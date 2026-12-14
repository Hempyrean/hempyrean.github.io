///////////////////////////////////////////////////////////////////////////////
// SceneValidator.cpp
//
// What this file does:
// Checks a whole scene before any of it reaches the graphics card. The scene
// can come from a database file that someone else could edit, so every value
// is treated as untrusted input.
//
// Instead of stopping at the first problem, Validate() collects every problem
// it finds. That way one run shows the whole list of what needs fixing.
//
// Some rules here cannot be written as database constraints, such as the
// shader supporting only one directional light. That is why this check still
// runs after the database has done its own checks.
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "SceneValidator.h"
#include "LightingRig.h"
#include "TextureRegistry.h"

#include <cmath>
#include <unordered_set>

namespace
{
	// Small helpers used by the checks below. IsFinite rejects NaN and infinity,
	// which would otherwise spread through every matrix they touch.
	bool IsFinite(const glm::vec2& v) { return std::isfinite(v.x) && std::isfinite(v.y); }
	bool IsFinite(const glm::vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

	bool AllPositive(const glm::vec2& v) { return v.x > 0.0f && v.y > 0.0f; }
	bool AllPositive(const glm::vec3& v) { return v.x > 0.0f && v.y > 0.0f && v.z > 0.0f; }

	bool InUnitRange(float value) { return std::isfinite(value) && value >= 0.0f && value <= 1.0f; }
	bool InUnitRange(const glm::vec3& v) { return InUnitRange(v.x) && InUnitRange(v.y) && InUnitRange(v.z); }
	bool InUnitRange(const glm::vec4& v) { return InUnitRange(glm::vec3(v)) && InUnitRange(v.w); }

	// Adds a "where: problem" message to the result, for example
	// "object 'Lamp' part 'Cap': color must be between 0 and 1".
	class ErrorList
	{
	public:
		explicit ErrorList(std::vector<std::string>& errors) : m_errors(errors) {}
		void Add(const std::string& where, const std::string& problem)
		{
			m_errors.push_back(where + ": " + problem);
		}
	private:
		std::vector<std::string>& m_errors;
	};
}

// Checks textures, materials, lights, objects, and parts, in that order.
// Textures and materials are checked first so that parts can be checked
// against the tags that actually exist. maxTextures is the number of texture
// units this graphics card provides, minus the one used for the fallback.
ValidationResult SceneValidator::Validate(const SceneDefinition& scene, std::size_t maxTextures)
{
	ValidationResult result;
	ErrorList errors(result.errors);

	// ---- textures ----
	if (scene.textures.size() > maxTextures)
	{
		errors.Add("textures", "scene needs " + std::to_string(scene.textures.size()) +
			" textures but only " + std::to_string(maxTextures) + " units are available");
	}
	std::unordered_set<std::string> textureTags;
	for (const TextureDefinition& texture : scene.textures)
	{
		const std::string where = "texture '" + texture.tag + "'";
		if (texture.tag.empty() || texture.tag.size() > TextureRegistry::kMaxTagLength)
		{
			errors.Add(where, "tag is empty or too long");
		}
		else if (!textureTags.insert(texture.tag).second)
		{
			errors.Add(where, "duplicate tag");
		}
		if (!TexturePathPolicy::IsSafeRelativePath(texture.file))
		{
			errors.Add(where, "unsafe or invalid file path '" + texture.file + "'");
		}
	}

	// ---- materials ----
	std::unordered_set<std::string> materialTags;
	for (const MaterialDefinition& material : scene.materials)
	{
		const std::string where = "material '" + material.tag + "'";
		if (material.tag.empty())
		{
			errors.Add(where, "tag is empty");
		}
		else if (!materialTags.insert(material.tag).second)
		{
			errors.Add(where, "duplicate tag");
		}
		if (!InUnitRange(material.diffuseColor) || !InUnitRange(material.specularColor))
		{
			errors.Add(where, "colors must be between 0 and 1");
		}
		if (!std::isfinite(material.shininess) ||
			material.shininess < kMinShininess || material.shininess > kMaxShininess)
		{
			errors.Add(where, "shininess must be between 1 and 256");
		}
	}

	// Lights moved into the scene data in Milestone Four, so they are checked
	// here too, including against the number of slots in the shader.
	// ---- lights (Milestone Four) ----
	int directionalLights = 0;
	int pointLights = 0;
	for (std::size_t i = 0; i < scene.lights.size(); ++i)
	{
		const LightDefinition& light = scene.lights[i];
		const std::string where = "light " + std::to_string(i + 1);
		if (light.kind == LightKind::Directional)
		{
			++directionalLights;
			if (!IsFinite(light.direction) || glm::length(light.direction) < 1e-6f)
			{
				errors.Add(where, "direction must be a finite, non-zero vector");
			}
		}
		else
		{
			++pointLights;
			if (!IsFinite(light.position) ||
				std::fabs(light.position.x) > kWorldLimit ||
				std::fabs(light.position.y) > kWorldLimit ||
				std::fabs(light.position.z) > kWorldLimit)
			{
				errors.Add(where, "position is not finite or is outside the world bounds");
			}
		}
		if (!InUnitRange(light.ambient) || !InUnitRange(light.diffuse) || !InUnitRange(light.specular))
		{
			errors.Add(where, "colors must be between 0 and 1");
		}
	}
	if (directionalLights > LightingRig::kTotalDirectionalLights)
	{
		errors.Add("lights", "the shader supports only " +
			std::to_string(LightingRig::kTotalDirectionalLights) + " directional light");
	}
	if (pointLights > LightingRig::kTotalPointLights)
	{
		errors.Add("lights", "the shader supports only " +
			std::to_string(LightingRig::kTotalPointLights) + " point lights");
	}

	// Every part must have a finite transform, a scale above zero (a zero scale
	// makes the matrix impossible to invert), and a texture or color that is valid,
	// plus a material that exists.
	// ---- objects and parts ----
	if (scene.objects.empty())
	{
		errors.Add("scene", "has no objects");
	}
	if (scene.objects.size() > kMaxObjects)
	{
		errors.Add("scene", "has more than " + std::to_string(kMaxObjects) + " objects");
	}

	std::unordered_set<std::string> objectNames;
	for (const ObjectDefinition& object : scene.objects)
	{
		const std::string where = "object '" + object.name + "'";
		if (object.name.empty())
		{
			errors.Add(where, "name is empty");
		}
		else if (!objectNames.insert(object.name).second)
		{
			errors.Add(where, "duplicate name");
		}
		if (!IsFinite(object.basePosition) ||
			std::fabs(object.basePosition.x) > kWorldLimit ||
			std::fabs(object.basePosition.y) > kWorldLimit ||
			std::fabs(object.basePosition.z) > kWorldLimit)
		{
			errors.Add(where, "base position is not finite or is outside the world bounds");
		}
		if (object.parts.empty())
		{
			errors.Add(where, "has no parts");
		}
		if (object.parts.size() > kMaxPartsPerObject)
		{
			errors.Add(where, "has more than " + std::to_string(kMaxPartsPerObject) + " parts");
		}

		for (const PartDefinition& part : object.parts)
		{
			const std::string partWhere = where + " part '" + part.name + "'";
			const Transform& t = part.local;
			if (!IsFinite(t.scale) || !IsFinite(t.rotationDegrees) || !IsFinite(t.position))
			{
				errors.Add(partWhere, "transform contains a value that is not a finite number");
			}
			else if (!AllPositive(t.scale))
			{
				errors.Add(partWhere, "scale must be greater than zero on every axis");
			}

			if (part.look.useTexture)
			{
				if (textureTags.find(part.look.textureTag) == textureTags.end())
				{
					errors.Add(partWhere, "uses unknown texture '" + part.look.textureTag + "'");
				}
				if (!IsFinite(part.look.uvScale) || !AllPositive(part.look.uvScale))
				{
					errors.Add(partWhere, "UV scale must be greater than zero");
				}
			}
			else if (!InUnitRange(part.look.color))
			{
				errors.Add(partWhere, "color must be between 0 and 1");
			}

			if (materialTags.find(part.materialTag) == materialTags.end())
			{
				errors.Add(partWhere, "uses unknown material '" + part.materialTag + "'");
			}
		}
	}

	return result;
}
