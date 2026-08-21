#ifndef ove_resourceObjects_hpp
#define ove_resourceObjects_hpp
#include "allocator.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{
//

struct BufferViewCreateInfo {
	vk::Format format;
	vk::DeviceSize offset;
	vk::DeviceSize range;
};

struct ImageViewCreateInfo {
	vk::ComponentMapping components;
	vk::ImageSubresourceRange subresourceRange;		// Aspect can be vk::ImageAspectFlagBits::eNone and the best aspect will be chosen
};


constexpr ImageViewCreateInfo defaultImageViewCreateInfo {
	{vk::ComponentSwizzle::eR, vk::ComponentSwizzle::eG, vk::ComponentSwizzle::eB, vk::ComponentSwizzle::eA},
	{
		vk::ImageAspectFlagBits::eNone,
		0, VK_REMAINING_MIP_LEVELS,
		0, VK_REMAINING_ARRAY_LAYERS
	}
};

class Buffer {
public:
	/**
	 * @brief Creates an empty/invalid buffer
	 */
	Buffer() noexcept {}

	/**
	 * @brief Creates a buffer with memory allocated through an ove::Allocator
	 *
	 * @param[in]	allocator				Reference to an ove::Allocator
	 * @param[in]	size					Size in bytes
	 * @param[in]	bufferUsage				Buffer usage flags
	 * @param[in]	memoryProperties		Memory property flags
	 * @param[in]	bufferViewCreateInfo	
	 *
	 * @return ove::Buffer
	 */
	Buffer(
		Allocator &allocator,
		vk::DeviceSize size,
		vk::BufferUsageFlags bufferUsage,
		vk::MemoryPropertyFlags memoryProperties,
		std::optional<BufferViewCreateInfo> bufferViewCreateInfo = {}
	) { construct(&allocator, size, bufferUsage, memoryProperties, bufferViewCreateInfo); }

	/**
	 * @brief Creates a buffer with a dedicated memory allocation
	 *
	 * @param[in]	size					Size in bytes
	 * @param[in]	bufferUsage				Buffer usage flags
	 * @param[in]	memoryProperties		Memory property flags
	 * @param[in]	bufferViewCreateInfo	
	 *
	 * @return ove::Buffer
	 */
	Buffer(
		vk::DeviceSize size,
		vk::BufferUsageFlags bufferUsage,
		vk::MemoryPropertyFlags memoryProperties,
		std::optional<BufferViewCreateInfo> bufferViewCreateInfo = {}
	) { construct(nullptr, size, bufferUsage, memoryProperties, bufferViewCreateInfo); }

	~Buffer() { destroy(); }

	void destroy(void) noexcept;

	// Delete copy operators for RAII
	Buffer(const Buffer&) = delete;
	Buffer& operator=(const Buffer&) = delete;

	// Move constructor
	Buffer(Buffer&& other) noexcept { move(other); }

	// Move assignment
	Buffer& operator=(Buffer&& other) noexcept;

	/**
	 * @brief Returns a const reference to the ove::internal::Allocation struct
	 */
	const internal::Allocation &getAllocationInfo(void) const noexcept { return allocation; }

	/**
	 * @brief Returns a const reference the vk::Buffer
	 */
	const vk::Buffer &getBuffer(void) const noexcept { return buffer; }

	const vk::BufferView &getView() const noexcept { return view; }

	explicit operator bool() const noexcept { return buffer && allocation.successful(); }

private:
	ove::Allocator *pAllocator = nullptr;
	ove::internal::Allocation allocation = internal::Allocation::createFailedAllocation();
	vk::Buffer buffer = VK_NULL_HANDLE;
	vk::BufferView view = VK_NULL_HANDLE;

	void construct(
		Allocator *pAllocator,
		vk::DeviceSize size,
		vk::BufferUsageFlags bufferUsage,
		vk::MemoryPropertyFlags memoryProperties,

		std::optional<BufferViewCreateInfo> bufferViewCreateInfo
	);

	void move(Buffer &other) noexcept;
};

class Texture {
public:
	Texture() noexcept {}

	Texture(
		Allocator &allocator,
		vk::Format format,
		vk::ImageTiling imageTiling,
		vk::ImageType imageType,
		vk::Extent3D resolution,
		vk::SampleCountFlagBits samples,
		vk::ImageUsageFlags imageUsage,
		vk::MemoryPropertyFlags memoryProperties,
		uint32_t mipLevels = 1,
		uint32_t layerCount = 1,
		std::optional<ImageViewCreateInfo> imageViewCreateInfo = defaultImageViewCreateInfo
	) { construct(&allocator, format, imageTiling, imageType, resolution, samples, imageUsage, memoryProperties, mipLevels, layerCount, imageViewCreateInfo); }

	Texture(
		vk::Format format,
		vk::ImageTiling imageTiling,
		vk::ImageType imageType,
		vk::Extent3D resolution,
		vk::SampleCountFlagBits samples,
		vk::ImageUsageFlags imageUsage,
		vk::MemoryPropertyFlags memoryProperties,
		uint32_t mipLevels = 1,
		uint32_t layerCount = 1,
		std::optional<ImageViewCreateInfo> imageViewCreateInfo = defaultImageViewCreateInfo
	) { construct(nullptr, format, imageTiling, imageType, resolution, samples, imageUsage, memoryProperties, mipLevels, layerCount, imageViewCreateInfo); }


	// /**
	//  * @brief Creates a texture with memory allocated through an ove::Allocator
	//  *
	//  * @param[in]	allocator				Reference to an ove::Allocator
	//  * @param[in]	format					Image format
	//  * @param[in]	imageTiling				Image tiling
	//  * @param[in]	imageType				Dimensions of image
	//  * @param[in]	resolution				Resolution of image
	//  * @param[in]	samples					MSAA samples
	//  * @param[in]	imageUsage				Image usage flags
	//  * @param[in]	memoryProperties		Memory property flags
	//  * @param[in]	createView				Whether an image view is created
	//  * @param[in]	viewAspectFlags			Image aspect flags used to create view
	//  *
	//  * @return ove::Texture
	//  */

	~Texture() { destroy(); }

	void destroy(void) noexcept;

	// Delete copy operators for RAII
	Texture(const Texture&) = delete;
	Texture& operator=(const Texture&) = delete;

	// Move constructor
	Texture(Texture&& other) noexcept { move(other); }

	// Move assignment
	Texture& operator=(Texture&& other) noexcept;

	const vk::Image &getImage() const noexcept { return image; }

	const vk::ImageView &getView() const noexcept { return view; }

	explicit operator bool() const noexcept { return image && allocation.successful(); }

private:
	ove::Allocator *pAllocator = nullptr;
	ove::internal::Allocation allocation = internal::Allocation::createFailedAllocation();
	vk::Image image = VK_NULL_HANDLE;
	vk::ImageView view = VK_NULL_HANDLE;

	bool construct(
		Allocator *pAllocator,
		vk::Format format,
		vk::ImageTiling imageTiling,
		vk::ImageType imageType,
		vk::Extent3D resolution,
		vk::SampleCountFlagBits samples,
		vk::ImageUsageFlags imageUsage,
		vk::MemoryPropertyFlags memoryProperties,
		uint32_t mipLevels,
		uint32_t layerCount,

		std::optional<ImageViewCreateInfo> imageViewCreateInfo
	);

	void move(Texture &other) noexcept;
};

}

#endif // ove_resourceObjects_hpp