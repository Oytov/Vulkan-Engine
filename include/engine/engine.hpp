#ifndef ove_engine_hpp
#define ove_engine_hpp

#include <vulkan/vulkan.hpp>

#include "engine/window.hpp"
#include "engine/device.hpp"
#include "engine/swapchain.hpp"

namespace ove
{

/**
 * @brief Vulkan instance wrapper.
 *
 * Wrapper that tracks an instance and a debug messenger
 */
class Instance {
	private:
	vk::Instance instance;
	vk::DebugUtilsMessengerEXT messenger = VK_NULL_HANDLE;

	public:
	/**
	 * @brief Constructs an ove::Instance.
	 *
	 * @param[in]	validationLayers	Whether validation layers are enabled.
	 */
	Instance(bool validationLayers);

	/**
	 * @brief Destructs an ove::Instance.
	 */
	~Instance();

	// Delete some operators for RAII
	Instance(const Instance&) = delete;
	Instance& operator=(const Instance&) = delete;

	/**
	 * @brief Constructs an ove::Instance.
	 *
	 * @return Returns a vk::Instance handle
	 */
	vk::Instance getInstance(void) const;
};


class Engine {
	private:
	GLFWContext glfwCtx;
	Instance inst;
	Window window;
	Device device;
	Swapchain swapchain;

	public:
	/**
	 * @brief Constructs the engine.
	 *
	 * @param[in]	width					Window width.
	 * @param[in]	height					Window height.
	 * @param[in]	title					Window title.
	 * @param[in]	validationLayers		Whether validation layers are enabled.
	 * @param[in]	numSwapchainImages		Number of swapchain images.
	 * @param[in]	numFramesInFlight		Number of frames in flight.
	 * @param[in]	preferredPresentMode	Presentation mode.
	 */
	Engine(
		int width,
		int height,
		const char *title,
		bool validationLayers,
		uint32_t numSwapchainImages,
		uint32_t numFramesInFlight,
		vk::PresentModeKHR preferredPresentMode
	);

	// Delete some operators for RAII
	Engine(const Engine&) = delete;
	Engine& operator=(const Engine&) = delete;

	// Getters
	/**
	 * @brief Gets a reference to the window.
	 *
	 * @return Returns a ove::Window reference
	 */
	Window &getWindow(void) {return window;}

	/**
	 * @brief Gets a const reference to the window.
	 *
	 * @return Returns a const ove::Window reference
	 */
	const Window &getWindow(void) const {return window;}

	/**
	 * @brief Gets a reference to the swapchain.
	 *
	 * @return Returns a ove::Swapchain reference
	 */
	Swapchain &getSwapchain(void) {return swapchain;}

	/**
	 * @brief Gets a const reference to the swapchain.
	 *
	 * @return Returns a const ove::Swapchain reference
	 */
	const Swapchain &getSwapchain(void) const {return swapchain;}
};

}



#endif // ove_engine_hpp