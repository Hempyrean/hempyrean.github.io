///////////////////////////////////////////////////////////////////////////////
// RenderQueue.h
//
// The list of parts to draw this frame, sorted so that parts which share
// GPU state are drawn next to each other.
//
// Each entry carries one 64-bit sort key. Packing the order into a single
// integer means one std::sort over plain numbers (O(n log n)) instead of a
// comparison function that checks several fields.
//
//   Opaque parts      bit 63 = 0
//                     bits 47-62  material index
//                     bits 31-46  texture slot + 1 (0 = solid color)
//                     bits 24-30  mesh type
//                     bits  0-23  draw item index (keeps the order stable)
//
//   Transparent parts bit 63 = 1, so they are drawn after every opaque part
//                     bits 24-55  inverted depth, so farthest is drawn first
//                     bits  0-23  draw item index
//
// Opaque parts are grouped by material first, then texture, then mesh.
// The usual rule is to sort by the most expensive state change first. I
// first followed the common textbook order and put the mesh first, but
// measuring this program showed that was the wrong choice here. The SNHU
// ShapeMeshes class binds and unbinds its vertex array on every draw, so
// grouping by mesh saves nothing, while a material change costs three
// shader writes. Sorting by mesh first scattered the materials and made
// the scene need 119 shader writes per frame instead of 95 in plain scene
// order. Sorting by material first brings it down to 84. The test
// SortedOrderNeedsFewerShaderWrites guards this result.
//
// Transparent parts are drawn back to front, because
// blending only looks right when the farther surface is already on screen.
// The original scene has no transparent parts, but blending is turned on
// in ViewManager, so the queue handles them correctly for future scenes.
//
// The item index in the low bits makes every key unique, so the result
// is the same on every run and every compiler.
//
// CS 499 Computer Science Capstone, Milestone Three
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

struct RenderItem
{
	std::uint64_t key = 0;
	std::uint32_t drawIndex = 0;
};

class RenderQueue
{
public:
	static constexpr std::uint32_t kMaxItems = (1u << 24) - 1;
	static constexpr std::uint32_t kMaxMeshId = (1u << 7) - 1;
	static constexpr std::uint32_t kMaxMaterialId = (1u << 16) - 1;
	static constexpr int kMaxTextureSlot = (1 << 16) - 2;

	// Each Add returns false and adds nothing if a value does not fit in
	// its part of the key. Values that overflowed would silently sort into
	// the wrong place, so they are refused instead.
	bool AddOpaque(std::uint32_t drawIndex, std::uint32_t meshId,
		std::uint32_t materialId, int textureSlot);
	bool AddTransparent(std::uint32_t drawIndex, float viewDepth);

	void Sort();

	// Empties the queue but keeps its memory, so a frame does not allocate.
	void Clear() { m_items.clear(); }
	void Reserve(std::size_t count) { m_items.reserve(count); }

	const std::vector<RenderItem>& Items() const { return m_items; }
	std::size_t Size() const { return m_items.size(); }
	std::size_t Capacity() const { return m_items.capacity(); }

	static bool IsTransparentKey(std::uint64_t key) { return (key >> 63) != 0; }

private:
	std::vector<RenderItem> m_items;
};
