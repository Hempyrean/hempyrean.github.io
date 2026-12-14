///////////////////////////////////////////////////////////////////////////////
// TextureRegistry.cpp
//
// What this file does:
// Keeps track of which texture tag is in which texture slot, and stops the
// program from going past the number of slots the graphics card has.
//
// The original code used a fixed array of 16 slots with no bounds check, so a
// 17th texture would have written past the end of the array (a buffer
// overflow). This class replaces it with a hash map for O(1) lookups and a
// hard capacity check.
//
// The second half of the file, TexturePathPolicy, decides which texture file
// paths are safe to open.
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TextureRegistry.h"

#include <algorithm>
#include <cctype>

// capacity is the number of slots available for real textures.
TextureRegistry::TextureRegistry(std::size_t capacity)
	: m_capacity(capacity)
{
	m_tags.reserve(capacity);
	m_slotByTag.reserve(capacity);
}

// Gives a new tag the next free slot and returns that slot in outSlot.
// Returns an error code instead of adding if the tag is invalid, already
// used, or there are no slots left.
TextureRegistry::AddResult TextureRegistry::Add(const std::string& tag, std::size_t& outSlot)
{
	if (tag.empty() || tag.size() > kMaxTagLength)
	{
		return AddResult::InvalidTag;
	}
	if (m_slotByTag.find(tag) != m_slotByTag.end())
	{
		return AddResult::Duplicate;
	}
	// The bounds check that the original fixed array was missing.
	if (IsFull())
	{
		return AddResult::Full;
	}

	outSlot = m_tags.size();
	m_tags.push_back(tag);
	m_slotByTag.emplace(tag, outSlot);
	return AddResult::Added;
}

// Returns the slot for a tag, or no value if the tag was never added.
std::optional<std::size_t> TextureRegistry::Find(const std::string& tag) const
{
	const auto found = m_slotByTag.find(tag);
	if (found == m_slotByTag.end())
	{
		return std::nullopt;
	}
	return found->second;
}

// Rules for texture file paths. A path from the scene data is only allowed if
// it stays inside the textures folder and names an image file. This stops a
// changed scene file from making the program open other files on the computer.
namespace TexturePathPolicy
{
	namespace
	{
		std::string ToLower(std::string text)
		{
			std::transform(text.begin(), text.end(), text.begin(),
				[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return text;
		}

		// Only common image types are allowed. The check ignores upper or lower case.
		bool HasAllowedExtension(const std::string& path)
		{
			const std::size_t dot = path.find_last_of('.');
			if (dot == std::string::npos)
			{
				return false;
			}
			const std::string extension = ToLower(path.substr(dot));
			return extension == ".jpg" || extension == ".jpeg" ||
				extension == ".png" || extension == ".bmp";
		}
	}

	// Returns true only for a short, relative path with no ".." step that
	// could climb out of the textures folder.
	bool IsSafeRelativePath(const std::string& path)
	{
		if (path.empty() || path.size() > 260)
		{
			return false;
		}
		// absolute paths: "/etc/x", "\\server\x", "C:\x"
		if (path[0] == '/' || path[0] == '\\' || path.find(':') != std::string::npos)
		{
			return false;
		}
		// control characters have no place in a file name
		for (unsigned char c : path)
		{
			if (c < 32)
			{
				return false;
			}
		}
		// reject any ".." segment, with either kind of slash
		std::size_t start = 0;
		while (start <= path.size())
		{
			std::size_t end = path.find_first_of("/\\", start);
			if (end == std::string::npos)
			{
				end = path.size();
			}
			if (path.compare(start, end - start, "..") == 0 && end - start == 2)
			{
				return false;
			}
			start = end + 1;
		}
		return HasAllowedExtension(path);
	}
}
