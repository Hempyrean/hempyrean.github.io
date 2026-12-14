///////////////////////////////////////////////////////////////////////////////
// RenderQueueTests.cpp
//
// Checks the sorted render queue and the uniform state cache:
//   1) opaque parts are grouped by material, then texture, then mesh
//   2) transparent parts come after opaque parts, farthest first
//   3) the order is the same every time, and bad values are refused
//   4) on the real scene, the sorted order lets the state cache skip
//      shader writes, and the values the shader ends up with are still
//      correct for every part
//
// CS 499 Computer Science Capstone, Milestone Three
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TestFramework.h"
#include "TestScene.h"
#include "RecordingUniformSink.h"
#include "RenderQueue.h"
#include "UniformStateCache.h"

#include <limits>

namespace
{
	std::vector<std::uint32_t> Order(const RenderQueue& queue)
	{
		std::vector<std::uint32_t> order;
		for (const RenderItem& item : queue.Items())
		{
			order.push_back(item.drawIndex);
		}
		return order;
	}

	// Sends the scene to a recording sink in the given order and returns
	// how many writes were made. With useCache false, every value is sent
	// for every part, which is what Milestone Two did.
	std::size_t CountWrites(const RenderPlanner& planner, const std::vector<std::uint32_t>& order, bool useCache)
	{
		RecordingUniformSink sink;
		UniformStateCache cache(sink);
		for (std::uint32_t index : order)
		{
			const DrawItem& item = planner.Items()[index];
			if (!useCache)
			{
				cache.Reset();
			}
			cache.Apply(item, planner.Graph().WorldMatrix(item.node), planner.Material(item.materialIndex));
		}
		return static_cast<std::size_t>(sink.writes);
	}
}

TEST(OpaqueSortGroupsByMaterialThenTextureThenMesh)
{
	RenderQueue queue;
	//             item mesh material texture
	queue.AddOpaque(0,   5,   2,       1);
	queue.AddOpaque(1,   1,   9,       0);
	queue.AddOpaque(2,   5,   1,       3);
	queue.AddOpaque(3,   7,   1,      -1);
	queue.AddOpaque(4,   1,   9,       0);
	queue.AddOpaque(5,   2,   1,      -1);
	queue.Sort();
	// material 1 first: solid color items 5 (mesh 2) and 3 (mesh 7), then
	// textured item 2. Then material 2, then material 9 with items 1 and 4
	// kept in the order they were added.
	const std::vector<std::uint32_t> expected = { 5, 3, 2, 0, 1, 4 };
	CHECK(Order(queue) == expected);
}

TEST(TransparentPartsComeLastFarthestFirst)
{
	RenderQueue queue;
	queue.AddTransparent(0, 4.0f);
	queue.AddOpaque(1, 120, 60000, 100);   // largest opaque values still sort first
	queue.AddTransparent(2, 25.0f);
	queue.AddTransparent(3, 1.0f);
	queue.AddOpaque(4, 0, 0, -1);
	queue.Sort();
	const std::vector<std::uint32_t> expected = { 4, 1, 2, 0, 3 };
	CHECK(Order(queue) == expected);
	CHECK(!RenderQueue::IsTransparentKey(queue.Items()[1].key));
	CHECK(RenderQueue::IsTransparentKey(queue.Items()[2].key));
}

TEST(BadDepthDoesNotBreakTheSort)
{
	RenderQueue queue;
	CHECK(queue.AddTransparent(0, std::numeric_limits<float>::quiet_NaN()));
	CHECK(queue.AddTransparent(1, -5.0f));
	CHECK(queue.AddTransparent(2, std::numeric_limits<float>::infinity()));
	CHECK(queue.AddTransparent(3, 2.0f));
	queue.Sort();
	// infinity is farthest, NaN and negative are treated as distance zero
	const std::vector<std::uint32_t> expected = { 2, 3, 0, 1 };
	CHECK(Order(queue) == expected);
}

TEST(QueueRefusesValuesThatDoNotFitTheKey)
{
	RenderQueue queue;
	CHECK(!queue.AddOpaque(0, RenderQueue::kMaxMeshId + 1, 0, 0));
	CHECK(!queue.AddOpaque(0, 0, RenderQueue::kMaxMaterialId + 1, 0));
	CHECK(!queue.AddOpaque(0, 0, 0, -2));
	CHECK(!queue.AddOpaque(0, 0, 0, RenderQueue::kMaxTextureSlot + 1));
	CHECK(!queue.AddOpaque(RenderQueue::kMaxItems + 1, 0, 0, 0));
	CHECK(!queue.AddTransparent(RenderQueue::kMaxItems + 1, 1.0f));
	CHECK_EQ(queue.Size(), static_cast<std::size_t>(0));
}

TEST(ClearKeepsTheQueueMemory)
{
	RenderQueue queue;
	for (std::uint32_t i = 0; i < 100; ++i)
	{
		queue.AddOpaque(i, 0, 0, 0);
	}
	const std::size_t capacity = queue.Capacity();
	queue.Clear();
	CHECK_EQ(queue.Size(), static_cast<std::size_t>(0));
	CHECK_EQ(queue.Capacity(), capacity);
}

