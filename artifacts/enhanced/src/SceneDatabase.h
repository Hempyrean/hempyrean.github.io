///////////////////////////////////////////////////////////////////////////////
// SceneDatabase.h
//
// Shared pieces of the Milestone Four scene database:
//
//   * the file id and schema version every scene database must have
//   * CheckDatabase(), which every reader runs before trusting a file
//   * CreateFromScripts(), which builds a new database from schema.sql
//     and a seed script (used by scene_db_tool and the tests)
//   * WriteScene(), which saves a SceneDefinition into a database with
//     prepared INSERT statements inside one transaction (used by
//     scene_db_tool to export the built-in scene, and by the tests)
//
// The schema itself is in database/schema.sql.
//
// CS 499 Computer Science Capstone, Milestone Four
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "SceneTypes.h"
#include "SqliteHandle.h"

#include <cstdint>
#include <string>

namespace SceneDatabase
{
	// PRAGMA application_id: 0x4D534831, the letters "MSH1"
	constexpr std::int64_t kApplicationId = 0x4D534831;
	// PRAGMA user_version: bump this when schema.sql changes
	constexpr std::int64_t kSchemaVersion = 1;

	constexpr const char* kDefaultSceneName = "Mushroom Desk Scene";

	// largest script CreateFromScripts will read
	constexpr std::size_t kMaxScriptBytes = 4u << 20;

	// Refuses a database unless it has the right file id and schema
	// version, passes SQLite's quick integrity check, and has no rows
	// that break a foreign key. The last check matters because any tool
	// can write to the file with foreign keys switched off.
	bool CheckDatabase(const SqliteConnection& db, std::string& outError);

	// Creates a new database file from the schema and an optional seed
	// script, in one transaction, then runs CheckDatabase(). Refuses to
	// overwrite a file that already exists.
	bool CreateFromScripts(const std::string& path, const std::string& schemaSql,
		const std::string& seedSql, std::string& outError);

	// Saves a scene into a database that already has the schema. Every
	// value is bound to a prepared statement. Nothing is saved unless
	// every row is accepted.
	bool WriteScene(const SqliteConnection& db, const SceneDefinition& scene,
		const std::string& description, std::string& outError);

	// Turns a name from the mesh_type table into a MeshType.
	bool MeshTypeFromName(const std::string& name, MeshType& outType);
}
