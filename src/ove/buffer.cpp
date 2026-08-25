#include "ove/buffer.hpp"
#include "ove/internal/internal.hpp"

#define _nonCoherentAtomSize (global::pDevice->properties.limits.nonCoherentAtomSize)

namespace ove
{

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
	vk::MemoryPropertyFlags optionalMemoryProperties,

	std::optional<BufferViewCreateInfo> bufferViewCreateInfo
) {
	this->pAllocator = pAllocator;

	{// Create buffer
	std::array involvedQueueFamilyIndices = {global::pDevice->queues.graphicsFamily, global::pDevice->queues.transferFamily};
	uint32_t queueFamilyIndexCount;
	uint32_t queueFamilyIndices[involvedQueueFamilyIndices.size()];
	vk::SharingMode sharingMode = getSharingMode(involvedQueueFamilyIndices, &queueFamilyIndexCount, queueFamilyIndices);

	vk::BufferCreateInfo createInfo {
		{},
		size,
		bufferUsage,
		sharingMode,
		queueFamilyIndexCount, queueFamilyIndices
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

StagingBuffer::StagingBuffer(vk::DeviceSize stagingBufferSize) :
	stagingBufferSize(roundUp(stagingBufferSize, _nonCoherentAtomSize)),
	buffer(
		stagingBufferSize,
		vk::BufferUsageFlagBits::eTransferSrc,
		vk::MemoryPropertyFlagBits::eHostVisible,
		vk::MemoryPropertyFlagBits::eHostCached
	),
	cmdPool(
		vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
		global::pDevice->queues.transfer[0], global::pDevice->queues.transferFamily
	),
	cmdBuff(cmdPool.allocateCommandBuffer())
{}

void StagingBuffer::bufferUpload(size_t srcSize, const void *pSrc, Buffer &dst, vk::DeviceSize offset) {
	size_t totalSize = std::min(srcSize, dst.getAllocationInfo().size - offset);

	for (size_t i = 0; i < totalSize; i += stagingBufferSize) {
		size_t copySize = std::min(stagingBufferSize, srcSize - i);
		std::memcpy(buffer.getAllocationInfo().mappedPointer, static_cast<const char*>(pSrc) + i, copySize);

		vk::DeviceSize flushSize = roundUp(copySize, _nonCoherentAtomSize);
		logicalDevice.flushMappedMemoryRanges(vk::MappedMemoryRange{
			buffer.getAllocationInfo().memory,
			0,
			flushSize
		});

		// Record command buffer
		cmdBuff->begin({vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
		cmdBuff->copyBuffer(buffer.getBuffer(), dst.getBuffer(), vk::BufferCopy{0, i + offset, copySize});
		cmdBuff->end();

		// Submit and wait on command buffer
		cmdBuff.submit(fence);
		fence.waitAndReset();
		cmdBuff->reset();
	}
}

}