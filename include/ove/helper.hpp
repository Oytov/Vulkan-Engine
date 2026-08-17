#ifndef ove_helper_hpp
#define ove_helper_hpp
#include "executionObjects.hpp"
#include "resourceObjects.hpp"

namespace ove
{

// Stream output
// struct Size {size_t size;};
// std::ostream &operator<<(std::ostream &os, const Size&);

class StagingBuffer {
public:
	StagingBuffer(vk::DeviceSize stagingBufferSize = 8 * 1024 * 1024);

	~StagingBuffer() = default;

	// Delete copy operators for RAII
	StagingBuffer(const StagingBuffer&) = delete;
	StagingBuffer& operator=(const StagingBuffer&) = delete;

	/**
	 * @brief Binds vertex buffers to a command buffer using ove::Buffers.
	 *
	 * @param[in]	srcSize		Number of bytes to copy from the source memory
	 * @param[in]	src			Const void pointer to source memory
	 * @param[in]	dst			Destination buffer reference
	 * @param[in]	offset		Offset into the destination buffer
	 *
	 * @note Will throw exceptions on errors
	 */
	void bufferUpload(size_t srcSize, const void *src, Buffer &dst, vk::DeviceSize offset = 0);

private:
	vk::DeviceSize stagingBufferSize;
	Buffer buffer;
	CommandPool cmdPool;
	CommandBuffer cmdBuff;
	Fence fence;
};

}

#endif // ove_helper_hpp