///////////////////////////////////////////////////////////////////////////////
// MaterialLibrary.h
//
// Stores the scene's materials and sends the right one to the shader
// before each mesh is drawn.
//
// The original code declared an m_objectMaterials vector and a
// FindMaterial() method but never filled the vector, never wrote the
// method, and never sent a material to the shader. The shader's
// material.diffuseColor stayed at zero, so the diffuse and specular
// lighting terms were always zero and only ambient light reached the
// objects. That is why the scene looked flat. Finishing the material
// system fixes the lighting.
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "IUniformSink.h"
#include "SceneTypes.h"

#include <string>
#include <unordered_map>
#include <unordered_set>

class MaterialLibrary
{
public:
	// Adds a material. Returns false if the tag is empty or already used.
	bool Add(const MaterialDefinition& material);

	// Returns the material for a tag, or nullptr if it is not defined.
	const MaterialDefinition* Find(const std::string& tag) const;

	// Sends a material to the shader. An unknown tag uses the default
	// material and prints a warning once.
	void Apply(const std::string& tag, IUniformSink& sink) const;

	std::size_t Size() const { return m_materials.size(); }

	// a neutral material used when a tag is missing
	static MaterialDefinition Default();

private:
	std::unordered_map<std::string, MaterialDefinition> m_materials;
	mutable std::unordered_set<std::string> m_warnedTags;
};
