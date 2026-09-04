#define VULKAN_HPP_DISPATCH_LOADER_DYNAMIC 1
#include <vulkan/vulkan.hpp>

#include "ove/Instance.hpp"
#include "ove/Internal/Internal.hpp"

#include "OytovSimpleLogging.hpp"

#include <vector>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

namespace ove
{

namespace internal
{

#ifdef __APPLE__
	constexpr std::array<const char*, 1> requiredExtensions = {vk::KHRPortabilityEnumerationExtensionName};
#else
	constexpr std::array<const char*, 0> requiredExtensions = {};
#endif

constexpr std::array<const char*, 1> validationLayerNames = {"VK_LAYER_KHRONOS_validation"};

}

static std::vector<const char*> getRequiredGLFWExtensions(void) {
	uint32_t count;
	const char **extensions = glfwGetRequiredInstanceExtensions(&count);

	std::vector<const char*>out;
	for (uint32_t i = 0; i < count; i++) out.push_back(extensions[i]);

	return out;
}

VKAPI_ATTR vk::Bool32 VKAPI_CALL vulkanValidationLayerCallback(
	vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
	vk::DebugUtilsMessageTypeFlagsEXT types,
	const vk::DebugUtilsMessengerCallbackDataEXT* data,
	void* userData
) {
	(void)userData; (void)types;

	switch (severity) {
	case vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose:
		oslVerbose << "Validation: " << data->pMessage;
		return vk::False;
	case vk::DebugUtilsMessageSeverityFlagBitsEXT::eInfo:
		oslInfo << "Validation: " << data->pMessage;
		return vk::False;
	case vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning:
		oslWarn << "Validation: " << data->pMessage;
		return vk::False;
	case vk::DebugUtilsMessageSeverityFlagBitsEXT::eError:
		oslError << "Validation: " << data->pMessage;
		return vk::False;

	default:
		return vk::False;
	}
}


Instance::Instance(bool validationLayersEnabled) {
	if (global::pInstance != nullptr) {
		throw std::runtime_error("Vulkan already initialized");
	}

	VULKAN_HPP_DEFAULT_DISPATCHER.init(vkGetInstanceProcAddr);

	vk::DebugUtilsMessengerCreateInfoEXT debugMessengerCreateInfo {
		{},
		// vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose |
		// vk::DebugUtilsMessageSeverityFlagBitsEXT::eInfo |		// A LOT of yap
		vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
		vk::DebugUtilsMessageSeverityFlagBitsEXT::eError,
		vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
		vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation |
		vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance,
		vulkanValidationLayerCallback, nullptr
	};

	// Check validation layer support
	if (validationLayersEnabled) {
		bool validationLayerFound = false, debugUtilsExtensionFound = false;
		for (auto layer : vk::enumerateInstanceLayerProperties()) {
			if (strcmp(layer.layerName, "VK_LAYER_KHRONOS_validation") == 0) {
				validationLayerFound = true;
				break;
			}
		}
		for (auto ext : vk::enumerateInstanceExtensionProperties()) {
			if (strcmp(ext.extensionName, vk::EXTDebugUtilsExtensionName) == 0) {
				debugUtilsExtensionFound = true;
				break;
			}
		}

		if (validationLayerFound && debugUtilsExtensionFound) {
			this->validationLayersEnabled = true;
		}
		else {
			this->validationLayersEnabled = false;
			oslWarn << "Validation layers or debug extension not found";
		}
	}

	{// Create Instance
	std::vector<const char *> instanceExtensions = combineExtensionLists(internal::requiredExtensions, getRequiredGLFWExtensions());

	uint32_t enabledLayerCount;
	const char * const *enabledLayerNames;
	const void *pNext;

	if (this->validationLayersEnabled) {
		enabledLayerCount = internal::validationLayerNames.size();
		enabledLayerNames = internal::validationLayerNames.data();
		pNext = &debugMessengerCreateInfo;

		instanceExtensions.push_back(vk::EXTDebugUtilsExtensionName);
	}
	else {
		enabledLayerCount = 0;
		enabledLayerNames = nullptr;
		pNext = nullptr;
	}

	vk::ApplicationInfo appInfo {
		"Oytov's Vulkan Engine",	vk::makeVersion(0, 0, 0),
		nullptr,					vk::makeVersion(0, 0, 0),
		vulkanApiVersion
	};

	vk::InstanceCreateFlags instanceFlags = {};
#ifdef __APPLE__
	instanceFlags |= vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;
#endif

	instance = vk::createInstance(
		{
			instanceFlags,
			&appInfo,
			enabledLayerCount, enabledLayerNames,
			static_cast<uint32_t>(instanceExtensions.size()), instanceExtensions.data(),
			pNext
		},
		vulkanAllocator
	);

	VULKAN_HPP_DEFAULT_DISPATCHER.init(instance);
	}

	if (validationLayersEnabled && instance.createDebugUtilsMessengerEXT(&debugMessengerCreateInfo, vulkanAllocator, &messenger) != vk::Result::eSuccess) {
		oslError << "Failed to create debug utils messenger";
	}

	oslInfo << "Vulkan instance created";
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