///////////////////////////////////////////////////////////////////////////////
// SceneDatabase.cpp
//
// What this file does:
// Helper functions shared by the scene loader, the scene_db_tool program,
// and the tests. They check that a file is a valid scene database, create a
// new database from the schema and seed scripts, and save a scene that was
// built in code into a database.
//
// Every function reports problems through outError instead of throwing, and
// every write happens inside a transaction, so a failed save leaves the
// database exactly as it was.
//
// CS 499 Computer Science Capstone, Milestone Four
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "SceneDatabase.h"

#include <sqlite3.h>

#include <filesystem>
#include <unordered_map>

namespace
{
	// Runs a query that returns a single number (such as a PRAGMA) and stores it
	// in outValue.
	bool QueryInt(const SqliteConnection& db, const char* sql, std::int64_t& outValue, std::string& outError)
	{
		SqliteStatement statement;
		if (!db.Prepare(sql, statement, outError))
		{
			return false;
		}
		if (statement.Step() != SqliteStatement::StepResult::Row || !statement.GetInt(0, outValue))
		{
			outError = std::string("could not read result of '") + sql + "'";
			return false;
		}
		return true;
	}

	// Runs a prepared INSERT and reports which row failed.
	bool StepInsert(SqliteStatement& statement, const SqliteConnection& db,
		const std::string& what, std::string& outError)
	{
		if (statement.Step() != SqliteStatement::StepResult::Done)
		{
			outError = "could not save " + what + ": " + db.LastError();
			return false;
		}
		statement.Reset();
		return true;
	}

	// Binds three floats to ?first, ?first+1, ?first+2.
	bool BindVec3(SqliteStatement& statement, int first, const glm::vec3& v)
	{
		return statement.BindDouble(first, v.x) &&
			statement.BindDouble(first + 1, v.y) &&
			statement.BindDouble(first + 2, v.z);
	}
}

namespace SceneDatabase
{
	// Turns a mesh name stored in the database (such as "cylinder") back into a
	// MeshType. Returns false for any name the program does not know.
	bool MeshTypeFromName(const std::string& name, MeshType& outType)
	{
		const MeshType all[] = {
			MeshType::Box, MeshType::Plane, MeshType::Cylinder, MeshType::Cone,
			MeshType::Prism, MeshType::Pyramid4, MeshType::Sphere, MeshType::HalfSphere,
			MeshType::TaperedCylinder, MeshType::Torus
		};
		for (MeshType type : all)
		{
			if (name == MeshTypeName(type))
			{
				outType = type;
				return true;
			}
		}
		return false;
	}

	// Decides whether an open file can be trusted before anything is read from
	// it. It checks, in order:
	//   application_id  the file was made for this program
	//   user_version    the schema version matches what this code expects
	//   quick_check     the file is not damaged
	//   foreign_key_check  every reference points to a row that exists
	// The last check matters because another tool could have edited the file with
	// foreign keys turned off.
	bool CheckDatabase(const SqliteConnection& db, std::string& outError)
	{
		std::int64_t applicationId = 0;
		std::int64_t version = 0;
		if (!QueryInt(db, "PRAGMA application_id", applicationId, outError) ||
			!QueryInt(db, "PRAGMA user_version", version, outError))
		{
			return false;
		}
		if (applicationId != kApplicationId)
		{
			outError = "this file is not a mushroom scene database";
			return false;
		}
		if (version != kSchemaVersion)
		{
			outError = "database schema version is " + std::to_string(version) +
				" but this program needs version " + std::to_string(kSchemaVersion);
			return false;
		}

		// quick_check returns one row saying "ok" when the file is sound
		SqliteStatement check;
		if (!db.Prepare("PRAGMA quick_check", check, outError))
		{
			return false;
		}
		std::string status;
		if (check.Step() != SqliteStatement::StepResult::Row || !check.GetText(0, status, 256) || status != "ok")
		{
			outError = "database file is damaged (quick_check: " + status + ")";
			return false;
		}

		// foreign_key_check returns one row for every broken reference
		SqliteStatement keys;
		if (!db.Prepare("PRAGMA foreign_key_check", keys, outError))
		{
			return false;
		}
		const SqliteStatement::StepResult result = keys.Step();
		if (result == SqliteStatement::StepResult::Row)
		{
			std::string table;
			keys.GetText(0, table, 64);
			outError = "table '" + table + "' has a row that refers to something that does not exist";
			return false;
		}
		if (result == SqliteStatement::StepResult::Error)
		{
			outError = "could not check foreign keys: " + db.LastError();
			return false;
		}
		return true;
	}

