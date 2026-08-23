#ifndef ove_device_hpp
#define ove_device_hpp
#include "ove/DeviceFeatures.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{

struct DepthStencilFormats {
	vk::Format depth;
	vk::Format stencil;
	vk::Format depthStencil;
};

struct QueuesInfo {			// todo compute queues
	uint32_t graphicsFamily, presentFamily, transferFamily;
	vk::Queue graphics, present, transfer;		// todo support for multiple queues for each family
};

enum class QueueFamily {
	graphics,
	transfer,
	present
};

/**
 * @brief Vulkan device wrapper.
 *
 * Wrapper that tracks a logical device, its queues, and its corresponding physical device.
 */
class Device {
public:
	const DepthStencilFormats& depthStencilFormats = formats;
	const QueuesInfo& queues = _queues;

	Device(
		vk::SurfaceKHR surface,
		const vk::ArrayProxy<const char*> &requiredExtensions = {},
		const vk::ArrayProxy<const char*> &optionalExtensions = {},
		DeviceFeatureFlags requiredFeatures = {},
		DeviceFeatureFlags optionalFeatures = {}
	);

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

	/**
	 * @brief Waits until device is idle
	 */
	void waitUntilIdle(void) const { logicalDevice.waitIdle(); }

private:
	vk::Device			logicalDevice;
	vk::PhysicalDevice	physicalDevice;
	vk::PhysicalDeviceProperties properties;
	DepthStencilFormats formats;

	QueuesInfo _queues;
};

namespace global
{
extern Device *pDevice;
}

}

#endif // ove_device_hpp