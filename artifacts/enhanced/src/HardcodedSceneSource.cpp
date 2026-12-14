///////////////////////////////////////////////////////////////////////////////
// HardcodedSceneSource.cpp
//
// What this file does:
// Builds the original CS 330 mushroom desk scene in code and returns it as a
// SceneDefinition. In the original program these values were spread through
// five Render functions. Here they are plain data, which made it possible to
// move the same scene into a database in Milestone Four.
//
// This class is still useful after Milestone Four: the --builtin option uses
// it, scene_db_tool export-builtin saves it to a database, and the tests
// compare the database scene against it value for value.
//
// Each Build function returns one object made of parts. Part positions are
// relative to the object's base position, so an object can be moved by
// changing only its base position.
//
// CS 499 Computer Science Capstone, Milestone Two
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "HardcodedSceneSource.h"
#include "LightingRig.h"

#include <cmath>

namespace
{
	// helper that keeps each part definition on a few readable lines
	PartDefinition MakePart(
		const std::string& name,
		MeshType mesh,
		glm::vec3 scale,
		glm::vec3 rotationDegrees,
		glm::vec3 position,
		const Appearance& look,
		const std::string& materialTag)
	{
		PartDefinition part;
		part.name = name;
		part.mesh = mesh;
		part.local.scale = scale;
		part.local.rotationDegrees = rotationDegrees;
		part.local.position = position;
		part.look = look;
		part.materialTag = materialTag;
		return part;
	}

	const glm::vec3 kNoRotation(0.0f, 0.0f, 0.0f);
}

// Returns point index (0 to 4) of a five-pointed star with the given radius,
// centered on the origin. The points are 72 degrees apart, starting at the top.
// The objects are placed on these points instead of on hand-typed positions.
glm::vec3 HardcodedSceneSource::PentagramPoint(int index, float radius)
{
	const float angle = glm::radians(90.0f - 72.0f * static_cast<float>(index));
	// negative Z is "north" (away from the starting camera)
	return glm::vec3(radius * std::cos(angle), 0.0f, -radius * std::sin(angle));
}

// Returns a point on the surface of a dome (half sphere). polarDegrees is how
// far down from the top the point is, and azimuthDegrees is how far around.
// Used to place the white dots exactly on the red mushroom's cap.
glm::vec3 HardcodedSceneSource::PointOnDome(float radius, float polarDegrees, float azimuthDegrees)
{
	const float polar = glm::radians(polarDegrees);
	const float azimuth = glm::radians(azimuthDegrees);
	return glm::vec3(
		radius * std::sin(polar) * std::cos(azimuth),
		radius * std::cos(polar),
		radius * std::sin(polar) * std::sin(azimuth));
}

// Fills outScene with the full mushroom desk scene: 8 textures, 10 materials,
// 2 lights, the floor, and 5 objects (26 parts in all). Building in code
// cannot fail, so this always returns true.
bool HardcodedSceneSource::Load(SceneDefinition& outScene, std::string& outError)
{
	SceneDefinition scene;
	scene.name = "Mushroom Desk Scene";

	scene.textures = {
		{ "tatami_mat",      "tatami_mat.jpg" },
		{ "wood_base",       "wood_base.jpg" },
		{ "plastic_smooth",  "plastic_smooth.jpg" },
		{ "plastic_bumpy",   "plastic_bumpy.jpg" },
		{ "metal_dark",      "metal_dark.jpg" },
		{ "green_patina",    "green_patina.jpg" },
		{ "green_verdigris", "green_verdigris.jpg" },
		{ "driftwood",       "driftwood.jpg" }
	};

	// Materials finish the system the original code left empty.
	// Matte surfaces get low specular and shininess, glossy ones high.
	scene.materials = {
		{ "tatami",          glm::vec3(0.90f), glm::vec3(0.10f),   8.0f },
		{ "wood",            glm::vec3(0.85f), glm::vec3(0.20f),  16.0f },
		{ "driftwood",       glm::vec3(0.85f), glm::vec3(0.05f),   4.0f },
		{ "plastic",         glm::vec3(1.00f), glm::vec3(0.60f),  64.0f },
		{ "glazed_ceramic",  glm::vec3(1.00f), glm::vec3(0.50f),  48.0f },
		{ "metal",           glm::vec3(0.80f), glm::vec3(0.90f),  96.0f },
		{ "patina",          glm::vec3(0.90f), glm::vec3(0.35f),  32.0f },
		{ "stone",           glm::vec3(0.80f), glm::vec3(0.10f),   4.0f },
		{ "moss",            glm::vec3(0.90f), glm::vec3(0.05f),   2.0f },
		{ "resin",           glm::vec3(0.95f), glm::vec3(0.45f),  40.0f }
	};

	// the two lights from the original SetupSceneLights()
	scene.lights = LightingRig::DefaultLights();

	// Draw order matches the original RenderScene(): floor first, then
	// each object on its pentagram point.
	scene.objects.push_back(BuildFloor());
	scene.objects.push_back(BuildRedSpottedMushroom(PentagramPoint(3)));
	scene.objects.push_back(BuildMushroomLamp(PentagramPoint(4)));
	scene.objects.push_back(BuildGreenMushroomFigurine(PentagramPoint(0)));
	scene.objects.push_back(BuildDiceTower(PentagramPoint(1)));
	scene.objects.push_back(BuildWoodenMushroomCluster(PentagramPoint(2)));

	outScene = std::move(scene);
	outError.clear();
	return true;
}

