///////////////////////////////////////////////////////////////////////////////
// RenderQueue.cpp
//
// What this file does:
// Puts the visible parts in a good drawing order. Each part gets one 64-bit
// sort key, and sorting the keys groups parts that share a material and
// texture, so the shader values change as few times as possible.
//
// Key layout for opaque parts (highest bits sort first):
//   bit 63        0 for opaque, 1 for transparent (so transparent parts go last)
//   bits 47 to 62 material id
//   bits 31 to 46 texture slot plus one (0 means no texture)
//   bits 24 to 30 mesh id
//   bits 0 to 23  the part's index, which keeps the order stable
// Material comes first because a material change costs three shader writes,
// and measuring showed that order gives the fewest writes for this scene.
//
// CS 499 Computer Science Capstone, Milestone Three
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "RenderQueue.h"

#include <algorithm>
#include <cmath>
#include <cstring>

// Adds an opaque part. Values too large for their place in the key are
// refused (returns false), because they would spill into the next field and
// quietly break the sort order.
bool RenderQueue::AddOpaque(std::uint32_t drawIndex, std::uint32_t meshId,
	std::uint32_t materialId, int textureSlot)
{
	if (drawIndex > kMaxItems || meshId > kMaxMeshId || materialId > kMaxMaterialId ||
		textureSlot < -1 || textureSlot > kMaxTextureSlot)
	{
		return false;
	}
	const std::uint64_t texture = static_cast<std::uint64_t>(textureSlot + 1);
	const std::uint64_t key =
		(static_cast<std::uint64_t>(materialId) << 47) |
		(texture << 31) |
		(static_cast<std::uint64_t>(meshId) << 24) |
		static_cast<std::uint64_t>(drawIndex);
	m_items.push_back({ key, drawIndex });
	return true;
}

// Adds a see-through part. Transparent parts must be drawn after all
// opaque parts and from farthest to nearest, or the blending looks wrong.
bool RenderQueue::AddTransparent(std::uint32_t drawIndex, float viewDepth)
{
	if (drawIndex > kMaxItems)
	{
		return false;
	}
	// a NaN or negative depth is treated as zero (nearest), which keeps
	// the key well formed
	if (!(viewDepth > 0.0f) || !std::isfinite(viewDepth))
	{
		viewDepth = std::isinf(viewDepth) && viewDepth > 0.0f ? 3.0e38f : 0.0f;
	}

	// For positive floats, the bit pattern read as an integer grows with
	// the value, so the bits can be compared directly. Inverting them puts
	// the farthest part first when the keys are sorted from low to high.
	std::uint32_t depthBits = 0;
	std::memcpy(&depthBits, &viewDepth, sizeof(depthBits));
	const std::uint64_t inverted = static_cast<std::uint64_t>(~depthBits);

	const std::uint64_t key =
		(1ull << 63) |
		(inverted << 24) |
		static_cast<std::uint64_t>(drawIndex);
	m_items.push_back({ key, drawIndex });
	return true;
}

// Sorts by key from low to high. O(n log n) for n queued parts.
void RenderQueue::Sort()
{
	std::sort(m_items.begin(), m_items.end(),
		[](const RenderItem& a, const RenderItem& b) { return a.key < b.key; });
}
