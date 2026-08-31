#define ove_device_cpp

#include "ove/Device.hpp"
#include "ove/Instance.hpp"
#include "ove/Internal/Internal.hpp"

#include "OytovSimpleLogging.hpp"
#include "OutputStreamUtils.hpp"

#include <map>
#include <cstring>
#include <algorithm>

#include <vulkan/vulkan.hpp>

namespace ove
{

namespace internal
{
	std::vector<const char*> requiredExtensions = {vk::KHRSwapchainExtensionName};
	std::vector<const char*> optionalExtensions = {};

	DeviceFeatures requiredFeatures{};
	DeviceFeatures optionalFeatures{};
}

struct DeviceOptionalSupportScore {
	uint32_t extensions;
	DeviceFeatures supportedOptionalFeatures;
};

static std::optional<DeviceOptionalSupportScore> isPhysicalDeviceSuitable(
	vk::PhysicalDevice physicalDevice,
	vk::SurfaceKHR surface,

	const vk::ArrayProxy<const char*> &requiredExtensions,
	const vk::ArrayProxy<const char*> &optionalExtensions,
	DeviceFeatures requiredFeatures,
	DeviceFeatures optionalFeatures
) {
	{// Present queue support
	auto queueFamilies = physicalDevice.getQueueFamilyProperties();
	bool foundPresentQueue = false;

	for (uint32_t idx = 0; idx < queueFamilies.size(); idx++) {
		if (physicalDevice.getSurfaceSupportKHR(idx, surface)) {
			foundPresentQueue = true;
		}
	}

	if (!foundPresentQueue) {
		oslInfo << "Device '" << physicalDevice.getProperties().deviceName << "' doesnt have a present queue";
		return std::nullopt;
	}
	}

	uint32_t optionalExtensionsSupported = 0;
	DeviceFeatures supportedOptionalFeatures;
	{// Device extensions and features
	vk::PhysicalDeviceDynamicRenderingFeatures dynamicRenderingFeatures {};
	vk::PhysicalDeviceFeatures2 deviceFeatures2 { {}, &dynamicRenderingFeatures };
	physicalDevice.getFeatures2(&deviceFeatures2);
	DeviceFeatures physicalDeviceFeatureFlags = deviceFeatures2.features;

	auto availableExtensions = physicalDevice.enumerateDeviceExtensionProperties();

	// Check for dynamic rendering
	if (!dynamicRenderingFeatures.dynamicRendering) {
		oslInfo << "Device '" << physicalDevice.getProperties().deviceName << "' doesnt support dynamic rendering";
		return std::nullopt;
	}

	// Check for required extensions
	for (auto &extensionName : requiredExtensions) {
		if (!extensionPresent(availableExtensions, extensionName)) {
			oslInfo << "Device '" << physicalDevice.getProperties().deviceName << "' doesnt support required extension '" << extensionName << "'";
			return std::nullopt;
		}
	}

	// Check for required device features
	if (requiredFeatures != (physicalDeviceFeatureFlags & requiredFeatures)) {
		oslInfo << "Device '" << physicalDevice.getProperties().deviceName << "' doesnt support all required features";
		return std::nullopt;
	}

	// Count optional extensions
	optionalExtensionsSupported = 0;
	for (auto &extensionName : optionalExtensions) {
		if (!extensionPresent(availableExtensions, extensionName))
			optionalExtensionsSupported++;
	}

	// Supported optional device features
	supportedOptionalFeatures = physicalDeviceFeatureFlags & optionalFeatures;
	}

	return DeviceOptionalSupportScore{optionalExtensionsSupported, supportedOptionalFeatures};
}


/**
 * @brief Used to choose the best physical device
 */
struct DeviceComparisonInfo {
	vk::PhysicalDevice physicalDevice;
	DeviceOptionalSupportScore supportScore;
};

/**
 * @brief Chooses a device from the valid devices list.
 *
 * @param[in]	validDevices	Vector of valid devices and information about them.
 *
 * @return Best device from the valid devices.
 */
static DeviceComparisonInfo choosePhysicalDevice(const std::vector<DeviceComparisonInfo> &validDevices) {		// Todo: better decision
	if (validDevices.empty()) {
		oslFatal << "No valid devices found";
		throw std::runtime_error("No valid devices");
	}

	return validDevices[0];
}


struct ChosenQueueFamilies {
	uint32_t graphics = UINT32_MAX;
	uint32_t present = UINT32_MAX;
	uint32_t transfer = UINT32_MAX;
};

static ChosenQueueFamilies chooseQueueFamilies(vk::PhysicalDevice physicalDevice, vk::SurfaceKHR surface) {
	std::vector<vk::QueueFamilyProperties> queueFamilies = physicalDevice.getQueueFamilyProperties();
	ChosenQueueFamilies out;

	// Find transfer only queue
	for (uint32_t i = 0; i < queueFamilies.size(); i++) {
		bool isTransfer = static_cast<bool>(queueFamilies[i].queueFlags & vk::QueueFlagBits::eTransfer);
		bool isGraphics = static_cast<bool>(queueFamilies[i].queueFlags & vk::QueueFlagBits::eGraphics);
		bool isCompute  = static_cast<bool>(queueFamilies[i].queueFlags & vk::QueueFlagBits::eCompute);
		if (isTransfer && !isGraphics && !isCompute) {
			out.transfer = i;
			break;
		}
	}

	// Find graphics and present queues
	for (uint32_t i = 0; i < queueFamilies.size(); i++) {
		bool isGraphics = static_cast<bool>(queueFamilies[i].queueFlags & vk::QueueFlagBits::eGraphics);
		bool presentSupported = physicalDevice.getSurfaceSupportKHR(i, surface);

		if (isGraphics && out.graphics == UINT32_MAX) {
			out.graphics = i;
			if (presentSupported) out.present = i;
			break;
		}

		if (presentSupported && out.present == UINT32_MAX) {
			out.present = i;
		}
	}

	// No transfer only queue found, use graphics queue
	if (out.transfer == UINT32_MAX) out.transfer = out.graphics;
	
	return out;
}

/**
 * @brief For vk::DeviceQueueCreateInfo
 */
constexpr float queuePriorities[] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};		// Todo: length

