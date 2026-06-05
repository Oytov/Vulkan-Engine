#include "ove/common.hpp"
#include "ove/window.hpp"
#include "ove/instance.hpp"

#include <thread>
#include <iostream>
#include <stdexcept>

#include <vulkan/vulkan.hpp>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>


namespace ove
{

namespace Global
{
GLFWContext *pGlfwContext = nullptr;
}

static void GLFWErrorCallback(int error_code, const char *description) {
	std::cerr << "GLFW error, code: " << error_code << ", description: " << description << std::endl;
}

/**
 * @brief Initializes GLFW.
 */
GLFWContext::GLFWContext(void) {
	if (Global::pGlfwContext != nullptr) throw std::runtime_error("GLFW already initialized");

	// Main thread id
	mainThreadID = std::this_thread::get_id();

	glfwSetErrorCallback(GLFWErrorCallback);
	// glfwInitHint(GLFW_JOYSTICK_HAT_BUTTONS, GLFW_TRUE);

	if (glfwInit() == GLFW_FALSE) {
		throw std::runtime_error("GLFW Initialization failed");
	}

	Global::pGlfwContext = this;
}

/**
 * @brief Deinitializes GLFW.
 */
GLFWContext::~GLFWContext() {
	Global::pGlfwContext = nullptr;
	glfwTerminate();
}


/**
 * @brief Constructs an ove::Window.
 *
 * @param[in]	width		Window width
 * @param[in]	height		Window height
 * @param[in]	title		Window title
 *
 * @note Only to be called from the main thread.
 */
Window::Window(int width, int height, const char *title) {
	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

	window = glfwCreateWindow(width, height, title, nullptr, nullptr);
	if (window == nullptr) {
		throw std::runtime_error("GLFW window creation failed");
	}


	VkSurfaceKHR temp;
	if (glfwCreateWindowSurface(Global::pInstance->getInstance(), window, (const VkAllocationCallbacks*)vulkanAllocator, &temp) != VK_SUCCESS) {
		glfwDestroyWindow(window);
		throw std::runtime_error("GLFW window surface creation failed");
	}

	surface = vk::SurfaceKHR(temp);
}

/**
 * @brief Destructs an ove::Window.
 */
Window::~Window() {
	glfwDestroyWindow(window);
	Global::pInstance->getInstance().destroySurfaceKHR(surface, vulkanAllocator);
}

/**
 * @brief Returns the associated GLFWwindow handle.
 *
 * @return GLFWwindow* handle.
 */
GLFWwindow *Window::getWindow(void) const {
	return window;
}

/**
 * @brief Returns the associated vulkan surface handle.
 *
 * @return vk::SurfaceKHR handle.
 */
vk::SurfaceKHR Window::getSurface(void) const {
	return surface;
}

/**
 * @brief Returns the size of the window.
 *
 * @return vk::Extent2D dimensions.
 */
vk::Extent2D Window::getFramebufferExtent(void) const {
	int width, height;
	glfwGetFramebufferSize(window, &width, &height);
	return vk::Extent2D(width, height);
}

/**
 * @brief Returns whether the window should close.
 *
 * @return boolean.
 */
bool Window::shouldClose(void) const {
	return glfwWindowShouldClose(window);
}

/**
 * @brief Waits until the window is restored.
 */
void Window::waitUntilRestored(bool pollEvents) const {
	vk::Extent2D extent = getFramebufferExtent();

	while (extent.width == 0 || extent.height == 0) {
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
		if (pollEvents) glfwPollEvents();
		extent = getFramebufferExtent();
	} 
}

void Window::pollEvents(void) const {
	glfwPollEvents();
}

}