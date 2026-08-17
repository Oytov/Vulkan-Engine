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


Window::Window(vk::Extent2D size, const char *title) {
	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

	window = glfwCreateWindow(size.width, size.height, title, nullptr, nullptr);
	if (window == nullptr) {
		throw std::runtime_error("GLFW window creation failed");
	}
	glfwSetWindowUserPointer(window, static_cast<void*>(this));
	glfwSetFramebufferSizeCallback(window, resize_callback);

	glfwGetFramebufferSize(window, reinterpret_cast<int*>(&size.width), reinterpret_cast<int*>(&size.height));
	frameBufferExtent = size;

	vk::Result res = static_cast<vk::Result>(glfwCreateWindowSurface(
		global::pInstance->getInstance(),
		window,
		reinterpret_cast<const VkAllocationCallbacks*>(vulkanAllocator),
		reinterpret_cast<VkSurfaceKHR*>(&surface)
	));
	if (res != vk::Result::eSuccess) {
		glfwDestroyWindow(window);
		throw vk::SystemError(res, "glfwCreateWindowSurface()");
	}

	oslInfo << "Window '" << title << "' created";
}


Window::~Window() {
	glfwDestroyWindow(window);
	global::pInstance->getInstance().destroySurfaceKHR(surface, vulkanAllocator);
}


void Window::waitUntilRestored(void) const {
	if (global::pGlfwContext->onMainThread()) {
		while (isMinimised()) {
			glfwWaitEvents();
		}
	}
	else {
		std::unique_lock<std::mutex> lock(mtx);
		cv.wait(lock, [this] { return !isMinimised(); });
	}
}

// void Window::pollEvents(void) const {
// 	glfwPollEvents();
// }

}