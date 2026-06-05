#include "ove/allocator.hpp"
#include "ove/device.hpp"
#include "ove/common.hpp"

#include "OytovSimpleLogging.h"

#include <vulkan/vulkan.hpp>

// #include <iostream>
#include <cinttypes>

#define logicalDevice (Global::pDevice->getLogicalDevice())

namespace ove
{

namespace internal {
	/**
	 * @brief Finds a memory type index that has all property flags and is a supported memory type.
	 *
	 * @param[in]	memoryFlags		Required memory property flags
	 * @param[in]	memoryTypeBits	Supported memory types
	 *
	 * @return Memory type index, or UINT32_MAX if a valid memory type wasn't found.
	 */
	static uint32_t findMemoryTypeIndex(vk::MemoryPropertyFlags memoryFlags, uint32_t memoryTypeBits) {
		vk::PhysicalDeviceMemoryProperties memProps = Global::pDevice->getPhysicalDevice().getMemoryProperties();

		for (size_t index = 0; index < memProps.memoryTypeCount; index++) {
			auto memoryTypePropertyFlags = memProps.memoryTypes[index].propertyFlags;
			if ( ((memoryFlags & memoryTypePropertyFlags) == memoryFlags) && ((1u << index) & memoryTypeBits) ) {
				return index;
			}
		}

		return UINT32_MAX;
	}

	/**
	 * @brief Merges two contiguous free chunks.
	 *
	 * @param[in]	a	Pointer to the chunk on the left
	 * @param[in]	b	Pointer to the chunk on the right
	 */
	static void mergeChunks(Chunk *a, Chunk *b) {
		// Null or occupied chunk present
		if (a == nullptr || b == nullptr || a->occupied || b->occupied) return;

		// Chunks arent contiguous 
		if (a->offset + a->size != b->offset) {
			oslLogError("Non contiguous chunks\n");
			return;
		}

		a->size += b->size;
		a->pNext = b->pNext;

		delete b;
	}

	/**
	 * @brief Destructs a pool, separate function because of the requirement of a move assignment.
	 */
	void Pool::destruct(void) {
		if (memory != VK_NULL_HANDLE) logicalDevice.freeMemory(memory, vulkanAllocator);
		memory = VK_NULL_HANDLE;

		Chunk *stepper = pHead;
		while (stepper != nullptr) {
			Chunk *tmp = stepper;
			stepper = stepper->pNext;
			delete tmp;
		}
		pHead = nullptr;
	}

	/**
	 * @brief Pool constructor.
	 *
	 * @param[in]	size			Total memory size of the pool
	 * @param[in]	memoryTypeIndex	The memory type to create the pool with
	 */
	Pool::Pool(vk::DeviceSize size, uint32_t memoryTypeIndex) : poolSize(size), freeSize(size), memoryIndex(memoryTypeIndex) {
		vk::PhysicalDeviceMemoryProperties memProps = Global::pDevice->getPhysicalDevice().getMemoryProperties();
		memoryFlags = memProps.memoryTypes[memoryTypeIndex].propertyFlags;

		memory = logicalDevice.allocateMemory({size, memoryTypeIndex}, vulkanAllocator);
		if (memory == VK_NULL_HANDLE) {
			oslLogError("Device memory allocation failed in call Pool::Pool(%" PRIu64", %" PRIu32")\n", size, memoryTypeIndex);
			throw std::runtime_error("Device memory allocation failed");
		}

		pHead = new Chunk(0, size, false, nullptr);
	}

	/**
	 * @brief Official pool destructor, calls Pool::destruct().
	 */
	Pool::~Pool() {
		destruct();
	}

	/**
	 * @brief Checks whether the pool is suitable to allocate from.
	 *
	 * @param[in]	memoryTypeBits		Valid memory type indices
	 * @param[in]	memoryPropertyFlags	Required memory properties
	 *
	 * @return Suitability of the pool
	 */
	bool Pool::validMemoryType(uint32_t memoryTypeBits, vk::MemoryPropertyFlags memoryPropertyFlags) const {
		return ((1u << memoryIndex) & memoryTypeBits) && ( (memoryFlags & memoryPropertyFlags) == memoryPropertyFlags );
	}

