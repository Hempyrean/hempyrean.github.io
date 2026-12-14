///////////////////////////////////////////////////////////////////////////////
// TextureRegistry.h
//
// Keeps track of which texture tag owns which texture slot. This class has
// no OpenGL code so its rules can be unit tested directly.
//
// It replaces the fixed TEXTURE_INFO m_textureIDs[16] array from the
// original SceneManager, which had two problems:
//   1) Nothing stopped a 17th texture from writing past the end of the
//      array (a buffer overflow).
//   2) Every lookup walked the array from the start (O(n)), and the same
//      search was copied into two methods.
// Here the capacity is enforced on every add, and lookups use a hash map
// for average O(1) time.
//
// TexturePathPolicy holds the rule for which file paths may be opened.
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class TextureRegistry
{
public:
	enum class AddResult
	{
		Added,       // the tag was stored in the next free slot
		Duplicate,   // the tag is already registered
		Full,        // every slot is in use
		InvalidTag   // the tag is empty or too long
	};

	static constexpr std::size_t kMaxTagLength = 64;

	explicit TextureRegistry(std::size_t capacity);

	// Registers a tag and returns the slot it was given in outSlot.
	AddResult Add(const std::string& tag, std::size_t& outSlot);

	// Returns the slot for a tag, or nothing if the tag is unknown.
	std::optional<std::size_t> Find(const std::string& tag) const;

	std::size_t Size() const { return m_tags.size(); }
	std::size_t Capacity() const { return m_capacity; }
	bool IsFull() const { return m_tags.size() >= m_capacity; }

	// tags in slot order
	const std::vector<std::string>& Tags() const { return m_tags; }

private:
	std::size_t m_capacity;
	std::vector<std::string> m_tags;
	std::unordered_map<std::string, std::size_t> m_slotByTag;
};

namespace TexturePathPolicy
{
	// Returns true when a texture path is safe to open: it must be a
	// relative path inside the textures folder, with no ".." segments,
	// no drive letter or leading slash, and an image file extension.
	bool IsSafeRelativePath(const std::string& path);
}
