#include "ove/allocator.hpp"
#include "ove/device.hpp"
#include "ove/common.hpp"

#include "OytovSimpleLogging.hpp"

#include <vulkan/vulkan.hpp>


#define logicalDevice (global::pDevice->getLogicalDevice())

namespace ove
{

namespace internal {
	static uint32_t findMemoryTypeIndex(vk::MemoryPropertyFlags memoryFlags, uint32_t memoryTypeBits) {
		vk::PhysicalDeviceMemoryProperties memProps = global::pDevice->getPhysicalDevice().getMemoryProperties();

		for (size_t index = 0; index < memProps.memoryTypeCount; index++) {
			auto memoryTypePropertyFlags = memProps.memoryTypes[index].propertyFlags;
			if ( ((memoryFlags & memoryTypePropertyFlags) == memoryFlags) && ((1u << index) & memoryTypeBits) ) {
				return index;
			}
		}

		return UINT32_MAX;
	}


	static void mergeChunks(Chunk *a, Chunk *b) {
		// Null or occupied chunk present
		if (a == nullptr || b == nullptr || a->occupied || b->occupied) return;

		// Chunks arent contiguous 
		if (a->offset + a->size != b->offset) {
			oslError << "Non contiguous chunks";
			return;
		}

		a->size += b->size;
		a->pNext = b->pNext;

		delete b;
	}


	void Pool::destruct(void) {
		if (ptr != nullptr) {
			logicalDevice.unmapMemory(memory);
			ptr = nullptr;
		}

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


	Pool::Pool(vk::DeviceSize size, uint32_t memoryTypeIndex) : poolSize(size), freeSize(size), memoryIndex(memoryTypeIndex) {
		vk::PhysicalDeviceMemoryProperties memProps = global::pDevice->getPhysicalDevice().getMemoryProperties();
		memoryFlags = memProps.memoryTypes[memoryTypeIndex].propertyFlags;

		memory = logicalDevice.allocateMemory({size, memoryTypeIndex}, vulkanAllocator);
		if (memory == VK_NULL_HANDLE) {
			oslError << "Device memory allocation failed in call Pool::Pool(" << size << ", " << memoryTypeIndex << ')';
			throw std::runtime_error("Device memory allocation failed");
		}

		if (memoryFlags & vk::MemoryPropertyFlagBits::eHostVisible) {
			ptr = logicalDevice.mapMemory(memory, 0, vk::WholeSize);
			oslDebug << "Pool memory mapped to " << ptr;
		}

		pHead = new Chunk(0, size, false, nullptr);
	}


	Pool::~Pool() {
		destruct();
	}


	bool Pool::validMemoryType(uint32_t memoryTypeBits, vk::MemoryPropertyFlags memoryPropertyFlags) const {
		return ((1u << memoryIndex) & memoryTypeBits) && ( (memoryFlags & memoryPropertyFlags) == memoryPropertyFlags );
	}


	Allocation Pool::allocate(vk::DeviceSize allocationSize, vk::DeviceSize alignment) {
		if (allocationSize > freeSize) return failedPoolAllocationResult;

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
			return failedPoolAllocationResult;
		}

		// Found chunk of exact size
		if (stepper->size == totalSize) {
			stepper->occupied = true;
			freeSize -= totalSize;
			
			vk::DeviceSize offset = stepper->offset + padSize;
			void *hostPtr = (ptr == nullptr) ? nullptr : (static_cast<char*>(ptr) + offset);
			return {false, memory, allocationSize, offset, hostPtr};
		}

		// Found chunk that is larger than the required size
		else {
			Chunk *newChunk = new Chunk(stepper->offset, totalSize, true, stepper);
			*pPreviousPNext = newChunk;
			
			stepper->offset += totalSize;
			stepper->size -= totalSize;
			freeSize -= totalSize;

			vk::DeviceSize offset = stepper->offset - totalSize + padSize;
			void *hostPtr = (ptr == nullptr) ? nullptr : (static_cast<char*>(ptr) + offset);
			return {false, memory, allocationSize, offset, hostPtr};
		}
	}


