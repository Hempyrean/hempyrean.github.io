///////////////////////////////////////////////////////////////////////////////
// LightingRig.cpp
//
// What this file does:
// Sends the scene's lights to the shader. Since Milestone Four the lights
// are part of the scene data (and the database), so this class only needs to
// know the shader's light slots, not the scene's light values.
//
// CS 499 Computer Science Capstone, Milestone Two and Four
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "LightingRig.h"

#include <string>

// The two lights from the original CS 330 project. HardcodedSceneSource uses
// them, and the database seed script stores the same values.
std::vector<LightDefinition> LightingRig::DefaultLights()
{
	// primary light: overhead key light, angled down and slightly
	// toward the camera so the faces the viewer sees are lit
	LightDefinition key;
	key.kind = LightKind::Directional;
	key.direction = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.5f));
	key.ambient = glm::vec3(0.25f);
	key.diffuse = glm::vec3(0.8f);
	key.specular = glm::vec3(1.0f);

	// secondary light: soft fill from near the camera so nothing on
	// the viewer's side goes fully black
	LightDefinition fill;
	fill.kind = LightKind::Point;
	fill.position = glm::vec3(0.0f, 8.0f, 10.0f);
	fill.ambient = glm::vec3(0.15f);
	fill.diffuse = glm::vec3(0.5f);
	fill.specular = glm::vec3(0.3f);

	return { key, fill };
}

// Writes each light into the matching shader slot. The shader has room for
// kTotalDirectionalLights directional lights and kTotalPointLights point
// lights. Extra lights are ignored here, and SceneValidator reports them as an
// error before this point, so it should never happen in practice.
void LightingRig::Apply(const std::vector<LightDefinition>& lights, IUniformSink& sink)
{
	sink.SetInt("bUseLighting", 1);

	int directionalCount = 0;
	int pointCount = 0;
	for (const LightDefinition& light : lights)
	{
		if (light.kind == LightKind::Directional && directionalCount < kTotalDirectionalLights)
		{
			sink.SetVec3("directionalLight.direction", glm::normalize(light.direction));
			sink.SetVec3("directionalLight.ambient", light.ambient);
			sink.SetVec3("directionalLight.diffuse", light.diffuse);
			sink.SetVec3("directionalLight.specular", light.specular);
			sink.SetInt("directionalLight.bActive", 1);
			++directionalCount;
		}
		else if (light.kind == LightKind::Point && pointCount < kTotalPointLights)
		{
			const std::string prefix = "pointLights[" + std::to_string(pointCount) + "].";
			sink.SetVec3(prefix + "position", light.position);
			sink.SetVec3(prefix + "ambient", light.ambient);
			sink.SetVec3(prefix + "diffuse", light.diffuse);
			sink.SetVec3(prefix + "specular", light.specular);
			sink.SetInt(prefix + "bActive", 1);
			++pointCount;
		}
	}

	// switch off every light the scene does not use
	if (directionalCount == 0)
	{
		sink.SetInt("directionalLight.bActive", 0);
	}
	for (int i = pointCount; i < kTotalPointLights; ++i)
	{
		sink.SetInt("pointLights[" + std::to_string(i) + "].bActive", 0);
	}
	sink.SetInt("spotLight.bActive", 0);
}
