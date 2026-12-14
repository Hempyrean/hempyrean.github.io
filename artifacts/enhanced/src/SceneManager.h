///////////////////////////////////////////////////////////////////////////////
// SceneManager.h
//
// Coordinates preparing and drawing the scene. In the original CS 330
// project this one class (957 lines) loaded textures, held materials,
// set up lights, built transforms, and contained five hard-coded Render
// functions. Each of those jobs now lives in its own class:
//
//   TextureManager       owns OpenGL textures (RAII, bounds checked)
//   LightingRig          sets up the lights
//   ISceneSource         supplies the scene data
//   SceneValidator       checks the data before it is used
//   RenderPlanner        scene graph, culling, and sorted render queue
//                        (Milestone Three)
//   UniformStateCache    skips shader writes that would not change
//                        anything (Milestone Three)
//
// SceneManager only connects them. Each frame it asks the planner which
// parts are visible and in what order, then draws them.
//
// Original framework: CS-330 Computational Graphics and Visualization,
// Southern New Hampshire University, Framework Version 2026 C4.
// CS 499 Milestone Two refactor and Milestone Three algorithms: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "ISceneSource.h"
#include "RenderPlanner.h"
#include "RenderQueue.h"
#include "SceneTypes.h"
#include "ShaderManager.h"
#include "ShaderUniformSink.h"
#include "ShapeMeshes.h"
#include "TextureManager.h"
#include "UniformStateCache.h"

#include <memory>
#include <string>

class SceneManager
{
public:
	SceneManager(ShaderManager& shaderManager,
		std::unique_ptr<ISceneSource> source,
		const std::string& textureRoot);
	~SceneManager();

	SceneManager(const SceneManager&) = delete;
	SceneManager& operator=(const SceneManager&) = delete;

	// Loads and validates the scene, then loads textures, meshes, and
	// lights and builds the scene graph. Returns false if anything
	// required fails.
	bool PrepareScene();

	// Draws the parts the camera can see, sorted to reduce state changes.
	void RenderScene(const glm::mat4& viewProjection, const glm::vec3& cameraPosition);

	void SetCullingEnabled(bool enabled) { m_planner.SetCullingEnabled(enabled); }
	bool CullingEnabled() const { return m_planner.CullingEnabled(); }

	const FrameStats& LastFrameStats() const { return m_stats; }
	std::size_t LastUniformWrites() const { return m_stateCache.Writes(); }
	std::size_t LastUniformWritesSkipped() const { return m_stateCache.Skipped(); }

	const SceneDefinition& Scene() const { return m_scene; }
	RenderPlanner& Planner() { return m_planner; }

private:
	void LoadMeshesUsedByScene();
	void DrawMesh(MeshType mesh);

	ShaderManager& m_shaderManager;
	ShaderUniformSink m_uniforms;
	std::unique_ptr<ISceneSource> m_source;
	std::string m_textureRoot;

	std::unique_ptr<ShapeMeshes> m_meshes;
	std::unique_ptr<TextureManager> m_textures;
	SceneDefinition m_scene;

	RenderPlanner m_planner;
	RenderQueue m_queue;
	UniformStateCache m_stateCache{ m_uniforms };
	FrameStats m_stats;
	bool m_prepared = false;
};
