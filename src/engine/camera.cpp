#include "ove/camera.hpp"

#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

#include "OytovSimpleLogging.hpp"

namespace ove
{
//

static inline glm::mat4 perspectiveForwardZ(float FoVy, float aspect, float zNear, float zFar) {
	glm::mat4 out = glm::perspective(FoVy, aspect, zNear, zFar);
	out[1][1] *= -1.0f;
	return out;
}

static inline glm::mat4 perspectiveReverseZ(float FoVy, float aspect, float zNear, float zFar) {
	float f = 1.0f / std::tan(FoVy * 0.5f);
	glm::mat4 out(0.0f);

	out[0][0] = f / aspect;
	out[1][1] = -f;

#ifdef GLM_FORCE_LEFT_HANDED
	out[2][2] = -zNear / (zFar - zNear);
	out[2][3] = 1.0f;
#else
	out[2][2] = zNear / (zFar - zNear);
	out[2][3] = -1.0f;
#endif

	out[3][2] = (zFar * zNear) / (zFar - zNear);

	return out;
}

static inline glm::mat4 perspectiveReverseZWithInfiniteFarPlane(float FoVy, float aspect, float zNear) {
	float f = 1.0f / std::tan(FoVy * 0.5f);
	glm::mat4 out(0.0f);

	out[0][0] = f / aspect;
	out[1][1] = -f;

	out[2][2] = 0.0f;

#ifdef GLM_FORCE_LEFT_HANDED
	out[2][3] = 1.0f;
#else
	out[2][3] = -1.0f;
#endif

	out[3][2] = zNear;

	return out;
}


inline float toFoVy(float FoVx, float aspectRatio) {
	return 2.0f * std::atan(std::tan(FoVx / 2.0f) / aspectRatio);
}

namespace Camera
{
//

static inline glm::mat4 perspective(DepthType depthType, float FoVy, float aspect, float zNear, float zFar) {
	switch (depthType) {
	case DepthType::ForwardZ:
		return perspectiveForwardZ(FoVy, aspect, zNear, zFar);
	case DepthType::ReverseZ:
		return perspectiveReverseZ(FoVy, aspect, zNear, zFar);
	case DepthType::ReverseZWithInfiniteFarPlane:
		return perspectiveReverseZWithInfiniteFarPlane(FoVy, aspect, zNear);
	default:
		oslError << "Unknown depth type: " << static_cast<int>(depthType);
		throw std::runtime_error("Unknown depth type");
	}
}

glm::mat4 FirstPerson::viewProjection(void) const {
	glm::vec3 look = lookVector();
	glm::vec3 up = upVector();

	glm::mat4 view = glm::lookAt(pos, pos + look, up);
	glm::mat4 proj = perspective(depthType, FoVy, aspect, zNear, zFar);

	return proj * view;
}

}

}