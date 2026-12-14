///////////////////////////////////////////////////////////////////////////////
// TestDatabase.h
//
// Shared helpers for the Milestone Four database tests: a temporary
// folder that is deleted afterward, the schema and seed scripts from the
// database folder, and a check that two scenes are exactly equal.
//
// CMake passes SCENE_SOURCE_DIR so the tests can find database/*.sql.
//
// CS 499 Computer Science Capstone, Milestone Four
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "SceneDatabase.h"
#include "SceneTypes.h"
#include "SqliteHandle.h"

#include <chrono>
#include <filesystem>
#include <string>

#ifndef SCENE_SOURCE_DIR
#define SCENE_SOURCE_DIR "."
#endif

namespace testdb
{
	// A folder under the system temp folder, removed when this goes out
	// of scope, so the tests never touch the real scene database.
	class TempFolder
	{
	public:
		TempFolder()
		{
			const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
			m_path = std::filesystem::temp_directory_path() /
				("mushroom_db_tests_" + std::to_string(stamp) + "_" + std::to_string(++Counter()));
			std::filesystem::create_directories(m_path);
		}
		~TempFolder()
		{
			std::error_code ec;
			std::filesystem::remove_all(m_path, ec);
		}
		TempFolder(const TempFolder&) = delete;
		TempFolder& operator=(const TempFolder&) = delete;

		std::string File(const std::string& name) const { return (m_path / name).string(); }

	private:
		static int& Counter()
		{
			static int counter = 0;
			return counter;
		}
		std::filesystem::path m_path;
	};

	inline std::string ReadScript(const std::string& name)
	{
		std::string text;
		std::string error;
		ReadTextFile(std::string(SCENE_SOURCE_DIR) + "/database/" + name, text, SceneDatabase::kMaxScriptBytes, error);
		return text;
	}

	inline std::string Schema() { return ReadScript("schema.sql"); }
	inline std::string Seed() { return ReadScript("seed_mushroom_scene.sql"); }

	// builds a database from schema.sql and the seed script
	inline bool MakeSeedDatabase(const std::string& path)
	{
		std::string error;
		return SceneDatabase::CreateFromScripts(path, Schema(), Seed(), error);
	}

	// opens a database for a test to change on purpose
	inline bool OpenForWriting(const std::string& path, SqliteConnection& db)
	{
		std::string error;
		return db.Open(path, SqliteConnection::Mode::ReadWrite, error);
	}

	// ---- exact comparison of two scenes ----

	inline bool Same(const glm::vec2& a, const glm::vec2& b) { return a == b; }
	inline bool Same(const glm::vec3& a, const glm::vec3& b) { return a == b; }
	inline bool Same(const glm::vec4& a, const glm::vec4& b) { return a == b; }

	// Returns an empty string when the scenes match, otherwise the first
	// difference. Floats are compared exactly, not with a tolerance,
	// because the database must give back the very same values.
	inline std::string FirstDifference(const SceneDefinition& a, const SceneDefinition& b)
	{
		if (a.name != b.name) return "scene name";
		if (a.textures.size() != b.textures.size()) return "texture count";
		for (std::size_t i = 0; i < a.textures.size(); ++i)
		{
			if (a.textures[i].tag != b.textures[i].tag || a.textures[i].file != b.textures[i].file)
				return "texture " + a.textures[i].tag;
		}
		if (a.materials.size() != b.materials.size()) return "material count";
		for (std::size_t i = 0; i < a.materials.size(); ++i)
		{
			const MaterialDefinition& x = a.materials[i];
			const MaterialDefinition& y = b.materials[i];
			if (x.tag != y.tag || !Same(x.diffuseColor, y.diffuseColor) ||
				!Same(x.specularColor, y.specularColor) || x.shininess != y.shininess)
				return "material " + x.tag;
		}
		if (a.lights.size() != b.lights.size()) return "light count";
		for (std::size_t i = 0; i < a.lights.size(); ++i)
		{
			const LightDefinition& x = a.lights[i];
			const LightDefinition& y = b.lights[i];
			if (x.kind != y.kind || !Same(x.ambient, y.ambient) || !Same(x.diffuse, y.diffuse) ||
				!Same(x.specular, y.specular))
				return "light " + std::to_string(i + 1);
			if (x.kind == LightKind::Directional ? !Same(x.direction, y.direction) : !Same(x.position, y.position))
				return "light " + std::to_string(i + 1) + " direction or position";
		}
		if (a.objects.size() != b.objects.size()) return "object count";
		for (std::size_t i = 0; i < a.objects.size(); ++i)
		{
			const ObjectDefinition& x = a.objects[i];
			const ObjectDefinition& y = b.objects[i];
			if (x.name != y.name || !Same(x.basePosition, y.basePosition) || x.parts.size() != y.parts.size())
				return "object " + x.name;
			for (std::size_t j = 0; j < x.parts.size(); ++j)
			{
				const PartDefinition& p = x.parts[j];
				const PartDefinition& q = y.parts[j];
				const std::string where = "part " + x.name + "/" + p.name;
				if (p.name != q.name || p.mesh != q.mesh || p.materialTag != q.materialTag) return where;
				if (!Same(p.local.scale, q.local.scale) || !Same(p.local.rotationDegrees, q.local.rotationDegrees) ||
					!Same(p.local.position, q.local.position))
					return where + " transform";
				if (p.look.useTexture != q.look.useTexture) return where + " appearance";
				if (p.look.useTexture && (p.look.textureTag != q.look.textureTag || !Same(p.look.uvScale, q.look.uvScale)))
					return where + " texture";
				if (!p.look.useTexture && !Same(p.look.color, q.look.color)) return where + " color";
			}
		}
		return "";
	}
}
