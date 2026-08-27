#ifndef ove_Utils_hpp
#define ove_Utils_hpp
#include "ExecutionObjects.hpp"
#include "Buffer.hpp"
#include "Texture.hpp"

namespace ove
{

class StagingBuffer {
public:
	StagingBuffer(vk::DeviceSize stagingBufferSize = 8 * 1024 * 1024);

	~StagingBuffer() = default;

	// Delete copy operators for RAII
	StagingBuffer(const StagingBuffer&) = delete;
	StagingBuffer& operator=(const StagingBuffer&) = delete;

	/**
	 * @brief Uploads data to a buffer
	 *
	 * @param[in]	srcSize		Number of bytes to copy from the source memory
	 * @param[in]	src			Const void pointer to source memory
	 * @param[in]	dst			Destination buffer
	 * @param[in]	offset		Offset into the destination buffer
	 */
	void bufferUpload(size_t srcSize, const void *src, vk::Buffer dst, vk::DeviceSize offset = 0);

	// todo rewrite this
	void textureUpload(
		vk::Extent2D srcExtent,
		const void *pSrc,
		vk::Image dst,
		vk::ImageLayout outputLayout = vk::ImageLayout::eShaderReadOnlyOptimal,
		vk::Offset2D dstOffset = {0, 0}
	);

	// void buildMipMaps(
	// 	vk::Extent2D lod0Resolution,
	// 	uint32_t mipLevels,
	// 	vk::Image dst
	// );

private:
	vk::DeviceSize stagingBufferSize;
	Buffer buffer;
	CommandPool cmdPool;
	CommandBuffer cmdBuff;
	Fence fence;
};

Texture loadFromFile(Allocator *pAllocator, StagingBuffer &staging, ove::CommandBuffer &graphicsCmdBuff, ove::Fence &fence, const char *filePath, uint32_t mipLevels);

}

#endif // ove_Utils_hpp