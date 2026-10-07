#ifndef ove_internal_hpp
#define ove_internal_hpp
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

[[nodiscard]] static inline bool extensionPresent(
	const vk::ArrayProxy<const char*> &extensions,
	const char *extensionName
) {
	for (auto ext : extensions) {
		if (strcmp(ext, extensionName) == 0)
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
	uint32_t queueFamiliesSize,
	uint32_t queueFamilies[],
	uint32_t *pQueueFamilyIndexCount,
	uint32_t **ppQueueFamilyIndices
) {
	*pQueueFamilyIndexCount = 1;

	for (uint32_t i = 1; i < queueFamiliesSize; i++) {
		bool found = false;
		for (uint32_t j = 0; j < *pQueueFamilyIndexCount; j++) {
			if (queueFamilies[i] == queueFamilies[j]) {
				found = true;
				break;
			}
		}

		if (!found) {
			queueFamilies[*pQueueFamilyIndexCount] = queueFamilies[i];
			(*pQueueFamilyIndexCount)++;
		}
	}

	if (*pQueueFamilyIndexCount == 1) {
		*pQueueFamilyIndexCount = 0;
		*ppQueueFamilyIndices = nullptr;
		return vk::SharingMode::eExclusive;
	}
	else {
		*ppQueueFamilyIndices = queueFamilies;
		return vk::SharingMode::eConcurrent;
	}
}

template <std::size_t N>
[[nodiscard]] static inline vk::SharingMode getSharingMode(
	std::array<uint32_t, N> &queueFamilies,
	uint32_t *pQueueFamilyIndexCount,
	uint32_t **ppQueueFamilyIndices
) {
	return getSharingMode(queueFamilies.size(), queueFamilies.data(), pQueueFamilyIndexCount, ppQueueFamilyIndices);
}

[[nodiscard]] static inline std::vector<const char*> combineExtensionLists(
	const vk::ArrayProxy<const char*> &a,
	const vk::ArrayProxy<const char*> &b
) {
	std::vector<const char*> out;

	for (auto name : a)
		if (!extensionPresent(out, name)) out.push_back(name);
	
	for (auto name : b)
		if (!extensionPresent(out, name)) out.push_back(name);
	
	return out;
}

}

#endif // ove_internal_hpp