///////////////////////////////////////////////////////////////////////////////
// RenderPlanner.h
//
// Turns the scene data into a scene graph once, then decides each frame
// what to draw and in what order. This class has no OpenGL code, so every
// step can be unit tested and timed by the benchmark.
//
// Build(), called once when the scene is prepared:
//   * creates a graph node for every object and every part
//   * gives each part node a bounding box and sphere for its mesh
//   * looks up each part's texture slot and material once and stores them
//     as small integers. Milestone Two did two hash map lookups by string
//     for every part on every frame. Now a frame does none.
//
// Plan(), called every frame, in three steps:
//   1) update world matrices (only the ones that changed)
//   2) cull: skip every part whose bounds are outside the frustum
//   3) queue and sort the parts that are left
//
// CS 499 Computer Science Capstone, Milestone Three
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "Frustum.h"
#include "RenderQueue.h"
#include "SceneGraph.h"
#include "SceneTypes.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Everything needed to draw one part, with names already turned into ids.
struct DrawItem
{
	std::string name;                  // "object/part", for messages
	NodeId node = kInvalidNode;
	MeshType mesh = MeshType::Box;
	bool useTexture = false;
	int textureSlot = -1;              // -1 means the texture failed to load
	glm::vec2 uvScale{ 1.0f };
	glm::vec4 color{ 1.0f };
	std::uint16_t materialIndex = 0;   // 0 is the default material
	bool transparent = false;
};

struct FrameStats
{
	std::size_t totalParts = 0;
	std::size_t culledParts = 0;
	std::size_t drawnParts = 0;
	std::size_t transparentParts = 0;
	std::size_t matricesUpdated = 0;
};

class RenderPlanner
{
public:
	// returns the texture slot for a tag, or -1 if it is not loaded
	using TextureSlotLookup = std::function<int(const std::string&)>;

	// Builds the graph and the draw list from a scene that has already
	// passed SceneValidator. Returns false and sets outError on failure.
	bool Build(const SceneDefinition& scene, const TextureSlotLookup& textureSlotFor,
		std::string& outError);

	// Fills the queue with the visible parts in draw order.
	void Plan(const glm::mat4& viewProjection, const glm::vec3& cameraPosition,
		RenderQueue& queue, FrameStats& outStats);

	void SetCullingEnabled(bool enabled) { m_cullingEnabled = enabled; }
	bool CullingEnabled() const { return m_cullingEnabled; }

	SceneGraph& Graph() { return m_graph; }
	const SceneGraph& Graph() const { return m_graph; }
	const std::vector<DrawItem>& Items() const { return m_items; }

	// material 0 is always the default material
	const MaterialDefinition& Material(std::uint16_t index) const;
	std::size_t MaterialCount() const { return m_materials.size(); }

private:
	SceneGraph m_graph;
	std::vector<DrawItem> m_items;
	std::vector<MaterialDefinition> m_materials;
	bool m_cullingEnabled = true;
};
