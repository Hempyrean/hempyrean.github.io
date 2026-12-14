///////////////////////////////////////////////////////////////////////////////
// SceneGraph.h
//
// A tree of transforms. Each node has a local transform relative to its
// parent, and its world matrix is parent world * local. In the mushroom
// scene the tree is:
//
//   root
//    |-- tatami_floor
//    |     '-- tatami_floor/mat
//    |-- red_spotted_mushroom
//    |     |-- red_spotted_mushroom/stem
//    |     |-- red_spotted_mushroom/cap
//    |     '-- ... five dots
//    '-- ... the other four objects and their parts
//
// Design choices:
//
//   * Nodes live in one std::vector and refer to each other by index, not
//     by pointer. The memory is contiguous (good for the cache), there are
//     no pointers that can dangle when the vector grows, and an index is
//     easy to bounds check.
//
//   * A node can only be added under a parent that already exists, so a
//     parent's index is always lower than its children's. That makes the
//     vector a topological order of the tree, and one front-to-back pass
//     updates every world matrix with no recursion. Cycles cannot exist.
//
//   * Dirty flags: changing a node's local transform only marks that node.
//     The update pass recomputes a node's world matrix only when the node
//     or one of its ancestors changed. A still scene costs zero matrix
//     multiplications per frame. Moving one object costs one matrix per
//     node in that object's subtree, not one per node in the whole scene.
//     The original code rebuilt every model matrix every frame.
//
//   * Name lookup uses a hash map, so finding a node by name is O(1) on
//     average instead of a linear search.
//
//   * Limits on node count and depth protect the program when the tree
//     comes from outside data, such as the SQLite database in Category
//     Three. A very deep or very large tree is rejected instead of using
//     up memory.
//
// CS 499 Computer Science Capstone, Milestone Three
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "Bounds.h"
#include "Transform.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using NodeId = std::uint32_t;
constexpr NodeId kInvalidNode = std::numeric_limits<NodeId>::max();

struct SceneNode
{
	std::string name;
	NodeId parent = kInvalidNode;
	std::vector<NodeId> children;
	std::uint32_t depth = 0;           // root is depth 0

	Transform local;
	glm::mat4 world{ 1.0f };           // cached, valid after UpdateWorldTransforms()
	bool dirty = true;

	bool hasBounds = false;
	BoundingBox localBox;
	BoundingSphere localBounds;        // sphere around localBox
	BoundingSphere worldBounds;        // cached alongside the world matrix
	BoundingBox worldBox;              // cached alongside the world matrix
};

class SceneGraph
{
public:
	static constexpr std::size_t kMaxNodes = 1u << 20;   // about one million
	static constexpr std::uint32_t kMaxDepth = 32;
	static constexpr std::size_t kMaxNameLength = 128;

	enum class AddResult
	{
		Added,
		InvalidName,     // empty or too long
		DuplicateName,
		UnknownParent,
		TooDeep,
		Full
	};

	// Creates the graph with a single root node named "root".
	SceneGraph();

	NodeId Root() const { return 0; }

	// Adds a node under an existing parent and returns its id in outId.
	AddResult AddNode(const std::string& name, NodeId parent, const Transform& local, NodeId& outId);

	// Gives a node a bounding box in its own local space. The sphere
	// around the box is worked out here.
	bool SetLocalBounds(NodeId id, const BoundingBox& box);

	// Replaces a node's local transform and marks it dirty.
	// Returns false for an unknown id.
	bool SetLocalTransform(NodeId id, const Transform& local);

	// Recomputes the world matrix and world bounds of every node that is
	// dirty or has a dirty ancestor. Visits each node once: O(n) checks,
	// and matrix work only for nodes that changed.
	void UpdateWorldTransforms();

	// Marks every node dirty. Used by the benchmark to measure the cost
	// of the old "rebuild everything every frame" approach.
	void MarkAllDirty();

	std::optional<NodeId> Find(const std::string& name) const;
	bool IsValid(NodeId id) const { return id < m_nodes.size(); }

	// These assume a valid id. Use IsValid() first for outside input.
	const SceneNode& Node(NodeId id) const { return m_nodes[id]; }
	const glm::mat4& WorldMatrix(NodeId id) const { return m_nodes[id].world; }

	std::size_t Size() const { return m_nodes.size(); }

	// how many world matrices the last update recomputed
	std::size_t LastUpdateCount() const { return m_lastUpdateCount; }

	void Reserve(std::size_t nodeCount);

private:
	std::vector<SceneNode> m_nodes;
	std::unordered_map<std::string, NodeId> m_idByName;
	std::vector<char> m_updatedThisPass;   // scratch space reused every frame
	std::size_t m_lastUpdateCount = 0;
};