TEST(SceneQueueIsSortedAndComplete)
{
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	RenderQueue queue;
	FrameStats stats;
	planner.Plan(testscene::StartingCamera(), testscene::kCameraPosition, queue, stats);

	std::vector<int> seen(planner.Items().size(), 0);
	for (std::size_t i = 0; i < queue.Size(); ++i)
	{
		if (i > 0)
		{
			CHECK(queue.Items()[i - 1].key < queue.Items()[i].key);
		}
		++seen[queue.Items()[i].drawIndex];
	}
	// every part is in the queue exactly once
	for (int count : seen)
	{
		CHECK_EQ(count, 1);
	}

	// running the same frame again gives the same order
	const std::vector<std::uint32_t> first = Order(queue);
	planner.Plan(testscene::StartingCamera(), testscene::kCameraPosition, queue, stats);
	CHECK(Order(queue) == first);
}

TEST(StateCacheSkipsRepeatedValues)
{
	RecordingUniformSink sink;
	UniformStateCache cache(sink);
	DrawItem item;
	item.useTexture = true;
	item.textureSlot = 2;
	item.materialIndex = 3;
	MaterialDefinition material;

	cache.Apply(item, glm::mat4(1.0f), material);
	// model, bUseTexture, objectTexture, UVscale, and 3 material values
	CHECK_EQ(sink.writes, 7);
	cache.Apply(item, glm::mat4(2.0f), material);
	// only the model matrix changes
	CHECK_EQ(sink.writes, 8);
	CHECK_EQ(cache.Skipped(), static_cast<std::size_t>(6));

	// after Reset everything is sent again
	cache.Reset();
	cache.Apply(item, glm::mat4(1.0f), material);
	CHECK_EQ(sink.writes, 15);
}

TEST(StateCacheResendsAfterSwitchingTextureMode)
{
	RecordingUniformSink sink;
	UniformStateCache cache(sink);
	MaterialDefinition material;
	DrawItem textured;
	textured.useTexture = true;
	textured.textureSlot = 1;
	DrawItem colored;
	colored.useTexture = false;
	colored.color = glm::vec4(0.5f, 0.1f, 0.1f, 1.0f);

	cache.Apply(textured, glm::mat4(1.0f), material);
	cache.Apply(colored, glm::mat4(1.0f), material);
	cache.Apply(textured, glm::mat4(1.0f), material);

	// the shader must end up with the textured part's values
	CHECK_EQ(sink.ints["bUseTexture"], 1);
	CHECK_EQ(sink.ints["objectTexture"], 1);
	CHECK(sink.vec4s["objectColor"] == colored.color);
}

TEST(SortedOrderNeedsFewerShaderWrites)
{
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	RenderQueue queue;
	FrameStats stats;
	planner.Plan(testscene::StartingCamera(), testscene::kCameraPosition, queue, stats);

	std::vector<std::uint32_t> sceneOrder;
	for (std::uint32_t i = 0; i < planner.Items().size(); ++i)
	{
		sceneOrder.push_back(i);
	}
	const std::size_t milestoneTwo = CountWrites(planner, sceneOrder, false);
	const std::size_t cachedOnly = CountWrites(planner, sceneOrder, true);
	const std::size_t sortedAndCached = CountWrites(planner, Order(queue), true);

	CHECK(cachedOnly < milestoneTwo);
	CHECK(sortedAndCached < cachedOnly);
	std::cout << "    shader writes per frame: Milestone Two " << milestoneTwo
		<< ", cache only " << cachedOnly << ", sorted and cached " << sortedAndCached << '\n';
}

TEST(CachedValuesMatchWhatEachPartNeeds)
{
	// after each part, the shader must hold exactly that part's values,
	// so skipping writes can never draw a part with the wrong look
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	RenderQueue queue;
	FrameStats stats;
	planner.Plan(testscene::StartingCamera(), testscene::kCameraPosition, queue, stats);

	RecordingUniformSink sink;
	UniformStateCache cache(sink);
	for (const RenderItem& entry : queue.Items())
	{
		const DrawItem& item = planner.Items()[entry.drawIndex];
		const MaterialDefinition& material = planner.Material(item.materialIndex);
		cache.Apply(item, planner.Graph().WorldMatrix(item.node), material);

		CHECK(sink.mat4s["model"] == planner.Graph().WorldMatrix(item.node));
		CHECK_EQ(sink.ints["bUseTexture"], item.useTexture ? 1 : 0);
		if (item.useTexture)
		{
			CHECK_EQ(sink.ints["objectTexture"], item.textureSlot);
			CHECK(sink.vec2s["UVscale"] == item.uvScale);
		}
		else
		{
			CHECK(sink.vec4s["objectColor"] == item.color);
		}
		CHECK(sink.vec3s["material.diffuseColor"] == material.diffuseColor);
		CHECK(sink.vec3s["material.specularColor"] == material.specularColor);
		CHECK(sink.floats["material.shininess"] == material.shininess);
	}
}