	/**
	 * @brief Allocates from the pool with.
	 *
	 * @param[in]	allocationSize	Size required
	 * @param[in]	alignment		Alignment required
	 *
	 * @return Allocation details
	 */
	Allocation Pool::allocate(vk::DeviceSize allocationSize, vk::DeviceSize alignment) {
		if (allocationSize > freeSize) return {VK_NULL_HANDLE, 0};

		Chunk *stepper = nullptr, **pPreviousPNext = &pHead;	// Pointer to previous pNext
		vk::DeviceSize padSize, totalSize;
		for (stepper = pHead; stepper != nullptr; pPreviousPNext = &stepper->pNext, stepper = stepper->pNext) {
			if (stepper->occupied) continue;

			padSize = (alignment - (stepper->offset % alignment)) % alignment;
			totalSize = padSize + allocationSize;

			if (stepper->size >= totalSize) break;
		}

		// No free chunk found
		if (stepper == nullptr) {
			return {VK_NULL_HANDLE, 0};
		}

		// Found chunk of exact size
		if (stepper->size == totalSize) {
			stepper->occupied = true;
			freeSize -= totalSize;
			return {memory, stepper->offset + padSize};
		}

		// Found chunk that is larger than the required size
		else {
			Chunk *newChunk = new Chunk(stepper->offset, totalSize, true, stepper);
			*pPreviousPNext = newChunk;
			
			stepper->offset += totalSize;
			stepper->size -= totalSize;

			freeSize -= totalSize;
			return {memory, stepper->offset - totalSize + padSize};
		}
	}

