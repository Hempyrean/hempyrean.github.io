///////////////////////////////////////////////////////////////////////////////
// RenderPlanner.cpp
//
// What this file does:
// Prepares each frame before anything is sent to the graphics card.
// Build() runs once when the scene loads and turns the scene data into a
// scene graph plus a list of draw items. Plan() runs every frame and does
// three steps:
//   1) update the world matrices that changed (scene graph)
//   2) skip parts outside the camera's view (frustum culling)
//   3) sort the remaining parts into the best drawing order (render queue)
//
// This file has no OpenGL calls, which is what lets the unit tests and the
// benchmark run it without a window or a graphics card.
//
// CS 499 Computer Science Capstone, Milestone Three
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "RenderPlanner.h"

#include "MaterialLibrary.h"

#include <iostream>
#include <unordered_map>

namespace
{
	// Turns a SceneGraph error code into words for the error message.
	const char* AddResultText(SceneGraph::AddResult result)
	{
		switch (result)
		{
		case SceneGraph::AddResult::Added:         return "added";
		case SceneGraph::AddResult::InvalidName:   return "name is empty or too long";
		case SceneGraph::AddResult::DuplicateName: return "name is already used";
		case SceneGraph::AddResult::UnknownParent: return "parent does not exist";
		case SceneGraph::AddResult::TooDeep:       return "tree is too deep";
		case SceneGraph::AddResult::Full:          return "graph is full";
		}
		return "unknown error";
	}
}

// Turns a SceneDefinition into the scene graph and draw items. Texture and
// material names are turned into small integer ids here, once, so no name
// lookups happen during a frame. textureSlotFor is a function supplied by the
// caller that returns the texture slot for a tag (the tests pass a fake one).
bool RenderPlanner::Build(const SceneDefinition& scene, const TextureSlotLookup& textureSlotFor,
	std::string& outError)
{
	m_graph = SceneGraph();
	m_items.clear();
	m_materials.clear();
	outError.clear();

	// ---- material table: one hash map lookup per tag, here, once ----
	m_materials.push_back(MaterialLibrary::Default());
	std::unordered_map<std::string, std::uint16_t> materialIndexByTag;
	for (const MaterialDefinition& material : scene.materials)
	{
		if (m_materials.size() > RenderQueue::kMaxMaterialId)
		{
			outError = "too many materials for the render queue";
			return false;
		}
		const auto index = static_cast<std::uint16_t>(m_materials.size());
		if (materialIndexByTag.emplace(material.tag, index).second)
		{
			m_materials.push_back(material);
		}
	}

	const std::size_t partCount = scene.PartCount();
	if (partCount > RenderQueue::kMaxItems)
	{
		outError = "scene has more parts than the render queue can hold";
		return false;
	}
	m_graph.Reserve(1 + scene.objects.size() + partCount);
	m_items.reserve(partCount);

	// ---- one node per object, one child node per part ----
	for (const ObjectDefinition& object : scene.objects)
	{
		Transform objectTransform;
		objectTransform.position = object.basePosition;

		NodeId objectNode = kInvalidNode;
		const SceneGraph::AddResult objectResult =
			m_graph.AddNode(object.name, m_graph.Root(), objectTransform, objectNode);
		if (objectResult != SceneGraph::AddResult::Added)
		{
			outError = "object '" + object.name + "': " + AddResultText(objectResult);
			return false;
		}

		for (const PartDefinition& part : object.parts)
		{
			const std::string nodeName = object.name + "/" + part.name;
			NodeId partNode = kInvalidNode;
			const SceneGraph::AddResult partResult =
				m_graph.AddNode(nodeName, objectNode, part.local, partNode);
			if (partResult != SceneGraph::AddResult::Added)
			{
				outError = "part '" + nodeName + "': " + AddResultText(partResult);
				return false;
			}
			// The bounds come from the mesh type, before scaling. The scene graph
			// applies the part's transform to them.
			m_graph.SetLocalBounds(partNode, Bounds::LocalBoxFor(part.mesh));

			DrawItem item;
			item.name = nodeName;
			item.node = partNode;
			item.mesh = part.mesh;
			item.useTexture = part.look.useTexture;
			item.uvScale = part.look.uvScale;
			item.color = part.look.color;
			item.textureSlot = part.look.useTexture && textureSlotFor
				? textureSlotFor(part.look.textureTag)
				: -1;
			// Only colored parts can be transparent. Textured parts are always opaque.
			item.transparent = !part.look.useTexture && part.look.color.a < 1.0f;

			const auto found = materialIndexByTag.find(part.materialTag);
			if (found == materialIndexByTag.end())
			{
				std::cerr << "Missing material '" << part.materialTag << "' on " << nodeName
					<< ", using default\n";
				item.materialIndex = 0;
			}
			else
			{
				item.materialIndex = found->second;
			}
			m_items.push_back(std::move(item));
		}
	}

	// compute every world matrix once so the graph is ready to use
	m_graph.UpdateWorldTransforms();
	return true;
}

// Returns the material for an id made by Build(). Index 0 is the default.
const MaterialDefinition& RenderPlanner::Material(std::uint16_t index) const
{
	// an out-of-range index falls back to the default instead of reading
	// past the end of the table
	return index < m_materials.size() ? m_materials[index] : m_materials.front();
}

// Called once per frame. Fills queue with the parts to draw, in order, and
// fills outStats with counts that the console readout and the benchmark use.
void RenderPlanner::Plan(const glm::mat4& viewProjection, const glm::vec3& cameraPosition,
	RenderQueue& queue, FrameStats& outStats)
{
	outStats = FrameStats();
	outStats.totalParts = m_items.size();

	// 1) world matrices
	m_graph.UpdateWorldTransforms();
	outStats.matricesUpdated = m_graph.LastUpdateCount();

	// 2) culling and 3) queueing
	const Frustum frustum = Frustum::FromMatrix(viewProjection);
	queue.Clear();
	queue.Reserve(m_items.size());

	for (std::size_t i = 0; i < m_items.size(); ++i)
	{
		const DrawItem& item = m_items[i];
		const SceneNode& node = m_graph.Node(item.node);
		const BoundingSphere& bounds = node.worldBounds;

		if (m_cullingEnabled)
		{
			// cheap sphere test first, box test only when it is unsure
			const Frustum::Containment sphereResult = frustum.Classify(bounds);
			const bool outside = sphereResult == Frustum::Containment::Outside ||
				(sphereResult == Frustum::Containment::Intersecting &&
					frustum.Classify(node.worldBox) == Frustum::Containment::Outside);
			if (outside)
			{
				++outStats.culledParts;
				continue;
			}
		}

		const auto index = static_cast<std::uint32_t>(i);
		if (item.transparent)
		{
			// Squared distance is enough for sorting by distance and avoids a square root.
			const glm::vec3 toPart = bounds.center - cameraPosition;
			queue.AddTransparent(index, glm::dot(toPart, toPart));
			++outStats.transparentParts;
		}
		else
		{
			queue.AddOpaque(index, static_cast<std::uint32_t>(item.mesh),
				item.materialIndex, item.useTexture ? item.textureSlot : -1);
		}
	}

	queue.Sort();
	outStats.drawnParts = queue.Size();
}