	// Creates a brand new database at path by running the schema script and then
	// the seed script. It refuses to overwrite an existing file. The scripts run
	// in one transaction, so a failure leaves nothing half built, and the result
	// is checked with CheckDatabase() before returning.
	bool CreateFromScripts(const std::string& path, const std::string& schemaSql,
		const std::string& seedSql, std::string& outError)
	{
		std::error_code ec;
		if (std::filesystem::exists(path, ec))
		{
			outError = "'" + path + "' already exists";
			return false;
		}

		SqliteConnection db;
		if (!db.Open(path, SqliteConnection::Mode::ReadWriteCreate, outError))
		{
			return false;
		}

		{
			SqliteTransaction transaction(db);
			if (!transaction.Begun())
			{
				outError = "could not start a transaction: " + db.LastError();
				return false;
			}
			if (!db.ExecScript(schemaSql, outError))
			{
				outError = "schema " + outError;
				return false;
			}
			if (!seedSql.empty() && !db.ExecScript(seedSql, outError))
			{
				outError = "seed " + outError;
				return false;
			}
			if (!transaction.Commit(outError))
			{
				return false;
			}
		}
		return CheckDatabase(db, outError);
	}

	// Saves a scene that was built in code (for example by HardcodedSceneSource)
	// into an open database. The rows are written in dependency order: scene,
	// textures, materials, lights, then nodes, because nodes refer to the rows
	// written before them. Each insert remembers the new row id so later rows can
	// point to it. All values are bound as parameters.
	bool WriteScene(const SqliteConnection& db, const SceneDefinition& scene,
		const std::string& description, std::string& outError)
	{
		SqliteTransaction transaction(db);
		if (!transaction.Begun())
		{
			outError = "could not start a transaction: " + db.LastError();
			return false;
		}

		// ---- scene ----
		SqliteStatement insertScene;
		if (!db.Prepare("INSERT INTO scene (name, description) VALUES (?1, ?2)", insertScene, outError))
		{
			return false;
		}
		insertScene.BindText(1, scene.name);
		if (description.empty())
		{
			insertScene.BindNull(2);
		}
		else
		{
			insertScene.BindText(2, description);
		}
		if (!StepInsert(insertScene, db, "scene '" + scene.name + "'", outError))
		{
			return false;
		}
		// The id SQLite gave the new scene row. Every other row below belongs to it.
		const std::int64_t sceneId = sqlite3_last_insert_rowid(db.Raw());

		// The mesh_type table is filled by the schema script, so its ids are read
		// here instead of being assumed.
		// ---- mesh types: name to id ----
		std::unordered_map<std::string, std::int64_t> meshIds;
		{
			SqliteStatement meshes;
			if (!db.Prepare("SELECT mesh_type_id, name FROM mesh_type", meshes, outError))
			{
				return false;
			}
			while (meshes.Step() == SqliteStatement::StepResult::Row)
			{
				std::int64_t id = 0;
				std::string name;
				if (meshes.GetInt(0, id) && meshes.GetText(1, name, 32))
				{
					meshIds[name] = id;
				}
			}
		}

		// ---- textures ----
		std::unordered_map<std::string, std::int64_t> textureIds;
		SqliteStatement insertTexture;
		if (!db.Prepare("INSERT INTO texture (scene_id, tag, file) VALUES (?1, ?2, ?3)", insertTexture, outError))
		{
			return false;
		}
		for (const TextureDefinition& texture : scene.textures)
		{
			insertTexture.BindInt(1, sceneId);
			insertTexture.BindText(2, texture.tag);
			insertTexture.BindText(3, texture.file);
			if (!StepInsert(insertTexture, db, "texture '" + texture.tag + "'", outError))
			{
				return false;
			}
			textureIds[texture.tag] = sqlite3_last_insert_rowid(db.Raw());
		}

		// ---- materials ----
		std::unordered_map<std::string, std::int64_t> materialIds;
		SqliteStatement insertMaterial;
		if (!db.Prepare(
			"INSERT INTO material (scene_id, tag, diffuse_r, diffuse_g, diffuse_b, "
			"specular_r, specular_g, specular_b, shininess) "
			"VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)", insertMaterial, outError))
		{
			return false;
		}
		for (const MaterialDefinition& material : scene.materials)
		{
			insertMaterial.BindInt(1, sceneId);
			insertMaterial.BindText(2, material.tag);
			BindVec3(insertMaterial, 3, material.diffuseColor);
			BindVec3(insertMaterial, 6, material.specularColor);
			insertMaterial.BindDouble(9, material.shininess);
			if (!StepInsert(insertMaterial, db, "material '" + material.tag + "'", outError))
			{
				return false;
			}
			materialIds[material.tag] = sqlite3_last_insert_rowid(db.Raw());
		}

		// ---- lights ----
		SqliteStatement insertLight;
		if (!db.Prepare(
			"INSERT INTO light (scene_id, kind, sort_order, direction_x, direction_y, direction_z, "
			"position_x, position_y, position_z, ambient_r, ambient_g, ambient_b, "
			"diffuse_r, diffuse_g, diffuse_b, specular_r, specular_g, specular_b) "
			"VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18)",
			insertLight, outError))
		{
			return false;
		}
		for (std::size_t i = 0; i < scene.lights.size(); ++i)
		{
			const LightDefinition& light = scene.lights[i];
			insertLight.BindInt(1, sceneId);
			insertLight.BindText(2, light.kind == LightKind::Directional ? "directional" : "point");
			insertLight.BindInt(3, static_cast<std::int64_t>(i));
			BindVec3(insertLight, 4, light.direction);
			BindVec3(insertLight, 7, light.position);
			BindVec3(insertLight, 10, light.ambient);
			BindVec3(insertLight, 13, light.diffuse);
			BindVec3(insertLight, 16, light.specular);
			if (!StepInsert(insertLight, db, "light " + std::to_string(i + 1), outError))
			{
				return false;
			}
		}

		// ---- nodes: objects, then their parts ----
		SqliteStatement insertNode;
		if (!db.Prepare(
			"INSERT INTO node (scene_id, parent_id, name, sort_order, mesh_type_id, "
			"scale_x, scale_y, scale_z, rotation_x, rotation_y, rotation_z, "
			"position_x, position_y, position_z, texture_id, uv_scale_u, uv_scale_v, "
			"color_r, color_g, color_b, color_a, material_id) "
			"VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, "
			"?15, ?16, ?17, ?18, ?19, ?20, ?21, ?22)",
			insertNode, outError))
		{
			return false;
		}

		for (std::size_t objectIndex = 0; objectIndex < scene.objects.size(); ++objectIndex)
		{
			const ObjectDefinition& object = scene.objects[objectIndex];

			// Objects have no mesh, texture, or material of their own, so those columns
			// are NULL and the scale and color columns get neutral values.
			// object row: only a name, an order, and a base position
			insertNode.BindInt(1, sceneId);
			insertNode.BindNull(2);
			insertNode.BindText(3, object.name);
			insertNode.BindInt(4, static_cast<std::int64_t>(objectIndex));
			insertNode.BindNull(5);
			BindVec3(insertNode, 6, glm::vec3(1.0f));
			BindVec3(insertNode, 9, glm::vec3(0.0f));
			BindVec3(insertNode, 12, object.basePosition);
			insertNode.BindNull(15);
			insertNode.BindDouble(16, 1.0);
			insertNode.BindDouble(17, 1.0);
			for (int c = 18; c <= 21; ++c)
			{
				insertNode.BindDouble(c, 1.0);
			}
			insertNode.BindNull(22);
			if (!StepInsert(insertNode, db, "object '" + object.name + "'", outError))
			{
				return false;
			}
			const std::int64_t objectId = sqlite3_last_insert_rowid(db.Raw());

			for (std::size_t partIndex = 0; partIndex < object.parts.size(); ++partIndex)
			{
				const PartDefinition& part = object.parts[partIndex];
				const std::string where = "part '" + object.name + "/" + part.name + "'";

				const auto mesh = meshIds.find(MeshTypeName(part.mesh));
				const auto material = materialIds.find(part.materialTag);
				if (mesh == meshIds.end() || material == materialIds.end())
				{
					outError = "could not save " + where + ": unknown mesh or material";
					return false;
				}

				insertNode.BindInt(1, sceneId);
				insertNode.BindInt(2, objectId);
				insertNode.BindText(3, part.name);
				insertNode.BindInt(4, static_cast<std::int64_t>(partIndex));
				insertNode.BindInt(5, mesh->second);
				BindVec3(insertNode, 6, part.local.scale);
				BindVec3(insertNode, 9, part.local.rotationDegrees);
				BindVec3(insertNode, 12, part.local.position);
				if (part.look.useTexture)
				{
					const auto texture = textureIds.find(part.look.textureTag);
					if (texture == textureIds.end())
					{
						outError = "could not save " + where + ": unknown texture '" + part.look.textureTag + "'";
						return false;
					}
					insertNode.BindInt(15, texture->second);
				}
				else
				{
					insertNode.BindNull(15);
				}
				insertNode.BindDouble(16, part.look.uvScale.x);
				insertNode.BindDouble(17, part.look.uvScale.y);
				insertNode.BindDouble(18, part.look.color.r);
				insertNode.BindDouble(19, part.look.color.g);
				insertNode.BindDouble(20, part.look.color.b);
				insertNode.BindDouble(21, part.look.color.a);
				insertNode.BindInt(22, material->second);
				if (!StepInsert(insertNode, db, where, outError))
				{
					return false;
				}
			}
		}

		return transaction.Commit(outError);
	}
}
