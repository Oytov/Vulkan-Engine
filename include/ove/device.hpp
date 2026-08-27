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
	std::vector<vk::Queue> graphics, present, transfer;
};

/**
 * @brief Vulkan device wrapper.
 *
 * Wrapper that tracks a logical device, its queues, and its corresponding physical device.
 */
class Device {
public:
	const std::vector<const char*> &deviceExtensions = _deviceExtensions;
	const DeviceFeatures &deviceFeatures = _deviceFeatures;

	const vk::PhysicalDeviceProperties &properties = _properties;
	const DepthStencilFormats& depthStencilFormats = formats;
	const QueuesInfo& queues = _queues;

	// Todo: non present capable constructor

	/**
	 * @brief Creates a device with present support
	 *
	 * @param[in]	surface					Used to query present support
	 * @param[in]	requiredExtensions		Required device extensions
	 * @param[in]	optionalExtensions		Optional device extensions
	 * @param[in]	requiredFeatures		Required device features
	 * @param[in]	optionalFeatures		Optional device features
	 */
	Device(
		vk::SurfaceKHR surface,
		const vk::ArrayProxy<const char*> &requiredExtensions = {},
		const vk::ArrayProxy<const char*> &optionalExtensions = {},
		DeviceFeatures requiredFeatures = {},
		DeviceFeatures optionalFeatures = {}
	);

	/**
	 * @brief Destructs an ove::Device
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
	 * @brief Waits until device is idle
	 */
	void waitUntilIdle(void) const { logicalDevice.waitIdle(); }

private:
	vk::Device			logicalDevice;
	vk::PhysicalDevice	physicalDevice;

	std::vector<const char*> _deviceExtensions;
	DeviceFeatures _deviceFeatures;
	vk::PhysicalDeviceProperties _properties;
	DepthStencilFormats formats;
	QueuesInfo _queues;
};


namespace global
{
extern Device *pDevice;
}

}

#endif // ove_device_hpp