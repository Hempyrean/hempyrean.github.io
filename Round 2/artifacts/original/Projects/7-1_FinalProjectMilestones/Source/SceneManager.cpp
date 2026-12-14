///////////////////////////////////////////////////////////////////////////////
// SceneManager.cpp
//
// Implements scene setup, texture/material management, lighting configuration,
// and rendering for the CS-330 OpenGL scene framework.
//
// CS-330 Computational Graphics and Visualization
// Southern New Hampshire University
// CS330Content2026 Framework
// Release: 2026 C4
///////////////////////////////////////////////////////////////////////////////
#include "SceneManager.h"
#ifndef STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#endif
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/transform.hpp>
// declaration of global variables
namespace
{
	const char* g_ModelName = "model";
	const char* g_ColorValueName = "objectColor";
	const char* g_TextureValueName = "objectTexture";
	const char* g_UseTextureName = "bUseTexture";
	const char* g_UseLightingName = "bUseLighting";
}
/***********************************************************
 *  SceneManager()
 *
 *  The constructor for the class
 ***********************************************************/
SceneManager::SceneManager(ShaderManager* pShaderManager)
{
	m_pShaderManager = pShaderManager;
	m_basicMeshes = new ShapeMeshes();
	// initialize the texture collection
	for (int i = 0; i < 16; i++)
	{
		m_textureIDs[i].tag = "/0";
		m_textureIDs[i].ID = -1;
	}
	m_loadedTextures = 0;
}
/***********************************************************
 *  ~SceneManager()
 *
 *  The destructor for the class
 ***********************************************************/
SceneManager::~SceneManager()
{
	// clear the allocated memory
	m_pShaderManager = NULL;
	delete m_basicMeshes;
	m_basicMeshes = NULL;
	// destroy the created OpenGL textures
	DestroyGLTextures();
}
/***********************************************************
 *  CreateGLTexture()
 *
 *  This method is used for loading textures from image files,
 *  configuring the texture mapping parameters in OpenGL,
 *  generating the mipmaps, and loading the read texture into
 *  the next available texture slot in memory.
 ***********************************************************/
bool SceneManager::CreateGLTexture(const char* filename, std::string tag)
{
	int width = 0;
	int height = 0;
	int colorChannels = 0;
	GLuint textureID = 0;
	// indicate to always flip images vertically when loaded
	stbi_set_flip_vertically_on_load(true);
	// try to parse the image data from the specified image file
	unsigned char* image = stbi_load(
		filename,
		&width,
		&height,
		&colorChannels,
		0);
	// if the image was successfully read from the image file
	if (image)
	{
		std::cout << "Successfully loaded image:" << filename << ", width:" << width << ", height:" << height << ", channels:" << colorChannels << std::endl;
		glGenTextures(1, &textureID);
		glBindTexture(GL_TEXTURE_2D, textureID);
		// set the texture wrapping parameters
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		// set texture filtering parameters
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		// if the loaded image is in RGB format
		if (colorChannels == 3)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, image);
		// if the loaded image is in RGBA format - it supports transparency
		else if (colorChannels == 4)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image);
		else
		{
			std::cout << "Not implemented to handle image with " << colorChannels << " channels" << std::endl;
			return false;
		}
		// generate the texture mipmaps for mapping textures to lower resolutions
		glGenerateMipmap(GL_TEXTURE_2D);
		// free the image data from local memory
		stbi_image_free(image);
		glBindTexture(GL_TEXTURE_2D, 0); // Unbind the texture
		// register the loaded texture and associate it with the special tag string
		m_textureIDs[m_loadedTextures].ID = textureID;
		m_textureIDs[m_loadedTextures].tag = tag;
		m_loadedTextures++;
		return true;
	}
	std::cout << "Could not load image:" << filename << std::endl;
	// Error loading the image
	return false;
}
/***********************************************************
 *  BindGLTextures()
 *
 *  This method is used for binding the loaded textures to
 *  OpenGL texture memory slots.  There are up to 16 slots.
 ***********************************************************/
void SceneManager::BindGLTextures()
{
	for (int i = 0; i < m_loadedTextures; i++)
	{
		// bind textures on corresponding texture units
		glActiveTexture(GL_TEXTURE0 + i);
		glBindTexture(GL_TEXTURE_2D, m_textureIDs[i].ID);
	}
}
/***********************************************************
 *  DestroyGLTextures()
 *
 *  This method is used for freeing the memory in all the
 *  used texture memory slots.
 ***********************************************************/
