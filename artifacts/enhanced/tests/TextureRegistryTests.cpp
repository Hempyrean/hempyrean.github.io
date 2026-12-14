///////////////////////////////////////////////////////////////////////////////
// TextureRegistryTests.cpp
//
// Checks the texture limit that fixes the original buffer overflow, the
// hash map lookups, and the rules for safe texture file paths.
//
// CS 499 Computer Science Capstone, Milestone Two
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TestFramework.h"
#include "TextureRegistry.h"

TEST(RegistryAssignsSlotsInOrder)
{
	TextureRegistry registry(16);
	std::size_t slot = 99;
	CHECK(registry.Add("tatami_mat", slot) == TextureRegistry::AddResult::Added);
	CHECK_EQ(slot, 0u);
	CHECK(registry.Add("wood_base", slot) == TextureRegistry::AddResult::Added);
	CHECK_EQ(slot, 1u);
	CHECK_EQ(registry.Size(), 2u);
}

TEST(SeventeenthTextureIsRejectedNotOverflowed)
{
	// the original fixed array of 16 had no check here
	TextureRegistry registry(16);
	std::size_t slot = 0;
	for (int i = 0; i < 16; ++i)
	{
		CHECK(registry.Add("texture_" + std::to_string(i), slot) == TextureRegistry::AddResult::Added);
	}
	CHECK(registry.IsFull());
	CHECK(registry.Add("texture_16", slot) == TextureRegistry::AddResult::Full);
	CHECK_EQ(registry.Size(), 16u);
	CHECK(!registry.Find("texture_16").has_value());
}

TEST(DuplicateTagIsRejected)
{
	TextureRegistry registry(4);
	std::size_t slot = 0;
	registry.Add("driftwood", slot);
	CHECK(registry.Add("driftwood", slot) == TextureRegistry::AddResult::Duplicate);
	CHECK_EQ(registry.Size(), 1u);
}

TEST(EmptyOrLongTagIsRejected)
{
	TextureRegistry registry(4);
	std::size_t slot = 0;
	CHECK(registry.Add("", slot) == TextureRegistry::AddResult::InvalidTag);
	CHECK(registry.Add(std::string(65, 'x'), slot) == TextureRegistry::AddResult::InvalidTag);
	CHECK_EQ(registry.Size(), 0u);
}

TEST(FindReturnsSlotOrNothing)
{
	TextureRegistry registry(4);
	std::size_t slot = 0;
	registry.Add("metal_dark", slot);
	registry.Add("green_patina", slot);
	CHECK(registry.Find("green_patina").has_value());
	CHECK_EQ(*registry.Find("green_patina"), 1u);
	CHECK(!registry.Find("missing").has_value());
}

TEST(SafePathsAreAccepted)
{
	CHECK(TexturePathPolicy::IsSafeRelativePath("tatami_mat.jpg"));
	CHECK(TexturePathPolicy::IsSafeRelativePath("wood/oak.PNG"));
	CHECK(TexturePathPolicy::IsSafeRelativePath("sub\\folder\\image.jpeg"));
	CHECK(TexturePathPolicy::IsSafeRelativePath("my..texture.bmp"));
}

TEST(UnsafePathsAreRejected)
{
	CHECK(!TexturePathPolicy::IsSafeRelativePath(""));
	CHECK(!TexturePathPolicy::IsSafeRelativePath("../secret.jpg"));
	CHECK(!TexturePathPolicy::IsSafeRelativePath("a/../../b.jpg"));
	CHECK(!TexturePathPolicy::IsSafeRelativePath("..\\b.png"));
	CHECK(!TexturePathPolicy::IsSafeRelativePath("/etc/image.png"));
	CHECK(!TexturePathPolicy::IsSafeRelativePath("\\\\server\\share\\x.jpg"));
	CHECK(!TexturePathPolicy::IsSafeRelativePath("C:\\Windows\\x.jpg"));
	CHECK(!TexturePathPolicy::IsSafeRelativePath("texture.exe"));
	CHECK(!TexturePathPolicy::IsSafeRelativePath("noextension"));
	CHECK(!TexturePathPolicy::IsSafeRelativePath(std::string("bad\nname.jpg")));
}