// The Build functions below each return one object. The comments inside
// explain any rotation or placement that is not obvious from the numbers.
ObjectDefinition HardcodedSceneSource::BuildFloor()
{
	ObjectDefinition floor;
	floor.name = "tatami_floor";
	floor.basePosition = glm::vec3(0.0f);
	// tile the tatami texture so it looks like several mats side by side
	floor.parts.push_back(MakePart("mat", MeshType::Plane,
		{ 20.0f, 1.0f, 10.0f }, kNoRotation, { 0.0f, 0.0f, 0.0f },
		Appearance::Texture("tatami_mat", 4.0f, 2.0f), "tatami"));
	return floor;
}

ObjectDefinition HardcodedSceneSource::BuildRedSpottedMushroom(const glm::vec3& base)
{
	ObjectDefinition mushroom;
	mushroom.name = "red_spotted_mushroom";
	mushroom.basePosition = base;

	const float stemHeight = 2.0f;
	const float capRadius = 1.8f;

	// stem: rotated 180 degrees about X so the wide end is on top where
	// the cap sits and the narrow end rests on the floor
	mushroom.parts.push_back(MakePart("stem", MeshType::TaperedCylinder,
		{ 1.3f, stemHeight, 1.3f }, { 180.0f, 0.0f, 0.0f }, { 0.0f, stemHeight, 0.0f },
		Appearance::Color(0.97f, 0.95f, 0.92f), "glazed_ceramic"));

	// cap: half sphere whose flat face sits on top of the stem
	mushroom.parts.push_back(MakePart("cap", MeshType::HalfSphere,
		glm::vec3(capRadius), kNoRotation, { 0.0f, stemHeight, 0.0f },
		Appearance::Color(0.91f, 0.24f, 0.20f), "glazed_ceramic"));

	// five white dots placed exactly on the cap's surface: one on top,
	// four in a ring 55 degrees down from the top
	const glm::vec3 capCenter(0.0f, stemHeight, 0.0f);
	const float dotRadius = 0.32f;
	const glm::vec3 dotOffsets[5] = {
		PointOnDome(capRadius, 0.0f, 0.0f),
		PointOnDome(capRadius, 55.0f, 0.0f),
		PointOnDome(capRadius, 55.0f, 90.0f),
		PointOnDome(capRadius, 55.0f, 180.0f),
		PointOnDome(capRadius, 55.0f, 270.0f)
	};
	for (int i = 0; i < 5; ++i)
	{
		mushroom.parts.push_back(MakePart("dot_" + std::to_string(i), MeshType::Sphere,
			glm::vec3(dotRadius), kNoRotation, capCenter + dotOffsets[i],
			Appearance::Color(1.0f, 1.0f, 1.0f), "glazed_ceramic"));
	}
	return mushroom;
}

ObjectDefinition HardcodedSceneSource::BuildMushroomLamp(const glm::vec3& base)
{
	ObjectDefinition lamp;
	lamp.name = "mushroom_lamp";
	lamp.basePosition = base;

	// wooden base, with the grain tiled so the rings do not stretch
	lamp.parts.push_back(MakePart("wood_base", MeshType::Cylinder,
		{ 1.3f, 0.4f, 1.3f }, kNoRotation, { 0.0f, 0.0f, 0.0f },
		Appearance::Texture("wood_base", 2.0f, 4.0f), "wood"));

	lamp.parts.push_back(MakePart("stem", MeshType::Cylinder,
		{ 0.25f, 2.0f, 0.25f }, kNoRotation, { 0.0f, 0.4f, 0.0f },
		Appearance::Texture("plastic_smooth"), "plastic"));

	lamp.parts.push_back(MakePart("cap", MeshType::HalfSphere,
		{ 1.6f, 0.9f, 1.6f }, kNoRotation, { 0.0f, 2.4f, 0.0f },
		Appearance::Texture("plastic_bumpy"), "plastic"));
	return lamp;
}

