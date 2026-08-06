#include "ove/window.hpp"
#include "ove/instance.hpp"
#include "ove/internal/internal.hpp"

#include "OytovSimpleLogging.hpp"

#include <thread>
#include <stdexcept>

#include <vulkan/vulkan.hpp>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>


namespace ove
{

namespace global
{
GLFWContext *pGlfwContext = nullptr;
}

static void GLFWErrorCallback(int error_code, const char *description) {
	oslError << "GLFW error, code: " << error_code << ", description: " << description;
}


GLFWContext::GLFWContext(void) {
	if (global::pGlfwContext != nullptr) throw std::runtime_error("GLFW already initialized");

	// Main thread id
	mainThreadID = std::this_thread::get_id();

	glfwSetErrorCallback(GLFWErrorCallback);
	// glfwInitHint(GLFW_JOYSTICK_HAT_BUTTONS, GLFW_TRUE);

	if (glfwInit() == GLFW_FALSE) {
		throw std::runtime_error("GLFW Initialization failed");
	}

	global::pGlfwContext = this;

	oslInfo << "GLFW context initialized";
}


GLFWContext::~GLFWContext() {
	global::pGlfwContext = nullptr;
	glfwTerminate();
}


Window::Window(int width, int height, const char *title) {
	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

	window = glfwCreateWindow(width, height, title, nullptr, nullptr);
	if (window == nullptr) {
		throw std::runtime_error("GLFW window creation failed");
	}


	VkSurfaceKHR temp;
	if (glfwCreateWindowSurface(global::pInstance->getInstance(), window, (const VkAllocationCallbacks*)vulkanAllocator, &temp) != VK_SUCCESS) {
		glfwDestroyWindow(window);
		throw std::runtime_error("GLFW window surface creation failed");
	}

	surface = vk::SurfaceKHR(temp);

	oslInfo << "Window '" << title << "' created";
}


Window::~Window() {
	glfwDestroyWindow(window);
	global::pInstance->getInstance().destroySurfaceKHR(surface, vulkanAllocator);
}


vk::Extent2D Window::getFramebufferExtent(void) const {
	int width, height;
	glfwGetFramebufferSize(window, &width, &height);
	return vk::Extent2D(width, height);
}


bool Window::shouldClose(void) const {
	return glfwWindowShouldClose(window);
}


void Window::waitUntilRestored(bool pollEvents) const {
	vk::Extent2D extent = getFramebufferExtent();

	while (extent.width == 0 || extent.height == 0) {
		if (pollEvents) glfwWaitEvents();
		extent = getFramebufferExtent();
	}
}

void Window::pollEvents(void) const {
	glfwPollEvents();
}

}