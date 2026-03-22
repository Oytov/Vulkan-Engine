#include "engine/window.hpp"
#include "engine/common.hpp"

#include <iostream>
#include <stdexcept>

#include <vulkan/vulkan.hpp>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>


namespace ove
{
//

static void GLFWErrorCallback(int error_code, const char *description) {
	std::cerr << "GLFW error, code: " << error_code << ", description: " << description << std::endl;
}

// GLFW Initialization
GLFWContext::GLFWContext(void) {
	glfwSetErrorCallback(GLFWErrorCallback);
	// glfwInitHint(GLFW_JOYSTICK_HAT_BUTTONS, GLFW_TRUE);

	if (glfwInit() == GLFW_FALSE) {
		throw std::runtime_error("GLFW Initialization failed");
	}
}

// GLFW Termination
GLFWContext::~GLFWContext() {
	glfwTerminate();
}


// Only to be called from the main thread
Window::Window(vk::Instance instance, int width, int height, const char *title) : vulkanInstance(instance) {
	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

	window = glfwCreateWindow(width, height, title, nullptr, nullptr);
	if (window == nullptr) {
		throw std::runtime_error("GLFW window creation failed");
	}


	VkSurfaceKHR temp;
	if (glfwCreateWindowSurface(instance, window, (const VkAllocationCallbacks*)vulkanAllocator, &temp) != VK_SUCCESS) {
		glfwDestroyWindow(window);
		throw std::runtime_error("GLFW window surface creation failed");
	}

	surface = vk::SurfaceKHR(temp);
}

Window::~Window() {
	glfwDestroyWindow(window);
	vulkanInstance.destroySurfaceKHR(surface, vulkanAllocator);
}

GLFWwindow *Window::getWindow(void) const {
	return window;
}

vk::SurfaceKHR Window::getSurface(void) const {
	return surface;
}

vk::Extent2D Window::getFramebufferExtent(void) const {
	int width, height;
	glfwGetFramebufferSize(window, &width, &height);
	return vk::Extent2D(width, height);
}

bool Window::shouldClose(void) const {
	return glfwWindowShouldClose(window);
}

void Window::pollEvents(void) const {
	glfwPollEvents();
}

}