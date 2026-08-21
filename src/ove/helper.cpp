#include "ove/helper.hpp"
#include "ove/internal/internal.hpp"

namespace ove
{

#define _nonCoherentAtomSize (global::pDevice->getPhysicalDeviceProps().limits.nonCoherentAtomSize)

StagingBuffer::StagingBuffer(vk::DeviceSize stagingBufferSize) :
	stagingBufferSize(roundUp(stagingBufferSize, _nonCoherentAtomSize)),
	cmdPool(vk::CommandPoolCreateFlagBits::eResetCommandBuffer, ove::QueueFamily::transfer),
	cmdBuff(cmdPool.allocateCommandBuffer())
{
	try {
		buffer = Buffer(
			this->stagingBufferSize,
			vk::BufferUsageFlagBits::eTransferSrc,
			vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCached
		);
	} catch (const std::bad_alloc &e) {
		buffer = Buffer(
			this->stagingBufferSize,
			vk::BufferUsageFlagBits::eTransferSrc,
			vk::MemoryPropertyFlagBits::eHostVisible
		);
	}
}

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

#undef _nonCoherentAtomSize

}