	/**
	 * @brief Frees an allocation from the pool.
	 *
	 * @param[in]	allocation	Allocation details
	 *
	 * @return Whether a de-allocation occurred in the pool
	 */
	bool Pool::free(const Allocation &allocation) {
		if (this->memory != allocation.memory) return false;

		for (Chunk *stepper = pHead, *previous = nullptr; stepper != nullptr; previous = stepper, stepper = stepper->pNext) {
			if (stepper->offset <= allocation.offset && allocation.offset < stepper->offset + stepper->size) {
				stepper->occupied = false;
				freeSize += stepper->size;

				mergeChunks(stepper, stepper->pNext);
				mergeChunks(previous, stepper);
				return true;
			}
		}

		return false;
	}
}


/**
 * @brief If more than 'maximumAllowedEmptyPools' empty pools exist, then one pool is destroyed.
 *
 * @return Whether a pool was destroyed or not.
 */
bool Allocator::prunePools(void) {
	size_t numEmptyPoolsFound = 0;
	for (auto it = memoryPools.begin(); it != memoryPools.end(); it++) {
		if (!it->isEmpty()) continue;

		if (++numEmptyPoolsFound > maximumAllowedEmptyPools) {
			memoryPools.erase(it);
			return true;
		}
	}

	return false;
}

/**
 * @brief Satisfies the allocation request with one of the owned pools.
 *
 * @param[in]	allocationSize		Size in bytes of allocation
 * @param[in]	alignment			Minimum alignment
 * @param[in]	memoryTypeBits		Memory type bitmask
 * @param[in]	memoryPropertyFlags	Required memory properties
 *
 * @return Allocation details struct
 */
internal::Allocation Allocator::allocateWithinPools(
	vk::DeviceSize allocationSize,
	vk::DeviceSize alignment,
	uint32_t memoryTypeBits,
	vk::MemoryPropertyFlags memoryPropertyFlags
) {
	for (auto &pool : memoryPools) {
		// Pool isn't the valid memory type
		if (!pool.validMemoryType(memoryTypeBits, memoryPropertyFlags)) continue;

		auto allocation = pool.allocate(allocationSize, alignment);

		// Unable to allocate within this pool
		if (allocation.memory == VK_NULL_HANDLE) continue;

		// Successful allocation
		return allocation;
	}

	return {VK_NULL_HANDLE, 0};
}


/**
 * @brief Destructs an allocator.
 */
Allocator::~Allocator() {
	for (auto &buffer : buffers) {
		logicalDevice.destroyBuffer(buffer, vulkanAllocator);
	}

	for (auto &image : images) {
		logicalDevice.destroyImage(image, vulkanAllocator);
	}

	for (auto &dedicatedAllocation : dedicatedAllocations) {
		logicalDevice.freeMemory(dedicatedAllocation, vulkanAllocator);
	}
}

// TODO: a lot of similar code in the following functions

/**
 * @brief Creates a buffer and binds it to memory.
 *
 * @param[in]	size						Size in bytes of buffer
 * @param[in]	bufferUsage					Buffer usage flags
 * @param[in]	memoryFlags					Memory property flags
 * @param[in]	forceDedicatedAllocation	Whether to force an allocation outside of a memory pool (false by default)
 *
 * @return A buffer bound to memory
 */
Buffer Allocator::allocateBuffer(
	vk::DeviceSize size,
	vk::BufferUsageFlags bufferUsage,
	vk::MemoryPropertyFlags memoryFlags,
	bool forceDedicatedAllocation
) {
	vk::Buffer buffer;
	vk::MemoryRequirements memoryRequirements;

	{// Create buffer
	const uint32_t *pQueueFamilyIndices;
	uint32_t queueFamilyIndexCount;
	vk::SharingMode sharingMode = Global::pDevice->getGPUResourceSharingMode(&queueFamilyIndexCount, &pQueueFamilyIndices);

	vk::BufferCreateInfo createInfo {
		{},
		size,
		bufferUsage,
		sharingMode,
		queueFamilyIndexCount, pQueueFamilyIndices
	};

	buffer = logicalDevice.createBuffer(createInfo, vulkanAllocator);
	memoryRequirements = logicalDevice.getBufferMemoryRequirements(buffer);
	buffers.insert(buffer);
	}

	{// If allocation is above threshold then create a dedicated allocation
	if (memoryRequirements.size > dedicatedAllocationThreshold || forceDedicatedAllocation) {
		uint32_t memoryTypeIndex = internal::findMemoryTypeIndex(memoryFlags, memoryRequirements.memoryTypeBits);
		if (memoryTypeIndex == UINT32_MAX) {
			throw std::runtime_error("Failed to find a valid memory type");
		}
		
		vk::DeviceMemory dedicatedMemory = logicalDevice.allocateMemory({memoryRequirements.size, memoryTypeIndex}, vulkanAllocator);
		dedicatedAllocations.insert(dedicatedMemory);

		logicalDevice.bindBufferMemory(buffer, dedicatedMemory, 0);
		return {true, buffer, {dedicatedMemory, 0}};
	}
	}

	{// Allocate within existing pools or a new pool if not enough memory
	auto allocation = allocateWithinPools(memoryRequirements.size, memoryRequirements.alignment, memoryRequirements.memoryTypeBits, memoryFlags);
	if (allocation.successful()) {
		return {false, buffer, allocation};
	}
	else {
		uint32_t memoryTypeIndex = internal::findMemoryTypeIndex(memoryFlags, memoryRequirements.memoryTypeBits);
		if (memoryTypeIndex == UINT32_MAX) {
			throw std::runtime_error("Failed to find a valid memory type");
		}

		memoryPools.emplace_back(poolSize, memoryTypeIndex);

		allocation = allocateWithinPools(memoryRequirements.size, memoryRequirements.alignment, memoryRequirements.memoryTypeBits, memoryFlags);
		if (!allocation.successful()) {
			throw std::runtime_error("Failed allocation after creating a new pool");
		}

		return {false, buffer, allocation};
	}
	}
}

/**
 * @brief Creates a texture (image) and binds it to memory.
 *
 * @param[in]	imageType					Number of dimensions of the image
 * @param[in]	format						Pixel format
 * @param[in]	dimensions					Number of pixels in each dimension
 * @param[in]	samples						Number of samples (MSAA)
 * @param[in]	imageTiling					How the pixels are stored in memory
 * @param[in]	imageUsage					Image usage flags
 * @param[in]	memoryFlags					Memory property flags
 * @param[in]	forceDedicatedAllocation	Whether to force an allocation outside of a memory pool (false by default)
 *
 * @return A texture (image) bound to memory
 */
Texture Allocator::allocateTexture(
	vk::ImageType imageType,
	vk::Format format,
	vk::Extent3D dimensions,
	vk::SampleCountFlagBits samples,
	vk::ImageTiling imageTiling,
	vk::ImageUsageFlags imageUsage,

	vk::MemoryPropertyFlags memoryFlags,
	bool forceDedicatedAllocation
) {
	vk::Image image;
	vk::MemoryRequirements memoryRequirements;

	{// Create image
	const uint32_t *pQueueFamilyIndices;
	uint32_t queueFamilyIndexCount;
	vk::SharingMode sharingMode = Global::pDevice->getGPUResourceSharingMode(&queueFamilyIndexCount, &pQueueFamilyIndices);

	// Sanitize the extent
	switch (imageType) {
	case vk::ImageType::e1D:
		dimensions.setHeight(1);
	case vk::ImageType::e2D:
		dimensions.setDepth(1);
	default:;
	}

	vk::ImageCreateInfo createInfo {
		{},
		imageType,
		format,
		dimensions,
		/* TODO: */	{}, {},
		samples,
		imageTiling,
		imageUsage,
		sharingMode,
		queueFamilyIndexCount, pQueueFamilyIndices,
		vk::ImageLayout::eUndefined
	};

	image = logicalDevice.createImage(createInfo, vulkanAllocator);
	memoryRequirements = logicalDevice.getImageMemoryRequirements(image);
	images.insert(image);
	}

	{// Dedicated allocation
	if (memoryRequirements.size > dedicatedAllocationThreshold || forceDedicatedAllocation) {
		uint32_t memoryTypeIndex = internal::findMemoryTypeIndex(memoryFlags, memoryRequirements.memoryTypeBits);
		if (memoryTypeIndex == UINT32_MAX) {
			throw std::runtime_error("Failed to find a valid memory type");
		}

		vk::DeviceMemory dedicatedMemory = logicalDevice.allocateMemory({memoryRequirements.size, memoryTypeIndex}, vulkanAllocator);
		dedicatedAllocations.insert(dedicatedMemory);

		logicalDevice.bindImageMemory(image, dedicatedMemory, 0);
		return {true, image, {dedicatedMemory, 0}};
	}
	}

	{// Allocate within existing pools or a new pool if not enough memory
	auto allocation = allocateWithinPools(memoryRequirements.size, memoryRequirements.alignment, memoryRequirements.memoryTypeBits, memoryFlags);
	if (allocation.successful()) {
		return {false, image, allocation};
	}
	else {
		uint32_t memoryTypeIndex = internal::findMemoryTypeIndex(memoryFlags, memoryRequirements.memoryTypeBits);
		if (memoryTypeIndex == UINT32_MAX) {
			throw std::runtime_error("Failed to find a valid memory type");
		}

		memoryPools.emplace_back(poolSize, memoryTypeIndex);

		allocation = allocateWithinPools(memoryRequirements.size, memoryRequirements.alignment, memoryRequirements.memoryTypeBits, memoryFlags);
		if (!allocation.successful()) {
			throw std::runtime_error("Failed allocation after creating a new pool");
		}

		return {false, image, allocation};
	}
	}
}

// TODO: pruning activation code can be a bit better, doesnt matter tbf, but yea

/**
 * @brief Frees and destroyes the buffer.
 *
 * @param[in]	buffer	Reference to the buffer
 */
void Allocator::freeBuffer(Buffer &buffer) {
	buffers.erase(buffer.buffer);
	logicalDevice.destroyBuffer(buffer.buffer, vulkanAllocator);
	buffer.buffer = VK_NULL_HANDLE;

	if (buffer.isDedicatedAllocation) {
		dedicatedAllocations.erase(buffer.allocation.memory);
		logicalDevice.free(buffer.allocation.memory);
	}
	else {
		for (auto &pool : memoryPools) {
			// Wrong pool
			if (!pool.free(buffer.allocation)) continue;

			// Deallocated
			prunePools();
			return;
		}
	}
}

/**
 * @brief Frees and destroyes the texture.
 *
 * @param[in]	texture	Reference to the texture
 */
void Allocator::freeTexture(Texture &texture) {
	images.erase(texture.image);
	logicalDevice.destroyImage(texture.image);
	texture.image = VK_NULL_HANDLE;

	if (texture.isDedicatedAllocation) {
		dedicatedAllocations.erase(texture.allocation.memory);
		logicalDevice.free(texture.allocation.memory);
	}
	else {
		for (auto &pool : memoryPools) {
			// Wrong pool
			if (!pool.free(texture.allocation)) continue;

			// Deallocated
			prunePools();
			return;
		}
	}
}

}

#undef logicalDevice