void SceneManager::DestroyGLTextures()
{
	for (int i = 0; i < m_loadedTextures; i++)
	{
		glGenTextures(1, &m_textureIDs[i].ID);
	}
}
/***********************************************************
 *  FindTextureID()
 *
 *  This method is used for getting an ID for the previously
 *  loaded texture bitmap associated with the passed in tag.
 ***********************************************************/
int SceneManager::FindTextureID(std::string tag)
{
	int textureID = -1;
	int index = 0;
	bool bFound = false;
	while ((index < m_loadedTextures) && (bFound == false))
	{
		if (m_textureIDs[index].tag.compare(tag) == 0)
		{
			textureID = m_textureIDs[index].ID;
			bFound = true;
		}
		else
			index++;
	}
	return(textureID);
}
/***********************************************************
 *  FindTextureSlot()
 *
 *  This method is used for getting a slot index for the previously
 *  loaded texture bitmap associated with the passed in tag.
 ***********************************************************/
int SceneManager::FindTextureSlot(std::string tag)
{
	int textureSlot = -1;
	int index = 0;
	bool bFound = false;
	while ((index < m_loadedTextures) && (bFound == false))
	{
		if (m_textureIDs[index].tag.compare(tag) == 0)
		{
			textureSlot = index;
			bFound = true;
		}
		else
			index++;
	}
	return(textureSlot);
}
/***********************************************************
 *  SetTransformations()
 *
 *  This method is used for setting the transform buffer
 *  using the passed in transformation values.
 ***********************************************************/
void SceneManager::SetTransformations(
	glm::vec3 scaleXYZ,
	float XrotationDegrees,
	float YrotationDegrees,
	float ZrotationDegrees,
	glm::vec3 positionXYZ)
{
	// variables for this method
	glm::mat4 modelView;
	glm::mat4 scale;
	glm::mat4 rotationX;
	glm::mat4 rotationY;
	glm::mat4 rotationZ;
	glm::mat4 translation;
	// set the scale value in the transform buffer
	scale = glm::scale(scaleXYZ);
	// set the rotation values in the transform buffer
	rotationX = glm::rotate(glm::radians(XrotationDegrees), glm::vec3(1.0f, 0.0f, 0.0f));
	rotationY = glm::rotate(glm::radians(YrotationDegrees), glm::vec3(0.0f, 1.0f, 0.0f));
	rotationZ = glm::rotate(glm::radians(ZrotationDegrees), glm::vec3(0.0f, 0.0f, 1.0f));
	// set the translation value in the transform buffer
	translation = glm::translate(positionXYZ);
	modelView = translation * rotationZ * rotationY * rotationX * scale;
	if (NULL != m_pShaderManager)
	{
		m_pShaderManager->setMat4Value(g_ModelName, modelView);
	}
}
/***********************************************************
 *  SetShaderColor()
 *
 *  This method is used for setting the passed in color
 *  into the shader for the next draw command
 ***********************************************************/
void SceneManager::SetShaderColor(
	float redColorValue,
	float greenColorValue,
	float blueColorValue,
	float alphaValue)
{
	// variables for this method
	glm::vec4 currentColor;
	currentColor.r = redColorValue;
	currentColor.g = greenColorValue;
	currentColor.b = blueColorValue;
	currentColor.a = alphaValue;
	if (NULL != m_pShaderManager)
	{
		m_pShaderManager->setIntValue(g_UseTextureName, false);
		m_pShaderManager->setVec4Value(g_ColorValueName, currentColor);
	}
}
/***********************************************************
 *  SetShaderTexture()
 *
 *  This method is used for setting the texture data
 *  associated with the passed in ID into the shader.
 ***********************************************************/
void SceneManager::SetShaderTexture(
	std::string textureTag)
{
	if (NULL != m_pShaderManager)
	{
		m_pShaderManager->setIntValue(g_UseTextureName, true);
		int textureID = -1;
		textureID = FindTextureSlot(textureTag);
		m_pShaderManager->setSampler2DValue(g_TextureValueName, textureID);
	}
}
/***********************************************************
 *  SetTextureUVScale()
 *
 *  This method is used for setting the texture UV scale
 *  values into the shader.
 ***********************************************************/
