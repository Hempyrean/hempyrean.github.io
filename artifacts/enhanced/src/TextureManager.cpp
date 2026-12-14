///////////////////////////////////////////////////////////////////////////////
// TextureManager.cpp
//
// What this file does:
// Owns every OpenGL texture the scene uses. It loads image files, uploads
// them to the graphics card, binds them to texture units, and frees them all
// in its destructor. Freeing in the destructor is the RAII pattern: the
// textures are released automatically when the TextureManager is destroyed,
// so they cannot leak.
//
// This fixes three problems from the original code: textures were never
// freed, image memory leaked on one error path, and a missing texture failed
// silently. A missing texture now shows a magenta checkerboard so the problem
// is easy to see.
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TextureManager.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <algorithm>
#include <iostream>
#include <memory>

namespace
{
	// stb_image memory is freed automatically when this pointer goes out
	// of scope, on every return path
	using ImagePtr = std::unique_ptr<unsigned char, decltype(&stbi_image_free)>;
}

// Must be created after the OpenGL context exists, because it asks the
// graphics card how many texture units it has and creates the fallback texture.
TextureManager::TextureManager(const std::string& textureRoot, std::size_t maxUnits)
	// one unit is kept for the checkerboard fallback texture
	: m_root(textureRoot),
	  m_registry(QueryUnitLimit(maxUnits) - 1)
{
	stbi_set_flip_vertically_on_load(true);
	CreateFallbackTexture();
}

// Frees every texture this class created.
TextureManager::~TextureManager()
{
	// The original DestroyGLTextures() called glGenTextures() here.
	if (!m_textureIds.empty())
	{
		glDeleteTextures(static_cast<GLsizei>(m_textureIds.size()), m_textureIds.data());
	}
	if (m_fallbackId != 0)
	{
		glDeleteTextures(1, &m_fallbackId);
	}
}

// Returns the smaller of the requested unit count and what the graphics card
// supports, so the program never asks for a unit that does not exist.
std::size_t TextureManager::QueryUnitLimit(std::size_t requested)
{
	GLint hardwareUnits = 0;
	glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &hardwareUnits);
	std::size_t limit = requested;
	if (hardwareUnits > 0)
	{
		limit = std::min(limit, static_cast<std::size_t>(hardwareUnits));
	}
	// need room for at least the fallback texture and one real texture
	return std::max<std::size_t>(limit, 2);
}

// Builds a tiny checkerboard in memory and uploads it. Parts whose texture is
// missing use this instead of drawing with an invalid texture slot.
void TextureManager::CreateFallbackTexture()
{
	// 8x8 magenta and black checkerboard
	unsigned char pixels[8 * 8 * 3];
	for (int y = 0; y < 8; ++y)
	{
		for (int x = 0; x < 8; ++x)
		{
			const bool magenta = ((x / 2) + (y / 2)) % 2 == 0;
			unsigned char* p = &pixels[(y * 8 + x) * 3];
			p[0] = magenta ? 255 : 0;
			p[1] = 0;
			p[2] = magenta ? 255 : 0;
		}
	}

	glGenTextures(1, &m_fallbackId);
	glBindTexture(GL_TEXTURE_2D, m_fallbackId);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 8, 8, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glBindTexture(GL_TEXTURE_2D, 0);

	// the fallback lives in the last unit, after every real texture
	m_fallbackUnit = static_cast<int>(m_registry.Capacity());
}

// Loads one image file and registers it under tag. Returns false, with a
// message on the console, if the path is unsafe, the tag is already used, the
// slots are full, or the file cannot be read. Each check happens before any
// GPU memory is created, so a failure never leaves a texture behind.
bool TextureManager::Load(const std::string& tag, const std::string& relativeFile)
{
	if (!TexturePathPolicy::IsSafeRelativePath(relativeFile))
	{
		std::cerr << "Texture rejected, unsafe path: " << relativeFile << '\n';
		return false;
	}
	if (m_registry.Find(tag))
	{
		std::cerr << "Texture tag already loaded: " << tag << '\n';
		return false;
	}
	if (m_registry.IsFull())
	{
		std::cerr << "Texture limit of " << m_registry.Capacity()
			<< " reached, cannot load: " << tag << '\n';
		return false;
	}

	const std::string fullPath = m_root + "/" + relativeFile;
	int width = 0;
	int height = 0;
	int channels = 0;
	ImagePtr image(stbi_load(fullPath.c_str(), &width, &height, &channels, 0), &stbi_image_free);
	if (!image)
	{
		std::cerr << "Could not load image: " << fullPath << '\n';
		return false;
	}

	// check the format before creating anything on the GPU
	GLenum internalFormat = 0;
	GLenum pixelFormat = 0;
	if (channels == 3)
	{
		internalFormat = GL_RGB8;
		pixelFormat = GL_RGB;
	}
	else if (channels == 4)
	{
		internalFormat = GL_RGBA8;
		pixelFormat = GL_RGBA;
	}
	else
	{
		std::cerr << "Unsupported channel count (" << channels << ") in " << fullPath << '\n';
		return false;   // image memory is freed by ImagePtr
	}

	// Upload the image and build mipmaps (smaller copies used when the
	// texture is far away), then unbind so later code starts from a clean state.
	GLuint textureId = 0;
	glGenTextures(1, &textureId);
	glBindTexture(GL_TEXTURE_2D, textureId);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(internalFormat), width, height, 0,
		pixelFormat, GL_UNSIGNED_BYTE, image.get());
	glGenerateMipmap(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, 0);

	std::size_t slot = 0;
	if (m_registry.Add(tag, slot) != TextureRegistry::AddResult::Added)
	{
		glDeleteTextures(1, &textureId);
		return false;
	}
	m_textureIds.push_back(textureId);

	std::cout << "Loaded texture '" << tag << "' (" << width << "x" << height
		<< ", " << channels << " channels) into unit " << slot << '\n';
	return true;
}

// Binds each texture to its own unit once, so the shader only needs to be
// told which unit to read from when a part is drawn.
void TextureManager::BindAll() const
{
	for (std::size_t slot = 0; slot < m_textureIds.size(); ++slot)
	{
		glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(slot));
		glBindTexture(GL_TEXTURE_2D, m_textureIds[slot]);
	}
	glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(m_fallbackUnit));
	glBindTexture(GL_TEXTURE_2D, m_fallbackId);
	glActiveTexture(GL_TEXTURE0);
}

// Returns the texture unit for a tag, or the checkerboard's unit if the tag
// was never loaded.
int TextureManager::SlotFor(const std::string& tag) const
{
	const std::optional<std::size_t> slot = m_registry.Find(tag);
	if (slot)
	{
		return static_cast<int>(*slot);
	}
	// warn once per tag so the console is not flooded every frame
	if (m_warnedTags.insert(tag).second)
	{
		std::cerr << "Missing texture '" << tag << "', using checkerboard\n";
	}
	return m_fallbackUnit;
}
