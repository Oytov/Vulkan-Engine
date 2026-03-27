#define VULKAN_HPP_DISPATCH_LOADER_DYNAMIC 1
#include <vulkan/vulkan.hpp>

#include "engine/engine.hpp"
#include "engine/common.hpp"
#include "engine/swapchain.hpp"

#include <iostream>
#include <vector>
#include <set>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

namespace ove
{

/**
 * @brief Gets required vulkan instance extensions.
 *
 * @return Vector containing the extensions.
 */
static std::vector<const char*> getRequiredInstanceExtensions(bool validationLayers) {
	std::set<const char*> instanceExtensionsSet;

	// Add GLFW extensions
	uint32_t glfwExtensionCount = 0;
	const char **glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
	for (uint32_t i = 0; i < glfwExtensionCount; i++) {
		instanceExtensionsSet.insert(glfwExtensions[i]);
		std::cout << "Inserting GLFW ext " << glfwExtensions[i] << std::endl;
	}

	// Portability extension for MACOS
	instanceExtensionsSet.insert(vk::KHRPortabilityEnumerationExtensionName);

	// Validation layers related extensions
	if (validationLayers) {
		instanceExtensionsSet.insert(vk::EXTDebugUtilsExtensionName);
	}

	return std::vector<const char*>(instanceExtensionsSet.begin(), instanceExtensionsSet.end());
}

/**
 * @brief Validation layer messenger callback.
 *
 * TODO: proper logging
 */
VKAPI_ATTR vk::Bool32 VKAPI_CALL vulkanValidationLayerCallback(
	vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
	vk::DebugUtilsMessageTypeFlagsEXT types,
	const vk::DebugUtilsMessengerCallbackDataEXT* data,
	void* userData
) {
	(void)userData; (void)severity; (void)types;

	std::cerr << "Vulkan validation layer: " << data->pMessage << std::endl;
	return vk::False;
}

/**
 * @brief Constructs an ove::Instance.
 *
 * @param[in]	validationLayers	Whether validation layers are enabled.
 */
Instance::Instance(bool validationLayers) {
	VULKAN_HPP_DEFAULT_DISPATCHER.init(vkGetInstanceProcAddr);

	vk::ApplicationInfo appInfo {
		"Oytov's Vulkan Engine",	vk::makeVersion(0, 0, 0),
		nullptr,					vk::makeVersion(0, 0, 0),
		vk::ApiVersion13
	};

	vk::DebugUtilsMessengerCreateInfoEXT debugMessengerCreateInfo {
		{},
		vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
		vk::DebugUtilsMessageSeverityFlagBitsEXT::eError,
		vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
		vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation |
		vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance,
		vulkanValidationLayerCallback, nullptr
	};

	uint32_t enabledLayerCount;
	const char * const *enabledLayerNames;
	const void *pNext;

	if (validationLayers) {	// Todo: check for support
		enabledLayerCount = validationLayerNames.size();
		enabledLayerNames = validationLayerNames.data();
		pNext = &debugMessengerCreateInfo;
	}
	else {
		enabledLayerCount = 0;
		enabledLayerNames = nullptr;
		pNext = nullptr;
	}

	std::vector<const char *> instanceExtensions = getRequiredInstanceExtensions(validationLayers);
	uint32_t enabledExtensionCount = instanceExtensions.size();
	const char * const *enabledExtensionNames = instanceExtensions.data();

	vk::InstanceCreateInfo createInfo {
		vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR,
		&appInfo,
		enabledLayerCount, enabledLayerNames,
		enabledExtensionCount, enabledExtensionNames,
		pNext
	};

	if (vk::createInstance(&createInfo, vulkanAllocator, &instance) != vk::Result::eSuccess) {
		throw std::runtime_error("Vulkan instance creation failed");
	}

	VULKAN_HPP_DEFAULT_DISPATCHER.init(instance);

	messenger = VK_NULL_HANDLE;
	if (validationLayers && instance.createDebugUtilsMessengerEXT(&debugMessengerCreateInfo, vulkanAllocator, &messenger) != vk::Result::eSuccess) {
		throw std::runtime_error("Debug messenger creation failed");
	}
}

/**
 * @brief Destructs an ove::Instance.
 */
Instance::~Instance() {
	if (messenger != VK_NULL_HANDLE) {
		instance.destroyDebugUtilsMessengerEXT(messenger, vulkanAllocator);
	}

	instance.destroy(vulkanAllocator);
}

/**
 * @brief Constructs an ove::Instance.
 *
 * @return Returns a vk::Instance handle
 */
vk::Instance Instance::getInstance(void) const {
	return instance;
}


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
Engine::Engine(
	int width,
	int height,
	const char *title,
	bool validationLayers,
	uint32_t numSwapchainImages,
	uint32_t numFramesInFlight,
	vk::PresentModeKHR preferredPresentMode
) :
	glfwCtx(),
	inst(validationLayers),
	window(inst.getInstance(), width, height, title),
	device(inst.getInstance(), window, numSwapchainImages, preferredPresentMode, validationLayers),
	swapchain(device, window, numSwapchainImages, numFramesInFlight, preferredPresentMode)
{}
}