///////////////////////////////////////////////////////////////////////////////
// SceneBenchmark.cpp
//
// Stress test for the Milestone Three algorithms. The real scene has only
// 26 parts, which is too small to show how each approach grows, so this
// program copies the five mushroom objects into a grid and times one
// frame of CPU work at several sizes.
//
// Four ways of preparing a frame are compared:
//
//   milestone_two     what Milestone Two did: rebuild every model matrix,
//                     look up the texture and material by name in a hash
//                     map, and send every shader value for every part
//   m3_no_culling     Milestone Three with culling turned off, to show the
//                     effect of the dirty flags, sorting, and state cache
//   m3_still          Milestone Three, camera and objects not moving
//   m3_moving         Milestone Three with 5 percent of the objects moving
//                     every frame, so their subtrees must be rebuilt
//
// The camera flies low over one corner of the grid with the program's
// 80 degree view and 100 unit far plane, like a user moving through a
// large scene.
//
// Only CPU time is measured. Shader writes go to a counter instead of the
// GPU, so the real savings are larger than shown: every culled part is
// also a draw call and a set of shader writes the GPU never receives.
//
// Results print as a table and are saved to benchmark_results.csv for
// analysis.
//
// Milestone Four: with --telemetry FILE, every frame of the two
// Milestone Three runs without moving objects (culling off and culling
// on) is also saved to a telemetry database through TelemetryRecorder,
// the same way the program records itself. analysis/telemetry_report.py
// can then chart it.
//
//   scene_benchmark --telemetry benchmark_telemetry.db
//
// Build in Release for meaningful numbers:
//   cmake --build build --config Release --target scene_benchmark
//
// CS 499 Computer Science Capstone, Milestone Three
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "HardcodedSceneSource.h"
#include "IUniformSink.h"
#include "RenderPlanner.h"
#include "TelemetryRecorder.h"
#include "UniformStateCache.h"

