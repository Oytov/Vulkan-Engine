#ifndef ove_device_hpp
#define ove_device_hpp

#include <set>

#include "ove/window.hpp"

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

	std::set<vk::Fence> fences;

	uint32_t queueFamilyIndicesGPUResource[2];

	public:
	uint32_t graphicsQueueFamily, presentQueueFamily, transferQueueFamily;
	vk::Queue graphicsQueue, presentQueue, transferQueue;

	/**
	 * @brief Constructs an ove::Device.
	 *
	 * @param[in]	window					Reference to an ove::Window.
	 * @param[in]	numSwapchainImages		Number of swapchain images, usually 2 (double buffering) or 3 (triple buffering).
	 * @param[in]	preferredPresentMode	Preferred presentation mode, defaults to immediate if not found.
	 */
	Device(
		const Window &window,
		uint32_t numSwapchainImages,
		vk::PresentModeKHR preferredPresentMode
	);

	/**
	 * @brief Destructs an ove::Device.
	 */
	~Device();

	// Delete copy operators for RAII
	Device(const Device&) = delete;
	Device& operator=(const Device&) = delete;

	// Write some better category here idk

	/**
	 * @brief Creates a fence.
	 *
	 * @param[in]	flags	Creation flags
	 *
	 * @return vk::Fence handle.
	 */
	vk::Fence createFence(vk::FenceCreateFlags flags = {});

	/**
	 * @brief Destroys a fence.
	 *
	 * @param[in]	fence	The fence to destroy
	 */
	void destroyFence(vk::Fence fence);

	// Getters

	/**
	 * @brief Returns a vulkan (logical) device handle.
	 *
	 * @return vk::Device handle.
	 */
	vk::Device getLogicalDevice(void) const {return logicalDevice;}

	/**
	 * @brief Returns a vulkan physical device handle.
	 *
	 * @return vk::PhysicalDevice handle.
	 */
	vk::PhysicalDevice getPhysicalDevice(void) const {return physicalDevice;}

	/**
	 * @brief Waits until device is idle
	 */
	void waitUntilIdle(void) const {logicalDevice.waitIdle();}

	/**
	 * @brief Gets details needed for resource creation like buffers and images.
	 *
	 * @param[out]	pQueueFamilyIndexCount	Number of queue family indices in the array.
	 * @param[out]	ppQueueFamilyIndices	Pointer to the array.
	 *
	 * @return Sharing mode for stuff like buffers and images.
	 */
	vk::SharingMode getGPUResourceSharingMode(uint32_t *pQueueFamilyIndexCount, const uint32_t **ppQueueFamilyIndices) const;
};

namespace global
{
extern Device *pDevice;
}

}

#endif // ove_device_hpp