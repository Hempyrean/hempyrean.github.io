///////////////////////////////////////////////////////////////////////////////
// SQLiteSceneSource.cpp
//
// What this file does:
// Loads the mushroom scene from a SQLite database file and turns it into a
// SceneDefinition, the same structure HardcodedSceneSource builds in code.
// Because both classes implement ISceneSource, the renderer does not know or
// care which one supplied the scene.
//
// How the load works (the numbered steps match the comments in Load()):
//   1) open the file read-only
//   2) check it is a real, undamaged scene database of the right version
//   3) find the scene by name
//   4) read its textures, materials, and lights
//   5) read the whole scene graph with one recursive query
//   6) make sure every node in the file was actually reached
//
// Security notes:
// Every value is passed to SQLite as a bound parameter (?1, ?2, ...), never
// pasted into the SQL text, so a scene name cannot inject SQL. Every value
// read back is checked for type and length before it is used, and the
// SceneValidator checks the finished scene again after this file returns.
//
// CS 499 Computer Science Capstone, Milestone Four
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "SQLiteSceneSource.h"

#include "SceneDatabase.h"
#include "SceneGraph.h"
#include "SqliteHandle.h"
#include "TextureRegistry.h"

#include <unordered_map>
#include <utility>

namespace
{
	// Upper limits for text read from the file. Anything longer is refused, so a
	// damaged or hostile file cannot make the program use huge strings.
	constexpr std::size_t kMaxNameLength = 64;
	constexpr std::size_t kMaxSceneNameLength = 128;
	constexpr std::size_t kMaxPathLength = 260;

	// The whole scene graph in one query. The first SELECT finds the
	// roots (objects) and the second joins each node found so far to its
	// children. "tree.depth < ?2" stops the walk at the scene graph's
	// depth limit. ORDER BY depth means every parent is read before its
	// children, the same order SceneGraph stores its nodes in.
	constexpr const char* kTreeQuery = R"SQL(
WITH RECURSIVE tree (node_id, depth) AS (
    SELECT node_id, 0
      FROM node
     WHERE scene_id = ?1 AND parent_id IS NULL
    UNION ALL
    SELECT child.node_id, tree.depth + 1
      FROM node AS child
      JOIN tree ON child.parent_id = tree.node_id
     WHERE child.scene_id = ?1 AND tree.depth < ?2
)
SELECT n.node_id, n.parent_id, tree.depth, n.name, mesh.name,
       n.scale_x, n.scale_y, n.scale_z,
       n.rotation_x, n.rotation_y, n.rotation_z,
       n.position_x, n.position_y, n.position_z,
       tex.tag, n.uv_scale_u, n.uv_scale_v,
       n.color_r, n.color_g, n.color_b, n.color_a,
       mat.tag, n.texture_id IS NOT NULL
  FROM tree
  JOIN node AS n ON n.node_id = tree.node_id
  LEFT JOIN mesh_type AS mesh ON mesh.mesh_type_id = n.mesh_type_id
  LEFT JOIN texture   AS tex  ON tex.texture_id = n.texture_id AND tex.scene_id = n.scene_id
  LEFT JOIN material  AS mat  ON mat.material_id = n.material_id AND mat.scene_id = n.scene_id
 ORDER BY tree.depth, n.sort_order, n.node_id
 LIMIT ?3
)SQL";

	// Reads columns from the current row and remembers the first
	// problem, so the loading code can read a whole row and check once.
	class RowReader
	{
	public:
		RowReader(const SqliteStatement& statement, std::string where)
			: m_statement(statement), m_where(std::move(where))
		{
		}

		float Float(int column)
		{
			double value = 0.0;
			if (!m_statement.GetDouble(column, value))
			{
				// Fail() records the problem but still returns a value, so the caller
				// can read the rest of the row and check Ok() once at the end.
				Fail(column, "is not a number");
			}
			return static_cast<float>(value);
		}

		glm::vec3 Vec3(int first)
		{
			const float x = Float(first);
			const float y = Float(first + 1);
			const float z = Float(first + 2);
			return glm::vec3(x, y, z);
		}

		std::int64_t Int(int column)
		{
			std::int64_t value = 0;
			if (!m_statement.GetInt(column, value))
			{
				Fail(column, "is not a whole number");
			}
			return value;
		}

		std::string Text(int column, std::size_t maxLength)
		{
			std::string value;
			if (!m_statement.GetText(column, value, maxLength) || value.empty())
			{
				Fail(column, "is missing, empty, or longer than " + std::to_string(maxLength) + " characters");
			}
			return value;
		}

		// returns false when the column is NULL
		bool OptionalText(int column, std::size_t maxLength, std::string& outValue)
		{
			if (m_statement.ColumnIsNull(column))
			{
				return false;
			}
			outValue = Text(column, maxLength);
			return true;
		}

		void Fail(const std::string& problem)
		{
			if (m_ok)
			{
				m_ok = false;
				m_error = m_where + ": " + problem;
			}
		}

		bool Ok() const { return m_ok; }
		const std::string& Error() const { return m_error; }

	private:
		void Fail(int column, const std::string& problem)
		{
			Fail("column " + std::to_string(column + 1) + " " + problem);
		}

		const SqliteStatement& m_statement;
		std::string m_where;
		bool m_ok = true;
		std::string m_error;
	};

	// Returns true (and fills in outError) when SQLite reported an error while
	// stepping through results. Reaching the end of the rows is not an error.
	bool StepFailed(SqliteStatement::StepResult result, const SqliteConnection& db,
		const std::string& what, std::string& outError)
	{
		if (result == SqliteStatement::StepResult::Error)
		{
			outError = "could not read " + what + ": " + db.LastError();
			return true;
		}
		return false;
	}

	// keeps a name that came from outside short enough for a log line
	std::string Shorten(const std::string& text)
	{
		return text.size() <= 64 ? text : text.substr(0, 61) + "...";
	}
}

