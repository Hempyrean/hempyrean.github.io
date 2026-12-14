///////////////////////////////////////////////////////////////////////////////
// SceneValidator.h
//
// Checks a SceneDefinition before the renderer uses it. Since Milestone
// Four the scene normally comes from a database file that anyone could
// edit, so every value is treated as outside input. The validator collects
// every problem it finds instead of stopping at the first, so one run
// shows everything that needs fixing.
//
// Rules:
//   * textures: tags unique and non-empty, safe relative paths, and no
//     more textures than the texture-unit limit allows
//   * materials: tags unique and non-empty, colors between 0 and 1,
//     shininess between 1 and 256
//   * objects: names unique and non-empty, between 1 and kMaxPartsPerObject
//     parts, base position inside the world bounds
//   * parts: every number finite, scale and UV scale above zero, colors
//     between 0 and 1, texture and material tags that exist
//   * lights (Milestone Four): no more than the shader supports, finite
//     non-zero directions, positions inside the world bounds, and
//     colors between 0 and 1
//
// The database also enforces most of these rules with CHECK and FOREIGN
// KEY constraints. The validator still runs on every load, because a
// database file can be edited by any tool, and the program should not
// trust that the constraints were in place when the rows were written.
//
// CS 499 Computer Science Capstone, Milestone Two and Four
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "SceneTypes.h"

#include <string>
#include <vector>

struct ValidationResult
{
	std::vector<std::string> errors;
	bool IsValid() const { return errors.empty(); }
};

class SceneValidator
{
public:
	static constexpr std::size_t kMaxObjects = 1024;
	static constexpr std::size_t kMaxPartsPerObject = 64;
	static constexpr float kWorldLimit = 1000.0f;
	static constexpr float kMinShininess = 1.0f;
	static constexpr float kMaxShininess = 256.0f;

	// maxTextures is how many textures the TextureManager can hold
	static ValidationResult Validate(const SceneDefinition& scene, std::size_t maxTextures);
};
