#pragma once
///////////////////////////////////////////////////////////////////////////////
// ViewManager.h
//
// Defines the ViewManager class, which manages the application window, camera,
// user input, and view/projection matrices used to render the 3D scene.
//
// CS-330 Computational Graphics and Visualization
// Southern New Hampshire University
// Framework Version: 2026 C4
//
// CS 499 Milestone Three change (Mardi Hem): the view and projection
// matrices are kept after each frame so the scene can use them for
// frustum culling. Nothing else in this framework class was changed.
///////////////////////////////////////////////////////////////////////////////


#include "ShaderManager.h"
#include <glm/glm.hpp>
#include "camera.h"

// GLFW library
#include "GLFW/glfw3.h" 

class ViewManager
{
public:
	// constructor
	ViewManager(
		ShaderManager* pShaderManager);
	// destructor
	~ViewManager();

	// mouse position callback for mouse interaction with the 3D scene
	static void Mouse_Position_Callback(GLFWwindow* window, double xMousePos, double yMousePos);

	// mouse scroll callback used to adjust the camera's movement speed
	static void Mouse_Scroll_Callback(GLFWwindow* window, double xOffset, double yOffset);

private:
	// pointer to shader manager object
	ShaderManager* m_pShaderManager;
	// active OpenGL display window
	GLFWwindow* m_pWindow;

	// process keyboard events for interaction with the 3D scene
	void ProcessKeyboardEvents();

public:
	// create the initial OpenGL display window
	GLFWwindow* CreateDisplayWindow(const char* windowTitle);

	// prepare the conversion from 3D object display to 2D scene display
	void PrepareSceneView();

	// projection * view from the last PrepareSceneView(), used for culling
	const glm::mat4& ViewProjection() const { return m_viewProjection; }
	// camera position from the last PrepareSceneView()
	const glm::vec3& CameraPosition() const { return m_cameraPosition; }

private:
	glm::mat4 m_viewProjection{ 1.0f };
	glm::vec3 m_cameraPosition{ 0.0f };
};