// Only stores the file path and scene name. Nothing is opened until Load().
SQLiteSceneSource::SQLiteSceneSource(std::string databasePath, std::string sceneName)
	: m_path(std::move(databasePath)), m_sceneName(std::move(sceneName))
{
}

// Short description used in log messages, for example
// "Loaded scene from SQLite database 'mushroom_scene.db'".
std::string SQLiteSceneSource::Describe() const
{
	return "SQLite database '" + m_path + "'";
}

// Reads the scene into outScene. On any problem it returns false with a
// readable message in outError and leaves outScene unchanged, so the program
// never draws a half-loaded scene.
bool SQLiteSceneSource::Load(SceneDefinition& outScene, std::string& outError)
{
	if (m_sceneName.empty() || m_sceneName.size() > kMaxSceneNameLength)
	{
		outError = "scene name must be 1 to " + std::to_string(kMaxSceneNameLength) + " characters";
		return false;
	}

	// ---- 1) open read-only and 2) check the file ----
	SqliteConnection db;
	if (!db.Open(m_path, SqliteConnection::Mode::ReadOnly, outError) ||
		!SceneDatabase::CheckDatabase(db, outError))
	{
		return false;
	}

	// Everything is built into this local copy first and only moved into
	// outScene at the very end, once every check has passed.
	SceneDefinition scene;

	// ---- 3) find the scene by name (bound parameter, not string building) ----
	std::int64_t sceneId = 0;
	{
		SqliteStatement find;
		if (!db.Prepare("SELECT scene_id, name FROM scene WHERE name = ?1", find, outError))
		{
			return false;
		}
		find.BindText(1, m_sceneName);
		const SqliteStatement::StepResult result = find.Step();
		if (StepFailed(result, db, "scene", outError))
		{
			return false;
		}
		if (result != SqliteStatement::StepResult::Row)
		{
			outError = "no scene named '" + Shorten(m_sceneName) + "' in the database";
			return false;
		}
		RowReader row(find, "scene");
		sceneId = row.Int(0);
		scene.name = row.Text(1, kMaxSceneNameLength);
		if (!row.Ok())
		{
			outError = row.Error();
			return false;
		}
	}

	// Each query below asks for one row more than the limit (LIMIT ?2 is the
	// limit plus one). If that extra row comes back, the file has too many
	// entries and is refused, without reading an unlimited number of rows.
	// ---- 4a) textures, in saved order so the texture slots match ----
	{
		SqliteStatement query;
		if (!db.Prepare("SELECT tag, file FROM texture WHERE scene_id = ?1 ORDER BY texture_id LIMIT ?2",
			query, outError))
		{
			return false;
		}
		query.BindInt(1, sceneId);
		query.BindInt(2, static_cast<std::int64_t>(kMaxTextures + 1));
		SqliteStatement::StepResult result;
		while ((result = query.Step()) == SqliteStatement::StepResult::Row)
		{
			RowReader row(query, "texture " + std::to_string(scene.textures.size() + 1));
			TextureDefinition texture;
			texture.tag = row.Text(0, TextureRegistry::kMaxTagLength);
			texture.file = row.Text(1, kMaxPathLength);
			if (!row.Ok())
			{
				outError = row.Error();
				return false;
			}
			scene.textures.push_back(std::move(texture));
		}
		if (StepFailed(result, db, "textures", outError))
		{
			return false;
		}
		if (scene.textures.size() > kMaxTextures)
		{
			outError = "scene has more than " + std::to_string(kMaxTextures) + " textures";
			return false;
		}
	}

	// ---- 4b) materials ----
	{
		SqliteStatement query;
		if (!db.Prepare(
			"SELECT tag, diffuse_r, diffuse_g, diffuse_b, specular_r, specular_g, specular_b, shininess "
			"FROM material WHERE scene_id = ?1 ORDER BY material_id LIMIT ?2", query, outError))
		{
			return false;
		}
		query.BindInt(1, sceneId);
		query.BindInt(2, static_cast<std::int64_t>(kMaxMaterials + 1));
		SqliteStatement::StepResult result;
		while ((result = query.Step()) == SqliteStatement::StepResult::Row)
		{
			RowReader row(query, "material " + std::to_string(scene.materials.size() + 1));
			MaterialDefinition material;
			material.tag = row.Text(0, kMaxNameLength);
			material.diffuseColor = row.Vec3(1);
			material.specularColor = row.Vec3(4);
			material.shininess = row.Float(7);
			if (!row.Ok())
			{
				outError = row.Error();
				return false;
			}
			scene.materials.push_back(std::move(material));
		}
		if (StepFailed(result, db, "materials", outError))
		{
			return false;
		}
		if (scene.materials.size() > kMaxMaterials)
		{
			outError = "scene has more than " + std::to_string(kMaxMaterials) + " materials";
			return false;
		}
	}

	// ---- 4c) lights ----
	{
		SqliteStatement query;
		if (!db.Prepare(
			"SELECT kind, direction_x, direction_y, direction_z, position_x, position_y, position_z, "
			"ambient_r, ambient_g, ambient_b, diffuse_r, diffuse_g, diffuse_b, "
			"specular_r, specular_g, specular_b "
			"FROM light WHERE scene_id = ?1 ORDER BY sort_order LIMIT ?2", query, outError))
		{
			return false;
		}
		query.BindInt(1, sceneId);
		query.BindInt(2, static_cast<std::int64_t>(kMaxLights + 1));
		SqliteStatement::StepResult result;
		while ((result = query.Step()) == SqliteStatement::StepResult::Row)
		{
			RowReader row(query, "light " + std::to_string(scene.lights.size() + 1));
			LightDefinition light;
			// The kind column is stored as text. Anything other than the two kinds
			// the shader understands is refused.
			const std::string kind = row.Text(0, 16);
			if (kind == "directional")
			{
				light.kind = LightKind::Directional;
			}
			else if (kind == "point")
			{
				light.kind = LightKind::Point;
			}
			else
			{
				row.Fail("unknown light kind '" + Shorten(kind) + "'");
			}
			light.direction = row.Vec3(1);
			light.position = row.Vec3(4);
			light.ambient = row.Vec3(7);
			light.diffuse = row.Vec3(10);
			light.specular = row.Vec3(13);
			if (!row.Ok())
			{
				outError = row.Error();
				return false;
			}
			scene.lights.push_back(light);
		}
		if (StepFailed(result, db, "lights", outError))
		{
			return false;
		}
		if (scene.lights.size() > kMaxLights)
		{
			outError = "scene has more than " + std::to_string(kMaxLights) + " lights";
			return false;
		}
	}

	// ---- 5) the scene graph, with one recursive query ----
	std::size_t nodesRead = 0;
	{
		SqliteStatement query;
		if (!db.Prepare(kTreeQuery, query, outError))
		{
			return false;
		}
		query.BindInt(1, sceneId);
		query.BindInt(2, static_cast<std::int64_t>(SceneGraph::kMaxDepth));
		query.BindInt(3, static_cast<std::int64_t>(kMaxNodes + 1));

		// Lets each part find its object in O(1) time using the parent_id column.
		// node id of each object to its position in scene.objects
		std::unordered_map<std::int64_t, std::size_t> objectIndexById;

		SqliteStatement::StepResult result;
		while ((result = query.Step()) == SqliteStatement::StepResult::Row)
		{
			++nodesRead;
			if (nodesRead > kMaxNodes)
			{
				outError = "scene has more than " + std::to_string(kMaxNodes) + " nodes";
				return false;
			}

			RowReader row(query, "node " + std::to_string(nodesRead));
			const std::int64_t nodeId = row.Int(0);
			const std::int64_t depth = row.Int(2);
			const std::string name = row.Text(3, kMaxNameLength);
			if (!row.Ok())
			{
				outError = row.Error();
				return false;
			}

			// Depth 0 rows are objects (they have no parent). Deeper rows are parts.
			if (depth == 0)
			{
				// an object: name and base position only
				ObjectDefinition object;
				object.name = name;
				object.basePosition = row.Vec3(11);
				if (!row.Ok())
				{
					outError = row.Error();
					return false;
				}
				objectIndexById[nodeId] = scene.objects.size();
				scene.objects.push_back(std::move(object));
				continue;
			}

			// The database could store deeper trees, but this scene format only has
			// objects and their parts, so anything nested deeper is refused.
			if (depth > kPartDepth)
			{
				outError = "node '" + Shorten(name) + "' is nested " + std::to_string(depth) +
					" levels deep, but this scene format supports only objects and their parts";
				return false;
			}

			// a part: parents are always read first because of ORDER BY depth
			const auto parent = objectIndexById.find(row.Int(1));
			if (parent == objectIndexById.end())
			{
				outError = "part '" + Shorten(name) + "' has no parent object";
				return false;
			}

			PartDefinition part;
			part.name = name;

			std::string meshName;
			if (!row.OptionalText(4, 32, meshName) || !SceneDatabase::MeshTypeFromName(meshName, part.mesh))
			{
				row.Fail("part '" + Shorten(name) + "' has a missing or unknown mesh type");
			}

			part.local.scale = row.Vec3(5);
			part.local.rotationDegrees = row.Vec3(8);
			part.local.position = row.Vec3(11);

			std::string textureTag;
			// A part either uses a texture or a plain color. Column 22 says whether the
			// part's texture_id is set, which tells a missing texture apart from a part
			// that was meant to use a color.
			const bool hasTextureId = row.Int(22) != 0;
			if (row.OptionalText(14, TextureRegistry::kMaxTagLength, textureTag))
			{
				part.look = Appearance::Texture(textureTag, row.Float(15), row.Float(16));
			}
			else if (hasTextureId)
			{
				// the id is set but the join found nothing, so it points
				// to a texture that is missing or in another scene
				row.Fail("part '" + Shorten(name) + "' refers to a texture outside this scene");
			}
			else
			{
				part.look = Appearance::Color(row.Float(17), row.Float(18), row.Float(19), row.Float(20));
			}

			if (!row.OptionalText(21, kMaxNameLength, part.materialTag))
			{
				row.Fail("part '" + Shorten(name) + "' has no material in this scene");
			}

			if (!row.Ok())
			{
				outError = row.Error();
				return false;
			}
			scene.objects[parent->second].parts.push_back(std::move(part));
		}
		if (StepFailed(result, db, "scene graph", outError))
		{
			return false;
		}
	}

	// The recursive query only starts from objects, so a node inside a parent
	// cycle, or nested too deeply, is silently never reached. Comparing the number
	// of nodes read with the number in the table is what catches that case.
	// ---- 6) every node must have been reached from an object ----
	{
		SqliteStatement count;
		if (!db.Prepare("SELECT count(*) FROM node WHERE scene_id = ?1", count, outError))
		{
			return false;
		}
		count.BindInt(1, sceneId);
		std::int64_t total = 0;
		if (count.Step() != SqliteStatement::StepResult::Row || !count.GetInt(0, total))
		{
			outError = "could not count nodes: " + db.LastError();
			return false;
		}
		if (static_cast<std::size_t>(total) != nodesRead)
		{
			outError = std::to_string(total - static_cast<std::int64_t>(nodesRead)) +
				" node(s) could not be reached from any object. They may form a parent cycle "
				"or be nested deeper than " + std::to_string(SceneGraph::kMaxDepth) + " levels";
			return false;
		}
	}

	outScene = std::move(scene);
	outError.clear();
	return true;
}
