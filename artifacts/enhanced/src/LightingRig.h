///////////////////////////////////////////////////////////////////////////////
// LightingRig.h
//
// Sets up the scene's lights. This was SetupSceneLights() in the original
// SceneManager. The light values are unchanged: an overhead directional
// key light and a soft point fill light near the camera. Unused point
// lights and the spot light are switched off.
//
// Milestone Four: the light values are now data (LightDefinition), so a
// scene loaded from the database brings its own lights. DefaultLights()
// returns the original two lights, and a scene with no lights uses them.
//
// CS 499 Computer Science Capstone, Milestone Two and Four
// Enhancement author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#pragma once

#include "IUniformSink.h"
#include "SceneTypes.h"

#include <vector>

class LightingRig
{
public:
	// must match TOTAL_POINT_LIGHTS in fragmentShader.glsl
	static constexpr int kTotalPointLights = 5;
	// the shader has one directional light
	static constexpr int kTotalDirectionalLights = 1;

	// the two lights from the original CS 330 scene
	static std::vector<LightDefinition> DefaultLights();

	// Sends the lights to the shader and switches off every unused
	// light. Extra lights beyond the shader's limits are ignored, but
	// SceneValidator refuses such scenes before this is called.
	static void Apply(const std::vector<LightDefinition>& lights, IUniformSink& sink);

	static void ApplyDefaultLights(IUniformSink& sink) { Apply(DefaultLights(), sink); }
};
