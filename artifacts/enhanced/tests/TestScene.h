///////////////////////////////////////////////////////////////////////////////
// TestScene.h
//
// Shared helpers for the Milestone Three tests: the real mushroom scene,
// a texture lookup that gives each texture its slot in load order, and
// the camera from ViewManager's starting position.
//
// CS 499 Computer Science Capstone, Milestone Three
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "HardcodedSceneSource.h"
#include "RenderPlanner.h"

#include <glm/gtc/matrix_transform.hpp>
#include <string>

namespace testscene
{
	inline SceneDefinition Load()
	{
		HardcodedSceneSource source;
		SceneDefinition scene;
		std::string error;
		source.Load(scene, error);
		return scene;
	}

	// slot = position in the scene's texture list, like TextureManager
	inline RenderPlanner::TextureSlotLookup SlotLookup(const SceneDefinition& scene)
	{
		return [scene](const std::string& tag) {
			for (std::size_t i = 0; i < scene.textures.size(); ++i)
			{
				if (scene.textures[i].tag == tag)
				{
					return static_cast<int>(i);
				}
			}
			return -1;
		};
	}

	inline bool BuildPlanner(RenderPlanner& planner, const SceneDefinition& scene)
	{
		std::string error;
		return planner.Build(scene, SlotLookup(scene), error);
	}

	// same values as ViewManager: position (0, 5, 12), looking forward
	// and down, 80 degree field of view, 1000 x 800 window
	const glm::vec3 kCameraPosition(0.0f, 5.0f, 12.0f);

	inline glm::mat4 CameraLookingAlong(const glm::vec3& position, const glm::vec3& front)
	{
		const glm::mat4 view = glm::lookAt(position, position + front, glm::vec3(0.0f, 1.0f, 0.0f));
		const glm::mat4 projection = glm::perspective(glm::radians(80.0f), 1000.0f / 800.0f, 0.1f, 100.0f);
		return projection * view;
	}

	inline glm::mat4 StartingCamera()
	{
		return CameraLookingAlong(kCameraPosition, glm::vec3(0.0f, -0.5f, -2.0f));
	}
}
