///////////////////////////////////////////////////////////////////////////////
// Transform.h
//
// A small value type that holds the scale, rotation, and position of one
// mesh and turns them into a model matrix. This replaces the five loose
// variables and the long SetTransformations() argument list that were
// repeated in every Render function of the original SceneManager.
//
// The matrix order is the same as the original code:
//     model = translation * rotationZ * rotationY * rotationX * scale
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>

struct Transform
{
	glm::vec3 scale{ 1.0f, 1.0f, 1.0f };
	glm::vec3 rotationDegrees{ 0.0f, 0.0f, 0.0f };   // rotation about X, Y, Z
	glm::vec3 position{ 0.0f, 0.0f, 0.0f };

	// Builds the model matrix. An optional offset is added to the
	// position so that a part can be placed relative to the base
	// position of the object it belongs to.
	glm::mat4 ToMatrix(const glm::vec3& offset = glm::vec3(0.0f)) const
	{
		const glm::mat4 scaleMatrix = glm::scale(scale);
		const glm::mat4 rotationX = glm::rotate(glm::radians(rotationDegrees.x), glm::vec3(1.0f, 0.0f, 0.0f));
		const glm::mat4 rotationY = glm::rotate(glm::radians(rotationDegrees.y), glm::vec3(0.0f, 1.0f, 0.0f));
		const glm::mat4 rotationZ = glm::rotate(glm::radians(rotationDegrees.z), glm::vec3(0.0f, 0.0f, 1.0f));
		const glm::mat4 translation = glm::translate(position + offset);
		return translation * rotationZ * rotationY * rotationX * scaleMatrix;
	}
};
