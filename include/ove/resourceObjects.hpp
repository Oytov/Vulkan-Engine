#ifndef ove_resourceObjects_hpp
#define ove_resourceObjects_hpp
#include "allocator.hpp"
#include "device.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{
//

class Buffer {
public:
	/**
	 * @brief Creates a buffer with memory allocated through an ove::Allocator
	 *
	 * @param[in]	allocator				Reference to an ove::Allocator
	 * @param[in]	size					Size in bytes
	 * @param[in]	bufferUsage				Buffer usage flags
	 * @param[in]	memoryProperties		Memory property flags
	 *
	 * @return ove::Buffer
	 */
	static Buffer createWithAllocator(
		Allocator &allocator,
		vk::DeviceSize size,
		vk::BufferUsageFlags bufferUsage,
		vk::MemoryPropertyFlags memoryProperties
	) {
		return Buffer(&allocator, size, bufferUsage, memoryProperties);
	}

	/**
	 * @brief Creates a buffer with a dedicated memory allocation
	 *
	 * @param[in]	size					Size in bytes
	 * @param[in]	bufferUsage				Buffer usage flags
	 * @param[in]	memoryProperties		Memory property flags
	 *
	 * @return ove::Buffer
	 */
	static Buffer createDedicated(
		vk::DeviceSize size,
		vk::BufferUsageFlags bufferUsage,
		vk::MemoryPropertyFlags memoryProperties
	) {
		return Buffer(nullptr, size, bufferUsage, memoryProperties);
	}

	/**
	 * @brief Creates a vertex buffer with memory allocated through an ove::Allocator
	 *
	 * Buffer usage flags 'eVertexBuffer' and 'eTransferDst' are set
	 * Memory property flag 'eDeviceLocal' is set
	 *
	 * @param[in]	allocator	Reference to an ove::Allocator
	 * @param[in]	size		Size in bytes
	 *
	 * @return ove::Buffer
	 */
	static Buffer createVertexBuffer(Allocator &allocator, vk::DeviceSize size) {
		return Buffer(&allocator, size, vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal);
	}

	/**
	 * @brief Creates an index buffer with memory allocated through an ove::Allocator
	 *
	 * Buffer usage flags 'eIndexBuffer' and 'eTransferDst' are set
	 * Memory property flag 'eDeviceLocal' is set
	 *
	 * @param[in]	allocator	Reference to an ove::Allocator
	 * @param[in]	size		Size in bytes
	 *
	 * @return ove::Buffer
	 */
	static Buffer createIndexBuffer(Allocator &allocator, vk::DeviceSize size) {
		return Buffer(&allocator, size, vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal);
	}

	~Buffer() { _destroy(); }

	// Delete copy operators for RAII
	Buffer(const Buffer&) = delete;
	Buffer& operator=(const Buffer&) = delete;

	// Move constructor
	Buffer(Buffer&& other) noexcept { _move(other); }

	// Move assignment
	Buffer& operator=(Buffer&& other) noexcept {
		if (this != &other) {
			_destroy();
			_move(other);
		}
		return *this;
	}

	/**
	 * @brief Returns a const reference to the ove::internal::Allocation struct
	 */
	const internal::Allocation &getAllocationInfo(void) const noexcept { return allocation; }

	/**
	 * @brief Returns a const reference the vk::Buffer
	 */
	const vk::Buffer &getBuffer(void) const noexcept { return buffer; }

private:
	ove::Allocator *pAllocator;
	ove::internal::Allocation allocation;
	vk::Buffer buffer = VK_NULL_HANDLE;

	Buffer(
		Allocator *pAllocator,
		vk::DeviceSize size,
		vk::BufferUsageFlags bufferUsage,
		vk::MemoryPropertyFlags memoryProperties
		// bool createView = false		// todo
	);

	void _move(Buffer &other) noexcept;

	void _destroy() noexcept;
};

class Texture {
public:
	/**
	 * @brief Creates a texture with memory allocated through an ove::Allocator
	 *
	 * @param[in]	allocator				Reference to an ove::Allocator
	 * @param[in]	format					Image format
	 * @param[in]	imageTiling				Image tiling
	 * @param[in]	imageType				Dimensions of image
	 * @param[in]	resolution				Resolution of image
	 * @param[in]	samples					MSAA samples
	 * @param[in]	imageUsage				Image usage flags
	 * @param[in]	memoryProperties		Memory property flags
	 * @param[in]	createView				Whether an image view is created
	 * @param[in]	viewAspectFlags			Image aspect flags used to create view
	 *
	 * @return ove::Texture
	 */
	static Texture createWithAllocator(
		Allocator &allocator,
		vk::Format format,
		vk::ImageTiling imageTiling,
		vk::ImageType imageType,
		vk::Extent3D resolution,
		vk::SampleCountFlagBits samples,
		vk::ImageUsageFlags imageUsage,
		vk::MemoryPropertyFlags memoryProperties,
		bool createView = true,
		vk::ImageAspectFlags viewAspectFlags = vk::ImageAspectFlagBits::eNone
	) {
		return Texture(&allocator, format, imageTiling, imageType, resolution, samples, imageUsage, memoryProperties, createView, viewAspectFlags);
	}

