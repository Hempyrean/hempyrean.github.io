///////////////////////////////////////////////////////////////////////////////
// HardcodedSceneSource.h
//
// Rebuilds the original CS 330 mushroom desk scene as data. Every size,
// rotation, position, color, and texture matches the five Render
// functions from the original SceneManager.cpp, so the scene looks the
// same as before apart from the lighting fix.
//
// The pentagram points and the red mushroom's dot positions used to be
// typed in by hand to four decimal places. They are now calculated from
// a radius and an angle, so they stay exact and can be changed in one
// place. The unit tests check that the calculated values match the old
// hand-typed ones.
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "ISceneSource.h"

class HardcodedSceneSource : public ISceneSource
{
public:
	bool Load(SceneDefinition& outScene, std::string& outError) override;
	std::string Describe() const override { return "built-in mushroom desk scene"; }

	// radius of the pentagram the five objects stand on
	static constexpr float kPentagramRadius = 4.0f;

	// Returns pentagram point i (0 to 4). Point 0 is straight "north"
	// (negative Z) and each next point is 72 degrees clockwise.
	static glm::vec3 PentagramPoint(int index, float radius = kPentagramRadius);

	// Returns a point on a dome's surface, relative to the dome's
	// center. polarDegrees is measured down from the top and
	// azimuthDegrees around the vertical axis from +X toward +Z.
	static glm::vec3 PointOnDome(float radius, float polarDegrees, float azimuthDegrees);

private:
	static ObjectDefinition BuildFloor();
	static ObjectDefinition BuildRedSpottedMushroom(const glm::vec3& base);
	static ObjectDefinition BuildMushroomLamp(const glm::vec3& base);
	static ObjectDefinition BuildGreenMushroomFigurine(const glm::vec3& base);
	static ObjectDefinition BuildDiceTower(const glm::vec3& base);
	static ObjectDefinition BuildWoodenMushroomCluster(const glm::vec3& base);
};
