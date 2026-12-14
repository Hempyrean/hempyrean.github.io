///////////////////////////////////////////////////////////////////////////////
// MaterialAndLightingTests.cpp
//
// Checks that materials are stored, looked up, and sent to the shader,
// which is the fix for the flat, ambient-only lighting. Also checks that
// the lighting rig turns on the two scene lights and turns off the rest.
//
// CS 499 Computer Science Capstone, Milestone Two
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TestFramework.h"
#include "LightingRig.h"
#include "MaterialLibrary.h"
#include "RecordingUniformSink.h"

TEST(MaterialAddAndFind)
{
	MaterialLibrary library;
	CHECK(library.Add({ "wood", glm::vec3(0.85f), glm::vec3(0.2f), 16.0f }));
	const MaterialDefinition* wood = library.Find("wood");
	CHECK(wood != nullptr);
	if (wood != nullptr)
	{
		CHECK_NEAR(wood->shininess, 16.0f, 1e-6f);
	}
	CHECK(library.Find("missing") == nullptr);
}

TEST(MaterialDuplicateAndEmptyTagsRejected)
{
	MaterialLibrary library;
	CHECK(library.Add({ "metal", glm::vec3(0.8f), glm::vec3(0.9f), 96.0f }));
	CHECK(!library.Add({ "metal", glm::vec3(0.1f), glm::vec3(0.1f), 2.0f }));
	CHECK(!library.Add({ "", glm::vec3(0.1f), glm::vec3(0.1f), 2.0f }));
	CHECK_EQ(library.Size(), 1u);
}

TEST(ApplySendsMaterialToShader)
{
	MaterialLibrary library;
	library.Add({ "plastic", glm::vec3(1.0f), glm::vec3(0.6f), 64.0f });
	RecordingUniformSink sink;
	library.Apply("plastic", sink);

	CHECK(sink.vec3s.count("material.diffuseColor") == 1);
	CHECK(sink.vec3s.count("material.specularColor") == 1);
	CHECK(sink.floats.count("material.shininess") == 1);
	CHECK_NEAR(sink.vec3s["material.specularColor"].x, 0.6f, 1e-6f);
	CHECK_NEAR(sink.floats["material.shininess"], 64.0f, 1e-6f);
	// a zero diffuse color is what made the original scene look flat
	CHECK(sink.vec3s["material.diffuseColor"].x > 0.0f);
}

TEST(ApplyUnknownMaterialUsesDefault)
{
	MaterialLibrary library;
	RecordingUniformSink sink;
	library.Apply("does_not_exist", sink);
	const MaterialDefinition fallback = MaterialLibrary::Default();
	CHECK_NEAR(sink.vec3s["material.diffuseColor"].x, fallback.diffuseColor.x, 1e-6f);
	CHECK_NEAR(sink.floats["material.shininess"], fallback.shininess, 1e-6f);
}

TEST(LightingRigTurnsOnTwoLightsOnly)
{
	RecordingUniformSink sink;
	LightingRig::ApplyDefaultLights(sink);
	CHECK_EQ(sink.ints["bUseLighting"], 1);
	CHECK_EQ(sink.ints["directionalLight.bActive"], 1);
	CHECK_EQ(sink.ints["pointLights[0].bActive"], 1);
	for (int i = 1; i < LightingRig::kTotalPointLights; ++i)
	{
		CHECK_EQ(sink.ints["pointLights[" + std::to_string(i) + "].bActive"], 0);
	}
	CHECK_EQ(sink.ints["spotLight.bActive"], 0);
	// the light direction must be a unit vector
	CHECK_NEAR(glm::length(sink.vec3s["directionalLight.direction"]), 1.0f, 1e-5f);
}