void SceneManager::SetTextureUVScale(float u, float v)
{
	if (NULL != m_pShaderManager)
	{
		m_pShaderManager->setVec2Value("UVscale", glm::vec2(u, v));
	}
}
/***********************************************************
 *  SetShaderMaterial()
 * 
 * 
 *  This method loads the diffuse color, specular color, and
 *  shininess values for the object about to be drawn into the
 *  shader's Material struct.
 *  ***********************************************************/
void SceneManager::SetShaderMaterial(
	glm::vec3 diffuseColor,
	glm::vec3 specularColor,
	float shininess)
{
	if (NULL != m_pShaderManager)
	{
		m_pShaderManager->setVec3Value("material.diffuseColor", diffuseColor);
		m_pShaderManager->setVec3Value("material.specularColor", specularColor);
		m_pShaderManager->setFloatValue("material.shininess", shininess);
	}
}
/**************************************************************/
/*** STUDENTS CAN MODIFY the code in the methods BELOW for  ***/
/*** preparing and rendering their own 3D replicated scenes.***/
/*** Please refer to the code in the OpenGL sample project  ***/
/*** for assistance.                                        ***/
/**************************************************************/
 /***********************************************************
  *  LoadSceneTextures()
  *
  *  This method is used for preparing the 3D scene by loading
  *  the shapes, textures in memory to support the 3D scene
  *  rendering
  ***********************************************************/
void SceneManager::LoadSceneTextures()
{
	CreateGLTexture("textures/tatami_mat.jpg", "tatami_mat");
	/*** Textures used by the white mushroom lamp object (base + stem +   ***/
	/*** cap). Each shape gets its own image so the finished object reads ***/
	/*** as a single, cohesive item made of two different materials       ***/
	/*** (wood and plastic).                                              ***/
	CreateGLTexture("textures/wood_base.jpg", "wood_base");
	CreateGLTexture("textures/plastic_smooth.jpg", "plastic_smooth");
	CreateGLTexture("textures/plastic_bumpy.jpg", "plastic_bumpy");
	/*** Textures used by the small green mushroom figurine (stem + cap). ***/
	/*** The dark metal stem and the green patina cap use different      ***/
	/*** images so the two shapes read as different, aged materials.     ***/
	CreateGLTexture("textures/metal_dark.jpg", "metal_dark");
	CreateGLTexture("textures/green_patina.jpg", "green_patina");
	/*** Texture used by the green dice tower's trunk, lattice ring, and ***/
	/*** cap - a mottled bronze/verdigris patina so the cast-metal prop  ***/
	/*** reads as a single aged material across all three shapes.       ***/
	CreateGLTexture("textures/green_verdigris.jpg", "green_verdigris");
	/*** Texture used by the driftwood mushroom cluster's log base.     ***/
	/*** Warm, weathered wood grain distinct from the smoother          ***/
	/*** "wood_base" used on the lamp so the driftwood reads as a       ***/
	/*** rougher, sun-bleached material.                                ***/
	CreateGLTexture("textures/driftwood.jpg", "driftwood");
	// after the texture image data is loaded into memory, the
	// loaded textures need to be bound to texture slots - there
	// are a total of 16 available slots for scene textures
	BindGLTextures();
}

/***********************************************************
 *  SetupSceneLights()
 *  Primary light - warm amber directional light:
 *  The green mushroom figurine sits at the pentagram's north
 *  point, position (0, 0, -4).
 *  Secondary light - soft, cool point light:
 *  Placed on the opposite side of the scene to fill in the
 *  shadows cast by the primary light
  ***********************************************************/
