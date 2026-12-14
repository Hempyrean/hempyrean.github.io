///////////////////////////////////////////////////////////////////////////////
// SceneTests.cpp
//
// Checks two things:
//   1) The data-driven scene matches the original CS 330 scene: same
//      objects, same draw order, 26 meshes, and calculated positions
//      that match the hand-typed values from the original code.
//   2) The SceneValidator accepts the real scene and rejects bad data.
//
// CS 499 Computer Science Capstone, Milestone Two
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TestFramework.h"
#include "HardcodedSceneSource.h"
#include "SceneValidator.h"

#include <limits>

namespace
{
	SceneDefinition LoadScene()
	{
		HardcodedSceneSource source;
		SceneDefinition scene;
		std::string error;
		source.Load(scene, error);
		return scene;
	}

	bool HasErrorContaining(const ValidationResult& result, const std::string& text)
	{
		for (const std::string& message : result.errors)
		{
			if (message.find(text) != std::string::npos)
			{
				return true;
			}
		}
		return false;
	}

	PartDefinition& FirstPart(SceneDefinition& scene, std::size_t objectIndex)
	{
		return scene.objects[objectIndex].parts[0];
	}
}

// ---------------- scene parity with the original ----------------

TEST(SceneLoadsWithoutError)
{
	HardcodedSceneSource source;
	SceneDefinition scene;
	std::string error = "not cleared";
	CHECK(source.Load(scene, error));
	CHECK(error.empty());
}

TEST(SceneHasSameObjectsAndDrawOrder)
{
	const SceneDefinition scene = LoadScene();
	CHECK_EQ(scene.objects.size(), 6u);
	if (scene.objects.size() == 6)
	{
		CHECK_EQ(scene.objects[0].name, std::string("tatami_floor"));
		CHECK_EQ(scene.objects[1].name, std::string("red_spotted_mushroom"));
		CHECK_EQ(scene.objects[2].name, std::string("mushroom_lamp"));
		CHECK_EQ(scene.objects[3].name, std::string("green_mushroom_figurine"));
		CHECK_EQ(scene.objects[4].name, std::string("dice_tower"));
		CHECK_EQ(scene.objects[5].name, std::string("driftwood_mushroom_cluster"));
	}
}

TEST(SceneDrawsTwentySixMeshes)
{
	// floor 1 + red mushroom 7 + lamp 3 + figurine 2 + tower 5 + cluster 8
	const SceneDefinition scene = LoadScene();
	CHECK_EQ(scene.PartCount(), 26u);
	CHECK_EQ(scene.textures.size(), 8u);
}

TEST(PentagramPointsMatchOriginalValues)
{
	// the four-decimal values typed into the original RenderScene()
	const glm::vec3 original[5] = {
		glm::vec3(0.0000f,  0.0f, -4.0000f),
		glm::vec3(3.8042f,  0.0f, -1.2361f),
		glm::vec3(2.3511f,  0.0f,  3.2361f),
		glm::vec3(-2.3511f, 0.0f,  3.2361f),
		glm::vec3(-3.8042f, 0.0f, -1.2361f)
	};
	for (int i = 0; i < 5; ++i)
	{
		const glm::vec3 point = HardcodedSceneSource::PentagramPoint(i);
		CHECK_NEAR(point.x, original[i].x, 1e-4f);
		CHECK_NEAR(point.y, original[i].y, 1e-6f);
		CHECK_NEAR(point.z, original[i].z, 1e-4f);
	}
}

TEST(RedMushroomDotsMatchOriginalValues)
{
	// original dot offsets from the base position
	const glm::vec3 original[5] = {
		glm::vec3(0.0f,     3.8000f,  0.0f),
		glm::vec3(1.4746f,  3.0325f,  0.0f),
		glm::vec3(0.0f,     3.0325f,  1.4746f),
		glm::vec3(-1.4746f, 3.0325f,  0.0f),
		glm::vec3(0.0f,     3.0325f, -1.4746f)
	};
	const SceneDefinition scene = LoadScene();
	const ObjectDefinition& mushroom = scene.objects[1];
	CHECK_EQ(mushroom.parts.size(), 7u);
	// The hand-typed values were rounded. The first run of this test
	// showed they sit up to 0.0003 units away from the exact 55 degree
	// ring (for example 1.4746 where the exact value is 1.4745). That is
	// far too small to see, so the tolerance allows for it.
	const float tolerance = 5e-4f;
	for (int i = 0; i < 5 && mushroom.parts.size() == 7; ++i)
	{
		const glm::vec3 position = mushroom.parts[2 + i].local.position;
		CHECK_NEAR(position.x, original[i].x, tolerance);
		CHECK_NEAR(position.y, original[i].y, tolerance);
		CHECK_NEAR(position.z, original[i].z, tolerance);
	}
}

