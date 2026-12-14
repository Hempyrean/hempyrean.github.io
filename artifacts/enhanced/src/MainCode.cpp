///////////////////////////////////////////////////////////////////////////////
// MainCode.cpp
//
// Application entry point. Initializes the OpenGL environment, creates the
// window, loads shaders and the scene, and runs the render loop.
//
// Changes from the CS 330 version (from the Milestone One code review):
//   * Every startup step is checked: window creation, shader loading,
//     and scene preparation. The program exits cleanly if one fails.
//   * Shutdown order is fixed. The SceneManager used to be a global smart
//     pointer destroyed after main() returned, so its destructor made
//     OpenGL calls after glfwTerminate() had already destroyed the
//     context. Objects are now released in order before glfwTerminate().
//   * glClearColor() is set once before the loop instead of every frame.
//   * The scene now comes from an ISceneSource.
//
// Changes for Milestone Three:
//   * The camera's projection * view matrix is passed to the scene so it
//     can skip parts outside the view (frustum culling).
//   * Pressing C turns culling on and off, to compare the two.
//   * Every two seconds the console shows how many parts were drawn and
//     culled, how many matrices were rebuilt, and how many shader writes
//     the render queue made unnecessary.
//
// Changes for Milestone Four:
//   * The scene is loaded from mushroom_scene.db by SQLiteSceneSource.
//     The build creates that file from database/schema.sql and the seed
//     script. --builtin still uses the scene built in code.
//   * Every frame is recorded to telemetry.db by TelemetryRecorder, on
//     its own connection, for analysis with SQL and Python.
//
// Command line (every option can be left out):
//   MushroomScene [--db FILE] [--scene NAME] [--builtin]
//                 [--telemetry FILE] [--no-telemetry]
//
// Original framework: CS-330 Computational Graphics and Visualization,
// Southern New Hampshire University, CS330Content2026 Framework 2026 C4.
// CS 499 Milestone Two, Three, and Four changes: Mardi Hem
///////////////////////////////////////////////////////////////////////////////

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include "HardcodedSceneSource.h"
#include "SQLiteSceneSource.h"
#include "SceneDatabase.h"
#include "SceneManager.h"
#include "ShaderManager.h"
#include "TelemetryRecorder.h"
#include "ViewManager.h"

namespace
{
	constexpr const char* kWindowTitle = "Mardi Hem - CS 499 Mushroom Desk Scene";
	constexpr const char* kVertexShaderPath = "shaders/vertexShader.glsl";
	constexpr const char* kFragmentShaderPath = "shaders/fragmentShader.glsl";
	constexpr const char* kTextureFolder = "textures";

	// Settings chosen on the command line. The defaults load the scene from
	// mushroom_scene.db and record telemetry to telemetry.db.
	struct Options
	{
		std::string databasePath = "mushroom_scene.db";
		std::string sceneName = SceneDatabase::kDefaultSceneName;
		std::string telemetryPath = "telemetry.db";
		bool useBuiltIn = false;
		bool telemetry = true;
	};

	// Reads the command line. Returns false (after printing why) for an
	// unknown option or an option with no value.
	bool ParseOptions(int argc, char* argv[], Options& options)
	{
		for (int i = 1; i < argc; ++i)
		{
			const std::string arg = argv[i];
			const bool hasValue = i + 1 < argc && std::strncmp(argv[i + 1], "--", 2) != 0;
			if (arg == "--builtin")
			{
				options.useBuiltIn = true;
			}
			else if (arg == "--no-telemetry")
			{
				options.telemetry = false;
			}
			else if ((arg == "--db" || arg == "--scene" || arg == "--telemetry") && hasValue)
			{
				const std::string value = argv[++i];
				if (arg == "--db") options.databasePath = value;
				else if (arg == "--scene") options.sceneName = value;
				else options.telemetryPath = value;
			}
			else
			{
				std::cerr << "Unknown or incomplete option '" << arg << "'.\n"
					<< "Usage: MushroomScene [--db FILE] [--scene NAME] [--builtin] "
					<< "[--telemetry FILE] [--no-telemetry]\n";
				return false;
			}
		}
		return true;
	}