void SceneManager::SetupSceneLights()
{
	if (NULL == m_pShaderManager)
	{
		return;
	}

	m_pShaderManager->setIntValue(g_UseLightingName, true);

	/****************************************************************/
	/*** Primary light: traditional overhead key light, angled     ***/
	/*** down and slightly toward the camera so the faces you see  ***/
	/*** are actually lit, not just the far side of each object.   ***/
	/****************************************************************/
	m_pShaderManager->setVec3Value("directionalLight.direction", glm::normalize(glm::vec3(-0.4f, -1.0f, -0.5f)));
	m_pShaderManager->setVec3Value("directionalLight.ambient", glm::vec3(0.25f, 0.25f, 0.25f));
	m_pShaderManager->setVec3Value("directionalLight.diffuse", glm::vec3(0.8f, 0.8f, 0.8f));
	m_pShaderManager->setVec3Value("directionalLight.specular", glm::vec3(1.0f, 1.0f, 1.0f));
	m_pShaderManager->setIntValue("directionalLight.bActive", true);

	/****************************************************************/
	/*** Secondary light: soft fill light from near the camera so  ***/
	/*** nothing on the viewer-facing side ever goes fully black.  ***/
	/****************************************************************/
	m_pShaderManager->setVec3Value("pointLights[0].position", glm::vec3(0.0f, 8.0f, 10.0f));
	m_pShaderManager->setVec3Value("pointLights[0].ambient", glm::vec3(0.15f, 0.15f, 0.15f));
	m_pShaderManager->setVec3Value("pointLights[0].diffuse", glm::vec3(0.5f, 0.5f, 0.5f));
	m_pShaderManager->setVec3Value("pointLights[0].specular", glm::vec3(0.3f, 0.3f, 0.3f));
	m_pShaderManager->setIntValue("pointLights[0].bActive", true);

	m_pShaderManager->setIntValue("pointLights[1].bActive", false);
	m_pShaderManager->setIntValue("pointLights[2].bActive", false);
	m_pShaderManager->setIntValue("pointLights[3].bActive", false);
	m_pShaderManager->setIntValue("pointLights[4].bActive", false);
	m_pShaderManager->setIntValue("spotLight.bActive", false);
}


/***********************************************************
 *  PrepareScene()
 *
 *  This method is used for preparing the 3D scene by loading
 *  the shapes, textures in memory to support the 3D scene
 *  rendering
 ***********************************************************/
void SceneManager::PrepareScene()
{
	// load the textures for the 3D scene
	LoadSceneTextures();
	// configure the light sources and enable lighting for the scene
	SetupSceneLights();
	// only one instance of a particular mesh needs to be
	// loaded in memory no matter how many times it is drawn
	// in the rendered 3D scene
	m_basicMeshes->LoadBoxMesh();
	m_basicMeshes->LoadPlaneMesh();
	m_basicMeshes->LoadCylinderMesh();
	m_basicMeshes->LoadConeMesh();
	m_basicMeshes->LoadPrismMesh();
	m_basicMeshes->LoadPyramid4Mesh();
	m_basicMeshes->LoadSphereMesh();
	m_basicMeshes->LoadTaperedCylinderMesh();
	m_basicMeshes->LoadTorusMesh();
}
/***********************************************************
 *  RenderScene()
 *
 *  This method is used for rendering the 3D scene by
 *  transforming and drawing the basic 3D shapes
 ***********************************************************/
void SceneManager::RenderScene()
{
	// Remove this line after testing 
	// SetShaderMaterial(glm::vec3(1.0f), glm::vec3(0.5f), 32.0f);
	// declare the variables for the transformations
	glm::vec3 scaleXYZ;
	float XrotationDegrees = 0.0f;
	float YrotationDegrees = 0.0f;
	float ZrotationDegrees = 0.0f;
	glm::vec3 positionXYZ;
	/*** Set needed transformations before drawing the basic mesh.  ***/
	/*** This same ordering of code should be used for transforming ***/
	/*** and drawing all the basic 3D shapes.						***/
	/******************************************************************/
	// set the XYZ scale for the mesh
	scaleXYZ = glm::vec3(20.0f, 1.0f, 10.0f);
	// set the XYZ rotation for the mesh
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;
	// set the XYZ position for the mesh
	positionXYZ = glm::vec3(0.0f, 0.0f, 0.0f);
	// set the transformations into memory to be used on the drawn meshes
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	// tile the tatami texture to look like separate mats combined
	SetTextureUVScale(4.0f, 2.0f);
	SetShaderTexture("tatami_mat");
	// draw the mesh with transformation values - this plane is used for the base
	m_basicMeshes->DrawPlaneMesh();

	/****************************************************************/
	/*** Pentagram layout - each mushroom object sits on one point ***/
	/*** Point angles are 90 - 72*i degrees (starting straight       ***/
	/*** "north" and stepping clockwise), radius 4.0 units, so       ***/
	/*** every point stays safely inside the 20x10 floor plane.      ***/
	/*** Two points (index 2 and 3) are left open for future scene   ***/
	/*** additions.                                                  ***/
	/****************************************************************/
	const glm::vec3 pentagramPoints[5] = {
		glm::vec3(0.0000f,  0.0f, -4.0000f),  // point 0 - north
		glm::vec3(3.8042f,  0.0f, -1.2361f),  // point 1 - northeast
		glm::vec3(2.3511f,  0.0f,  3.2361f),  // point 2 - southeast (open)
		glm::vec3(-2.3511f, 0.0f,  3.2361f),  // point 3 - southwest (open)
		glm::vec3(-3.8042f, 0.0f, -1.2361f)   // point 4 - northwest
	};

	RenderRedSpottedMushroom(pentagramPoints[3]);
	RenderMushroomLamp(pentagramPoints[4]);
	RenderGreenMushroomFigurine(pentagramPoints[0]);
	RenderDiceTower(pentagramPoints[1]);
	RenderWoodenMushroomCluster(pentagramPoints[2]);
}
	/****************************************************************/
	/*** Milestone 4 asset readded									***/
	/****************************************************************/
	/* MUSHROOM BODY / STEM (tapered cylinder) */
	// The stem's height is 2.0 units. Rotating it 180 degrees about X
	// flips the mesh so the wide end (radius 1 x scale) lands on top,
	// at y = 2.0, right where the cap sits, and the narrow end (half
	// that radius) lands at y = 0, resting on the floor.
