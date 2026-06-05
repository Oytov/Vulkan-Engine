#include "ove/commandBuffer.hpp"

#include <cstdlib>

// Todo: cross compiler support
#define OVE_ALLOCA(x) alloca(x)

namespace ove
{

/**
 * @brief Binds vertex buffers to a command buffer using ove::Buffers.
 *
 * @param[in]	firstBinding		Index of the first vertex input binding to be updated (within the command buffer)
 * @param[in]	bindingCount		Number of vertex buffers being bound
 * @param[in]	pVertexBuffers		Pointer to buffers as an ove::Buffer array
 * @param[in]	pOffsets			Pointer to an array of offsets within each buffer
 */
void CommandBuffer::bindVertexBuffers(
	uint32_t firstBinding,
	uint32_t bindingCount,
	const Buffer *pVertexBuffers,
	const vk::DeviceSize *pOffsets
) {
	vk::Buffer *buffers = static_cast<vk::Buffer*>(OVE_ALLOCA( sizeof(vk::Buffer) * bindingCount ));
	for (size_t i = 0; i < bindingCount; i++) {
		buffers[i] = pVertexBuffers[i].buffer;
	}

	buffer.bindVertexBuffers(firstBinding, bindingCount, buffers, pOffsets);
}

}

#undef OVE_ALLOCA