	bool Pool::free(const Allocation &allocation) {
		if (this->memory != allocation.getMemory()) return false;

		for (Chunk *stepper = pHead, *previous = nullptr; stepper != nullptr; previous = stepper, stepper = stepper->pNext) {
			if (stepper->offset <= allocation.getMemoryOffset() && allocation.getMemoryOffset() < stepper->offset + stepper->size) {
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
		if (!allocation.successful()) continue;

		// Successful allocation
		return allocation;
	}

	return internal::failedPoolAllocationResult;
}



Allocator::~Allocator() {
	for (auto &buffer : buffers) {
		logicalDevice.destroyBuffer(buffer, vulkanAllocator);
	}

	for (auto &image : images) {
		logicalDevice.destroyImage(image, vulkanAllocator);
	}

	for (auto &view : views) {
		logicalDevice.destroyImageView(view, vulkanAllocator);
	}

	for (auto &dedicatedAllocation : dedicatedAllocations) {
		logicalDevice.freeMemory(dedicatedAllocation, vulkanAllocator);
	}
}

// TODO: a lot of similar code in the following functions


Buffer Allocator::allocateBuffer(
	vk::DeviceSize size,
	vk::BufferUsageFlags bufferUsage,
	vk::MemoryPropertyFlags memoryFlags,
	bool forceDedicatedAllocation
) {
	std::lock_guard<std::mutex> lock(mtx);

	vk::Buffer buffer;
	vk::MemoryRequirements memoryRequirements;

	{// Create buffer
	const uint32_t *pQueueFamilyIndices;
	uint32_t queueFamilyIndexCount;
	vk::SharingMode sharingMode = global::pDevice->getGPUResourceSharingMode(&queueFamilyIndexCount, &pQueueFamilyIndices);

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
		
		void *ptr = nullptr;
		if (memoryFlags & vk::MemoryPropertyFlagBits::eHostVisible) {
			ptr = logicalDevice.mapMemory(dedicatedMemory, 0, vk::WholeSize);
		}

		return {buffer, {true, dedicatedMemory, size, 0, ptr}};
	}
	}

	{// Allocate within existing pools or a new pool if not enough memory
	auto allocation = allocateWithinPools(memoryRequirements.size, memoryRequirements.alignment, memoryRequirements.memoryTypeBits, memoryFlags);
	if (allocation.successful()) {
		logicalDevice.bindBufferMemory(buffer, allocation.getMemory(), allocation.getMemoryOffset());
		return {buffer, allocation};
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

		logicalDevice.bindBufferMemory(buffer, allocation.getMemory(), allocation.getMemoryOffset());
		return {buffer, allocation};
	}
	}
}


Texture Allocator::allocateTexture(
	vk::ImageType imageType,
	vk::Format format,
	vk::Extent3D dimensions,
	vk::SampleCountFlagBits samples,
	vk::ImageTiling imageTiling,
	vk::ImageUsageFlags imageUsage,

	vk::ImageAspectFlags imageViewAspectFlags,

	vk::MemoryPropertyFlags memoryFlags,
	bool forceDedicatedAllocation
) {
	std::lock_guard<std::mutex> lock(mtx);

	vk::Image image;
	vk::ImageView view;
	vk::MemoryRequirements memoryRequirements;

	{// Create image
	const uint32_t *pQueueFamilyIndices;
	uint32_t queueFamilyIndexCount;
	vk::SharingMode sharingMode = global::pDevice->getGPUResourceSharingMode(&queueFamilyIndexCount, &pQueueFamilyIndices);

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
		/* TODO: */	1, 1,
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

	vk::ImageViewCreateInfo imageViewCreateInfo;
	{// Create view
	vk::ImageViewType viewType;
	switch (imageType) {
	case vk::ImageType::e1D:
		viewType = vk::ImageViewType::e1D;
		break;
	case vk::ImageType::e2D:
		viewType = vk::ImageViewType::e2D;
		break;
	case vk::ImageType::e3D:
		viewType = vk::ImageViewType::e3D;
		break;
	}
	
	imageViewCreateInfo = {
		{},
		image,
		viewType,
		format,
		{},		// TODO: maybe user supplied value?
		{		// TODO:
			imageViewAspectFlags,
			0, 1,
			0, 1
		}
	};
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
		
		view = logicalDevice.createImageView(imageViewCreateInfo, vulkanAllocator);
		views.insert(view);

		void *ptr = nullptr;
		if (memoryFlags & vk::MemoryPropertyFlagBits::eHostVisible) {
			ptr = logicalDevice.mapMemory(dedicatedMemory, 0, vk::WholeSize);
		}
		
		return {image, view, {true, dedicatedMemory, memoryRequirements.size, 0, ptr}};
	}
	}

	{// Allocate within existing pools or a new pool if not enough memory
	auto allocation = allocateWithinPools(memoryRequirements.size, memoryRequirements.alignment, memoryRequirements.memoryTypeBits, memoryFlags);
	if (allocation.successful()) {
		logicalDevice.bindImageMemory(image, allocation.getMemory(), allocation.getMemoryOffset());
		view = logicalDevice.createImageView(imageViewCreateInfo, vulkanAllocator);
		views.insert(view);
		return {image, view, allocation};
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

		logicalDevice.bindImageMemory(image, allocation.getMemory(), allocation.getMemoryOffset());
		view = logicalDevice.createImageView(imageViewCreateInfo, vulkanAllocator);
		views.insert(view);
		return {image, view, allocation};
	}
	}
}

// TODO: pruning activation code can be a bit better, doesnt matter tbf, but yea


void Allocator::freeBuffer(Buffer &buffer) {
	std::lock_guard<std::mutex> lock(mtx);

	// Unmap memory
	if (buffer.isDedicatedAllocation() && buffer.isMapped()) {
		logicalDevice.unmapMemory(buffer.getMemory());
		// buffer.allocation.ptr = nullptr; // TODO
	}

	buffers.erase(buffer.getBuffer());
	logicalDevice.destroyBuffer(buffer.getBuffer(), vulkanAllocator);
	// buffer.buffer = VK_NULL_HANDLE;	TODO

	if (buffer.isDedicatedAllocation()) {
		dedicatedAllocations.erase(buffer.getMemory());
		logicalDevice.free(buffer.getMemory());
	}
	else {
		for (auto &pool : memoryPools) {
			// Wrong pool
			if (!pool.free(buffer.getAllocation())) continue;

			// Deallocated
			prunePools();
			return;
		}
	}
}


void Allocator::freeTexture(Texture &texture) {
	std::lock_guard<std::mutex> lock(mtx);

	// Unmap memory
	if (texture.isDedicatedAllocation() && texture.isMapped()) {
		logicalDevice.unmapMemory(texture.getMemory());
		// buffer.allocation.ptr = nullptr; TODO
	}

	images.erase(texture.getImage());
	logicalDevice.destroyImage(texture.getImage(), vulkanAllocator);
	// buffer.buffer = VK_NULL_HANDLE;	TODO

	views.erase(texture.getView());
	logicalDevice.destroyImageView(texture.getView(), vulkanAllocator);

	if (texture.isDedicatedAllocation()) {
		dedicatedAllocations.erase(texture.getMemory());
		logicalDevice.free(texture.getMemory());
	}
	else {
		for (auto &pool : memoryPools) {
			// Wrong pool
			if (!pool.free(texture.getAllocation())) continue;

			// Deallocated
			prunePools();
			return;
		}
	}
}

}

#undef logicalDevice