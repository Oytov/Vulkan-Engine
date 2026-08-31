#ifndef ove_internal_hpp
#define ove_internal_hpp
#include <array>

#include <vulkan/vulkan.hpp>

#ifndef ove_device_cpp
#include "../Device.hpp"
#define logicalDevice (global::pDevice->getLogicalDevice())
#endif

// Todo: cross compiler support
#define OVE_ALLOCA(Type, count) reinterpret_cast<Type*>(alloca(sizeof(Type) * (count)))

#define OVE_MOVE_HELPER(attribName)		\
	attribName = other.attribName;		\
	other.attribName = VK_NULL_HANDLE

#define OVE_DESTROY_HELPER(attribName, destroyMethod)				\
	if (attribName) 												\
		logicalDevice.destroyMethod(attribName, vulkanAllocator);	\
	attribName = VK_NULL_HANDLE

#define OVE_MOVE_ASSIGNMENT_HELPER()		\
	if (this != std::addressof(other)) {	\
		destroy();							\
		move(other);						\
	}										\
	return *this

namespace ove
{

constexpr auto vulkanApiVersion = vk::ApiVersion13;

constexpr vk::AllocationCallbacks *vulkanAllocator = nullptr;

constexpr std::array validationLayerNames = {"VK_LAYER_KHRONOS_validation"};

static inline size_t roundUp(size_t x, size_t multiple) {
    return ((x + multiple - 1) / multiple) * multiple;
}

/**
 * @brief Chooses a supported depth stencil format from the given list
 */
[[nodiscard]] static inline vk::Format chooseDepthStencilFormatFrom(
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

[[nodiscard]] static inline bool extensionPresent(
	const vk::ArrayProxy<vk::ExtensionProperties> &extensions,
	const char *extensionName
) {
	for (const auto& ext : extensions) {
		if (strcmp(ext.extensionName, extensionName) == 0)
			return true;
	}

	return false;
}

[[nodiscard]] static inline std::vector<const char*> getPresentExtensions(
	const vk::ArrayProxy<vk::ExtensionProperties> &available,
	const vk::ArrayProxy<const char*> &extensions
) {
	std::vector<const char*> out; out.reserve(extensions.size());

	for (const auto& extName : extensions) {
		if (extensionPresent(available, extName))
			out.push_back(extName);
	}

	return out;
}

[[nodiscard]] static inline vk::SharingMode getSharingMode(
	const vk::ArrayProxy<uint32_t> &queueFamilies,
	uint32_t *pQueueFamilyIndexCount,
	uint32_t queueFamilyIndices[]
) {
	*pQueueFamilyIndexCount = 0;

	for (uint32_t queueFamilyIndex : queueFamilies) {
		bool queueFamilyIndexPresent = false;
		for (uint32_t i = 0; i < *pQueueFamilyIndexCount; i++) {
			if (queueFamilyIndices[i] == queueFamilyIndex) {
				queueFamilyIndexPresent = true;
				break;
			}
		}

		if (!queueFamilyIndexPresent) {
			queueFamilyIndices[(*pQueueFamilyIndexCount)++] = queueFamilyIndex;
		}
	}

	return *pQueueFamilyIndexCount == 1 ? vk::SharingMode::eExclusive : vk::SharingMode::eConcurrent;
}

}

#endif // ove_internal_hpp