void SceneManager::RenderRedSpottedMushroom(glm::vec3 basePosition)
{
	glm::vec3 scaleXYZ;
	float XrotationDegrees = 0.0f;
	float YrotationDegrees = 0.0f;
	float ZrotationDegrees = 0.0f;
	glm::vec3 positionXYZ;
	/****************************************************************/
	/* MUSHROOM BODY / STEM (tapered cylinder) */
	// The stem's height is 2.0 units. Rotating it 180 degrees about X
	// flips the mesh so the wide end (radius 1 x scale) lands on top,
	// at y = 2.0, right where the cap sits, and the narrow end (half
	// that radius) lands at y = 0, resting on the floor.
	scaleXYZ = glm::vec3(1.3f, 2.0f, 1.3f);
	XrotationDegrees = 180.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x, 2.0f, basePosition.z);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	// off-white body color
	SetShaderColor(0.97f, 0.95f, 0.92f, 1.0f);
	m_basicMeshes->DrawTaperedCylinderMesh();

	/******************************************************************/
	/* MUSHROOM CAP (half sphere / dome) */
	/******************************************************************/
	// The half-sphere's flat (equator) face sits right at the top of
	// the stem (y = 2.0) and domes upward from there, overhanging the
	// stem slightly like a real mushroom cap.
	scaleXYZ = glm::vec3(1.8f, 1.8f, 1.8f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x, 2.0f, basePosition.z);

	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);

	// bright red cap color
	SetShaderColor(0.91f, 0.24f, 0.20f, 1.0f);
	m_basicMeshes->DrawHalfSphereMesh();

	// Each dot is a small sphere whose center is placed exactly on the
	// cap's outer surface (distance = cap radius from the cap's center).
	// One dot sits at the very top, and four more form a ring further
	// down the sides, spaced evenly around the dome. Positions are
	// given relative to basePosition so the whole dot ring moves with
	// the rest of the mushroom.
	const float dotRadius = 0.32f;

	glm::vec3 dotPositions[5] = {
		basePosition + glm::vec3(0.0f,     3.8000f,  0.0f),     // top-center dot (theta = 0)
		basePosition + glm::vec3(1.4746f,  3.0325f,  0.0f),     // ring dot, phi = 0
		basePosition + glm::vec3(0.0f,     3.0325f,  1.4746f),  // ring dot, phi = 90
		basePosition + glm::vec3(-1.4746f, 3.0325f,  0.0f),     // ring dot, phi = 180
		basePosition + glm::vec3(0.0f,     3.0325f, -1.4746f)   // ring dot, phi = 270
	};

	for (int i = 0; i < 5; i++)
	{
		scaleXYZ = glm::vec3(dotRadius, dotRadius, dotRadius);
		XrotationDegrees = 0.0f;
		YrotationDegrees = 0.0f;
		ZrotationDegrees = 0.0f;
		positionXYZ = dotPositions[i];

		SetTransformations(
			scaleXYZ,
			XrotationDegrees,
			YrotationDegrees,
			ZrotationDegrees,
			positionXYZ);
		SetShaderColor(1.0f, 1.0f, 1.0f, 1.0f);
		m_basicMeshes->DrawSphereMesh();
	}
}
/***********************************************************
 *  RenderMushroomLamp()
 *
 *  Builds the white mushroom lamp that sits on a wooden
 *  base, next to the mushroom night-light already in the
 *  scene. The object is made of three basic shapes, each
 *  carrying its own texture so the finished lamp reads as
 *  one cohesive item made of two different materials
 *  (wood and plastic):
 *
 *    1) wooden base    - short, wide cylinder, wood texture
 *    2) lamp stem       - thin, tall cylinder, smooth plastic
 *    3) lamp cap/dome   - flattened sphere, bumpy/textured plastic
 *
 *  The wood base also demonstrates a complex texturing
 *  technique: its UV coordinates are tiled (repeated)
 *  vertically so the wood-grain rings read at a believable
 *  scale instead of stretching across the whole base.
 *
 *  basePosition gives the (x, z) floor location the lamp
 *  stands on; all three shapes share that same point (only
 *  their height differs), so the lamp can be repositioned
 *  as a single unit.
 ***********************************************************/
