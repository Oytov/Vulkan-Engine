#ifndef ove_camera_hpp
#define ove_camera_hpp

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

// Todo complete rewrite basically

namespace ove
{
//

/**
 * @brief Calculates equivalent vertical FOV.
 *
 * @param[in]	FoVx		Horizontal FOV in radians
 * @param[in]	aspectRatio	Render target aspect ratio
 *
 * @return Vertical FOV.
 */
inline float toFoVy(float FoVx, float aspectRatio);


namespace Camera
{

enum class DepthType {
	ForwardZ,
	ReverseZ,
	ReverseZWithInfiniteFarPlane
};

class FirstPerson {
private:
	static constexpr glm::vec3 worldUp = {0.0f, 0.0f, 1.0f};

	// phi = pitch, theta = yaw
	glm::vec3 calculateVector(float phi, float theta) const {
		return {glm::cos(phi) * glm::cos(theta), glm::cos(phi) * glm::sin(theta), glm::sin(phi)};
	}

public:
	float FoVy, aspect;
	glm::vec3 pos;
	float pitchMax, pitch, yaw;
	DepthType depthType;
	float zNear, zFar;

	FirstPerson(
		float FoVy,
		float aspect,
		glm::vec3 pos = glm::vec3{0.0f, 0.0f, 0.0f},
		float pitchMax = glm::radians(90.0f),	// Less than or equal to
		float pitch = 0.0f,
		float yaw = 0.0f,
		DepthType depthType = DepthType::ReverseZWithInfiniteFarPlane,
		float zNear = 0.1f,
		float zFar = 10.0f
	) : FoVy(FoVy), aspect(aspect), pos(pos), pitchMax(pitchMax), pitch(pitch), yaw(yaw), depthType(depthType), zNear(zNear), zFar(zFar) {}

	glm::vec3 lookVector(void)	const {return calculateVector(pitch, yaw);}

	glm::vec3 rightVector(void)	const {return calculateVector(0.0f, yaw - glm::radians(90.0f));}

	glm::vec3 upVector(void)	const {return calculateVector(pitch + glm::radians(90.0f), yaw);}

	glm::mat4 viewProjection(void) const;

	void turn(float deltaPitch, float deltaYaw) {
		pitch = std::clamp(pitch + deltaPitch, -pitchMax, +pitchMax);
		yaw = std::fmodf(yaw + deltaYaw, glm::radians(360.0f));
	}

	// Local space
	void move(float forward, float right, float up) {
		pos = pos + (forward * lookVector()) + (right * rightVector()) + (up * upVector());
	}

	// World space
	void moveWorldSpace(glm::vec3 delta) {
		pos = pos + delta;
	}

	// Freecamera type movement
	void moveFreecam(float forward, float right, float up) {
		glm::vec3 forwardv = calculateVector(0.0f, yaw);
		pos = pos + (forward * forwardv) + (right * rightVector()) + (up * worldUp);
	}
};

};


/*
class Camera {
private:
	static constexpr glm::vec3 lookBasis  = {0.0f,  0.0f, -1.0f};
	static constexpr glm::vec3 rightBasis = {1.0f,  0.0f,  0.0f};
	static constexpr glm::vec3 upBasis    = {0.0f,  1.0f,  0.0f};

	float FoVy, aspectRatio;
	glm::vec3 position;
	glm::quat orientation;
	
public:
	Camera(
		float FoVx,			// horizontal fov in radians
		float aspectRatio,
		glm::vec3 position = {0.0f, 0.0f, 0.0f},
		glm::vec3 look = {1.0f, 0.0f, 0.0f},
		glm::vec3 up = {0.0f, 0.0f, 1.0f}
	);

	const glm::mat4 getViewProjectionMatrix(void) const;

	void getViewProjectionMatrix(glm::mat4 *pMatrix) const {*pMatrix = getViewProjectionMatrix();}


	void setFov(float FoVx );	//horizontal fov in radians

	void setAspectRatio(float newAspectRatio);

	void setPosition(glm::vec3 newPosition);

	void setDirection(glm::vec3 look = lookBasis, glm::vec3 up = upBasis);


	void rotateAround(glm::vec3 axis, float radians);

	void rotateEulerAngles(glm::vec3 eulerAngle);

	void rotateEulerAngles(float pitch, float yaw, float roll) {rotateEulerAngles(glm::vec3(pitch, yaw, roll));};

	
	void moveRelativeToWorld(glm::vec3 delta);

	void move(float forward, float right, float up);

	void move(glm::vec3 delta) {
		move(delta.x, delta.y, delta.z);
	}
};

class FPSCamera {
private:
	static constexpr glm::vec3 worldUp{0.0f, 0.0f, 1.0f};

	float FoVy, aspectRatio, pitch, yaw;
	glm::vec3 position;

public:
	FPSCamera(
		float FoVx,
		float aspectRatio,
		glm::vec3 position = {0.0f, 0.0f, 0.0f},
		float pitch = 0.0f,
		float yaw = 0.0f
	);

	const glm::mat4 getViewProjectionMatrix(void) const;

	void getViewProjectionMatrix(glm::mat4 *pMatrix) const {*pMatrix = getViewProjectionMatrix();}


	void setFov(float FoVx );

	void setAspectRatio(float newAspectRatio);

	void setPosition(glm::vec3 newPosition);

	void setDirection(float newPitch, float newYaw);


	void rotate(float deltaPitch, float deltaYaw);
	

	void moveRelativeToWorld(glm::vec3 delta);

	void move(float forward, float right, float up);

	void move(glm::vec3 delta) {
		move(delta.x, delta.y, delta.z);
	}
};
*/

}

#endif // ove_camera_hpp