///////////////////////////////////////////////////////////////////////////////
// SceneGraphTests.cpp
//
// Checks the scene graph:
//   1) world matrix = parent world * local, and the graph built from the
//      real scene gives every part exactly the matrix Milestone Two used
//   2) the dirty flags only rebuild what changed
//   3) bad input (duplicate names, unknown parents, too-deep trees, bad
//      ids) is refused instead of corrupting the tree
//
// CS 499 Computer Science Capstone, Milestone Three
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TestFramework.h"
#include "TestScene.h"
#include "SceneGraph.h"

namespace
{
	Transform Moved(float x, float y, float z)
	{
		Transform t;
		t.position = glm::vec3(x, y, z);
		return t;
	}

	float MaxDifference(const glm::mat4& a, const glm::mat4& b)
	{
		float largest = 0.0f;
		for (int c = 0; c < 4; ++c)
		{
			for (int r = 0; r < 4; ++r)
			{
				largest = std::max(largest, std::fabs(a[c][r] - b[c][r]));
			}
		}
		return largest;
	}
}

TEST(GraphStartsWithOnlyARoot)
{
	SceneGraph graph;
	CHECK_EQ(graph.Size(), static_cast<std::size_t>(1));
	CHECK_EQ(graph.Node(graph.Root()).name, std::string("root"));
	CHECK(graph.Find("root").has_value());
}

TEST(ChildWorldMatrixIsParentTimesLocal)
{
	SceneGraph graph;
	NodeId parent = kInvalidNode;
	NodeId child = kInvalidNode;
	Transform parentT = Moved(5.0f, 0.0f, 0.0f);
	parentT.rotationDegrees = glm::vec3(0.0f, 90.0f, 0.0f);
	CHECK(graph.AddNode("parent", graph.Root(), parentT, parent) == SceneGraph::AddResult::Added);
	CHECK(graph.AddNode("child", parent, Moved(1.0f, 2.0f, 0.0f), child) == SceneGraph::AddResult::Added);
	graph.UpdateWorldTransforms();

	const glm::mat4 expected = parentT.ToMatrix() * Moved(1.0f, 2.0f, 0.0f).ToMatrix();
	CHECK(MaxDifference(graph.WorldMatrix(child), expected) < 1e-5f);

	// the child's origin ends up 1 unit along the parent's rotated X axis
	const glm::vec3 origin = glm::vec3(graph.WorldMatrix(child) * glm::vec4(0, 0, 0, 1));
	CHECK_NEAR(origin.x, 5.0f, 1e-5f);
	CHECK_NEAR(origin.y, 2.0f, 1e-5f);
	CHECK_NEAR(origin.z, -1.0f, 1e-5f);
}

TEST(ParentIndexIsAlwaysLowerThanChildIndex)
{
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	const SceneGraph& graph = planner.Graph();
	for (NodeId id = 1; id < graph.Size(); ++id)
	{
		CHECK(graph.Node(id).parent < id);
	}
}

TEST(BuiltGraphHasOneNodePerObjectAndPart)
{
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	// root + 6 objects + 26 parts
	CHECK_EQ(planner.Graph().Size(), static_cast<std::size_t>(33));
	CHECK_EQ(planner.Items().size(), static_cast<std::size_t>(26));
	CHECK(planner.Graph().Find("mushroom_lamp/cap").has_value());
	CHECK(planner.Graph().Find("red_spotted_mushroom/dot_4").has_value());
}

TEST(BuiltGraphMatchesMilestoneTwoMatrices)
{
	// Milestone Two drew each part with part.local.ToMatrix(basePosition).
	// The graph must produce the same matrix as object node * part node.
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));

	std::size_t index = 0;
	for (const ObjectDefinition& object : scene.objects)
	{
		for (const PartDefinition& part : object.parts)
		{
			const DrawItem& item = planner.Items()[index++];
			const glm::mat4 milestoneTwo = part.local.ToMatrix(object.basePosition);
			CHECK(MaxDifference(planner.Graph().WorldMatrix(item.node), milestoneTwo) < 1e-5f);
		}
	}
	CHECK_EQ(index, static_cast<std::size_t>(26));
}

TEST(StillSceneRebuildsNoMatrices)
{
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	SceneGraph& graph = planner.Graph();
	graph.UpdateWorldTransforms();
	CHECK_EQ(graph.LastUpdateCount(), static_cast<std::size_t>(0));
}