struct QueueCountRequests {
	uint32_t graphics = 1;
	uint32_t present = 1;
	uint32_t transfer = 1;
};

struct AllocatedQueueIndices {
	std::vector<uint32_t> graphics;
	std::vector<uint32_t> present;
	std::vector<uint32_t> transfer;
};

struct DeviceQueueSetup {
	ChosenQueueFamilies queueFamilies;
	std::vector<vk::DeviceQueueCreateInfo> createInfos;
	AllocatedQueueIndices indices;
};

[[nodiscard]] DeviceQueueSetup buildDeviceQueueCreateInfos(
	vk::PhysicalDevice physicalDevice, 
	vk::SurfaceKHR surface,
	const QueueCountRequests& queueCounts
) {
	ChosenQueueFamilies queueFamilies = chooseQueueFamilies(physicalDevice, surface);
	std::vector<vk::QueueFamilyProperties> familyProps = physicalDevice.getQueueFamilyProperties();
	DeviceQueueSetup out;
	out.queueFamilies = queueFamilies;

	// Maps queueFamilyIndex -> total number of queues requested for that family
	std::map<uint32_t, uint32_t> familyQueueCounts;

	// Helper lambda to assign logical queue indices within a given family.
	// If the requested queues exceed device limits, indices will wrap around and share queues.
	auto allocateIndices = [&](uint32_t family, uint32_t count, std::vector<uint32_t>& outIndices) {
		if (count == 0) return;

		uint32_t maxSupported = familyProps[family].queueCount;

		for (uint32_t i = 0; i < count; ++i) {
			uint32_t assignedIndex = familyQueueCounts[family] % maxSupported;
			outIndices.push_back(assignedIndex);
			familyQueueCounts[family]++;
		}
	};

	allocateIndices(queueFamilies.graphics, queueCounts.graphics, out.indices.graphics);
	allocateIndices(queueFamilies.present,  queueCounts.present,  out.indices.present);
	allocateIndices(queueFamilies.transfer, queueCounts.transfer, out.indices.transfer);

	// Generate the create infos for unique queue families, clamping to device maximums
	for (const auto& [familyIndex, requestedCount] : familyQueueCounts) {
		if (requestedCount == 0) continue;

		uint32_t maxSupported = familyProps[familyIndex].queueCount;
		uint32_t actualCount = std::min(requestedCount, maxSupported);

		out.createInfos.push_back({
			{},
			familyIndex,
			actualCount,
			queuePriorities
		});
	}

	return out;
}


