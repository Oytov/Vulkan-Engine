#ifndef ove_window_hpp
#define ove_window_hpp
#include <thread>
#include <mutex>
#include <condition_variable>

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

	mutable std::mutex mtx;
	mutable std::condition_variable cv;
	vk::Extent2D frameBufferExtent;

	static void resize_callback(GLFWwindow *window, int width, int height) {
		Window *self = reinterpret_cast<Window*>(glfwGetWindowUserPointer(window));

		std::lock_guard<std::mutex> lock(self->mtx);
		self->frameBufferExtent = vk::Extent2D(width, height);
		self->cv.notify_all();
	}

public:
	/**
	 * @brief Constructs an ove::Window
	 *
	 * @param[in]	size	Window size
	 * @param[in]	title	Window title
	 *
	 * @thread_safety Only main thread
	 */
	Window(vk::Extent2D size, const char *title);

	/**
	 * @brief Destructs an ove::Window
	 */
	~Window();

	// Delete copy operators for RAII
	Window(const Window&) = delete;
	Window& operator=(const Window&) = delete;

	/**
	 * @brief Returns the associated GLFWwindow handle
	 *
	 * @return GLFWwindow* handle
	 */
	GLFWwindow *getWindow(void) const { return window; }

	/**
	 * @brief Implicit cast to GLFWwindow handle
	 */
	operator GLFWwindow*() const { return getWindow(); }

	/**
	 * @brief Returns the associated vulkan surface handle
	 *
	 * @return vk::SurfaceKHR handle
	 */
	vk::SurfaceKHR getSurface(void) const { return surface; }

	/**
	 * @brief Returns the size of the window
	 *
	 * @return vk::Extent2D dimensions
	 *
	 * @thread_safety Any thread
	 */
	vk::Extent2D getFramebufferExtent(void) const { std::lock_guard<std::mutex> lock(mtx); return frameBufferExtent; }

	/**
	 * @brief Returns if the window is minimised
	 *
	 * @thread_safety Any thread
	 */
	bool isMinimised(void) const { auto extent = getFramebufferExtent(); return extent.width == 0 || extent.height == 0; }

	/**
	 * @brief Returns whether the window should close
	 *
	 * @thread_safety Any thread
	 */
	bool shouldClose(void) const { return glfwWindowShouldClose(window); }

	/**
	 * @brief Waits until the window is restored, does not do event handling
	 *
	 * @thread_safety Any thread. Waits for events when called on the main thread
	 */
	void waitUntilRestored(void) const;

	// void pollEvents(void) const;		// TODO: remove this
};

namespace global
{
extern GLFWContext *pGlfwContext;
}

}

#endif // ove_window_hpp