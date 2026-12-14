///////////////////////////////////////////////////////////////////////////////
// SceneManager.h
//
// Defines the SceneManager class, which is responsible for preparing and
// rendering the 3D scene. The class manages textures, materials, lighting,
// object transformations, and rendering operations.
//
// CS-330 Computational Graphics and Visualization
// Southern New Hampshire University
// Framework Version: 2026 C4
///////////////////////////////////////////////////////////////////////////////

#pragma once

#include "ShaderManager.h"
#include "ShapeMeshes.h"

#include <string>
#include <vector>

/***********************************************************
 *  SceneManager
 *
 *  This class contains the code for preparing and rendering
 *  3D scenes, including the shader settings.
 ***********************************************************/
class SceneManager
{
public:
	// constructor
	SceneManager(ShaderManager *pShaderManager);
	// destructor
	~SceneManager();

	struct TEXTURE_INFO
	{
		std::string tag;
		uint32_t ID;
	};

	struct OBJECT_MATERIAL
	{
		glm::vec3 diffuseColor;
		glm::vec3 specularColor;
		float shininess;
		std::string tag;
	};

private:
	// pointer to shader manager object
	ShaderManager* m_pShaderManager;
	// pointer to basic shapes object
	ShapeMeshes* m_basicMeshes;
	// total number of loaded textures
	int m_loadedTextures;
	// loaded textures info
	TEXTURE_INFO m_textureIDs[16];
	// defined object materials
	std::vector<OBJECT_MATERIAL> m_objectMaterials;

	// load texture images and convert to OpenGL texture data
	bool CreateGLTexture(const char* filename, std::string tag);
	// bind loaded OpenGL textures to slots in memory
	void BindGLTextures();
	// free the loaded OpenGL textures
	void DestroyGLTextures();
	// find a loaded texture by tag
	int FindTextureID(std::string tag);
	int FindTextureSlot(std::string tag);
	// find a defined material by tag
	bool FindMaterial(std::string tag, OBJECT_MATERIAL& material);

	// set the transformation values 
	// into the transform buffer
	void SetTransformations(
		glm::vec3 scaleXYZ,
		float XrotationDegrees,
		float YrotationDegrees,
		float ZrotationDegrees,
		glm::vec3 positionXYZ);

	// set the color values into the shader
	void SetShaderColor(
		float redColorValue,
		float greenColorValue,
		float blueColorValue,
		float alphaValue);

	// set the texture data into the shader
	void SetShaderTexture(
		std::string textureTag);

	// set the UV scale for the texture mapping
	void SetTextureUVScale(
		float u, float v);

	void SetShaderMaterial(glm::vec3 diffuseColor, glm::vec3 specularColor, float shininess);
	void SetupSceneLights();

	// set the object material into the shader
	void SetShaderMaterial(
		std::string materialTag);
	/*** Milestone 4 additions: multi-shape objects, each placed on  ***/
	/*** a point of the scene's pentagram layout (see RenderScene). ***/
	/*** Every method takes the (x, z) floor position its object    ***/
	/*** should stand on, so the same object can be repositioned    ***/
	/*** without touching its internal geometry.                    ***/

	// builds the red-and-white spotted mushroom night-light
	// (tapered-cylinder stem + half-sphere cap + 5 dot spheres)
	void RenderRedSpottedMushroom(glm::vec3 basePosition);

	// builds the white mushroom lamp on its wooden base
	// (wood cylinder base + plastic cylinder stem + plastic dome cap)
	void RenderMushroomLamp(glm::vec3 basePosition);

	// builds the small green mushroom figurine
	// (dark metal stem + green-patina dome cap)
	void RenderGreenMushroomFigurine(glm::vec3 basePosition);


	// builds the green dice tower prop
	// (box footing + cylinder base/trunk + torus lattice ring + cone cap)
	void RenderDiceTower(glm::vec3 basePosition);

	// builds the driftwood mushroom cluster
	// (prism log + pyramid pebble + 3 tapered-cylinder/cone mushrooms)
	void RenderWoodenMushroomCluster(glm::vec3 basePosition);

public:

	// The following methods are for the students to
	// customize for their own 3D scene
	void PrepareScene();
	void RenderScene();

	// loads textures from image files
	void LoadSceneTextures();
};