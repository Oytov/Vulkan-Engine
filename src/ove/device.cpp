#include "ove/device.hpp"
#include "ove/window.hpp"
#include "ove/instance.hpp"
#include "ove/swapchain.hpp"

#include "OytovSimpleLogging.hpp"
#include "OutputStreamUtils.hpp"

#define OVE_DONT_DEFINE_LOGICAL_DEVICE_HELPER_MACRO
#include "ove/internal/internal.hpp"
#undef  OVE_DONT_DEFINE_LOGICAL_DEVICE_HELPER_MACRO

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
			if (presentSupported) presentQueueFamily = i;
			break;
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

static vk::Format chooseDepthStencilFormatFrom(
	vk::PhysicalDevice physicalDevice,
	const vk::ArrayProxy<vk::Format> &formats
) {
	for (const auto &format : formats) {
		vk::FormatProperties props = physicalDevice.getFormatProperties(format);
		if (props.optimalTilingFeatures & vk::FormatFeatureFlagBits::eDepthStencilAttachment)
			return format;
	}

	return vk::Format::eUndefined;
}


/**
 * @brief Stores information about a device.
 *
 * Used to choose the most suitable device.
 */
struct DeviceComparison {
	vk::PhysicalDevice device;									///< Vulkan physical device handle
	std::vector<const char*> supportedOptionalExtensions;		///< Vector of all the supported optional-extensions
	internal::SwapchainDetails swapchainDetails;				///< Supported swapchain details
	uint32_t graphicsFamily, presentFamily, transferFamily;		///< Queue families
};

/**
 * @brief Chooses a device from the valid devices list.
 *
 * @param[in]	validDevices	Vector of valid devices and information about them.
 *
 * @return Best device from the valid devices.
 */
static DeviceComparison choosePhysicalDevice(const std::vector<DeviceComparison> &validDevices) {		// Todo: better decision
	if (validDevices.empty()) {
		throw std::runtime_error("No valid devices");
	}

	for (auto &i : validDevices) {
		vk::PhysicalDeviceProperties properties = i.device.getProperties();

		if (properties.deviceType == vk::PhysicalDeviceType::eDiscreteGpu) {
			oslVerbose << "Chosen GPU: " << properties.deviceName.data();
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


Device::Device(const Window &window) {
	if (global::pDevice != nullptr) {
		throw std::runtime_error("Device already created");
	}

	DeviceComparison selectedDevice;
	{// Choose physical device
	std::vector<DeviceComparison> validDevices;
	std::vector<vk::PhysicalDevice> physicalDevices = global::pInstance->getInstance().enumeratePhysicalDevices();

	// Iterate through all devices
	for (auto &device : physicalDevices) {
		// Extensions
		std::vector<const char*> supportedOptionalExtensions;
		if (!deviceSupportsExtensions(device, requiredExtensions, optionalExtensions, supportedOptionalExtensions)) {
			std::cout << "Skipping device, extensions not supported\n";
			continue;
		}

		// Swapchain details
		internal::SwapchainDetails swapchainDetails;
		if (!internal::chooseSwapchainDetails(device, window, 0, {}, &swapchainDetails)) {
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
		0, nullptr,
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

	{// Depth and stencil formats
	constexpr std::array depthOnlyFormats = {
		vk::Format::eD32Sfloat,
		vk::Format::eX8D24UnormPack32,
		vk::Format::eD16Unorm
	};
	formats.depth = chooseDepthStencilFormatFrom(physicalDevice, depthOnlyFormats);

	constexpr std::array stencilOnlyFormats = {
		vk::Format::eS8Uint
	};
	formats.stencil = chooseDepthStencilFormatFrom(physicalDevice, stencilOnlyFormats);

	const std::array depthStencilFormats = {
		vk::Format::eD32SfloatS8Uint,
		vk::Format::eD24UnormS8Uint,
		vk::Format::eD16UnormS8Uint
	};
	formats.depthStencil = chooseDepthStencilFormatFrom(physicalDevice, depthStencilFormats);

	if (formats.depthStencil == vk::Format::eUndefined) {
		oslError << "No depth + stencil format";
	}
	oslVerbose << "Depth + stencil format chosen: " << vk::to_string(formats.depthStencil);

	if (formats.depth == vk::Format::eUndefined) {
		if (formats.depthStencil == vk::Format::eUndefined) {
			oslError << "No depth only format";
		}
		else {
			oslError << "No depth only format, choosing depth + stencil format";
			formats.depth = formats.depthStencil;
		}
	}
	oslVerbose << "Depth format chosen: " << vk::to_string(formats.depth);

	if (formats.stencil == vk::Format::eUndefined) {
		if (formats.depthStencil == vk::Format::eUndefined) {
			oslError << "No stencil only format";
		}
		else {
			oslError << "No stencil only format, choosing depth + stencil format";
			formats.stencil = formats.depthStencil;
		}
	}
	oslVerbose << "Stencil format chosen: " << vk::to_string(formats.stencil);

	}

	{// Print memory types and memory heaps
	auto memProps = physicalDevice.getMemoryProperties();

	oslVerbose << "Memory Heaps:";
	for (size_t i = 0; i < memProps.memoryHeapCount; i++) {
		oslVerbose << i << " -> size: "
			<< Size(memProps.memoryHeaps[i].size)
			<< "; flags: " << vk::to_string(memProps.memoryHeaps[i].flags);
	}

	oslVerbose << "Memory Types:";
	for (size_t i = 0; i < memProps.memoryTypeCount; i++) {
		oslVerbose << i << " -> heapIndex: "
			<< memProps.memoryTypes[i].heapIndex
			<< "; flags: " << vk::to_string(memProps.memoryTypes[i].propertyFlags);
	}
	}

	properties = physicalDevice.getProperties();

	oslInfo << "Logical device created";
	global::pDevice = this;
}


Device::~Device() {
	global::pDevice = nullptr;
	logicalDevice.destroy(vulkanAllocator);
}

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

namespace global
{
Device *pDevice = nullptr;
}

}