#ifndef ove_buffer_hpp
#define ove_buffer_hpp
#include "allocator.hpp"
#include "executionObjects.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{

struct BufferViewCreateInfo {
	vk::Format format;
	vk::DeviceSize offset;
	vk::DeviceSize range;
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
	 * @param[in]	bufferViewCreateInfo	ove::BufferViewCreateInfo
	 *
	 * @return ove::Buffer
	 */
	Buffer(
		Allocator &allocator,
		vk::DeviceSize size,
		vk::BufferUsageFlags bufferUsage,
		vk::MemoryPropertyFlags memoryProperties,
		vk::MemoryPropertyFlags optionalMemoryProperties = {},
		std::optional<BufferViewCreateInfo> bufferViewCreateInfo = {}
	) { construct(&allocator, size, bufferUsage, memoryProperties, optionalMemoryProperties, bufferViewCreateInfo); }

	/**
	 * @brief Creates a buffer with a dedicated memory allocation
	 *
	 * @param[in]	size					Size in bytes
	 * @param[in]	bufferUsage				Buffer usage flags
	 * @param[in]	memoryProperties		Memory property flags
	 * @param[in]	bufferViewCreateInfo	ove::BufferViewCreateInfo
	 *
	 * @return ove::Buffer
	 */
	Buffer(
		vk::DeviceSize size,
		vk::BufferUsageFlags bufferUsage,
		vk::MemoryPropertyFlags memoryProperties,
		vk::MemoryPropertyFlags optionalMemoryProperties = {},
		std::optional<BufferViewCreateInfo> bufferViewCreateInfo = {}
	) { construct(nullptr, size, bufferUsage, memoryProperties, optionalMemoryProperties, bufferViewCreateInfo); }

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
		vk::MemoryPropertyFlags optionalMemoryProperties,

		std::optional<BufferViewCreateInfo> bufferViewCreateInfo
	);

	void move(Buffer &other) noexcept;
};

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
	 * @param[in]	dst			Destination buffer reference
	 * @param[in]	offset		Offset into the destination buffer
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

#endif // ove_buffer_hpp