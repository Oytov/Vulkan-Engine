#ifndef ove_commandBuffer_hpp
#define ove_commandBuffer_hpp
#include "ove/allocator.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{
//

class CommandBuffer {
	private:
	vk::CommandBuffer buffer;

	public:
	CommandBuffer(const vk::CommandBuffer &other) {
		buffer = other;
	}

	/**
	 * @brief Binds vertex buffers to a command buffer using ove::Buffers.
	 *
	 * @param[in]	firstBinding		Index of the first vertex input binding to be updated (within the command buffer)
	 * @param[in]	bindingCount		Number of vertex buffers being bound
	 * @param[in]	pVertexBuffers		Pointer to buffers as an ove::Buffer array
	 * @param[in]	pOffsets			Pointer to an array of offsets within each buffer
	 */
	void bindVertexBuffers(
		uint32_t firstBinding,
		uint32_t bindingCount,
		const Buffer *pVertexBuffers,
		const vk::DeviceSize *pOffsets
	);
};

void uploadToBuffer(
	vk::CommandBuffer commandBuffer,		// from a resettable pool, from the transfer queue family
	vk::Fence fence,
	const Buffer& dest, 
	const Buffer& staging,
	const void *pSrc,
	size_t srcSize,
	bool isStagingMemoryCoherent = true
);

}

#endif // ove_commandBuffer_hpp