///////////////////////////////////////////////////////////////////////////////
// camera.h
//
// Defines the Camera class, a simple fly-through camera used for navigating
// the 3D scene. The camera converts keyboard and mouse input into position
// and orientation changes, and exposes a view matrix for rendering.
//
// CS-330 Computational Graphics and Visualization
// Southern New Hampshire University
///////////////////////////////////////////////////////////////////////////////


#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

// possible options for camera movement, kept as an abstraction so the
// camera class does not depend on any particular window/input library
enum Camera_Movement
{
	FORWARD,
	BACKWARD,
	LEFT,
	RIGHT,
	UP,
	DOWN
};

// default camera attribute values
namespace
{
	const float DEFAULT_YAW = -90.0f;
	const float DEFAULT_PITCH = 0.0f;
	const float DEFAULT_SPEED = 2.5f;
	const float DEFAULT_SENSITIVITY = 0.1f;
	const float DEFAULT_ZOOM = 45.0f;

	// keeps the scroll-adjustable movement speed within a usable range
	const float MIN_MOVEMENT_SPEED = 1.0f;
	const float MAX_MOVEMENT_SPEED = 75.0f;
}

/***********************************************************
 *  Camera
 *
 *  A simple fly-through camera. It tracks its own position
 *  and orientation (as Euler angles) and converts keyboard
 *  and mouse input into the corresponding movement, look
 *  direction, and view matrix used for rendering the scene.
 ***********************************************************/
class Camera
{
public:
	// camera attributes
	glm::vec3 Position;
	glm::vec3 Front;
	glm::vec3 Up;
	glm::vec3 Right;
	glm::vec3 WorldUp;

	// euler angles
	float Yaw;
	float Pitch;

	// camera options
	float MovementSpeed;
	float MouseSensitivity;
	float Zoom;

	/***********************************************************
	 *  Camera()
	 *
	 *  Constructs the camera at the given position/orientation
	 *  and initializes the remaining camera options to sensible
	 *  defaults.
	 ***********************************************************/
	Camera(
		glm::vec3 position = glm::vec3(0.0f, 0.0f, 0.0f),
		glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f),
		float yaw = DEFAULT_YAW,
		float pitch = DEFAULT_PITCH)
		: Front(glm::vec3(0.0f, 0.0f, -1.0f)),
		MovementSpeed(DEFAULT_SPEED),
		MouseSensitivity(DEFAULT_SENSITIVITY),
		Zoom(DEFAULT_ZOOM)
	{
		Position = position;
		WorldUp = up;
		Yaw = yaw;
		Pitch = pitch;

		UpdateCameraVectors();
	}

	/***********************************************************
	 *  GetViewMatrix()
	 *
	 *  Returns the view matrix calculated from the camera's
	 *  current position and Euler angles.
	 ***********************************************************/
	glm::mat4 GetViewMatrix()
	{
		return glm::lookAt(Position, Position + Front, Up);
	}

	/***********************************************************
	 *  ProcessKeyboard()
	 *
	 *  Translates the camera based on the requested movement
	 *  direction. Movement is scaled by the elapsed frame time
	 *  so that motion is consistent regardless of frame rate.
	 ***********************************************************/
	void ProcessKeyboard(Camera_Movement direction, float deltaTime)
	{
		float velocity = MovementSpeed * deltaTime;

		if (direction == FORWARD)
			Position += Front * velocity;
		if (direction == BACKWARD)
			Position -= Front * velocity;
		if (direction == LEFT)
			Position -= Right * velocity;
		if (direction == RIGHT)
			Position += Right * velocity;
		if (direction == UP)
			Position += WorldUp * velocity;
		if (direction == DOWN)
			Position -= WorldUp * velocity;
	}

	/***********************************************************
	 *  ProcessMouseMovement()
	 *
	 *  Updates the camera's look direction (yaw/pitch) based on
	 *  mouse cursor movement, letting the user look up/down and
	 *  left/right around the scene.
	 ***********************************************************/
	void ProcessMouseMovement(float xOffset, float yOffset, bool constrainPitch = true)
	{
		xOffset *= MouseSensitivity;
		yOffset *= MouseSensitivity;

		Yaw += xOffset;
		Pitch += yOffset;

		// keep the pitch within a safe range so the view never flips upside down
		if (constrainPitch)
		{
			if (Pitch > 89.0f)
				Pitch = 89.0f;
			if (Pitch < -89.0f)
				Pitch = -89.0f;
		}

		// recompute Front/Right/Up from the updated Euler angles
		UpdateCameraVectors();
	}

	/***********************************************************
	 *  ProcessMouseScroll()
	 *
	 *  Updates the camera's movement speed based on mouse scroll
	 *  wheel input, letting the user speed up or slow down camera
	 *  travel without changing the field of view.
	 ***********************************************************/
	void ProcessMouseScroll(float yOffset)
	{
		MovementSpeed += yOffset;

		// clamp the movement speed to a sensible, controllable range
		if (MovementSpeed < MIN_MOVEMENT_SPEED)
			MovementSpeed = MIN_MOVEMENT_SPEED;
		if (MovementSpeed > MAX_MOVEMENT_SPEED)
			MovementSpeed = MAX_MOVEMENT_SPEED;
	}

private:
	/***********************************************************
	 *  UpdateCameraVectors()
	 *
	 *  Recalculates the Front, Right, and Up vectors from the
	 *  camera's current Yaw and Pitch Euler angles.
	 ***********************************************************/
	void UpdateCameraVectors()
	{
		// calculate the new Front vector
		glm::vec3 front;
		front.x = cos(glm::radians(Yaw)) * cos(glm::radians(Pitch));
		front.y = sin(glm::radians(Pitch));
		front.z = sin(glm::radians(Yaw)) * cos(glm::radians(Pitch));
		Front = glm::normalize(front);

		// re-derive Right and Up so they stay orthogonal to the new Front
		Right = glm::normalize(glm::cross(Front, WorldUp));
		Up = glm::normalize(glm::cross(Right, Front));
	}
};

