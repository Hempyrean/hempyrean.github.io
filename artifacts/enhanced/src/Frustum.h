///////////////////////////////////////////////////////////////////////////////
// Frustum.h
//
// The six planes of the camera's view volume, used to skip parts that
// cannot be seen. The planes are pulled straight out of the combined
// projection * view matrix (the Gribb and Hartmann method), so the same
// code works for both the perspective and the orthographic view.
//
// Culling is a two-stage test, and the whole scene is O(n) in the number
// of parts:
//   1) The bounding sphere is tested first. It costs six dot products
//      and settles most parts: fully outside (skip) or fully inside (draw).
//   2) Only a sphere that crosses a plane gets the tighter box test. This
//      matters for long, flat shapes. The floor's sphere has a radius of
//      about 28, so it reached behind the camera even when the floor was
//      not in view, and the sphere test alone never culled it.
// A part is only skipped when its bounds are completely outside at least
// one plane.
//
// If the matrix is broken (for example it contains NaN), the frustum
// marks itself invalid and reports everything as visible. This "fail
// open" choice means a bad camera value can cost speed but can never make
// the scene disappear.
//
// CS 499 Computer Science Capstone, Milestone Three
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "Bounds.h"

#include <array>
#include <glm/glm.hpp>

class Frustum
{
public:
	enum class Plane { Left = 0, Right, Bottom, Top, Near, Far };

	enum class Containment
	{
		Outside,       // fully outside at least one plane, safe to skip
		Intersecting,  // crosses one or more planes, must be drawn
		Inside         // fully inside all six planes
	};

	// Builds the frustum from projection * view.
	static Frustum FromMatrix(const glm::mat4& viewProjection);

	Containment Classify(const BoundingSphere& sphere) const;
	Containment Classify(const BoundingBox& box) const;
	bool IsVisible(const BoundingSphere& sphere) const
	{
		return Classify(sphere) != Containment::Outside;
	}

	// Each plane is stored as (a, b, c, d) with a unit-length normal that
	// points into the view volume, so a*x + b*y + c*z + d is the signed
	// distance from the plane.
	const glm::vec4& PlaneAt(Plane plane) const { return m_planes[static_cast<int>(plane)]; }
	bool IsValid() const { return m_valid; }

private:
	std::array<glm::vec4, 6> m_planes{};
	bool m_valid = false;
};