Device::Device(
	vk::SurfaceKHR surface,
		const vk::ArrayProxy<const char*> &requiredExtensions,
		const vk::ArrayProxy<const char*> &optionalExtensions,
		DeviceFeatures requiredFeatures,
		DeviceFeatures optionalFeatures
) {
	if (global::pDevice != nullptr) {
		throw std::runtime_error("Device already created");
	}

	{// Choose a physical device and create a logical device
	// Device Extensions
	std::vector<const char*> allRequiredDeviceExtensions = internal::requiredExtensions;
	allRequiredDeviceExtensions.insert(allRequiredDeviceExtensions.end(), requiredExtensions.begin(), requiredExtensions.end());
	std::vector<const char*> supportedOptionalExtensions;

	// Device Features
	DeviceFeatures allRequiredDeviceFeatures = internal::requiredFeatures | requiredFeatures;
	DeviceFeatures supportedOptionalFeatures;

	{// Choose physical device and get supported optional extensions and features
	std::vector<const char*> allOptionalDeviceExtensions = internal::optionalExtensions;
	allOptionalDeviceExtensions.insert(allOptionalDeviceExtensions.end(), optionalExtensions.begin(), optionalExtensions.end());

	DeviceFeatures allOptionalDeviceFeatures = internal::optionalFeatures | optionalFeatures;
	std::vector<vk::PhysicalDevice> physicalDevices = global::pInstance->getInstance().enumeratePhysicalDevices();

	// Iterate through all devices
	std::vector<DeviceComparisonInfo> validDevices;
	for (const auto &physicalDevice : physicalDevices) {
		// Device support
		auto suitability = isPhysicalDeviceSuitable(
			physicalDevice, surface,
			allRequiredDeviceExtensions, allOptionalDeviceExtensions,
			allRequiredDeviceFeatures, allOptionalDeviceFeatures
		);
		if (!suitability.has_value()) continue;

		validDevices.push_back({ physicalDevice, suitability.value() });
	}

	// Choose a device
	auto chosenDevice = choosePhysicalDevice(validDevices);
	physicalDevice = chosenDevice.physicalDevice;

	supportedOptionalExtensions = getPresentExtensions(physicalDevice.enumerateDeviceExtensionProperties(), allOptionalDeviceExtensions);
	supportedOptionalFeatures = chosenDevice.supportScore.supportedOptionalFeatures;
	}

	{// Create logical device and get queues
	DeviceQueueSetup queueSetup = buildDeviceQueueCreateInfos(physicalDevice, surface, {});		// Todo: user input queue counts

	_deviceExtensions = allRequiredDeviceExtensions;
	_deviceExtensions.insert(_deviceExtensions.end(), supportedOptionalExtensions.begin(), supportedOptionalExtensions.end());

	_deviceFeatures = allRequiredDeviceFeatures | supportedOptionalFeatures;
	vk::PhysicalDeviceFeatures deviceFeaturesStruct = deviceFeatures;
	vk::PhysicalDeviceDynamicRenderingFeatures dynamicRendering {vk::True};
	vk::DeviceCreateInfo createInfo {
		{},
		static_cast<uint32_t>(queueSetup.createInfos.size()), queueSetup.createInfos.data(),
		0, nullptr,
		static_cast<uint32_t>(deviceExtensions.size()), deviceExtensions.data(),
		&deviceFeaturesStruct,
		&dynamicRendering
	};

	if (physicalDevice.createDevice(&createInfo, vulkanAllocator, &logicalDevice) != vk::Result::eSuccess) {
		throw std::runtime_error("Logical device creation failed");
	}
	
	// Get device queues
	_queues.graphicsFamily = queueSetup.queueFamilies.graphics;
	for (uint32_t queueIndex : queueSetup.indices.graphics) {
		_queues.graphics.push_back(logicalDevice.getQueue(queues.graphicsFamily, queueIndex));
	}
	
	_queues.presentFamily  = queueSetup.queueFamilies.present;
	for (uint32_t queueIndex : queueSetup.indices.present) {
		_queues.present.push_back(logicalDevice.getQueue(queues.presentFamily, queueIndex));
	}

	_queues.transferFamily = queueSetup.queueFamilies.transfer;
	for (uint32_t queueIndex : queueSetup.indices.transfer) {
		_queues.transfer.push_back(logicalDevice.getQueue(queues.transferFamily, queueIndex));
	}
	}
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

	const std::array depthAndStencilFormats = {
		vk::Format::eD32SfloatS8Uint,
		vk::Format::eD24UnormS8Uint,
		vk::Format::eD16UnormS8Uint
	};
	formats.depthStencil = chooseDepthStencilFormatFrom(physicalDevice, depthAndStencilFormats);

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

	_properties = physicalDevice.getProperties();

	oslInfo << "Logical device created";
	global::pDevice = this;
}


Device::~Device() {
	global::pDevice = nullptr;
	logicalDevice.destroy(vulkanAllocator);
}


namespace global
{
Device *pDevice = nullptr;
}

}