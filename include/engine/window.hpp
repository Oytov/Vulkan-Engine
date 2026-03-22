#ifndef ove_window_hpp
#define ove_window_hpp

#include <vulkan/vulkan.hpp>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace ove
{

class GLFWContext {
	public:
	GLFWContext(void);
	~GLFWContext();

	// Delete some operators for RAII
	GLFWContext(const GLFWContext&) = delete;
	GLFWContext& operator=(const GLFWContext&) = delete;
};

class Window {
	private:
	GLFWwindow *window;
	vk::SurfaceKHR surface;
	vk::Instance vulkanInstance;

	public:
	Window(vk::Instance instance, int width, int height, const char *title);
	~Window();

	// Delete some operators for RAII
	Window(const Window&) = delete;
	Window& operator=(const Window&) = delete;

	// Getters
	GLFWwindow *getWindow(void) const;
	vk::SurfaceKHR getSurface(void) const;
	vk::Extent2D getFramebufferExtent(void) const;

	bool shouldClose(void) const;

	void pollEvents(void) const;		// TODO: remove this
};

}

#endif // ove_window_hpp