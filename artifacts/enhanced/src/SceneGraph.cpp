///////////////////////////////////////////////////////////////////////////////
// SceneGraph.cpp
//
// What this file does:
// Builds and updates the scene graph, the tree that holds every object and
// its parts. Each node stores a position relative to its parent, so moving an
// object moves all of its parts with it.
//
// How it is stored:
// All nodes live in one vector and refer to each other by index. A parent is
// always added before its children, so walking the vector from front to back
// visits every parent before any of its children. This is what lets
// UpdateWorldTransforms() use a simple loop instead of recursion.
//
// CS 499 Computer Science Capstone, Milestone Three
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "SceneGraph.h"

// Every graph starts with one root node at index 0. Objects are added as
// children of the root, and parts are added as children of their object.
SceneGraph::SceneGraph()
{
	SceneNode root;
	root.name = "root";
	root.parent = kInvalidNode;
	root.depth = 0;
	m_nodes.push_back(root);
	m_idByName.emplace(root.name, 0);
}

// Sets aside memory for a known number of nodes up front, so the vector and
// hash map do not have to grow (and copy themselves) while the scene loads.
void SceneGraph::Reserve(std::size_t nodeCount)
{
	m_nodes.reserve(nodeCount);
	m_idByName.reserve(nodeCount);
	m_updatedThisPass.reserve(nodeCount);
}

// Adds one node under an existing parent and returns its new id in outId.
//
// The checks below run before anything is changed, so a rejected node never
// leaves the graph half updated. They also protect the program from bad scene
// data, since the scene can now come from a database file:
//   name must be 1 to kMaxNameLength characters and not already used
//   parent must already exist (this is also why cycles are impossible)
//   the graph cannot grow past kMaxNodes or deeper than kMaxDepth
SceneGraph::AddResult SceneGraph::AddNode(const std::string& name, NodeId parent,
	const Transform& local, NodeId& outId)
{
	outId = kInvalidNode;
	if (name.empty() || name.size() > kMaxNameLength)
	{
		return AddResult::InvalidName;
	}
	if (!IsValid(parent))
	{
		return AddResult::UnknownParent;
	}
	if (m_nodes.size() >= kMaxNodes)
	{
		return AddResult::Full;
	}
	const std::uint32_t depth = m_nodes[parent].depth + 1;
	if (depth > kMaxDepth)
	{
		return AddResult::TooDeep;
	}
	if (m_idByName.count(name) != 0)
	{
		return AddResult::DuplicateName;
	}

	// The new node's id is simply its position at the end of the vector. New
	// nodes start dirty so their world matrix is built on the next update.
	const NodeId id = static_cast<NodeId>(m_nodes.size());
	SceneNode node;
	node.name = name;
	node.parent = parent;
	node.depth = depth;
	node.local = local;
	node.dirty = true;

	// push_back can move the vector, so take no references into it
	// before this line
	m_nodes.push_back(std::move(node));
	m_nodes[parent].children.push_back(id);
	m_idByName.emplace(name, id);
	outId = id;
	return AddResult::Added;
}

// Stores the box around a part's mesh (in the part's own space) and a sphere
// that fits around that box. The frustum test uses the sphere first because it
// is cheaper, and the box only when the sphere result is unclear.
bool SceneGraph::SetLocalBounds(NodeId id, const BoundingBox& box)
{
	if (!IsValid(id))
	{
		return false;
	}
	SceneNode& node = m_nodes[id];
	node.hasBounds = true;
	node.localBox = box;
	node.localBounds = Bounds::SphereAround(box);
	node.dirty = true;   // world bounds must be recomputed
	return true;
}

// Changes a node's position, rotation, or scale. Marking it dirty tells the
// next update to rebuild this node and, through parentChanged, its children.
bool SceneGraph::SetLocalTransform(NodeId id, const Transform& local)
{
	if (!IsValid(id))
	{
		return false;
	}
	m_nodes[id].local = local;
	m_nodes[id].dirty = true;
	return true;
}

// Forces every world matrix to be rebuilt on the next update. Used after a
// change that affects the whole scene.
void SceneGraph::MarkAllDirty()
{
	for (SceneNode& node : m_nodes)
	{
		node.dirty = true;
	}
}

// Rebuilds the world matrix of every node that changed, and of every node
// whose parent changed, in one pass. A node that did not change and whose
// parent did not change is skipped, so a still scene rebuilds zero matrices.
// m_updatedThisPass remembers which nodes were rebuilt in this pass so their
// children know to rebuild too.
void SceneGraph::UpdateWorldTransforms()
{
	m_updatedThisPass.assign(m_nodes.size(), 0);
	m_lastUpdateCount = 0;

	// Parents always come before their children in the vector, so by the
	// time a node is reached its parent's world matrix is already current.
	for (std::size_t i = 0; i < m_nodes.size(); ++i)
	{
		SceneNode& node = m_nodes[i];
		const bool parentChanged = node.parent != kInvalidNode && m_updatedThisPass[node.parent];
		if (!node.dirty && !parentChanged)
		{
			continue;
		}

		// world = parent's world matrix times this node's local matrix. The root has
		// no parent, so its world matrix is just its local matrix.
		const glm::mat4 localMatrix = node.local.ToMatrix();
		node.world = node.parent == kInvalidNode
			? localMatrix
			: m_nodes[node.parent].world * localMatrix;

		// The bounds move with the node, so they are updated here too and cached
		// until the node changes again.
		if (node.hasBounds)
		{
			node.worldBounds = Bounds::Transformed(node.localBounds, node.world);
			node.worldBox = Bounds::Transformed(node.localBox, node.world);
		}

		node.dirty = false;
		m_updatedThisPass[i] = 1;
		++m_lastUpdateCount;
	}
}

// Looks up a node by its full name (for example "Lamp/Cap") in O(1) average
// time. Returns no value if the name is not in the graph.
std::optional<NodeId> SceneGraph::Find(const std::string& name) const
{
	const auto found = m_idByName.find(name);
	if (found == m_idByName.end())
	{
		return std::nullopt;
	}
	return found->second;
}
