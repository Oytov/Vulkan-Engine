#include "ove/resourceObjects.hpp"
#include "ove/device.hpp"
#include "ove/internal/internal.hpp"

#include <vulkan/vulkan.hpp>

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

/*----------------------------------Buffer-----------------------------------*/

void Buffer::_move(Buffer &other) noexcept {
	pAllocator = other.pAllocator;
	allocation = other.allocation;
	buffer = other.buffer;

	other.pAllocator = nullptr;
	other.allocation = internal::Allocation::createFailedAllocation();
	other.buffer = VK_NULL_HANDLE;
}

void Buffer::_destroy() noexcept {
	if (buffer != VK_NULL_HANDLE) logicalDevice.destroyBuffer(buffer);

	if (allocation.successful()) {
		if (allocation.isDedicatedAllocation) {
			internal::freeDedicatedAllocation(allocation);
		}
		else {
			pAllocator->free(allocation);
		}
	}
	
}

Buffer::Buffer(
	Allocator *pAllocator,
	vk::DeviceSize size,
	vk::BufferUsageFlags bufferUsage,
	vk::MemoryPropertyFlags memoryProperties
) : pAllocator(pAllocator) {
	{// Create buffer
	const uint32_t *pQueueFamilyIndices;
	uint32_t queueFamilyIndexCount;
	vk::SharingMode sharingMode = global::pDevice->getGPUResourceSharingMode(&queueFamilyIndexCount, &pQueueFamilyIndices);

	buffer = logicalDevice.createBuffer(
		{
			{},
			size,
			bufferUsage,
			sharingMode,
			queueFamilyIndexCount, pQueueFamilyIndices
		},
		vulkanAllocator
	);
	}

	{// Allocate memory
	vk::MemoryRequirements memoryRequirements;
	memoryRequirements = logicalDevice.getBufferMemoryRequirements(buffer);

	if (pAllocator) {
		allocation = pAllocator->allocate(memoryRequirements, memoryProperties);
	}
	else {
		allocation = internal::allocateDedicatedAllocation(memoryRequirements, memoryProperties);
	}

	if (!allocation.successful()) {
		throw std::runtime_error("Failed to create an allocation for the buffer");
	}

	logicalDevice.bindBufferMemory(buffer, allocation.memory, allocation.offset);
	}
}


/*----------------------------------Texture----------------------------------*/

void Texture::_move(Texture &other) noexcept {
	pAllocator = other.pAllocator;
	allocation = other.allocation;
	image = other.image;
	view  = other.view;
	aspect = other.aspect;

	other.pAllocator = nullptr;
	other.allocation = internal::Allocation::createFailedAllocation();
	other.image = VK_NULL_HANDLE;
	other.view  = VK_NULL_HANDLE;
	other.aspect = vk::ImageAspectFlagBits::eNone;
}

void Texture::_destroy() noexcept {
	if (view  != VK_NULL_HANDLE) logicalDevice.destroyImageView(view);
	if (image != VK_NULL_HANDLE) logicalDevice.destroyImage(image);

	if (allocation.successful()) {
		if (allocation.isDedicatedAllocation) {
			internal::freeDedicatedAllocation(allocation);
		}
		else {
			pAllocator->free(allocation);
		}
	}
	
}

Texture::Texture(
	Allocator *pAllocator,
	vk::Format format,
	vk::ImageTiling imageTiling,
	vk::ImageType imageType,
	vk::Extent3D resolution,
	vk::SampleCountFlagBits samples,
	vk::ImageUsageFlags imageUsage,
	vk::MemoryPropertyFlags memoryProperties,

	bool createView,
	vk::ImageAspectFlags viewAspectFlags
) : pAllocator(pAllocator) {
	{// Create Image

	// Sanitize input extent
	switch (imageType) {
	case vk::ImageType::e1D:
		resolution.setHeight(1);
	case vk::ImageType::e2D:
		resolution.setDepth(1);
	default:;
	}

	const uint32_t *pQueueFamilyIndices;
	uint32_t queueFamilyIndexCount;
	vk::SharingMode sharingMode = global::pDevice->getGPUResourceSharingMode(&queueFamilyIndexCount, &pQueueFamilyIndices);

	image = logicalDevice.createImage(
		{
			{},
			imageType,
			format,
			resolution,
			1, 1,			// TODO
			samples,
			imageTiling,
			imageUsage,
			sharingMode,
			queueFamilyIndexCount,
			pQueueFamilyIndices,
			vk::ImageLayout::eUndefined
		},
		vulkanAllocator
	);
	}

	{// Allocate memory
	vk::MemoryRequirements memoryRequirements;
	memoryRequirements = logicalDevice.getImageMemoryRequirements(image);

	if (pAllocator) {
		allocation = pAllocator->allocate(memoryRequirements, memoryProperties);
	}
	else {
		allocation = internal::allocateDedicatedAllocation(memoryRequirements, memoryProperties);
	}

	if (!allocation.successful()) {
		throw std::runtime_error("Failed to create an allocation for the image");
	}

	logicalDevice.bindImageMemory(image, allocation.memory, allocation.offset);
	}

	// Create image view
	if (createView) {
		// Get image-view type
		vk::ImageViewType viewType;
		switch (imageType) {
		case vk::ImageType::e1D:
			viewType = vk::ImageViewType::e1D;
			break;
		case vk::ImageType::e2D:
			viewType = vk::ImageViewType::e2D;
			break;
		case vk::ImageType::e3D:
			viewType = vk::ImageViewType::e3D;
			break;
		}

		{// Get aspect
		if (viewAspectFlags == vk::ImageAspectFlagBits::eNone)
			aspect = defaultAspectMask(format);
		else
			aspect = viewAspectFlags;
		}

		view = logicalDevice.createImageView(
			{
				{},
				image,
				viewType,
				format,
				{},		// TODO: maybe user supplied value?
				{		// TODO:
					aspect,
					0, 1,
					0, 1
				}
			},
			vulkanAllocator
		);
	}
}

}