	bool InitializeGLFW();
	bool InitializeGLEW();

	// Prints one line of render statistics. main() calls this every two seconds
	// so the console is readable while the program runs.
	void PrintFrameStats(const SceneManager& scene)
	{
		const FrameStats& stats = scene.LastFrameStats();
		std::cout << "Drawn " << stats.drawnParts << " of " << stats.totalParts << " parts ("
			<< stats.culledParts << " culled), " << stats.matricesUpdated << " matrices rebuilt, "
			<< scene.LastUniformWrites() << " shader writes (" << scene.LastUniformWritesSkipped()
			<< " skipped)\n";
	}

	// The framework's LoadShaders() prints "success" even when linking
	// fails, so the link status is checked here.
	bool ShaderProgramLinked(GLuint programId)
	{
		GLint linked = GL_FALSE;
		glGetProgramiv(programId, GL_LINK_STATUS, &linked);
		return linked == GL_TRUE;
	}
}

// Startup order: read options, start GLFW and create the window, start GLEW,
// load the shaders, load and prepare the scene, then run the render loop
// until the window is closed. If the options or GLFW fail, it returns right
// away. After the window exists, a failed step sets exitCode and the rest of
// the steps are skipped, but the cleanup at the bottom still runs.
int main(int argc, char* argv[])
{
	Options options;
	if (!ParseOptions(argc, argv, options))
	{
		return EXIT_FAILURE;
	}

	if (!InitializeGLFW())
	{
		return EXIT_FAILURE;
	}

	int exitCode = EXIT_SUCCESS;
	{
		// These objects live inside this block so they are destroyed
		// before glfwTerminate() runs below.
		auto shaderManager = std::make_unique<ShaderManager>();
		auto viewManager = std::make_unique<ViewManager>(shaderManager.get());
		std::unique_ptr<SceneManager> sceneManager;
		GLuint programId = 0;

		GLFWwindow* window = viewManager->CreateDisplayWindow(kWindowTitle);
		if (window == nullptr)
		{
			std::cerr << "Could not create the display window.\n";
			exitCode = EXIT_FAILURE;
		}
		else if (!InitializeGLEW())
		{
			exitCode = EXIT_FAILURE;
		}
		else if ((programId = shaderManager->LoadShaders(kVertexShaderPath, kFragmentShaderPath)) == 0
			|| !ShaderProgramLinked(programId))
		{
			std::cerr << "Could not load or link the shaders in the shaders folder.\n";
			exitCode = EXIT_FAILURE;
		}
		else
		{
			shaderManager->use();

			// the database by default, or the scene built in code
			std::unique_ptr<ISceneSource> source;
			if (options.useBuiltIn)
			{
				source = std::make_unique<HardcodedSceneSource>();
			}
			else
			{
				source = std::make_unique<SQLiteSceneSource>(options.databasePath, options.sceneName);
			}

			sceneManager = std::make_unique<SceneManager>(
				*shaderManager,
				std::move(source),
				kTextureFolder);

			if (!sceneManager->PrepareScene())
			{
				std::cerr << "Scene preparation failed. See the messages above.\n";
				if (!options.useBuiltIn)
				{
					std::cerr << "The build creates mushroom_scene.db next to the program. "
						<< "Run with --builtin to use the scene built into the code.\n";
				}
				exitCode = EXIT_FAILURE;
			}
			else
			{
				glEnable(GL_DEPTH_TEST);
				// grey background so the lighting is easy to see
				glClearColor(0.5f, 0.5f, 0.5f, 1.0f);

				// Telemetry is optional. If its file cannot be used, the
				// program says so and keeps running without it.
				TelemetryRecorder telemetry;
				if (options.telemetry)
				{
					std::string telemetryError;
					if (telemetry.Start(options.telemetryPath, sceneManager->Scene().name,
						options.useBuiltIn ? "builtin" : "sqlite", telemetryError))
					{
						std::cout << "Recording frame times to " << options.telemetryPath
							<< " (session " << telemetry.SessionId() << ").\n";
					}
					else
					{
						std::cerr << "Telemetry is off: " << telemetryError << '\n';
					}
				}

				std::cout << "Press C to turn frustum culling on or off.\n";
				bool cullKeyWasDown = false;
				double lastReport = glfwGetTime();
				double lastFrame = glfwGetTime();

				// The render loop. Each pass draws one frame. The CPU time measured
				// around RenderScene() is what the telemetry and benchmark compare.
				while (!glfwWindowShouldClose(window))
				{
					glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

					viewManager->PrepareSceneView();
					const auto cpuStart = std::chrono::steady_clock::now();
					sceneManager->RenderScene(viewManager->ViewProjection(), viewManager->CameraPosition());
					const auto cpuEnd = std::chrono::steady_clock::now();

					// frameMs is the full time since the last frame (including waiting
					// for the screen), and cpuMs is only the time spent in RenderScene().
					if (telemetry.Active())
					{
						const double frameTime = glfwGetTime();
						const FrameStats& stats = sceneManager->LastFrameStats();
						FrameSample sample;
						sample.frameMs = (frameTime - lastFrame) * 1000.0;
						sample.cpuMs = std::chrono::duration<double, std::milli>(cpuEnd - cpuStart).count();
						sample.partsTotal = static_cast<std::uint32_t>(stats.totalParts);
						sample.partsDrawn = static_cast<std::uint32_t>(stats.drawnParts);
						sample.partsCulled = static_cast<std::uint32_t>(stats.culledParts);
						sample.matricesRebuilt = static_cast<std::uint32_t>(stats.matricesUpdated);
						sample.shaderWrites = static_cast<std::uint32_t>(sceneManager->LastUniformWrites());
						sample.shaderWritesSkipped = static_cast<std::uint32_t>(sceneManager->LastUniformWritesSkipped());
						sample.cullingOn = sceneManager->CullingEnabled();
						telemetry.Record(sample);
						lastFrame = frameTime;
					}

					// toggle culling once per key press, not once per frame
					const bool cullKeyDown = glfwGetKey(window, GLFW_KEY_C) == GLFW_PRESS;
					if (cullKeyDown && !cullKeyWasDown)
					{
						sceneManager->SetCullingEnabled(!sceneManager->CullingEnabled());
						std::cout << "Frustum culling " << (sceneManager->CullingEnabled() ? "on" : "off") << '\n';
					}
					cullKeyWasDown = cullKeyDown;

					const double now = glfwGetTime();
					if (now - lastReport >= 2.0)
					{
						PrintFrameStats(*sceneManager);
						lastReport = now;
					}

					glfwSwapBuffers(window);
					glfwPollEvents();
				}
			}
		}

		// release GPU resources while the context still exists
		sceneManager.reset();
		if (programId != 0)
		{
			glDeleteProgram(programId);
		}
		viewManager.reset();
		shaderManager.reset();
	}

	glfwTerminate();
	return exitCode;
}

namespace
{
	bool InitializeGLFW()
	{
		if (!glfwInit())
		{
			std::cerr << "GLFW initialization failed.\n";
			return false;
		}

		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
		glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
		glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
		return true;
	}

	bool InitializeGLEW()
	{
		glewExperimental = GL_TRUE;
		const GLenum result = glewInit();
		if (result != GLEW_OK)
		{
			std::cerr << "GLEW initialization failed: " << glewGetErrorString(result) << '\n';
			return false;
		}

		std::cout << "OpenGL initialized successfully\n";
		std::cout << "OpenGL Version: " << glGetString(GL_VERSION) << '\n';
		return true;
	}
}
