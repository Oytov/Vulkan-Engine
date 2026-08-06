#ifndef ove_window_hpp
#define ove_window_hpp

#include <thread>

#include <vulkan/vulkan.hpp>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace ove
{

/**
 * @brief GLFW context class.
 *
 * Initializes and deinitializes GLFW.
 */
class GLFWContext {
	private:
	std::thread::id mainThreadID;

	public:
	/**
	 * @brief Initializes GLFW.
	 */
	GLFWContext(void);

	/**
	 * @brief Deinitializes GLFW.
	 */
	~GLFWContext();

	// Delete some operators for RAII
	GLFWContext(const GLFWContext&) = delete;
	GLFWContext& operator=(const GLFWContext&) = delete;

	bool onMainThread(void) noexcept {return std::this_thread::get_id() == mainThreadID;}
};

/**
 * @brief GLFW window wrapper class.
 *
 * Handles a GLFW window and its vulkan surface.
 */
class Window {
	private:
	GLFWwindow *window;
	vk::SurfaceKHR surface;

	public:
	/**
	 * @brief Constructs an ove::Window.
	 *
	 * @param[in]	width		Window width
	 * @param[in]	height		Window height
	 * @param[in]	title		Window title
	 *
	 * @note Only to be called from the main thread.
	 */
	Window(int width, int height, const char *title);

	/**
	 * @brief Destructs an ove::Window.
	 */
	~Window();

	// Delete copy operators for RAII
	Window(const Window&) = delete;
	Window& operator=(const Window&) = delete;

	/**
	 * @brief Returns the associated GLFWwindow handle.
	 *
	 * @return GLFWwindow* handle.
	 */
	GLFWwindow *getWindow(void) const { return window; }

	/**
	 * @brief Returns the associated vulkan surface handle.
	 *
	 * @return vk::SurfaceKHR handle.
	 */
	vk::SurfaceKHR getSurface(void) const { return surface; }

	/**
	 * @brief Returns the size of the window.
	 *
	 * @return vk::Extent2D dimensions.
	 */
	vk::Extent2D getFramebufferExtent(void) const;

	/**
	 * @brief Returns whether the window should close.
	 *
	 * @return boolean.
	 */
	bool shouldClose(void) const;

	/**
	 * @brief Waits until the window is restored.
	 */
	void waitUntilRestored(bool pollEvents) const;

	void pollEvents(void) const;		// TODO: remove this
};

namespace global
{
extern GLFWContext *pGlfwContext;
}

}

#endif // ove_window_hpp