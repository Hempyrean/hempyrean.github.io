///////////////////////////////////////////////////////////////////////////////
// Bounds.h
//
// Bounding volumes used for frustum culling. Each mesh type has a box that
// holds every vertex of that mesh at its default size (taken from the
// vertex data in the SNHU ShapeMeshes class). The box is wrapped in a
// sphere, and the sphere is moved and scaled into world space with the
// part's world matrix.
//
// A sphere is used instead of a box because testing a sphere against a
// plane is one dot product, and a sphere stays a sphere under rotation.
// The trade-off is that a sphere is looser than a box for long, thin
// shapes such as the floor, so a few parts that are just off screen are
// still drawn. Drawing a little too much is safe. Hiding something that
// should be visible is not, so every bound here errs on the large side.
//
// CS 499 Computer Science Capstone, Milestone Three
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "SceneTypes.h"

#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>

struct BoundingBox
{
	glm::vec3 min{ 0.0f };
	glm::vec3 max{ 0.0f };

	bool Contains(const glm::vec3& point) const
	{
		return point.x >= min.x && point.x <= max.x &&
			point.y >= min.y && point.y <= max.y &&
			point.z >= min.z && point.z <= max.z;
	}
};

struct BoundingSphere
{
	glm::vec3 center{ 0.0f };
	float radius = 0.0f;
};

namespace Bounds
{
	// The box that holds a mesh at its default size, before any transform.
	inline BoundingBox LocalBoxFor(MeshType mesh)
	{
		switch (mesh)
		{
		case MeshType::Box:
		case MeshType::Prism:
		case MeshType::Pyramid4:
			return { glm::vec3(-0.5f), glm::vec3(0.5f) };
		case MeshType::Plane:
			// flat 2 x 2 plane in XZ
			return { glm::vec3(-1.0f, 0.0f, -1.0f), glm::vec3(1.0f, 0.0f, 1.0f) };
		case MeshType::Cylinder:
		case MeshType::Cone:
		case MeshType::TaperedCylinder:
			// radius 1, base at y = 0, top at y = 1
			return { glm::vec3(-1.0f, 0.0f, -1.0f), glm::vec3(1.0f, 1.0f, 1.0f) };
		case MeshType::Sphere:
		case MeshType::HalfSphere:
			// the half sphere uses the full sphere's box to stay safe
			return { glm::vec3(-1.0f), glm::vec3(1.0f) };
		case MeshType::Torus:
			// ring radius 1.0 plus tube radius 0.3, lying in the XY plane
			return { glm::vec3(-1.3f, -1.3f, -0.3f), glm::vec3(1.3f, 1.3f, 0.3f) };
		}
		return { glm::vec3(-1.0f), glm::vec3(1.0f) };
	}

	// The smallest sphere centered on the box that holds all eight corners.
	inline BoundingSphere SphereAround(const BoundingBox& box)
	{
		BoundingSphere sphere;
		sphere.center = (box.min + box.max) * 0.5f;
		sphere.radius = glm::length(box.max - sphere.center);
		return sphere;
	}

	inline BoundingSphere LocalSphereFor(MeshType mesh)
	{
		return SphereAround(LocalBoxFor(mesh));
	}

	// Moves a box into the space of a matrix and returns the axis-aligned
	// box that holds the result (Arvo's method). Each new half-size is the
	// old half-sizes weighted by the absolute values of the matrix, so no
	// corners need to be transformed one by one.
	inline BoundingBox Transformed(const BoundingBox& box, const glm::mat4& matrix)
	{
		const glm::vec3 center = (box.min + box.max) * 0.5f;
		const glm::vec3 half = (box.max - box.min) * 0.5f;
		const glm::vec3 newCenter = glm::vec3(matrix * glm::vec4(center, 1.0f));
		glm::vec3 newHalf(0.0f);
		for (int row = 0; row < 3; ++row)
		{
			for (int col = 0; col < 3; ++col)
			{
				newHalf[row] += std::fabs(matrix[col][row]) * half[col];
			}
		}
		return { newCenter - newHalf, newCenter + newHalf };
	}

	// Moves a sphere into the space of a matrix. The radius is scaled by
	// the largest axis scale so the sphere still holds the mesh when the
	// scale is not the same on every axis.
	inline BoundingSphere Transformed(const BoundingSphere& sphere, const glm::mat4& matrix)
	{
		BoundingSphere result;
		result.center = glm::vec3(matrix * glm::vec4(sphere.center, 1.0f));
		const float scaleX = glm::length(glm::vec3(matrix[0]));
		const float scaleY = glm::length(glm::vec3(matrix[1]));
		const float scaleZ = glm::length(glm::vec3(matrix[2]));
		result.radius = sphere.radius * std::max(scaleX, std::max(scaleY, scaleZ));
		return result;
	}
}