void SceneManager::RenderMushroomLamp(glm::vec3 basePosition)
{
	glm::vec3 scaleXYZ;
	float XrotationDegrees = 0.0f;
	float YrotationDegrees = 0.0f;
	float ZrotationDegrees = 0.0f;
	glm::vec3 positionXYZ;
	/****************************************************************/
	/*** Shape 1: wooden base (short, wide cylinder)                 ***/
	/****************************************************************/
	scaleXYZ = glm::vec3(1.3f, 0.4f, 1.3f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x, 0.0f, basePosition.z);
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	// tile the wood-grain texture so the rings on the base don't stretch
	SetTextureUVScale(2.0f, 4.0f);
	SetShaderTexture("wood_base");
	m_basicMeshes->DrawCylinderMesh();
	/****************************************************************/
	/*** Shape 2: lamp stem (thin, tall cylinder)                    ***/
	/****************************************************************/
	scaleXYZ = glm::vec3(0.25f, 2.0f, 0.25f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x, 0.4f, basePosition.z);
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	// reset UV scale to 1:1 - this shape does not need to be tiled
	SetTextureUVScale(1.0f, 1.0f);
	SetShaderTexture("plastic_smooth");
	m_basicMeshes->DrawCylinderMesh();
	/****************************************************************/
	/*** Shape 3: lamp cap / dome (flattened half-sphere)            ***/
	/****************************************************************/
	scaleXYZ = glm::vec3(1.6f, 0.9f, 1.6f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x, 2.4f, basePosition.z);
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	SetTextureUVScale(1.0f, 1.0f);
	SetShaderTexture("plastic_bumpy");
	m_basicMeshes->DrawHalfSphereMesh();
}
/***********************************************************
 *  RenderGreenMushroomFigurine()
 *
 *  Builds the small green mushroom figurine that sits in
 *  the middle of the scene, on the round embroidered mat.
 *  The object is made of two basic shapes, each with its
 *  own texture so the dark metal stem reads as a different,
 *  aged material from the green-patina cap:
 *
 *    1) stem - small, narrow cylinder, dark metal texture
 *    2) cap  - small, flattened sphere, green-patina texture
 *
 *  basePosition gives the (x, z) floor location the figurine
 *  stands on; both shapes share that same point (only their
 *  height differs), so the figurine can be repositioned as a
 *  single unit.
 ***********************************************************/
