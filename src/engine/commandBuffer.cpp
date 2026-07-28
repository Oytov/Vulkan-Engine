#include "ove/commandBuffer.hpp"
#include "ove/common.hpp"
#include "ove/device.hpp"

#include <algorithm>
#include <cstdlib>

// #include "OytovSimpleLogging.hpp"

#define logicalDevice (global::pDevice->getLogicalDevice())

namespace ove
{
void CommandBuffer::bindVertexBuffers(
	uint32_t firstBinding,
	uint32_t bindingCount,
	const Buffer *pVertexBuffers,
	const vk::DeviceSize *pOffsets
) {
	vk::Buffer *buffers = static_cast<vk::Buffer*>(OVE_ALLOCA( sizeof(vk::Buffer) * bindingCount ));
	for (size_t i = 0; i < bindingCount; i++) {
		buffers[i] = pVertexBuffers[i].getBuffer();
	}

	buffer.bindVertexBuffers(firstBinding, bindingCount, buffers, pOffsets);
}


void uploadToBuffer(
	vk::CommandBuffer commandBuffer,		// from a resettable pool, from the transfer queue family
	vk::Fence fence,
	const Buffer& dest,
	const Buffer& staging,
	const void *pSrc,
	size_t srcSize,
	bool isStagingMemoryCoherent
) {
	size_t totalSize = std::min(srcSize, dest.getSize());
	size_t stagingSize = staging.getSize();

	for (size_t i = 0; i < totalSize; i += stagingSize) {
		// Copy data to staging buffer in CPU memory
		size_t copySize = std::min(stagingSize, srcSize - i);
		std::memcpy(staging.getMappedPointer(), static_cast<const char*>(pSrc) + i, copySize);
		if (!isStagingMemoryCoherent) {
			logicalDevice.flushMappedMemoryRanges(vk::MappedMemoryRange{staging.getMemory(), 0, copySize});
		}

		// Record commands to copy data from the staging buffer to the destination buffer
		commandBuffer.begin(vk::CommandBufferBeginInfo{});
		commandBuffer.copyBuffer(staging.getBuffer(), dest.getBuffer(), vk::BufferCopy{0, i, copySize});
		commandBuffer.end();

		// Submit commands and wait
		vk::SubmitInfo submitInfo {
			0, nullptr, nullptr,
			1, &commandBuffer,
			0, nullptr
		};
		global::pDevice->transferQueue.submit(submitInfo, fence);
		if (logicalDevice.waitForFences(fence, vk::True, UINT64_MAX) != vk::Result::eSuccess) {
			throw std::runtime_error("Failed wait for transfer complete fence");
		}

		logicalDevice.resetFences(fence);
		commandBuffer.reset();
	}
}

}

#undef logicalDevice