TEST(EveryPartHasAMaterial)
{
	const SceneDefinition scene = LoadScene();
	for (const ObjectDefinition& object : scene.objects)
	{
		for (const PartDefinition& part : object.parts)
		{
			CHECK(!part.materialTag.empty());
		}
	}
}

// ---------------- validation rules ----------------

TEST(ValidatorAcceptsTheRealScene)
{
	const ValidationResult result = SceneValidator::Validate(LoadScene(), 15);
	for (const std::string& message : result.errors)
	{
		std::cerr << "    unexpected: " << message << '\n';
	}
	CHECK(result.IsValid());
}

TEST(ValidatorRejectsTooManyTextures)
{
	const ValidationResult result = SceneValidator::Validate(LoadScene(), 4);
	CHECK(!result.IsValid());
	CHECK(HasErrorContaining(result, "units are available"));
}

TEST(ValidatorRejectsZeroScale)
{
	SceneDefinition scene = LoadScene();
	FirstPart(scene, 2).local.scale.y = 0.0f;
	CHECK(HasErrorContaining(SceneValidator::Validate(scene, 15), "scale must be greater than zero"));
}

TEST(ValidatorRejectsNotANumber)
{
	SceneDefinition scene = LoadScene();
	FirstPart(scene, 3).local.position.x = std::numeric_limits<float>::quiet_NaN();
	CHECK(HasErrorContaining(SceneValidator::Validate(scene, 15), "not a finite number"));

	SceneDefinition scene2 = LoadScene();
	scene2.objects[4].basePosition.z = std::numeric_limits<float>::infinity();
	CHECK(HasErrorContaining(SceneValidator::Validate(scene2, 15), "base position"));
}

TEST(ValidatorRejectsUnknownTextureAndMaterial)
{
	SceneDefinition scene = LoadScene();
	FirstPart(scene, 0).look.textureTag = "no_such_texture";
	FirstPart(scene, 1).materialTag = "no_such_material";
	const ValidationResult result = SceneValidator::Validate(scene, 15);
	CHECK(HasErrorContaining(result, "unknown texture 'no_such_texture'"));
	CHECK(HasErrorContaining(result, "unknown material 'no_such_material'"));
}

TEST(ValidatorRejectsDuplicates)
{
	SceneDefinition scene = LoadScene();
	scene.objects[2].name = scene.objects[1].name;
	scene.textures.push_back(scene.textures[0]);
	scene.materials.push_back(scene.materials[0]);
	const ValidationResult result = SceneValidator::Validate(scene, 15);
	CHECK(HasErrorContaining(result, "object 'red_spotted_mushroom': duplicate name"));
	CHECK(HasErrorContaining(result, "texture 'tatami_mat': duplicate tag"));
	CHECK(HasErrorContaining(result, "material 'tatami': duplicate tag"));
}

TEST(ValidatorRejectsBadMaterialValues)
{
	SceneDefinition scene = LoadScene();
	scene.materials[0].shininess = 0.0f;
	scene.materials[1].diffuseColor.r = 1.5f;
	const ValidationResult result = SceneValidator::Validate(scene, 15);
	CHECK(HasErrorContaining(result, "shininess must be between 1 and 256"));
	CHECK(HasErrorContaining(result, "colors must be between 0 and 1"));
}

TEST(ValidatorRejectsUnsafeTexturePath)
{
	SceneDefinition scene = LoadScene();
	scene.textures[0].file = "../../Windows/system.png";
	CHECK(HasErrorContaining(SceneValidator::Validate(scene, 15), "unsafe or invalid file path"));
}

TEST(ValidatorRejectsBadColorAndUV)
{
	SceneDefinition scene = LoadScene();
	FirstPart(scene, 1).look.color.g = -0.2f;   // red mushroom stem uses a color
	FirstPart(scene, 0).look.uvScale.x = 0.0f;  // floor uses a texture
	const ValidationResult result = SceneValidator::Validate(scene, 15);
	CHECK(HasErrorContaining(result, "color must be between 0 and 1"));
	CHECK(HasErrorContaining(result, "UV scale must be greater than zero"));
}

TEST(ValidatorRejectsEmptySceneAndEmptyObject)
{
	SceneDefinition empty;
	CHECK(HasErrorContaining(SceneValidator::Validate(empty, 15), "has no objects"));

	SceneDefinition scene = LoadScene();
	scene.objects[3].parts.clear();
	CHECK(HasErrorContaining(SceneValidator::Validate(scene, 15), "has no parts"));
}

TEST(ValidatorReportsEveryProblemAtOnce)
{
	SceneDefinition scene = LoadScene();
	FirstPart(scene, 1).local.scale.x = -1.0f;
	FirstPart(scene, 2).materialTag = "nope";
	scene.materials[0].shininess = 999.0f;
	CHECK(SceneValidator::Validate(scene, 15).errors.size() >= 3u);
}
