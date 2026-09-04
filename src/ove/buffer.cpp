#include "ove/Buffer.hpp"
#include "ove/Internal/Internal.hpp"

namespace ove
{

void Buffer::move(Buffer &other) noexcept {
	OVE_MOVE_HELPER(buffer);

	pAllocator = other.pAllocator;
	allocation = other.allocation;

	other.pAllocator = nullptr;
	other.allocation = internal::Allocation::createFailedAllocation();
}

void Buffer::destroy(void) noexcept {
	if (view  != VK_NULL_HANDLE) {
		logicalDevice.destroyBufferView(view);
		view = VK_NULL_HANDLE;
	}

	OVE_DESTROY_HELPER(buffer, destroyBuffer);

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
	vk::MemoryPropertyFlags optionalMemoryProperties,

	std::optional<BufferViewCreateInfo> bufferViewCreateInfo
) {
	this->pAllocator = pAllocator;

	{// Create buffer
	std::array involvedQueueFamilyIndices = {global::pDevice->queues.graphicsFamily, global::pDevice->queues.transferFamily};
	uint32_t queueFamilyIndexCount;
	uint32_t queueFamilyIndices[involvedQueueFamilyIndices.size()], *pQueueFamilyIndexCount;
	vk::SharingMode sharingMode = getSharingMode(involvedQueueFamilyIndices, &queueFamilyIndexCount, queueFamilyIndices, &pQueueFamilyIndexCount);

	vk::BufferCreateInfo createInfo {
		{},
		size,
		bufferUsage,
		sharingMode,
		queueFamilyIndexCount, pQueueFamilyIndexCount
	};
	vk::Result res = logicalDevice.createBuffer(&createInfo, vulkanAllocator, &buffer);

	if (res != vk::Result::eSuccess) {
		buffer = VK_NULL_HANDLE;
		throw vk::SystemError(res, "logicalDevice.createBuffer()");
	}
	}

	{// Allocate memory
	if (pAllocator) {
		allocation = pAllocator->allocate(buffer, memoryProperties, optionalMemoryProperties);
	}
	else {
		vk::MemoryRequirements memoryRequirements;
		memoryRequirements = logicalDevice.getBufferMemoryRequirements(buffer);
		allocation = internal::allocateDedicatedAllocation(buffer, memoryRequirements, memoryProperties, optionalMemoryProperties);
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

}