#include "ove/Utils.hpp"
#include "ove/Internal/Internal.hpp"

#include "OytovSimpleLogging.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include "stb/stb_image.h"

#define _nonCoherentAtomSize (global::pDevice->properties.limits.nonCoherentAtomSize)

namespace ove {

struct MissingTexturePixelData {
	stbi_uc* pixels = nullptr;
	int width, height, channels;

	MissingTexturePixelData(void) {
		pixels = stbi_load("textures/.png", &width, &height, &channels, STBI_rgb_alpha);
		if (pixels == nullptr) {
			throw std::runtime_error("The missing texture is missing");
		}

		oslVerbose << "Missing texture loaded";
	}

	~MissingTexturePixelData() {
		stbi_image_free(pixels);
		pixels = nullptr;
	}

	// Delete copy operators for RAII
	MissingTexturePixelData(const MissingTexturePixelData&) = delete;
	MissingTexturePixelData& operator=(const MissingTexturePixelData&) = delete;
};

static inline uint32_t calculateMaxMipLevels(uint32_t width, uint32_t height) {
	uint32_t maxMipLevels = 1;
	for (uint32_t size = std::max(width, height); size > 1; size >>= 1)
		maxMipLevels++;

	return maxMipLevels;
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
		QueueFamilyTypes::transfer
	),
	cmdBuff(cmdPool.allocateCommandBuffer())
{}

void StagingBuffer::bufferUpload(size_t srcSize, const void *pSrc, vk::Buffer dst, vk::DeviceSize offset) {
	for (size_t i = 0; i < srcSize; i += stagingBufferSize) {
		size_t copySize = std::min(stagingBufferSize, srcSize - i);
		std::memcpy(buffer.getAllocationInfo().hostPointer, static_cast<const char*>(pSrc) + i, copySize);

		vk::DeviceSize flushSize = roundUp(copySize, _nonCoherentAtomSize);
		logicalDevice.flushMappedMemoryRanges(vk::MappedMemoryRange{
			buffer.getAllocationInfo().deviceMemory,
			0,
			flushSize
		});

		// Record command buffer
		cmdBuff->begin({vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
		cmdBuff->copyBuffer(buffer.getBuffer(), dst, vk::BufferCopy{0, i + offset, copySize});
		cmdBuff->end();

		// Submit and wait on command buffer
		cmdBuff.submit(fence);
		fence.waitAndReset();
		cmdBuff->reset();
	}
}

// todo support texture sizes larger than staging buffer
void StagingBuffer::textureUpload(
	vk::Extent2D srcExtent,
	const void *pSrc,
	vk::Image dst,
	vk::ImageLayout outputLayout,
	vk::Offset2D dstOffset
) {
	vk::DeviceSize srcSize = srcExtent.width * srcExtent.height * 4;	// todo proper format input

	size_t copySize = std::min(stagingBufferSize, srcSize);
	std::memcpy(buffer.getAllocationInfo().hostPointer, pSrc, copySize);
	vk::DeviceSize flushSize = roundUp(copySize, _nonCoherentAtomSize);
	logicalDevice.flushMappedMemoryRanges(vk::MappedMemoryRange{
		buffer.getAllocationInfo().deviceMemory,
		0,
		flushSize
	});

	// Record command buffer
	cmdBuff->begin({vk::CommandBufferUsageFlagBits::eOneTimeSubmit});

	// Transfer layout
	cmdBuff.imageMemoryBarrier(
		dst,
		{}, vk::AccessFlagBits::eTransferWrite,
		vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal,
		{
			vk::ImageAspectFlagBits::eColor,
			0, 1,
			0, 1
		},
		vk::PipelineStageFlagBits::eTopOfPipe, vk::PipelineStageFlagBits::eTransfer
	);

	// Copy Buffer to Image
	cmdBuff->copyBufferToImage(
		buffer.getBuffer(),
		dst,
		vk::ImageLayout::eTransferDstOptimal,
		vk::BufferImageCopy{
			0, 0, 0,
			{
				vk::ImageAspectFlagBits::eColor,
				0,
				0, 1
			},
			{ dstOffset.x, dstOffset.y, 0 },
			{ srcExtent.width, srcExtent.height, 1 }
		}
	);

	// Output layout
	cmdBuff.imageMemoryBarrier(
		dst,
		vk::AccessFlagBits::eTransferWrite, {},
		vk::ImageLayout::eTransferDstOptimal, outputLayout,
		{
			vk::ImageAspectFlagBits::eColor,
			0, 1,
			0, 1
		},
		vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eBottomOfPipe
	);

	// Submit and wait on command buffer
	cmdBuff->end();
	cmdBuff.submit(fence);
	fence.waitAndReset();
	cmdBuff->reset();
}


Texture loadFromFile(Allocator *pAllocator, StagingBuffer &staging, ove::CommandBuffer &graphicsCmdBuff, ove::Fence &fence, const char *filePath, uint32_t mipLevels) {
	static MissingTexturePixelData missingTexture;

	int width, height, channels;
	stbi_uc* pixels = stbi_load(filePath, &width, &height, &channels, STBI_rgb_alpha);
	bool loadedTexture = pixels != nullptr;

	if (!loadedTexture) {
		oslError << "Failed to load texture '" << filePath << "'";
		width = missingTexture.width;
		height = missingTexture.height;
		channels = missingTexture.channels;
		pixels = missingTexture.pixels;
	}

	mipLevels = std::min(mipLevels, calculateMaxMipLevels(width, height));

	Texture out;
	{// Construct texture
	if (pAllocator) {
		out = Texture{
			*pAllocator,
			vk::Format::eR8G8B8A8Srgb, vk::ImageTiling::eOptimal,
			vk::ImageType::e2D, vk::Extent3D(width, height, 1), vk::SampleCountFlagBits::e1,
			vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eSampled,
			vk::MemoryPropertyFlagBits::eDeviceLocal, {},
			mipLevels
		};
	}
	else {
		out = Texture{
			vk::Format::eR8G8B8A8Srgb, vk::ImageTiling::eOptimal,
			vk::ImageType::e2D, vk::Extent3D(width, height, 1), vk::SampleCountFlagBits::e1,
			vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eSampled,
			vk::MemoryPropertyFlagBits::eDeviceLocal, {},
			mipLevels
		};
	}
	}

	staging.textureUpload(vk::Extent2D(width, height), pixels, out.getImage(), vk::ImageLayout::eTransferSrcOptimal);
	if (loadedTexture) stbi_image_free(pixels);

	graphicsCmdBuff->begin({vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
	graphicsCmdBuff.buildMipMaps(vk::Extent2D(width, height), mipLevels, out.getImage());
	graphicsCmdBuff->end();
	graphicsCmdBuff.submit(fence);
	fence.waitAndReset();

	return out;
}

}