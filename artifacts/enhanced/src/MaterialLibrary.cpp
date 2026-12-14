///////////////////////////////////////////////////////////////////////////////
// MaterialLibrary.cpp
//
// What this file does:
// Stores the scene's materials by tag and sends one to the shader before a
// part is drawn. A material controls how a surface reacts to light: its
// diffuse color, its specular (shine) color, and how sharp the shine is.
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "MaterialLibrary.h"

#include <iostream>

// Adds a material. Returns false for an empty tag or a tag already in use.
bool MaterialLibrary::Add(const MaterialDefinition& material)
{
	if (material.tag.empty())
	{
		return false;
	}
	return m_materials.emplace(material.tag, material).second;
}

// Returns the material with this tag, or nullptr if there is none.
const MaterialDefinition* MaterialLibrary::Find(const std::string& tag) const
{
	const auto found = m_materials.find(tag);
	return found == m_materials.end() ? nullptr : &found->second;
}

// A plain, neutral material used whenever a tag cannot be found, so a part
// is never drawn with its lighting switched off.
MaterialDefinition MaterialLibrary::Default()
{
	MaterialDefinition material;
	material.tag = "default";
	material.diffuseColor = glm::vec3(1.0f);
	material.specularColor = glm::vec3(0.5f);
	material.shininess = 32.0f;
	return material;
}

// Sends a material's values to the shader. A missing tag falls back to the
// default and is reported once, not on every frame.
void MaterialLibrary::Apply(const std::string& tag, IUniformSink& sink) const
{
	const MaterialDefinition* material = Find(tag);
	const MaterialDefinition fallback = Default();
	if (material == nullptr)
	{
		if (m_warnedTags.insert(tag).second)
		{
			std::cerr << "Missing material '" << tag << "', using default\n";
		}
		material = &fallback;
	}

	sink.SetVec3("material.diffuseColor", material->diffuseColor);
	sink.SetVec3("material.specularColor", material->specularColor);
	sink.SetFloat("material.shininess", material->shininess);
}
