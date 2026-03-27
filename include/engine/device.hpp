#ifndef ove_device_hpp
#define ove_device_hpp

#include "engine/window.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{

/**
 * @brief Vulkan device wrapper.
 *
 * Wrapper that tracks a logical device, its queues, and its corresponding physical device.
 */
class Device {
	private:
	vk::Device			logicalDevice;
	vk::PhysicalDevice	physicalDevice;

	public:
	uint32_t graphicsQueueFamily, presentQueueFamily, transferQueueFamily;
	vk::Queue graphicsQueue, presentQueue, transferQueue;

	/**
	 * @brief Constructs an ove::Device.
	 *
	 * @param[in]	instance				Vulkan instance handle.
	 * @param[in]	window					Reference to an ove::Window.
	 * @param[in]	numSwapchainImages		Number of swapchain images, usually 2 (double buffering) or 3 (triple buffering).
	 * @param[in]	preferredPresentMode	Preferred presentation mode, defaults to immediate if not found.
	 * @param[in]	validationLayers		Whether validation layers are enabled for the device.
	 */
	Device(
		vk::Instance instance,
		const Window &window,
		uint32_t numSwapchainImages,
		vk::PresentModeKHR preferredPresentMode,
		bool validationLayers
	);

	/**
	 * @brief Destructs an ove::Device.
	 */
	~Device();

	// Delete some operators for RAII
	Device(const Device&) = delete;
	Device& operator=(const Device&) = delete;

	// Getters

	/**
	 * @brief Returns a vulkan (logical) device handle.
	 *
	 * @return vk::Device handle.
	 */
	vk::Device getLogicalDevice(void) const;

	/**
	 * @brief Returns a vulkan physical device handle.
	 *
	 * @return vk::PhysicalDevice handle.
	 */
	vk::PhysicalDevice getPhysicalDevice(void) const;
};

}

#endif // ove_device_hpp