void SceneManager::RenderGreenMushroomFigurine(glm::vec3 basePosition)
{
	glm::vec3 scaleXYZ;
	float XrotationDegrees = 0.0f;
	float YrotationDegrees = 0.0f;
	float ZrotationDegrees = 0.0f;
	glm::vec3 positionXYZ;
	/****************************************************************/
	/*** Shape 1: figurine stem (small, narrow cylinder)             ***/
	/****************************************************************/
	scaleXYZ = glm::vec3(0.09f, 0.4f, 0.09f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x, 0.0f, basePosition.z);
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	SetTextureUVScale(1.0f, 1.0f);
	SetShaderTexture("metal_dark");
	m_basicMeshes->DrawCylinderMesh();
	/****************************************************************/
	/*** Shape 2: figurine cap (small, flattened half-sphere)        ***/
	/****************************************************************/
	scaleXYZ = glm::vec3(0.22f, 0.15f, 0.22f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x, 0.4f, basePosition.z);
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	SetTextureUVScale(1.0f, 1.0f);
	SetShaderTexture("green_patina");
	m_basicMeshes->DrawHalfSphereMesh();
}
/***********************************************************
 *  RenderDiceTower()
 *
 *  Builds the green dice tower prop that sits at the
 *  northeast point of the scene's pentagram layout. The
 *  object is a simple approximation of the spiky, mushroom-
 *  capped tower in the reference photo, built from five
 *  basic shapes stacked bottom to top:
 *
 *    1) footing   - box, half-buried dark stone color
 *    2) grass base - short, wide cylinder, solid green color
 *    3) trunk      - narrow cylinder, green-verdigris texture
 *    4) lattice ring - torus around the trunk, green-verdigris texture
 *    5) cap        - large cone, green-verdigris texture
 *
 *  NOTE: this framework's revolved shapes (cylinder, tapered
 *  cylinder) all place their base circle at the mesh's local
 *  y = 0 and grow upward from there when unrotated - confirmed
 *  from the existing lamp/mushroom code above. The cone and
 *  torus placements below assume they follow that same
 *  convention (base/ring at local y = 0). If the cap or ring
 *  comes in upside-down or sideways when you build this, that
 *  is the first thing to flip (add XrotationDegrees = 180.0f
 *  to the cone, or try 90.0f on the torus).
 *
 *  basePosition gives the (x, z) floor location the tower
 *  stands on; every shape shares that point (only height
 *  differs), so the whole prop can be repositioned as a
 *  single unit.
 ***********************************************************/
void SceneManager::RenderDiceTower(glm::vec3 basePosition)
{
	glm::vec3 scaleXYZ;
	float XrotationDegrees = 0.0f;
	float YrotationDegrees = 0.0f;
	float ZrotationDegrees = 0.0f;
	glm::vec3 positionXYZ;
	/****************************************************************/
	/*** Shape 1: stone footing (box, slightly embedded in the floor) ***/
	/****************************************************************/
	scaleXYZ = glm::vec3(1.1f, 0.25f, 1.1f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 20.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x, 0.0f, basePosition.z);
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	// dark, unlit stone color - no texture needed for this small footing
	SetShaderColor(0.22f, 0.20f, 0.19f, 1.0f);
	m_basicMeshes->DrawBoxMesh();
	/****************************************************************/
	/*** Shape 2: grassy base (short, wide cylinder)                 ***/
	/****************************************************************/
	scaleXYZ = glm::vec3(1.25f, 0.35f, 1.25f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x, 0.1f, basePosition.z);
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	SetShaderColor(0.24f, 0.42f, 0.18f, 1.0f);
	m_basicMeshes->DrawCylinderMesh();
	/****************************************************************/
	/*** Shape 3: trunk (narrow, tall cylinder)                      ***/
	/****************************************************************/
	scaleXYZ = glm::vec3(0.55f, 2.6f, 0.55f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x, 0.45f, basePosition.z);
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	// tile the patina texture vertically so it doesn't stretch up the tall trunk
	SetTextureUVScale(1.0f, 2.0f);
	SetShaderTexture("green_verdigris");
	m_basicMeshes->DrawCylinderMesh();
	/****************************************************************/
	/*** Shape 4: lattice ring (torus wrapped partway up the trunk)  ***/
	/****************************************************************/
	scaleXYZ = glm::vec3(0.85f, 0.85f, 0.85f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x, 2.05f, basePosition.z);
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	SetTextureUVScale(2.0f, 1.0f);
	SetShaderTexture("green_verdigris");
	m_basicMeshes->DrawTorusMesh();
	/****************************************************************/
	/*** Shape 5: mushroom cap (large cone, base resting on the trunk) ***/
	/****************************************************************/
	scaleXYZ = glm::vec3(2.0f, 2.2f, 2.0f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 0.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x, 3.05f, basePosition.z);
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	SetTextureUVScale(1.0f, 1.0f);
	SetShaderTexture("green_verdigris");
	m_basicMeshes->DrawConeMesh();
}
/***********************************************************
 *  RenderWoodenMushroomCluster()
 *
 *  Builds the driftwood mushroom cluster that sits at the
 *  southeast point of the scene's pentagram layout: a tilted
 *  log with three small mushrooms of different heights
 *  standing beside it, plus a small pebble for grounding.
 *
 *    1) log     - triangular prism, tilted, driftwood texture
 *    2) pebble  - small pyramid, dark solid stone color
 *    3-5) three mushrooms, each built from a tapered-cylinder
 *         stem (flipped narrow-end-down, same technique as
 *         RenderRedSpottedMushroom above) and a cone cap
 *         resting on top of it, in a pale bone/resin color.
 *
 *  basePosition gives the (x, z) floor location the whole
 *  cluster stands on; every offset below is relative to that
 *  point, so the cluster can be repositioned as a single unit.
 ***********************************************************/