TEST(MovingAnObjectRebuildsOnlyItsSubtree)
{
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	SceneGraph& graph = planner.Graph();

	const auto lamp = graph.Find("mushroom_lamp");
	CHECK(lamp.has_value());
	const auto cap = graph.Find("mushroom_lamp/cap");
	const auto dice = graph.Find("dice_tower/cap");
	const glm::mat4 diceBefore = graph.WorldMatrix(*dice);
	const glm::vec3 capBefore = glm::vec3(graph.WorldMatrix(*cap)[3]);

	Transform moved = graph.Node(*lamp).local;
	moved.position += glm::vec3(1.0f, 0.0f, 0.0f);
	CHECK(graph.SetLocalTransform(*lamp, moved));
	graph.UpdateWorldTransforms();

	// the lamp node and its 3 parts, nothing else
	CHECK_EQ(graph.LastUpdateCount(), static_cast<std::size_t>(4));
	const glm::vec3 capAfter = glm::vec3(graph.WorldMatrix(*cap)[3]);
	CHECK_NEAR(capAfter.x - capBefore.x, 1.0f, 1e-5f);
	CHECK(MaxDifference(graph.WorldMatrix(*dice), diceBefore) == 0.0f);
}

TEST(WorldBoundsFollowTheObject)
{
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	SceneGraph& graph = planner.Graph();
	const auto lamp = graph.Find("mushroom_lamp");
	const auto stem = graph.Find("mushroom_lamp/stem");
	const glm::vec3 before = graph.Node(*stem).worldBounds.center;

	Transform moved = graph.Node(*lamp).local;
	moved.position += glm::vec3(0.0f, 0.0f, -3.0f);
	graph.SetLocalTransform(*lamp, moved);
	graph.UpdateWorldTransforms();

	CHECK_NEAR(graph.Node(*stem).worldBounds.center.z - before.z, -3.0f, 1e-5f);
}

TEST(MarkAllDirtyRebuildsEveryNode)
{
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	planner.Graph().MarkAllDirty();
	planner.Graph().UpdateWorldTransforms();
	CHECK_EQ(planner.Graph().LastUpdateCount(), static_cast<std::size_t>(33));
}

TEST(GraphRejectsBadNodes)
{
	SceneGraph graph;
	NodeId id = kInvalidNode;
	CHECK(graph.AddNode("", graph.Root(), Transform(), id) == SceneGraph::AddResult::InvalidName);
	CHECK(graph.AddNode(std::string(200, 'x'), graph.Root(), Transform(), id) == SceneGraph::AddResult::InvalidName);
	CHECK(graph.AddNode("a", 999, Transform(), id) == SceneGraph::AddResult::UnknownParent);
	CHECK(graph.AddNode("a", kInvalidNode, Transform(), id) == SceneGraph::AddResult::UnknownParent);
	CHECK(id == kInvalidNode);
	CHECK(graph.AddNode("a", graph.Root(), Transform(), id) == SceneGraph::AddResult::Added);
	CHECK(graph.AddNode("a", graph.Root(), Transform(), id) == SceneGraph::AddResult::DuplicateName);
	CHECK_EQ(graph.Size(), static_cast<std::size_t>(2));
}

TEST(GraphRejectsTreesThatAreTooDeep)
{
	// a chain deeper than kMaxDepth could come from a bad database file;
	// it must stop at the limit instead of growing without bound
	SceneGraph graph;
	NodeId parent = graph.Root();
	std::uint32_t added = 0;
	for (std::uint32_t i = 0; i < SceneGraph::kMaxDepth + 5; ++i)
	{
		NodeId child = kInvalidNode;
		const auto result = graph.AddNode("n" + std::to_string(i), parent, Moved(0, 1, 0), child);
		if (result != SceneGraph::AddResult::Added)
		{
			CHECK(result == SceneGraph::AddResult::TooDeep);
			break;
		}
		parent = child;
		++added;
	}
	CHECK_EQ(added, SceneGraph::kMaxDepth);

	// the deepest node is still placed correctly, with no recursion
	graph.UpdateWorldTransforms();
	CHECK_NEAR(graph.WorldMatrix(parent)[3].y, static_cast<float>(SceneGraph::kMaxDepth), 1e-3f);
}

TEST(GraphRejectsUnknownIds)
{
	SceneGraph graph;
	CHECK(!graph.SetLocalTransform(42, Transform()));
	CHECK(!graph.SetLocalBounds(42, BoundingBox()));
	CHECK(!graph.IsValid(kInvalidNode));
	CHECK(!graph.Find("missing").has_value());
}

TEST(PlannerResolvesMaterialsAndTexturesOnce)
{
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));

	// 10 scene materials plus the default at index 0
	CHECK_EQ(planner.MaterialCount(), static_cast<std::size_t>(11));
	const DrawItem& floor = planner.Items()[0];
	CHECK(floor.useTexture);
	CHECK_EQ(floor.textureSlot, 0);   // tatami_mat is loaded first
	CHECK_EQ(planner.Material(floor.materialIndex).tag, std::string("tatami"));

	// an index past the end falls back to the default material
	CHECK_EQ(planner.Material(500).tag, std::string("default"));
}

TEST(PlannerUsesDefaultForMissingMaterial)
{
	SceneDefinition scene = testscene::Load();
	scene.objects[1].parts[0].materialTag = "no_such_material";
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	CHECK_EQ(planner.Items()[1].materialIndex, static_cast<std::uint16_t>(0));
}
