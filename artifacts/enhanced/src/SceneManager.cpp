///////////////////////////////////////////////////////////////////////////////
// SceneManager.cpp
//
// What this file does:
// SceneManager is the coordinator that connects the other classes. In the
// original CS 330 project it was 957 lines and did every job itself. It now
// only does three things:
//   PrepareScene()  load, check, and set up the scene once at startup
//   RenderScene()   draw one frame
//   DrawMesh()      draw one basic shape
// The real work is done by the classes it owns: an ISceneSource for the data,
// TextureManager, RenderPlanner, UniformStateCache, and ShapeMeshes.
//
// Original framework: CS-330 Computational Graphics and Visualization,
// Southern New Hampshire University, Framework Version 2026 C4.
// CS 499 Milestone Two refactor and Milestone Three algorithms: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "SceneManager.h"

#include "LightingRig.h"
#include "SceneValidator.h"

#include <iostream>
#include <set>

// The scene source is passed in, so main() decides whether the scene comes
// from code (HardcodedSceneSource) or a database (SQLiteSceneSource).
// Nothing is loaded here. That happens in PrepareScene().
SceneManager::SceneManager(ShaderManager& shaderManager,
	std::unique_ptr<ISceneSource> source,
	const std::string& textureRoot)
	: m_shaderManager(shaderManager),
	  m_uniforms(shaderManager),
	  m_source(std::move(source)),
	  m_textureRoot(textureRoot),
	  m_meshes(std::make_unique<ShapeMeshes>())
{
}

// Members are released in reverse order of declaration, so textures and
// meshes are freed here while the OpenGL context still exists. main()
// destroys the SceneManager before calling glfwTerminate().
SceneManager::~SceneManager() = default;

// Runs once before the first frame. Each numbered step below must succeed
// before the next one runs. If any step fails, the error is printed and the
// function returns false, and main() exits cleanly instead of drawing a broken
// scene.
bool SceneManager::PrepareScene()
{
	if (!m_source)
	{
		std::cerr << "No scene source was provided\n";
		return false;
	}

	// 1) get the scene data
	std::string error;
	if (!m_source->Load(m_scene, error))
	{
		std::cerr << "Could not load scene from " << m_source->Describe() << ": " << error << '\n';
		return false;
	}

	// 2) create the texture manager so the real texture-unit limit is known
	m_textures = std::make_unique<TextureManager>(m_textureRoot);

	// 3) validate everything before any of it reaches the GPU
	const ValidationResult validation = SceneValidator::Validate(m_scene, m_textures->Capacity());
	if (!validation.IsValid())
	{
		std::cerr << "Scene '" << m_scene.name << "' failed validation:\n";
		for (const std::string& message : validation.errors)
		{
			std::cerr << "  - " << message << '\n';
		}
		return false;
	}

	// 4) textures. A texture that fails to load is not fatal: the part
	//    is drawn with the checkerboard so the problem is visible.
	for (const TextureDefinition& texture : m_scene.textures)
	{
		m_textures->Load(texture.tag, texture.file);
	}
	m_textures->BindAll();

	// 5) scene graph and draw list. Texture slots and materials are
	//    looked up by name here, once, instead of on every frame.
	if (!m_planner.Build(m_scene,
		[this](const std::string& tag) { return m_textures->SlotFor(tag); },
		error))
	{
		std::cerr << "Could not build the scene graph: " << error << '\n';
		return false;
	}

	// 6) meshes and lights
	LoadMeshesUsedByScene();
	// a scene with no lights of its own gets the original two
	LightingRig::Apply(m_scene.lights.empty() ? LightingRig::DefaultLights() : m_scene.lights, m_uniforms);

	std::cout << "Prepared '" << m_scene.name << "' from " << m_source->Describe() << ": "
		<< m_scene.objects.size() << " objects, " << m_scene.PartCount() << " parts, "
		<< m_planner.Graph().Size() << " graph nodes, "
		<< m_textures->LoadedCount() << " textures, "
		<< (m_planner.MaterialCount() - 1) << " materials\n";

	m_prepared = true;
	return true;
}

// Loads only the mesh shapes the scene actually uses, so the GPU does not
// hold buffers for shapes that are never drawn.
void SceneManager::LoadMeshesUsedByScene()
{
	// only one copy of each mesh is needed no matter how often it is drawn
	std::set<MeshType> used;
	for (const ObjectDefinition& object : m_scene.objects)
	{
		for (const PartDefinition& part : object.parts)
		{
			used.insert(part.mesh == MeshType::HalfSphere ? MeshType::Sphere : part.mesh);
		}
	}

	for (MeshType mesh : used)
	{
		switch (mesh)
		{
		case MeshType::Box:             m_meshes->LoadBoxMesh(); break;
		case MeshType::Plane:           m_meshes->LoadPlaneMesh(); break;
		case MeshType::Cylinder:        m_meshes->LoadCylinderMesh(); break;
		case MeshType::Cone:            m_meshes->LoadConeMesh(); break;
		case MeshType::Prism:           m_meshes->LoadPrismMesh(); break;
		case MeshType::Pyramid4:        m_meshes->LoadPyramid4Mesh(); break;
		case MeshType::Sphere:          m_meshes->LoadSphereMesh(); break;
		case MeshType::TaperedCylinder: m_meshes->LoadTaperedCylinderMesh(); break;
		case MeshType::Torus:           m_meshes->LoadTorusMesh(); break;
		case MeshType::HalfSphere:      break;   // uses the sphere mesh
		}
	}
}

// Draws one frame. RenderPlanner decides what to draw and in what order, then
// this loop sends each part to the GPU. UniformStateCache skips any shader
// value that is already set, which is where the sorted order pays off.
void SceneManager::RenderScene(const glm::mat4& viewProjection, const glm::vec3& cameraPosition)
{
	if (!m_prepared)
	{
		return;
	}

	// update changed matrices, cull, and sort (no OpenGL calls)
	m_planner.Plan(viewProjection, cameraPosition, m_queue, m_stats);

	m_stateCache.Reset();
	m_stateCache.ResetCounters();

	const std::vector<DrawItem>& items = m_planner.Items();
	const SceneGraph& graph = m_planner.Graph();
	for (const RenderItem& entry : m_queue.Items())
	{
		const DrawItem& item = items[entry.drawIndex];
		m_stateCache.Apply(item, graph.WorldMatrix(item.node), m_planner.Material(item.materialIndex));
		DrawMesh(item.mesh);
	}
}

// Draws one basic shape using the SNHU ShapeMeshes framework class.
void SceneManager::DrawMesh(MeshType mesh)
{
	switch (mesh)
	{
	case MeshType::Box:             m_meshes->DrawBoxMesh(); break;
	case MeshType::Plane:           m_meshes->DrawPlaneMesh(); break;
	case MeshType::Cylinder:        m_meshes->DrawCylinderMesh(); break;
	case MeshType::Cone:            m_meshes->DrawConeMesh(); break;
	case MeshType::Prism:           m_meshes->DrawPrismMesh(); break;
	case MeshType::Pyramid4:        m_meshes->DrawPyramid4Mesh(); break;
	case MeshType::Sphere:          m_meshes->DrawSphereMesh(); break;
	case MeshType::HalfSphere:      m_meshes->DrawHalfSphereMesh(); break;
	case MeshType::TaperedCylinder: m_meshes->DrawTaperedCylinderMesh(); break;
	case MeshType::Torus:           m_meshes->DrawTorusMesh(); break;
	}
}
