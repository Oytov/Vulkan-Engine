#define VULKAN_HPP_DISPATCH_LOADER_DYNAMIC 1
#include <vulkan/vulkan.hpp>

#include "ove/instance.hpp"
#include "ove/internal/internal.hpp"

#include "OytovSimpleLogging.hpp"

#include <iostream>
#include <vector>
#include <set>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

namespace ove
{
static std::vector<const char*> getRequiredInstanceExtensions(bool validationLayersEnabled) {
	std::set<const char*> instanceExtensionsSet;

	// Add GLFW extensions
	uint32_t glfwExtensionCount = 0;
	const char **glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
	for (uint32_t i = 0; i < glfwExtensionCount; i++) {
		if ( instanceExtensionsSet.insert(glfwExtensions[i]).second ) {
			oslVerbose << "Added vulkan instance extension " << glfwExtensions[i];
		}
	}

	// Apple compatibility
	#ifdef __APPLE__
	if ( instanceExtensionsSet.insert(vk::KHRPortabilityEnumerationExtensionName).second ) {
		oslVerbose << "Added vulkan instance extension " << vk::KHRPortabilityEnumerationExtensionName;
	}
	#endif

	// Validation layers related extensions
	if (validationLayersEnabled) {
		if ( instanceExtensionsSet.insert(vk::EXTDebugUtilsExtensionName).second ) {
			oslVerbose << "Added vulkan instance extension " << vk::EXTDebugUtilsExtensionName;
		}
	}

	return std::vector<const char*>(instanceExtensionsSet.begin(), instanceExtensionsSet.end());
}


VKAPI_ATTR vk::Bool32 VKAPI_CALL vulkanValidationLayerCallback(
	vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
	vk::DebugUtilsMessageTypeFlagsEXT types,
	const vk::DebugUtilsMessengerCallbackDataEXT* data,
	void* userData
) {
	(void)userData; (void)severity; (void)types;

	oslWarn << "Vulkan validation layer: " << data->pMessage << std::endl;
	return vk::False;
}


Instance::Instance(bool validationLayersEnabled) : validationLayersEnabled(validationLayersEnabled) {
	if (global::pInstance != nullptr) {
		throw std::runtime_error("Vulkan already initialized");
	}

	VULKAN_HPP_DEFAULT_DISPATCHER.init(vkGetInstanceProcAddr);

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

	if (validationLayersEnabled) {	// Todo: check for support
		enabledLayerCount = validationLayerNames.size();
		enabledLayerNames = validationLayerNames.data();
		pNext = &debugMessengerCreateInfo;
	}
	else {
		enabledLayerCount = 0;
		enabledLayerNames = nullptr;
		pNext = nullptr;
	}

	{// Create Instance
	std::vector<const char *> instanceExtensions = getRequiredInstanceExtensions(validationLayersEnabled);
	uint32_t enabledExtensionCount = instanceExtensions.size();
	const char * const *enabledExtensionNames = instanceExtensions.data();

	vk::ApplicationInfo appInfo {
		"Oytov's Vulkan Engine",	vk::makeVersion(0, 0, 0),
		nullptr,					vk::makeVersion(0, 0, 0),
		vulkanApiVersion
	};

	vk::InstanceCreateFlags instanceFlags = {};
#ifdef __APPLE__
	instanceFlags |= vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;
#endif

	vk::InstanceCreateInfo createInfo {
		instanceFlags,
		&appInfo,
		enabledLayerCount, enabledLayerNames,
		enabledExtensionCount, enabledExtensionNames,
		pNext
	};

	if (vk::createInstance(&createInfo, vulkanAllocator, &instance) != vk::Result::eSuccess) {
		throw std::runtime_error("Vulkan instance creation failed");
	}

	VULKAN_HPP_DEFAULT_DISPATCHER.init(instance);
	}

	if (validationLayersEnabled && instance.createDebugUtilsMessengerEXT(&debugMessengerCreateInfo, vulkanAllocator, &messenger) != vk::Result::eSuccess) {
		throw std::runtime_error("Debug messenger creation failed");
	}

	global::pInstance = this;
}


Instance::~Instance() {
	if (messenger != VK_NULL_HANDLE) {
		instance.destroyDebugUtilsMessengerEXT(messenger, vulkanAllocator);
	}

	instance.destroy(vulkanAllocator);
}


namespace global
{
Instance *pInstance = nullptr;
}

}