#include <glm/gtc/matrix_transform.hpp>

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
	// counts shader writes without a GPU
	class CountingSink : public IUniformSink
	{
	public:
		void SetInt(const std::string&, int v) override { ++writes; checksum += static_cast<double>(v); }
		void SetFloat(const std::string&, float v) override { ++writes; checksum += v; }
		void SetVec2(const std::string&, const glm::vec2& v) override { ++writes; checksum += v.x; }
		void SetVec3(const std::string&, const glm::vec3& v) override { ++writes; checksum += v.x; }
		void SetVec4(const std::string&, const glm::vec4& v) override { ++writes; checksum += v.x; }
		void SetMat4(const std::string&, const glm::mat4& v) override { ++writes; checksum += v[3][0]; }
		std::size_t writes = 0;
		double checksum = 0.0;   // keeps the compiler from removing the work
	};

	// The real scene's five objects copied into a grid, plus one floor
	// stretched under all of them.
	SceneDefinition MakeGridScene(int gridSize, float spacing)
	{
		HardcodedSceneSource source;
		SceneDefinition original;
		std::string error;
		source.Load(original, error);

		SceneDefinition scene;
		scene.name = "benchmark grid";
		scene.textures = original.textures;
		scene.materials = original.materials;

		ObjectDefinition floor = original.objects[0];
		const float half = gridSize * spacing * 0.5f;
		floor.parts[0].local.scale = glm::vec3(half + 10.0f, 1.0f, half + 10.0f);
		floor.basePosition = glm::vec3(half, 0.0f, -half);
		scene.objects.push_back(floor);

		for (int row = 0; row < gridSize; ++row)
		{
			for (int col = 0; col < gridSize; ++col)
			{
				const glm::vec3 cell(col * spacing, 0.0f, -row * spacing);
				for (std::size_t i = 1; i < original.objects.size(); ++i)
				{
					ObjectDefinition copy = original.objects[i];
					copy.name += "_" + std::to_string(row) + "_" + std::to_string(col);
					copy.basePosition += cell;
					scene.objects.push_back(copy);
				}
			}
		}
		return scene;
	}

	// One row of results: one approach, at one scene size.
	struct Result
	{
		std::string approach;
		std::size_t parts = 0;
		double msPerFrame = 0.0;
		std::size_t partsSubmitted = 0;
		std::size_t shaderWrites = 0;
		std::size_t matricesRebuilt = 0;
	};

	using Clock = std::chrono::steady_clock;

	// Milestone Two: every part, every frame, everything rebuilt and sent
	Result RunMilestoneTwo(const SceneDefinition& scene, int frames)
	{
		std::unordered_map<std::string, int> slotByTag;
		for (std::size_t i = 0; i < scene.textures.size(); ++i)
		{
			slotByTag[scene.textures[i].tag] = static_cast<int>(i);
		}
		std::unordered_map<std::string, MaterialDefinition> materialByTag;
		for (const MaterialDefinition& m : scene.materials)
		{
			materialByTag[m.tag] = m;
		}

		CountingSink sink;
		Result result;
		result.approach = "milestone_two";
		result.parts = scene.PartCount();

		const auto start = Clock::now();
		for (int frame = 0; frame < frames; ++frame)
		{
			sink.writes = 0;
			for (const ObjectDefinition& object : scene.objects)
			{
				for (const PartDefinition& part : object.parts)
				{
					sink.SetMat4("model", part.local.ToMatrix(object.basePosition));
					if (part.look.useTexture)
					{
						sink.SetInt("bUseTexture", 1);
						sink.SetInt("objectTexture", slotByTag.find(part.look.textureTag)->second);
						sink.SetVec2("UVscale", part.look.uvScale);
					}
					else
					{
						sink.SetInt("bUseTexture", 0);
						sink.SetVec4("objectColor", part.look.color);
					}
					const MaterialDefinition& m = materialByTag.find(part.materialTag)->second;
					sink.SetVec3("material.diffuseColor", m.diffuseColor);
					sink.SetVec3("material.specularColor", m.specularColor);
					sink.SetFloat("material.shininess", m.shininess);
				}
			}
		}
		const auto end = Clock::now();

		result.msPerFrame = std::chrono::duration<double, std::milli>(end - start).count() / frames;
		result.partsSubmitted = result.parts;
		result.shaderWrites = sink.writes;
		result.matricesRebuilt = result.parts;
		if (sink.checksum == 12345.678) std::cout << ' ';
		return result;
	}

	// Milestone Three: planner, render queue, and state cache
	Result RunMilestoneThree(const SceneDefinition& scene, int frames, const std::string& name,
		bool culling, double movingFraction, const glm::mat4& camera, const glm::vec3& cameraPos,
		TelemetryRecorder* telemetry = nullptr)
	{
		RenderPlanner planner;
		std::string error;
		const auto slots = [&scene](const std::string& tag) {
			for (std::size_t i = 0; i < scene.textures.size(); ++i)
			{
				if (scene.textures[i].tag == tag) return static_cast<int>(i);
			}
			return -1;
		};
		planner.Build(scene, slots, error);
		planner.SetCullingEnabled(culling);

		// pick every Nth object to move
		std::vector<NodeId> movers;
		if (movingFraction > 0.0)
		{
			const std::size_t step = static_cast<std::size_t>(1.0 / movingFraction);
			for (std::size_t i = 1; i < scene.objects.size(); i += step)
			{
				movers.push_back(*planner.Graph().Find(scene.objects[i].name));
			}
		}

		RenderQueue queue;
		FrameStats stats;
		CountingSink sink;
		UniformStateCache cache(sink);
		Result result;
		result.approach = name;
		result.parts = scene.PartCount();

		const auto start = Clock::now();
		auto frameStart = start;
		for (int frame = 0; frame < frames; ++frame)
		{
			for (NodeId mover : movers)
			{
				Transform t = planner.Graph().Node(mover).local;
				t.rotationDegrees.y += 1.0f;   // spin in place
				planner.Graph().SetLocalTransform(mover, t);
			}

			planner.Plan(camera, cameraPos, queue, stats);

			sink.writes = 0;
			cache.Reset();
			cache.ResetCounters();
			for (const RenderItem& entry : queue.Items())
			{
				const DrawItem& item = planner.Items()[entry.drawIndex];
				cache.Apply(item, planner.Graph().WorldMatrix(item.node), planner.Material(item.materialIndex));
			}

			if (telemetry != nullptr)
			{
				// Record() only appends to a vector, and a batch is
				// written to disk every few hundred frames
				const auto frameEnd = Clock::now();
				FrameSample sample;
				sample.cpuMs = std::chrono::duration<double, std::milli>(frameEnd - frameStart).count();
				sample.frameMs = sample.cpuMs;   // no GPU or vsync here
				sample.partsTotal = static_cast<std::uint32_t>(stats.totalParts);
				sample.partsDrawn = static_cast<std::uint32_t>(stats.drawnParts);
				sample.partsCulled = static_cast<std::uint32_t>(stats.culledParts);
				sample.matricesRebuilt = static_cast<std::uint32_t>(stats.matricesUpdated);
				sample.shaderWrites = static_cast<std::uint32_t>(sink.writes);
				sample.shaderWritesSkipped = static_cast<std::uint32_t>(cache.Skipped());
				sample.cullingOn = culling;
				telemetry->Record(sample);
				frameStart = Clock::now();
			}
		}
		const auto end = Clock::now();

		result.msPerFrame = std::chrono::duration<double, std::milli>(end - start).count() / frames;
		result.partsSubmitted = stats.drawnParts;
		result.shaderWrites = sink.writes;
		result.matricesRebuilt = stats.matricesUpdated;
		if (sink.checksum == 12345.678) std::cout << ' ';
		return result;
	}
}

