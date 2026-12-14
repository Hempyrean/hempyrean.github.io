///////////////////////////////////////////////////////////////////////////////
// SceneTypes.h
//
// Plain data types that describe a scene: which textures and materials it
// needs, which objects it contains, and which meshes make up each object.
//
// In the original program this information was hard-coded inside five
// separate Render functions. Moving it into data means the renderer only
// needs one loop to draw any scene, and the same data can come from a
// SQLite database (added in Milestone Four) without changing the renderer.
//
// Milestone Four added LightDefinition, so the lights are data too.
//
// CS 499 Computer Science Capstone, Milestone Two and Four
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "Transform.h"

#include <string>
#include <vector>

// Every basic shape the scene can draw. HalfSphere uses the sphere mesh
// but calls the half-sphere draw method.
enum class MeshType
{
	Box,
	Plane,
	Cylinder,
	Cone,
	Prism,
	Pyramid4,
	Sphere,
	HalfSphere,
	TaperedCylinder,
	Torus
};

// Returns a readable name for a mesh type, used in error messages.
inline const char* MeshTypeName(MeshType type)
{
	switch (type)
	{
	case MeshType::Box:             return "Box";
	case MeshType::Plane:           return "Plane";
	case MeshType::Cylinder:        return "Cylinder";
	case MeshType::Cone:            return "Cone";
	case MeshType::Prism:           return "Prism";
	case MeshType::Pyramid4:        return "Pyramid4";
	case MeshType::Sphere:          return "Sphere";
	case MeshType::HalfSphere:      return "HalfSphere";
	case MeshType::TaperedCylinder: return "TaperedCylinder";
	case MeshType::Torus:           return "Torus";
	}
	return "Unknown";
}

// How a part's surface is colored: either a solid color or a texture.
struct Appearance
{
	bool useTexture = false;
	glm::vec4 color{ 1.0f, 1.0f, 1.0f, 1.0f };   // used when useTexture is false
	std::string textureTag;                       // used when useTexture is true
	glm::vec2 uvScale{ 1.0f, 1.0f };              // texture tiling

	static Appearance Color(float r, float g, float b, float a = 1.0f)
	{
		Appearance look;
		look.useTexture = false;
		look.color = glm::vec4(r, g, b, a);
		return look;
	}

	static Appearance Texture(const std::string& tag, float u = 1.0f, float v = 1.0f)
	{
		Appearance look;
		look.useTexture = true;
		look.textureTag = tag;
		look.uvScale = glm::vec2(u, v);
		return look;
	}
};

// One drawable mesh inside an object, such as the stem of a mushroom.
// Its transform is relative to the object's base position.
struct PartDefinition
{
	std::string name;
	MeshType mesh = MeshType::Box;
	Transform local;
	Appearance look;
	std::string materialTag;
};

// One object in the scene, such as the mushroom lamp.
struct ObjectDefinition
{
	std::string name;
	glm::vec3 basePosition{ 0.0f, 0.0f, 0.0f };
	std::vector<PartDefinition> parts;
};

// One texture image the scene needs. The file path is relative to the
// textures folder and is checked before it is opened.
struct TextureDefinition
{
	std::string tag;
	std::string file;
};

// Surface properties sent to the shader's Material struct.
struct MaterialDefinition
{
	std::string tag;
	glm::vec3 diffuseColor{ 1.0f, 1.0f, 1.0f };
	glm::vec3 specularColor{ 0.5f, 0.5f, 0.5f };
	float shininess = 32.0f;
};

// One light. The shader has one directional light and a fixed number of
// point lights (Milestone Four moved these values out of LightingRig so
// they can be stored in the database with the rest of the scene).
enum class LightKind
{
	Directional,
	Point
};

struct LightDefinition
{
	LightKind kind = LightKind::Point;
	glm::vec3 direction{ 0.0f, -1.0f, 0.0f };   // used by directional lights
	glm::vec3 position{ 0.0f, 0.0f, 0.0f };     // used by point lights
	glm::vec3 ambient{ 0.0f };
	glm::vec3 diffuse{ 0.0f };
	glm::vec3 specular{ 0.0f };
};

// Everything needed to prepare and draw one scene.
struct SceneDefinition
{
	std::string name;
	std::vector<TextureDefinition> textures;
	std::vector<MaterialDefinition> materials;
	std::vector<LightDefinition> lights;
	std::vector<ObjectDefinition> objects;

	// total number of meshes drawn each frame
	std::size_t PartCount() const
	{
		std::size_t count = 0;
		for (const ObjectDefinition& object : objects)
		{
			count += object.parts.size();
		}
		return count;
	}
};