ObjectDefinition HardcodedSceneSource::BuildGreenMushroomFigurine(const glm::vec3& base)
{
	ObjectDefinition figurine;
	figurine.name = "green_mushroom_figurine";
	figurine.basePosition = base;

	figurine.parts.push_back(MakePart("stem", MeshType::Cylinder,
		{ 0.09f, 0.4f, 0.09f }, kNoRotation, { 0.0f, 0.0f, 0.0f },
		Appearance::Texture("metal_dark"), "metal"));

	figurine.parts.push_back(MakePart("cap", MeshType::HalfSphere,
		{ 0.22f, 0.15f, 0.22f }, kNoRotation, { 0.0f, 0.4f, 0.0f },
		Appearance::Texture("green_patina"), "patina"));
	return figurine;
}

ObjectDefinition HardcodedSceneSource::BuildDiceTower(const glm::vec3& base)
{
	ObjectDefinition tower;
	tower.name = "dice_tower";
	tower.basePosition = base;

	// stone footing, turned 20 degrees so its corners do not line up
	// with the grassy base above it
	tower.parts.push_back(MakePart("footing", MeshType::Box,
		{ 1.1f, 0.25f, 1.1f }, { 0.0f, 20.0f, 0.0f }, { 0.0f, 0.0f, 0.0f },
		Appearance::Color(0.22f, 0.20f, 0.19f), "stone"));

	tower.parts.push_back(MakePart("grass_base", MeshType::Cylinder,
		{ 1.25f, 0.35f, 1.25f }, kNoRotation, { 0.0f, 0.1f, 0.0f },
		Appearance::Color(0.24f, 0.42f, 0.18f), "moss"));

	// tall trunk, texture tiled vertically so it does not stretch
	tower.parts.push_back(MakePart("trunk", MeshType::Cylinder,
		{ 0.55f, 2.6f, 0.55f }, kNoRotation, { 0.0f, 0.45f, 0.0f },
		Appearance::Texture("green_verdigris", 1.0f, 2.0f), "patina"));

	tower.parts.push_back(MakePart("lattice_ring", MeshType::Torus,
		glm::vec3(0.85f), kNoRotation, { 0.0f, 2.05f, 0.0f },
		Appearance::Texture("green_verdigris", 2.0f, 1.0f), "patina"));

	tower.parts.push_back(MakePart("cap", MeshType::Cone,
		{ 2.0f, 2.2f, 2.0f }, kNoRotation, { 0.0f, 3.05f, 0.0f },
		Appearance::Texture("green_verdigris"), "patina"));
	return tower;
}

ObjectDefinition HardcodedSceneSource::BuildWoodenMushroomCluster(const glm::vec3& base)
{
	ObjectDefinition cluster;
	cluster.name = "driftwood_mushroom_cluster";
	cluster.basePosition = base;

	// log: prism tipped almost flat, wood grain tiled along its length
	cluster.parts.push_back(MakePart("log", MeshType::Prism,
		{ 0.5f, 1.8f, 0.5f }, { 0.0f, 15.0f, 80.0f }, { 0.0f, 0.28f, 0.0f },
		Appearance::Texture("driftwood", 1.0f, 2.5f), "driftwood"));

	cluster.parts.push_back(MakePart("pebble", MeshType::Pyramid4,
		{ 0.3f, 0.22f, 0.3f }, { 0.0f, 15.0f, 0.0f }, { -0.55f, 0.0f, 0.35f },
		Appearance::Color(0.30f, 0.29f, 0.27f), "stone"));

	// three mushrooms of different heights beside the log
	struct MushroomSpec
	{
		float offsetX;
		float offsetZ;
		float stemHeight;
		float capScale;
	};
	const MushroomSpec mushrooms[3] = {
		{ -0.35f,  0.15f, 0.65f, 0.42f },   // tallest, left
		{  0.05f, -0.25f, 0.50f, 0.36f },   // medium, back
		{  0.35f,  0.05f, 0.32f, 0.26f }    // shortest, right
	};
	for (int i = 0; i < 3; ++i)
	{
		const MushroomSpec& spec = mushrooms[i];
		const glm::vec3 stemTop(spec.offsetX, spec.stemHeight, spec.offsetZ);
		const std::string index = std::to_string(i);

		// same 180 degree flip as the red mushroom's stem
		cluster.parts.push_back(MakePart("mushroom_" + index + "_stem", MeshType::TaperedCylinder,
			{ 0.08f, spec.stemHeight, 0.08f }, { 180.0f, 0.0f, 0.0f }, stemTop,
			Appearance::Color(0.88f, 0.82f, 0.68f), "resin"));

		cluster.parts.push_back(MakePart("mushroom_" + index + "_cap", MeshType::Cone,
			{ spec.capScale, spec.capScale * 0.8f, spec.capScale }, kNoRotation, stemTop,
			Appearance::Color(0.93f, 0.89f, 0.78f), "resin"));
	}
	return cluster;
}
