///////////////////////////////////////////////////////////////////////////////
// Frustum.cpp
//
// What this file does:
// Frustum culling, which skips parts the camera cannot see. The frustum is
// the shape of the camera's view, a box with six sides (left, right, bottom,
// top, near, far). A part whose bounds are completely outside any one side
// cannot be on screen, so it does not need to be drawn.
//
// The six planes come straight from the camera's view-projection matrix using
// the Gribb and Hartmann method. If the numbers are ever invalid, the tests
// "fail open" and report Intersecting, so bad data can only make the program
// draw too much, never hide something that should be visible.
//
// CS 499 Computer Science Capstone, Milestone Three
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "Frustum.h"

#include <cmath>

namespace
{
	// GLM stores matrices by column, so row i is m[0][i], m[1][i], ...
	glm::vec4 Row(const glm::mat4& m, int i)
	{
		return glm::vec4(m[0][i], m[1][i], m[2][i], m[3][i]);
	}

	bool IsFinite(const glm::vec4& v)
	{
		return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::isfinite(v.w);
	}

	bool IsFinite(const BoundingSphere& s)
	{
		return std::isfinite(s.center.x) && std::isfinite(s.center.y) &&
			std::isfinite(s.center.z) && std::isfinite(s.radius);
	}
}

// Builds the six planes from a view-projection matrix. Each plane is stored
// as (a, b, c, d) for the equation ax + by + cz + d = 0, with the normal
// (a, b, c) pointing into the visible space.
Frustum Frustum::FromMatrix(const glm::mat4& viewProjection)
{
	Frustum frustum;
	const glm::vec4 row0 = Row(viewProjection, 0);
	const glm::vec4 row1 = Row(viewProjection, 1);
	const glm::vec4 row2 = Row(viewProjection, 2);
	const glm::vec4 row3 = Row(viewProjection, 3);

	// a point is inside when -w <= x, y, z <= w in clip space
	frustum.m_planes[static_cast<int>(Plane::Left)]   = row3 + row0;
	frustum.m_planes[static_cast<int>(Plane::Right)]  = row3 - row0;
	frustum.m_planes[static_cast<int>(Plane::Bottom)] = row3 + row1;
	frustum.m_planes[static_cast<int>(Plane::Top)]    = row3 - row1;
	frustum.m_planes[static_cast<int>(Plane::Near)]   = row3 + row2;
	frustum.m_planes[static_cast<int>(Plane::Far)]    = row3 - row2;

	frustum.m_valid = true;
	for (glm::vec4& plane : frustum.m_planes)
	{
		const float length = glm::length(glm::vec3(plane));
		if (!IsFinite(plane) || !std::isfinite(length) || length < 1e-6f)
		{
			frustum.m_valid = false;
			break;
		}
		// normalizing makes the plane equation a true distance, which the
		// sphere test needs
		plane /= length;
	}
	return frustum;
}

// Box test. Returns Outside, Inside, or Intersecting (partly inside).
// For each plane, it compares the distance from the box's center to the plane
// with how far the box reaches toward that plane. If the center is farther
// outside than the box reaches, the whole box is outside.
Frustum::Containment Frustum::Classify(const BoundingBox& box) const
{
	const glm::vec3 center = (box.min + box.max) * 0.5f;
	const glm::vec3 half = (box.max - box.min) * 0.5f;
	const bool finite = std::isfinite(center.x) && std::isfinite(center.y) && std::isfinite(center.z) &&
		std::isfinite(half.x) && std::isfinite(half.y) && std::isfinite(half.z);
	if (!m_valid || !finite || half.x < 0.0f || half.y < 0.0f || half.z < 0.0f)
	{
		return Containment::Intersecting;
	}

	Containment result = Containment::Inside;
	for (const glm::vec4& plane : m_planes)
	{
		const glm::vec3 normal(plane);
		// how far the box reaches toward the plane along its normal
		const float reach = half.x * std::fabs(normal.x) + half.y * std::fabs(normal.y) +
			half.z * std::fabs(normal.z);
		const float distance = glm::dot(normal, center) + plane.w;
		if (distance < -reach)
		{
			return Containment::Outside;
		}
		if (distance < reach)
		{
			result = Containment::Intersecting;
		}
	}
	return result;
}

// Sphere test. Cheaper than the box test (one dot product per plane), but a
// sphere fits loosely around long, flat shapes like the floor. RenderPlanner
// runs this first and only uses the box test when this one says Intersecting.
Frustum::Containment Frustum::Classify(const BoundingSphere& sphere) const
{
	// fail open: never hide something because of bad numbers
	if (!m_valid || !IsFinite(sphere) || sphere.radius < 0.0f)
	{
		return Containment::Intersecting;
	}

	Containment result = Containment::Inside;
	for (const glm::vec4& plane : m_planes)
	{
		const float distance = glm::dot(glm::vec3(plane), sphere.center) + plane.w;
		if (distance < -sphere.radius)
		{
			return Containment::Outside;   // early exit, no need to test the rest
		}
		if (distance < sphere.radius)
		{
			result = Containment::Intersecting;
		}
	}
	return result;
}
