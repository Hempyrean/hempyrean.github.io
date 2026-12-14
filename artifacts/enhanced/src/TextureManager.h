///////////////////////////////////////////////////////////////////////////////
// TextureManager.h
//
// Owns every OpenGL texture the scene uses. Textures are created when they
// are loaded and deleted in the destructor (RAII), so they can no longer
// leak.
//
// Fixes from the code review:
//   * DestroyGLTextures() called glGenTextures() instead of
//     glDeleteTextures(), so textures were never freed. The destructor
//     here deletes them.
//   * When an image had an unsupported channel count, the early return
//     skipped stbi_image_free() and leaked the GPU texture. Image memory
//     is now held by a smart pointer, and the format is checked before
//     any GPU texture is created.
//   * A missing texture used to send slot -1 to the shader with no
//     warning. A magenta and black checkerboard is now used instead,
//     so the problem is easy to see, and a warning is printed once.
//   * File paths are checked by TexturePathPolicy before they are opened.
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "TextureRegistry.h"

#include <GL/glew.h>

#include <string>
#include <unordered_set>
#include <vector>

class TextureManager
{
public:
	// textureRoot is the folder all texture paths are relative to.
	// maxUnits is the most texture units this scene may use. The real
	// limit is the smaller of this value and what the graphics card
	// reports.
	TextureManager(const std::string& textureRoot, std::size_t maxUnits = 16);
	~TextureManager();

	// a texture has exactly one owner, so copying is not allowed
	TextureManager(const TextureManager&) = delete;
	TextureManager& operator=(const TextureManager&) = delete;

	// Loads an image file and registers it under the given tag.
	bool Load(const std::string& tag, const std::string& relativeFile);

	// Binds every loaded texture to its texture unit.
	void BindAll() const;

	// Returns the texture unit for a tag, or the checkerboard's unit
	// if the tag was never loaded.
	int SlotFor(const std::string& tag) const;

	std::size_t LoadedCount() const { return m_registry.Size(); }
	std::size_t Capacity() const { return m_registry.Capacity(); }

private:
	static std::size_t QueryUnitLimit(std::size_t requested);
	void CreateFallbackTexture();

	std::string m_root;
	TextureRegistry m_registry;
	std::vector<GLuint> m_textureIds;   // indexed by registry slot
	GLuint m_fallbackId = 0;
	int m_fallbackUnit = 0;
	mutable std::unordered_set<std::string> m_warnedTags;
};
