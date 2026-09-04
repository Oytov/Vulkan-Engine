#include "ove/Texture.hpp"
#include "ove/Internal/Internal.hpp"

namespace ove
{

static constexpr vk::ImageAspectFlags defaultAspectMask(vk::Format format) noexcept {
	switch (format) {
	// Depth + stencil
	case vk::Format::eD16UnormS8Uint:
	case vk::Format::eD24UnormS8Uint:
	case vk::Format::eD32SfloatS8Uint:
		return vk::ImageAspectFlagBits::eDepth | vk::ImageAspectFlagBits::eStencil;

	// Depth only
	case vk::Format::eD16Unorm:
	case vk::Format::eX8D24UnormPack32:
	case vk::Format::eD32Sfloat:
		return vk::ImageAspectFlagBits::eDepth;

	// Stencil only
	case vk::Format::eS8Uint:
		return vk::ImageAspectFlagBits::eStencil;

	// Everything else: ordinary color image.
	default:
		return vk::ImageAspectFlagBits::eColor;
	}
}

void Texture::move(Texture &other) noexcept {
	pAllocator = other.pAllocator;
	allocation = other.allocation;
	image = other.image;
	view  = other.view;

	other.pAllocator = nullptr;
	other.allocation = internal::Allocation::createFailedAllocation();
	other.image = VK_NULL_HANDLE;
	other.view  = VK_NULL_HANDLE;
}

void Texture::destroy(void) noexcept {
	if (view  != VK_NULL_HANDLE) {
		logicalDevice.destroyImageView(view);
		view = VK_NULL_HANDLE;
	}
	if (image != VK_NULL_HANDLE) {
		logicalDevice.destroyImage(image);
		image = VK_NULL_HANDLE;
	}

	if (allocation.successful()) {
		if (allocation.isDedicatedAllocation) {
			internal::freeDedicatedAllocation(allocation);
		}
		else {
			pAllocator->free(allocation);
		}

		allocation = internal::Allocation::createFailedAllocation();
	}
}

void Texture::construct(
	Allocator *pAllocator,
	vk::Format format,
	vk::ImageTiling imageTiling,
	vk::ImageType imageType,
	vk::Extent3D resolution,
	vk::SampleCountFlagBits samples,
	vk::ImageUsageFlags imageUsage,
	vk::MemoryPropertyFlags memoryProperties,
	vk::MemoryPropertyFlags optionalMemoryProperties,
	uint32_t mipLevels,
	uint32_t layerCount,

	std::optional<ImageViewCreateInfo> imageViewCreateInfo
) {
	this->pAllocator = pAllocator;

	{// Create Image
	// Sanitize input extent
	switch (imageType) {
	case vk::ImageType::e1D:
		resolution.setHeight(1);
	case vk::ImageType::e2D:
		resolution.setDepth(1);
	default:;
	}

	std::array involvedQueueFamilyIndices = {global::pDevice->queues.graphicsFamily, global::pDevice->queues.transferFamily};
	uint32_t queueFamilyIndexCount;
	uint32_t queueFamilyIndices[involvedQueueFamilyIndices.size()], *pQueueFamilyIndexCount;
	vk::SharingMode sharingMode = getSharingMode(involvedQueueFamilyIndices, &queueFamilyIndexCount, queueFamilyIndices, &pQueueFamilyIndexCount);

	vk::ImageCreateInfo createInfo {
		{},
		imageType,
		format,
		resolution,
		mipLevels, layerCount,
		samples,
		imageTiling,
		imageUsage,
		sharingMode,
		queueFamilyIndexCount, pQueueFamilyIndexCount,
		vk::ImageLayout::eUndefined
	};

	vk::Result res = logicalDevice.createImage(&createInfo, vulkanAllocator, &image);
	if (res != vk::Result::eSuccess) {
		image = VK_NULL_HANDLE;
		throw vk::SystemError(res, "logicalDevice.createImage()");
	}
	}

	{// Allocate memory
	if (pAllocator) {
		allocation = pAllocator->allocate(image, memoryProperties, optionalMemoryProperties);
	}
	else {
		vk::MemoryRequirements memoryRequirements;
		memoryRequirements = logicalDevice.getImageMemoryRequirements(image);
		allocation = internal::allocateDedicatedAllocation(image, memoryRequirements, memoryProperties, optionalMemoryProperties);
	}

	if (!allocation) {
		destroy();
		throw std::bad_alloc();
	}

	try {
		logicalDevice.bindImageMemory(image, allocation.memory, allocation.offset);
	} catch (const vk::SystemError& e) {
		destroy();
		throw;
	}
	}

	{// Create image view
	if (imageViewCreateInfo.has_value()) {
		// Get image-view type
		if (!imageViewCreateInfo->viewType.has_value()) {
			switch (imageType) {
			case vk::ImageType::e1D:
				imageViewCreateInfo->viewType = vk::ImageViewType::e1D;
				break;
			case vk::ImageType::e2D:
				imageViewCreateInfo->viewType = vk::ImageViewType::e2D;
				break;
			case vk::ImageType::e3D:
				imageViewCreateInfo->viewType = vk::ImageViewType::e3D;
				break;
			}
		}

		// Get aspect
		if (imageViewCreateInfo->subresourceRange.aspectMask == vk::ImageAspectFlagBits::eNone) {
			imageViewCreateInfo->subresourceRange.aspectMask = defaultAspectMask(format);
		}

		vk::ImageViewCreateInfo createInfo {
			{},
			image,
			imageViewCreateInfo->viewType.value(),
			format,
			imageViewCreateInfo->components,
			imageViewCreateInfo->subresourceRange
		};
		vk::Result res = logicalDevice.createImageView(&createInfo, vulkanAllocator, &view);

		if (res != vk::Result::eSuccess) {
			view = VK_NULL_HANDLE;
			destroy();
			throw vk::SystemError(res, "logicalDevice.createImageView()");
		}
	}
	}
}

Texture& Texture::operator=(Texture&& other) noexcept { OVE_MOVE_ASSIGNMENT_HELPER(); }


Sampler::Sampler(
	vk::Filter filter,
	vk::SamplerMipmapMode mipmapMode,
	float maxSamplerAnisotropy,
	vk::SamplerAddressMode addressMode
) {
	maxSamplerAnisotropy = std::min(maxSamplerAnisotropy, global::pDevice->properties.limits.maxSamplerAnisotropy);
	vk::Bool32 anisotropyEnable = maxSamplerAnisotropy > 1.0f;

	sampler = logicalDevice.createSampler(
		{
			{},
			filter, filter,
			mipmapMode,
			addressMode, addressMode, addressMode,
			0,
			anisotropyEnable, maxSamplerAnisotropy,
			vk::False, {},
			0.0f, VK_LOD_CLAMP_NONE,
			vk::BorderColor::eFloatOpaqueBlack,
			vk::False
		},
		vulkanAllocator
	);
}

void Sampler::move(Sampler &other) noexcept {
	OVE_MOVE_HELPER(sampler);
}

void Sampler::destroy(void) noexcept {
	OVE_DESTROY_HELPER(sampler, destroySampler);
}

Sampler& Sampler::operator=(Sampler&& other) noexcept {
	OVE_MOVE_ASSIGNMENT_HELPER();
}

}