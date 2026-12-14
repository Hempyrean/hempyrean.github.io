///////////////////////////////////////////////////////////////////////////////
// SQLiteSceneSource.h
//
// Loads a scene from a SQLite database file. It implements the same
// ISceneSource interface as HardcodedSceneSource (Milestone Two), so the
// renderer did not change at all to support the database.
//
// How a load works:
//   1) The file is opened read-only with query_only on, extension loading
//      off, triggers off, and symbolic links refused (least privilege:
//      the renderer can read the scene but has no way to change it).
//   2) CheckDatabase() confirms the file id, schema version, integrity,
//      and foreign keys before any row is read.
//   3) The scene is found by name with a bound parameter, never by
//      building a SQL string, so the name cannot inject SQL.
//   4) Textures, materials, and lights are read in their saved order.
//   5) The scene graph is read with one recursive common table
//      expression (WITH RECURSIVE). It starts at the objects (parent_id
//      IS NULL), walks down to their parts, and is ordered by depth so a
//      parent is always read before its children. The walk stops at
//      SceneGraph::kMaxDepth levels, and LIMIT caps the number of rows.
//   6) Every node of the scene must be reached by that walk. A node that
//      is not reached is part of a parent cycle or points to a missing
//      parent, and the load is refused.
//   7) Every column is read with a type check, and every string with a
//      length limit.
//
// SceneManager then runs SceneValidator on the result, exactly as it
// does for the built-in scene.
//
// CS 499 Computer Science Capstone, Milestone Four
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "ISceneSource.h"
#include "SceneValidator.h"

#include <string>

class SQLiteSceneSource : public ISceneSource
{
public:
	SQLiteSceneSource(std::string databasePath, std::string sceneName);

	bool Load(SceneDefinition& outScene, std::string& outError) override;
	std::string Describe() const override;

	// The scene format has objects (depth 0) and parts (depth 1). The
	// recursive query is allowed to walk as deep as the scene graph
	// supports, so a deeper tree is reported clearly instead of being
	// cut off without a warning.
	static constexpr int kPartDepth = 1;

	// the most rows read for one scene, from SceneValidator's limits
	static constexpr std::size_t kMaxNodes =
		SceneValidator::kMaxObjects * (1 + SceneValidator::kMaxPartsPerObject);
	static constexpr std::size_t kMaxTextures = 64;
	static constexpr std::size_t kMaxMaterials = 256;
	static constexpr std::size_t kMaxLights = 16;

private:
	std::string m_path;
	std::string m_sceneName;
};