void SceneManager::RenderWoodenMushroomCluster(glm::vec3 basePosition)
{
	glm::vec3 scaleXYZ;
	float XrotationDegrees = 0.0f;
	float YrotationDegrees = 0.0f;
	float ZrotationDegrees = 0.0f;
	glm::vec3 positionXYZ;
	/****************************************************************/
	/*** Shape 1: driftwood log (triangular prism, tilted near-flat) ***/
	/****************************************************************/
	scaleXYZ = glm::vec3(0.5f, 1.8f, 0.5f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 15.0f;
	ZrotationDegrees = 80.0f;
	positionXYZ = glm::vec3(basePosition.x, 0.28f, basePosition.z);
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	// tile the wood grain along the log's length
	SetTextureUVScale(1.0f, 2.5f);
	SetShaderTexture("driftwood");
	m_basicMeshes->DrawPrismMesh();
	/****************************************************************/
	/*** Shape 2: small pebble at the base of the log (pyramid)      ***/
	/****************************************************************/
	scaleXYZ = glm::vec3(0.3f, 0.22f, 0.3f);
	XrotationDegrees = 0.0f;
	YrotationDegrees = 15.0f;
	ZrotationDegrees = 0.0f;
	positionXYZ = glm::vec3(basePosition.x - 0.55f, 0.0f, basePosition.z + 0.35f);
	SetTransformations(
		scaleXYZ,
		XrotationDegrees,
		YrotationDegrees,
		ZrotationDegrees,
		positionXYZ);
	SetShaderColor(0.30f, 0.29f, 0.27f, 1.0f);
	m_basicMeshes->DrawPyramid4Mesh();
	/****************************************************************/
	/*** Shapes 3-5: three mushrooms of different heights, standing ***/
	/*** in a loose cluster beside the log.                          ***/
	/****************************************************************/
	struct MushroomSpec
	{
		float offsetX;
		float offsetZ;
		float stemHeight;
		float capScale;
	};
	const MushroomSpec mushrooms[3] = {
		{ -0.35f,  0.15f, 0.65f, 0.42f },  // tallest, left
		{  0.05f, -0.25f, 0.50f, 0.36f },  // medium, back
		{  0.35f,  0.05f, 0.32f, 0.26f }   // shortest, right
	};

	for (int i = 0; i < 3; i++)
	{
		float mushroomX = basePosition.x + mushrooms[i].offsetX;
		float mushroomZ = basePosition.z + mushrooms[i].offsetZ;
		float stemHeight = mushrooms[i].stemHeight;
		// the stem's top (where the cap sits) is where the floor
		// height (0.0) plus the stem's own height lands
		float stemTopY = 0.0f + stemHeight;

		/* stem - same flip technique as the red mushroom's stem: */
		/* rotating 180 about X puts the narrow end on the floor  */
		/* and the wide end up where the cap rests.               */
		scaleXYZ = glm::vec3(0.08f, stemHeight, 0.08f);
		XrotationDegrees = 180.0f;
		YrotationDegrees = 0.0f;
		ZrotationDegrees = 0.0f;
		positionXYZ = glm::vec3(mushroomX, stemTopY, mushroomZ);
		SetTransformations(
			scaleXYZ,
			XrotationDegrees,
			YrotationDegrees,
			ZrotationDegrees,
			positionXYZ);
		SetShaderColor(0.88f, 0.82f, 0.68f, 1.0f);
		m_basicMeshes->DrawTaperedCylinderMesh();

		/* cap - cone resting base-down on top of the stem */
		scaleXYZ = glm::vec3(mushrooms[i].capScale, mushrooms[i].capScale * 0.8f, mushrooms[i].capScale);
		XrotationDegrees = 0.0f;
		YrotationDegrees = 0.0f;
		ZrotationDegrees = 0.0f;
		positionXYZ = glm::vec3(mushroomX, stemTopY, mushroomZ);
		SetTransformations(
			scaleXYZ,
			XrotationDegrees,
			YrotationDegrees,
			ZrotationDegrees,
			positionXYZ);
		SetShaderColor(0.93f, 0.89f, 0.78f, 1.0f);
		m_basicMeshes->DrawConeMesh();
	}
}