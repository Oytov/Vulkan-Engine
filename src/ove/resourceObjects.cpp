#include "ove/resourceObjects.hpp"
#include "ove/device.hpp"
#include "ove/internal/internal.hpp"

#include <OytovSimpleLogging.hpp>

#include <vulkan/vulkan.hpp>

// todo: additional preferred memory property flags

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

void Buffer::move(Buffer &other) noexcept {
	pAllocator = other.pAllocator;
	allocation = other.allocation;
	buffer = other.buffer;

	other.pAllocator = nullptr;
	other.allocation = internal::Allocation::createFailedAllocation();
	other.buffer = VK_NULL_HANDLE;
}

void Buffer::destroy(void) noexcept {
	if (view  != VK_NULL_HANDLE) {
		logicalDevice.destroyBufferView(view);
		view = VK_NULL_HANDLE;
	}

	if (buffer != VK_NULL_HANDLE) {
		logicalDevice.destroyBuffer(buffer);
		buffer = VK_NULL_HANDLE;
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

Buffer& Buffer::operator=(Buffer&& other) noexcept { OVE_MOVE_ASSIGNMENT_HELPER(); }

void Buffer::construct(
	Allocator *pAllocator,
	vk::DeviceSize size,
	vk::BufferUsageFlags bufferUsage,
	vk::MemoryPropertyFlags memoryProperties,

	std::optional<BufferViewCreateInfo> bufferViewCreateInfo
) {
	this->pAllocator = pAllocator;

	{// Create buffer
	const uint32_t *pQueueFamilyIndices;
	uint32_t queueFamilyIndexCount;
	vk::SharingMode sharingMode = global::pDevice->getGPUResourceSharingMode(&queueFamilyIndexCount, &pQueueFamilyIndices);

	vk::BufferCreateInfo createInfo {
		{},
		size,
		bufferUsage,
		sharingMode,
		queueFamilyIndexCount, pQueueFamilyIndices
	};
	vk::Result res = logicalDevice.createBuffer(&createInfo, vulkanAllocator, &buffer);

	if (res != vk::Result::eSuccess) {
		buffer = VK_NULL_HANDLE;
		throw vk::SystemError(res, "logicalDevice.createBuffer()");
	}
	}

	{// Allocate memory
	if (pAllocator) {
		allocation = pAllocator->allocate(buffer, memoryProperties);
	}
	else {
		vk::MemoryRequirements memoryRequirements;
		memoryRequirements = logicalDevice.getBufferMemoryRequirements(buffer);
		allocation = internal::allocateDedicatedAllocation(buffer, memoryRequirements, memoryProperties);
	}

	if (!allocation) {
		destroy();
		throw std::bad_alloc();
	}

	try {
		logicalDevice.bindBufferMemory(buffer, allocation.memory, allocation.offset);
	} catch (const vk::SystemError& e) {
		destroy();
		throw;
	}
	}

	if (bufferViewCreateInfo.has_value()) {// Create buffer view
		vk::BufferViewCreateInfo createInfo {
			{},
			buffer,
			bufferViewCreateInfo->format,
			bufferViewCreateInfo->offset, bufferViewCreateInfo->range
		};

		vk::Result res = logicalDevice.createBufferView(&createInfo, vulkanAllocator, &view);

		if (res != vk::Result::eSuccess) {
			view = VK_NULL_HANDLE;
			destroy();
			throw vk::SystemError(res, "logicalDevice.createBufferView()");
		}
	}
}


/*----------------------------------Texture----------------------------------*/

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

bool Texture::construct(
	Allocator *pAllocator,
	vk::Format format,
	vk::ImageTiling imageTiling,
	vk::ImageType imageType,
	vk::Extent3D resolution,
	vk::SampleCountFlagBits samples,
	vk::ImageUsageFlags imageUsage,
	vk::MemoryPropertyFlags memoryProperties,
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

	const uint32_t *pQueueFamilyIndices;
	uint32_t queueFamilyIndexCount;
	vk::SharingMode sharingMode = global::pDevice->getGPUResourceSharingMode(&queueFamilyIndexCount, &pQueueFamilyIndices);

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
		queueFamilyIndexCount, pQueueFamilyIndices,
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
		allocation = pAllocator->allocate(image, memoryProperties);
	}
	else {
		vk::MemoryRequirements memoryRequirements;
		memoryRequirements = logicalDevice.getImageMemoryRequirements(image);
		allocation = internal::allocateDedicatedAllocation(image, memoryRequirements, memoryProperties);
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

	// Create image view
	if (imageViewCreateInfo.has_value()) {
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
		if (imageViewCreateInfo->subresourceRange.aspectMask == vk::ImageAspectFlagBits::eNone)
			imageViewCreateInfo->subresourceRange.aspectMask = defaultAspectMask(format);
		}

		vk::ImageViewCreateInfo createInfo {
			{},
			image,
			viewType,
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

	return true;
}

Texture& Texture::operator=(Texture&& other) noexcept { OVE_MOVE_ASSIGNMENT_HELPER(); }

}