// Runs every approach at each grid size and prints a table. The results are
// also saved to benchmark_results.csv, and with --telemetry FILE every
// measured frame is recorded for the SQL and Python analysis.
int main(int argc, char* argv[])
{
	// optional: --telemetry FILE
	TelemetryRecorder telemetry;
	TelemetryRecorder* recorder = nullptr;
	if (argc == 3 && std::string(argv[1]) == "--telemetry")
	{
		std::string error;
		if (!telemetry.Start(argv[2], "benchmark grid", "benchmark", error))
		{
			std::cerr << "Could not start telemetry: " << error << '\n';
			return 1;
		}
		recorder = &telemetry;
		std::cout << "Recording frames to " << argv[2] << " (session " << telemetry.SessionId() << ")\n";
	}
	else if (argc != 1)
	{
		std::cerr << "usage: scene_benchmark [--telemetry FILE]\n";
		return 1;
	}

	const float spacing = 12.0f;
	const int gridSizes[] = { 1, 4, 10, 20, 40, 63 };
	std::vector<Result> results;

	std::cout << "Mushroom scene benchmark (CPU time per frame)\n\n";
	std::cout << std::left << std::setw(16) << "approach" << std::right
		<< std::setw(9) << "parts" << std::setw(12) << "ms/frame"
		<< std::setw(12) << "submitted" << std::setw(14) << "shader writes"
		<< std::setw(12) << "matrices" << '\n';

	for (int grid : gridSizes)
	{
		const SceneDefinition scene = MakeGridScene(grid, spacing);
		const std::size_t parts = scene.PartCount();
		const int frames = parts < 2000 ? 2000 : (parts < 20000 ? 200 : 40);

		// low over the near corner, looking diagonally across the grid
		const glm::vec3 cameraPos(-6.0f, 6.0f, 6.0f);
		const glm::mat4 view = glm::lookAt(cameraPos, cameraPos + glm::vec3(1.0f, -0.35f, -1.0f), glm::vec3(0, 1, 0));
		const glm::mat4 projection = glm::perspective(glm::radians(80.0f), 1000.0f / 800.0f, 0.1f, 100.0f);
		const glm::mat4 camera = projection * view;

		const Result rows[] = {
			RunMilestoneTwo(scene, frames),
			RunMilestoneThree(scene, frames, "m3_no_culling", false, 0.0, camera, cameraPos, recorder),
			RunMilestoneThree(scene, frames, "m3_still", true, 0.0, camera, cameraPos, recorder),
			RunMilestoneThree(scene, frames, "m3_moving", true, 0.05, camera, cameraPos)
		};
		for (const Result& r : rows)
		{
			results.push_back(r);
			std::cout << std::left << std::setw(16) << r.approach << std::right
				<< std::setw(9) << r.parts << std::setw(12) << std::fixed << std::setprecision(4) << r.msPerFrame
				<< std::setw(12) << r.partsSubmitted << std::setw(14) << r.shaderWrites
				<< std::setw(12) << r.matricesRebuilt << '\n';
		}
		std::cout << '\n';
	}

	std::ofstream csv("benchmark_results.csv");
	csv << "approach,parts,ms_per_frame,parts_submitted,shader_writes,matrices_rebuilt\n";
	for (const Result& r : results)
	{
		csv << r.approach << ',' << r.parts << ',' << std::setprecision(6) << r.msPerFrame << ','
			<< r.partsSubmitted << ',' << r.shaderWrites << ',' << r.matricesRebuilt << '\n';
	}
	std::cout << "Saved benchmark_results.csv\n";

	if (recorder != nullptr)
	{
		std::string error;
		if (!telemetry.Flush(error))
		{
			std::cerr << "Could not save the last telemetry batch: " << error << '\n';
			return 1;
		}
		std::cout << "Saved " << telemetry.SamplesWritten() << " frame samples in "
			<< telemetry.BatchesWritten() << " batches\n";
	}
	return 0;
}
