///////////////////////////////////////////////////////////////////////////////
// TransformTests.cpp
//
// Checks that Transform builds the same model matrix as the original
// SetTransformations() method and applies scale, rotation, and
// translation in the right order.
//
// CS 499 Computer Science Capstone, Milestone Two
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TestFramework.h"
#include "Transform.h"

namespace
{
	// the exact formula from the original SceneManager::SetTransformations()
	glm::mat4 OriginalSetTransformations(glm::vec3 scaleXYZ, float rx, float ry, float rz, glm::vec3 positionXYZ)
	{
		glm::mat4 scale = glm::scale(scaleXYZ);
		glm::mat4 rotationX = glm::rotate(glm::radians(rx), glm::vec3(1.0f, 0.0f, 0.0f));
		glm::mat4 rotationY = glm::rotate(glm::radians(ry), glm::vec3(0.0f, 1.0f, 0.0f));
		glm::mat4 rotationZ = glm::rotate(glm::radians(rz), glm::vec3(0.0f, 0.0f, 1.0f));
		glm::mat4 translation = glm::translate(positionXYZ);
		return translation * rotationZ * rotationY * rotationX * scale;
	}

	bool MatricesNear(const glm::mat4& a, const glm::mat4& b, float tolerance = 1e-5f)
	{
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
				if (std::fabs(a[column][row] - b[column][row]) > tolerance)
					return false;
		return true;
	}
}

TEST(DefaultTransformIsIdentity)
{
	Transform t;
	CHECK(MatricesNear(t.ToMatrix(), glm::mat4(1.0f)));
}

TEST(TransformMatchesOriginalSetTransformations)
{
	// the driftwood log uses all three kinds of transform at once
	Transform t;
	t.scale = glm::vec3(0.5f, 1.8f, 0.5f);
	t.rotationDegrees = glm::vec3(0.0f, 15.0f, 80.0f);
	t.position = glm::vec3(2.3511f, 0.28f, 3.2361f);

	const glm::mat4 expected = OriginalSetTransformations(
		glm::vec3(0.5f, 1.8f, 0.5f), 0.0f, 15.0f, 80.0f, glm::vec3(2.3511f, 0.28f, 3.2361f));
	CHECK(MatricesNear(t.ToMatrix(), expected));
}

TEST(OffsetIsAddedToPosition)
{
	// a part at local (0, 2, 0) on an object based at (3, 0, -1)
	Transform t;
	t.scale = glm::vec3(1.3f, 2.0f, 1.3f);
	t.rotationDegrees = glm::vec3(180.0f, 0.0f, 0.0f);
	t.position = glm::vec3(0.0f, 2.0f, 0.0f);

	const glm::mat4 expected = OriginalSetTransformations(
		glm::vec3(1.3f, 2.0f, 1.3f), 180.0f, 0.0f, 0.0f, glm::vec3(3.0f, 2.0f, -1.0f));
	CHECK(MatricesNear(t.ToMatrix(glm::vec3(3.0f, 0.0f, -1.0f)), expected));
}

TEST(ScaleThenRotateThenTranslate)
{
	// point (1, 0, 0): scaled by 2 gives (2, 0, 0), turned 90 degrees
	// about Y gives (0, 0, -2), moved by (5, 0, 0) gives (5, 0, -2)
	Transform t;
	t.scale = glm::vec3(2.0f);
	t.rotationDegrees = glm::vec3(0.0f, 90.0f, 0.0f);
	t.position = glm::vec3(5.0f, 0.0f, 0.0f);

	const glm::vec4 result = t.ToMatrix() * glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);
	CHECK_NEAR(result.x, 5.0f, 1e-5f);
	CHECK_NEAR(result.y, 0.0f, 1e-5f);
	CHECK_NEAR(result.z, -2.0f, 1e-5f);
}

TEST(FlipAboutXTurnsStemUpsideDown)
{
	// the stems are flipped 180 degrees so the wide end is on top
	Transform t;
	t.rotationDegrees = glm::vec3(180.0f, 0.0f, 0.0f);
	const glm::vec4 top = t.ToMatrix() * glm::vec4(0.0f, 1.0f, 0.0f, 1.0f);
	CHECK_NEAR(top.y, -1.0f, 1e-5f);
}