	/**
	 * @brief Creates a texture with a dedicated memory allocation
	 *
	 * @param[in]	format				Image format
	 * @param[in]	imageTiling			Image tiling
	 * @param[in]	imageType			Dimensions of image
	 * @param[in]	resolution			Resolution of image
	 * @param[in]	samples				MSAA samples
	 * @param[in]	imageUsage			Image usage flags
	 * @param[in]	memoryProperties	Memory property flags
	 * @param[in]	createView			Whether an image view is created
	 * @param[in]	viewAspectFlags		Image aspect flags used to create view
	 *
	 * @return ove::Texture
	 */
	static Texture createDedicated(
		vk::Format format,
		vk::ImageTiling imageTiling,
		vk::ImageType imageType,
		vk::Extent3D resolution,
		vk::SampleCountFlagBits samples,
		vk::ImageUsageFlags imageUsage,
		vk::MemoryPropertyFlags memoryProperties,
		bool createView = true,
		vk::ImageAspectFlags viewAspectFlags = vk::ImageAspectFlagBits::eNone
	) {
		return Texture(nullptr, format, imageTiling, imageType, resolution, samples, imageUsage, memoryProperties, createView, viewAspectFlags);
	}

	/**
	 * @brief Creates a depth buffer with memory allocated through an ove::Allocator
	 *
	 * Format is chosen automatically at ove::Device creation
	 * Image usage flag 'eDepthStencilAttachment' is set
	 * Memory property flag 'eDeviceLocal' is set
	 *
	 * @param[in]	allocator				Reference to an ove::Allocator
	 * @param[in]	resolution				Resolution of image
	 * @param[in]	samples					MSAA samples
	 * @param[in]	additionalUsageFlags	Additional image usage flags
	 *
	 * @return ove::Texture
	 */
	static Texture createDepthBuffer(
		Allocator &allocator,
		vk::Extent2D resolution,
		vk::SampleCountFlagBits samples,
		vk::ImageUsageFlags additionalUsageFlags = {}
	) {
		return Texture(
			&allocator,
			global::pDevice->depthFormat, vk::ImageTiling::eOptimal,
			vk::ImageType::e2D, {resolution.width, resolution.height, 1}, samples,
			vk::ImageUsageFlagBits::eDepthStencilAttachment | additionalUsageFlags,
			vk::MemoryPropertyFlagBits::eDeviceLocal,
			true, vk::ImageAspectFlagBits::eDepth
		);
	}

	~Texture() { _destroy(); }

	// Delete copy operators for RAII
	Texture(const Texture&) = delete;
	Texture& operator=(const Texture&) = delete;

	// Move constructor
	Texture(Texture&& other) noexcept { _move(other); }

	// Move assignment
	Texture& operator=(Texture&& other) noexcept {
		if (this != &other) {
			_destroy();
			_move(other);
		}
		return *this;
	}

	const vk::Image &getImage() const noexcept { return image; }

	const vk::ImageView &getView() const noexcept { return view; }

private:
	ove::Allocator *pAllocator;
	ove::internal::Allocation allocation;
	vk::Image image = VK_NULL_HANDLE;
	vk::ImageView view = VK_NULL_HANDLE;
	vk::ImageAspectFlags aspect = vk::ImageAspectFlagBits::eNone;

	Texture(
		Allocator *pAllocator,
		vk::Format format,
		vk::ImageTiling imageTiling,
		vk::ImageType imageType,
		vk::Extent3D resolution,
		vk::SampleCountFlagBits samples,
		vk::ImageUsageFlags imageUsage,
		vk::MemoryPropertyFlags memoryProperties,
		bool createView = true,
		vk::ImageAspectFlags viewAspectFlags = vk::ImageAspectFlagBits::eNone
	);

	void _move(Texture &other) noexcept;

	void _destroy() noexcept;
};

}

#endif // ove_resourceObjects_hpp