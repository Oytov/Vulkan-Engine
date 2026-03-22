#ifndef ove_device_hpp
#define ove_device_hpp

#include "engine/window.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{
//

class Device {
	private:
	vk::Device			logicalDevice;
	vk::PhysicalDevice	physicalDevice;

	public:
	uint32_t graphicsQueueFamily, presentQueueFamily, transferQueueFamily;
	vk::Queue graphicsQueue, presentQueue, transferQueue;

	Device(
		vk::Instance instance,
		const Window &window,
		uint32_t numSwapchainImages,
		vk::PresentModeKHR preferredPresentMode,
		bool validationLayers
	);
	~Device();

	// Delete some operators for RAII
	Device(const Device&) = delete;
	Device& operator=(const Device&) = delete;

	// Getters
	vk::Device			getLogicalDevice(void) const;
	vk::PhysicalDevice	getPhysicalDevice(void) const;
};

}

#endif // ove_device_hpp