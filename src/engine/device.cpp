#include "ove/device.hpp"
#include "ove/common.hpp"
#include "ove/window.hpp"
#include "ove/instance.hpp"
#include "ove/swapchain.hpp"

#include <cstring>
#include <iostream>
#include <algorithm>

#include <vulkan/vulkan.hpp>

namespace ove
{

// Todo: take this as user input
std::vector<const char*> requiredExtensions = {vk::KHRSwapchainExtensionName};
std::vector<const char*> optionalExtensions = {};

/**
 * @brief Checks physical device for extension support.
 *
 * @param[in]	device						Vulkan physical device handle.
 * @param[in]	requiredExtensions			Vector of required extensions.
 * @param[in]	optionalExtensions			Vector of optional extensions.
 * @param[out]	supportedOptionalExtensions	Vector of supported optional extensions.
 *
 * @return Whether all required extensions are supported.
 */
static bool deviceSupportsExtensions(
	vk::PhysicalDevice device,
	const std::vector<const char*> &requiredExtensions,
	const std::vector<const char*> &optionalExtensions,
	std::vector<const char*> &supportedOptionalExtensions
) {
	{// Check for dynamic rendering
	vk::PhysicalDeviceDynamicRenderingFeatures dynamicRenderingFeatures {};
	vk::PhysicalDeviceFeatures2 deviceFeatures2 {
		{},
		&dynamicRenderingFeatures
	};
	device.getFeatures2(&deviceFeatures2);

	if (dynamicRenderingFeatures.dynamicRendering != vk::True) {
		return false;
	}
	}

	{// Check available extensions
	std::vector<vk::ExtensionProperties> availableExtensions = device.enumerateDeviceExtensionProperties();

	{// Check for required extensions
	for (auto &i : requiredExtensions) {
		bool found = false;
		for (auto &j : availableExtensions) {
			if (strcmp(i, j.extensionName) == 0) {
				found = true;
				break;
			}
		}

		if (!found) return false;
	}
	}

	{// Check for optional extensions
	for (auto &i : optionalExtensions) {
		bool found = false;
		for (auto &j : availableExtensions) {
			if (strcmp(i, j.extensionName) == 0) {
				found = true;
				break;
			}
		}

		if (found) {
			supportedOptionalExtensions.push_back(i);
		}
	}
	}
	}

	return true;
}

/**
 * @brief Chooses queue families for the required queues.
 *
 * @param[in]	device			Vulkan physical device handle.
 * @param[in]	surface			Vulkan surface handle.
 * @param[out]	pGraphicsFamily	Queue family for graphics queue.
 * @param[out]	pPresentFamily	Queue family for present queue.
 * @param[out]	pTransferFamily	Queue family for transfer queue.
 *
 * @return Whether required queue families are found.
 */
static bool chooseQueueFamilies(
	vk::PhysicalDevice device,
	vk::SurfaceKHR surface,
	uint32_t *pGraphicsFamily,
	uint32_t *pPresentFamily,
	uint32_t *pTransferFamily
) {
	std::vector<vk::QueueFamilyProperties> queueFamilies = device.getQueueFamilyProperties();

	// Find transfer only queue
	uint32_t transferQueueFamily = UINT32_MAX;
	for (uint32_t i = 0; i < queueFamilies.size(); i++) {
		bool isTransfer = static_cast<bool>(queueFamilies[i].queueFlags & vk::QueueFlagBits::eTransfer);
		bool isGraphics = static_cast<bool>(queueFamilies[i].queueFlags & vk::QueueFlagBits::eGraphics);
		bool isCompute  = static_cast<bool>(queueFamilies[i].queueFlags & vk::QueueFlagBits::eCompute);

		if (isTransfer && !isGraphics && !isCompute) {
			transferQueueFamily = i;
			break;
		}
	}

	// Find graphics and present queues
	uint32_t graphicsQueueFamily = UINT32_MAX;
	uint32_t presentQueueFamily = UINT32_MAX;
	for (uint32_t i = 0; i < queueFamilies.size(); i++) {
		bool isGraphics = static_cast<bool>(queueFamilies[i].queueFlags & vk::QueueFlagBits::eGraphics);
		bool presentSupported = device.getSurfaceSupportKHR(i, surface);

		if (isGraphics && graphicsQueueFamily == UINT32_MAX) {
			graphicsQueueFamily = i;

			if (presentSupported) {
				presentQueueFamily = i;
			}
		}

		if (presentSupported && presentQueueFamily == UINT32_MAX) {
			presentQueueFamily = i;
		}
	}

	// Graphics or present queue not found
	if (graphicsQueueFamily == UINT32_MAX || presentQueueFamily == UINT32_MAX) {
		return false;
	}

	// No transfer only queue found, use graphics queue
	if (transferQueueFamily == UINT32_MAX) transferQueueFamily = graphicsQueueFamily;

	*pGraphicsFamily = graphicsQueueFamily;
	*pPresentFamily = presentQueueFamily;
	*pTransferFamily = transferQueueFamily;
	return true;
}

/**
 * @brief Stores information about a device.
 *
 * Used to choose the most suitable device.
 */
struct DeviceComparison {
	vk::PhysicalDevice device;								///< Vulkan physical device handle
	std::vector<const char*> supportedOptionalExtensions;	///< Vector of all the supported optional-extensions
	SwapchainDetails swapchainDetails;						///< Supported swapchain details
	uint32_t graphicsFamily, presentFamily, transferFamily;	///< Queue families
};

/**
 * @brief Chooses a device from the valid devices list.
 *
 * @param[in]	validDevices	Vector of valid devices and information about them.
 *
 * @return Best device from the valid devices.
 */
DeviceComparison choosePhysicalDevice(const std::vector<DeviceComparison> &validDevices) {		// Todo: better decision
	if (validDevices.empty()) {
		throw std::runtime_error("No valid devices");
	}

	for (auto &i : validDevices) {
		vk::PhysicalDeviceProperties properties = i.device.getProperties();

		if (properties.deviceType == vk::PhysicalDeviceType::eDiscreteGpu) {
			return i;
		}
	}

	return validDevices[0];
}

/**
 * @brief Priorities of each queue.
 *
 * Required for vk::DeviceQueueCreateInfo.
 */
constexpr float queuePriorities[3] = {1.0f, 1.0f, 1.0f};

/**
 * @brief Populates a vector of vk::DeviceQueueCreateInfo.
 *
 * @param[in]	device				Vulkan vk::PhysicalDevice handle.
 * @param[in]	graphicsFamily		Chosen family of the graphics queue.
 * @param[in]	presentFamily		Chosen family of the present queue.
 * @param[in]	transferFamily		Chosen family of the transfer queue.
 * @param[out]	pGraphicsQueueIndex	Index of the graphics queue within its family.
 * @param[out]	pPresentQueueIndex	Index of the present queue within its family.
 * @param[out]	pTransferQueueIndex	Index of the transfer queue within its family.
 *
 * @return Vector of vk::DeviceQueueCreateInfo.
 */
static std::vector<vk::DeviceQueueCreateInfo> populateQueueCreateInfo(
	vk::PhysicalDevice device,
	uint32_t graphicsFamily,
	uint32_t presentFamily,
	uint32_t transferFamily,
	uint32_t *pGraphicsQueueIndex,
	uint32_t *pPresentQueueIndex,
	uint32_t *pTransferQueueIndex
) {
	std::vector<vk::QueueFamilyProperties> queueFamilies = device.getQueueFamilyProperties();

	// All same family
	if (graphicsFamily == presentFamily && presentFamily == transferFamily) {
		uint32_t queueCount = std::clamp(3u, 1u, queueFamilies[graphicsFamily].queueCount);

		if (queueCount == 1) {
			*pGraphicsQueueIndex = 0;
			*pPresentQueueIndex  = 0;
			*pTransferQueueIndex = 0;
		}
		else if (queueCount == 2) {
			*pGraphicsQueueIndex = 0;
			*pPresentQueueIndex  = 1;
			*pTransferQueueIndex = 0;
		}
		else {
			*pGraphicsQueueIndex = 0;
			*pPresentQueueIndex  = 1;
			*pTransferQueueIndex = 2;
		}

		std::vector<vk::DeviceQueueCreateInfo> createInfos{{{}, graphicsFamily, queueCount, queuePriorities}};
		return createInfos;
	}

	// Preferred condition
	else if (graphicsFamily == presentFamily && graphicsFamily != transferFamily) {
		uint32_t queueCount = std::clamp(2u, 1u, queueFamilies[graphicsFamily].queueCount);

		*pTransferQueueIndex = 0;
		if (queueCount == 1) {
			*pGraphicsQueueIndex = 0;
			*pPresentQueueIndex  = 0;
		}
		else {
			*pGraphicsQueueIndex = 0;
			*pPresentQueueIndex  = 1;
		}

		std::vector<vk::DeviceQueueCreateInfo> createInfos{{{}, graphicsFamily, queueCount, queuePriorities}};
		createInfos.emplace_back(static_cast<vk::DeviceQueueCreateFlags>(0), transferFamily, 1, queuePriorities);

		return createInfos;
	}

	else {
		throw std::runtime_error("Unsupported queue family configuration, TODO");
	}
}

/**
 * @brief Constructs an ove::Device.
 *
 * @param[in]	instance				Vulkan instance handle.
 * @param[in]	window					Reference to an ove::Window.
 * @param[in]	numSwapchainImages		Number of swapchain images, usually 2 (double buffering) or 3 (triple buffering).
 * @param[in]	preferredPresentMode	Preferred presentation mode, defaults to immediate if not found.
 * @param[in]	validationLayers		Whether validation layers are enabled for the device.
 */
Device::Device(
	const Window &window,
	uint32_t numSwapchainImages,
	vk::PresentModeKHR preferredPresentMode
) {
	if (Global::pDevice != nullptr) {
		throw std::runtime_error("Device already created");
	}

	DeviceComparison selectedDevice;
	{// Choose physical device
	std::vector<DeviceComparison> validDevices;
	std::vector<vk::PhysicalDevice> physicalDevices = Global::pInstance->getInstance().enumeratePhysicalDevices();
	
	// Iterate through all devices
	for (auto &device : physicalDevices) {
		// Extensions
		std::vector<const char*> supportedOptionalExtensions;
		if (!deviceSupportsExtensions(device, requiredExtensions, optionalExtensions, supportedOptionalExtensions)) {
			std::cout << "Skipping device, extensions not supported\n";
			continue;
		}

		// Swapchain details
		SwapchainDetails swapchainDetails;
		if (!_chooseSwapchainDetails(device, window, numSwapchainImages, preferredPresentMode, &swapchainDetails)) {
			std::cout << "Skipping device, swapchain not supported\n";
			continue;
		}

		// Queue family details
		uint32_t graphicsFamily, presentFamily, transferFamily;
		if (!chooseQueueFamilies(device, window.getSurface(), &graphicsFamily, &presentFamily, &transferFamily)) {
			std::cout << "Skipping device, required queues not found\n";
			continue;
		}

		validDevices.push_back({
			.device = device,
			.supportedOptionalExtensions = supportedOptionalExtensions,
			.swapchainDetails = swapchainDetails,
			.graphicsFamily = graphicsFamily,
			.presentFamily = presentFamily,
			.transferFamily = transferFamily
		});
	}

	// Choose and save details
	selectedDevice = choosePhysicalDevice(validDevices);
	physicalDevice = selectedDevice.device;
	graphicsQueueFamily = selectedDevice.graphicsFamily;
	presentQueueFamily  = selectedDevice.presentFamily;
	transferQueueFamily = selectedDevice.transferFamily;
	}

	uint32_t graphicsQueueIndex, presentQueueIndex, transferQueueIndex;
	{// Create logical device

	// Validation layers
	uint32_t enabledLayerCount;
	const char * const *enabledLayerNames;
	if (Global::pInstance->getValidationLayersEnabled()) {
		enabledLayerCount = validationLayerNames.size();
		enabledLayerNames = validationLayerNames.data();
	}
	else {
		enabledLayerCount = 0;
		enabledLayerNames = nullptr;
	}

	// Logical device creation
	std::vector<vk::DeviceQueueCreateInfo> queueCreateInfos = populateQueueCreateInfo(
		physicalDevice,
		graphicsQueueFamily, presentQueueFamily, transferQueueFamily,
		&graphicsQueueIndex, &presentQueueIndex, &transferQueueIndex
	);
	vk::PhysicalDeviceFeatures deviceFeatures{};
	vk::PhysicalDeviceDynamicRenderingFeatures dynamicRendering {vk::True};
	vk::DeviceCreateInfo createInfo {
		{},
		static_cast<uint32_t>(queueCreateInfos.size()), queueCreateInfos.data(),
		enabledLayerCount, enabledLayerNames,
		static_cast<uint32_t>(requiredExtensions.size()), requiredExtensions.data(),	// TODO
		&deviceFeatures,
		&dynamicRendering
	};

	if (physicalDevice.createDevice(&createInfo, vulkanAllocator, &logicalDevice) != vk::Result::eSuccess) {
		throw std::runtime_error("Logical device creation failed");
	}
	}

	{// Get device queues
	graphicsQueue = logicalDevice.getQueue(graphicsQueueFamily, graphicsQueueIndex);
	presentQueue  = logicalDevice.getQueue(presentQueueFamily,  presentQueueIndex);
	transferQueue = logicalDevice.getQueue(transferQueueFamily, transferQueueIndex);

	queueFamilyIndicesGPUResource[0] = graphicsQueueFamily;
	queueFamilyIndicesGPUResource[1] = transferQueueFamily;
	}

	Global::pDevice = this;
}

/**
 * @brief Destructs an ove::Device.
 */
Device::~Device() {
	Global::pDevice = nullptr;
	logicalDevice.destroy(vulkanAllocator);
}

/**
 * @brief Gets details needed for resource creation like buffers and images.
 *
 * @param[out]	pQueueFamilyIndexCount	Number of queue family indices in the array.
 * @param[out]	ppQueueFamilyIndices	Pointer to the array.
 *
 * @return Sharing mode for stuff like buffers and images.
 */
vk::SharingMode Device::getGPUResourceSharingMode(uint32_t *pQueueFamilyIndexCount, const uint32_t **ppQueueFamilyIndices) const {
	if (graphicsQueueFamily == transferQueueFamily) {
		*pQueueFamilyIndexCount = 0;
		*ppQueueFamilyIndices = nullptr;
		return vk::SharingMode::eExclusive;
	}
	else {
		*pQueueFamilyIndexCount = 2;
		*ppQueueFamilyIndices = queueFamilyIndicesGPUResource;
		return vk::SharingMode::eConcurrent;
	}
}

namespace Global
{
Device *pDevice = nullptr;
}

}