#ifndef ove_device_hpp
#define ove_device_hpp
#include "ove/window.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{

struct DepthStencilFormats {
	vk::Format depth;
	vk::Format stencil;
	vk::Format depthStencil;
};

/**
 * @brief Vulkan device wrapper.
 *
 * Wrapper that tracks a logical device, its queues, and its corresponding physical device.
 */
class Device {
public:
	// todo: these shouldnt be public
	uint32_t graphicsQueueFamily, presentQueueFamily, transferQueueFamily;
	vk::Queue graphicsQueue, presentQueue, transferQueue;

	/**
	 * @brief Constructs an ove::Device
	 *
	 * @param[in]	window					Reference to an ove::Window
	 */
	Device(const Window &window);

	/**
	 * @brief Destructs an ove::Device.
	 */
	~Device();

	// Delete copy operators for RAII
	Device(const Device&) = delete;
	Device& operator=(const Device&) = delete;

	// Getters

	/**
	 * @brief Returns a const reference to vk::Device (logical device)
	 */
	const vk::Device &getLogicalDevice(void) const noexcept { return logicalDevice; }

	/**
	 * @brief Returns a const reference to vk::PhysicalDevice
	 */
	const vk::PhysicalDevice &getPhysicalDevice(void) const noexcept { return physicalDevice; }

	/**
	 * @brief Returns a const reference to the vk::PhysicalDeviceProperties
	 */
	const vk::PhysicalDeviceProperties &getPhysicalDeviceProps(void) const noexcept { return properties; }

	DepthStencilFormats getDepthStencilFormats(void) const noexcept { return formats; }

	/**
	 * @brief Waits until device is idle
	 */
	void waitUntilIdle(void) const { logicalDevice.waitIdle(); }

	/**
	 * @brief Gets details needed for resource creation like buffers and images.
	 *
	 * @param[out]	pQueueFamilyIndexCount	Number of queue family indices in the array.
	 * @param[out]	ppQueueFamilyIndices	Pointer to the array.
	 *
	 * @return Sharing mode for stuff like buffers and images.
	 */
	vk::SharingMode getGPUResourceSharingMode(uint32_t *pQueueFamilyIndexCount, const uint32_t **ppQueueFamilyIndices) const;

private:
	vk::Device			logicalDevice;
	vk::PhysicalDevice	physicalDevice;
	vk::PhysicalDeviceProperties properties;
	DepthStencilFormats formats;

	uint32_t queueFamilyIndicesGPUResource[2];
};

namespace global
{
extern Device *pDevice;
}

}

#endif // ove_device_hpp