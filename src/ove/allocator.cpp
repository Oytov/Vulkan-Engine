#include <bit>

#define OYT_ALLOCATORS_IMPLEMENTATION
#include "oyt_Allocators.h"
#undef OYT_ALLOCATORS_IMPLEMENTATION

#include "ove/Allocator.hpp"
#include "ove/Device.hpp"
#include "ove/Internal/Internal.hpp"

#include "OytovSimpleLogging.hpp"
#include "OutputStreamUtils.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{

namespace internal
{
	/**
	 * @brief Find suitable memory type index
	 *
	 * @param[in]	memoryTypeBits				Bitmask of valid memory type indices
	 * @param[in]	memoryProperties			Required memory properties
	 * @param[in]	optionalMemoryProperties	Optional memory properties
	 *
	 * @return memory type index
	 */
	static uint32_t findMemoryTypeIndex(
		uint32_t memoryTypeBits,
		vk::MemoryPropertyFlags memoryProperties,
		vk::MemoryPropertyFlags optionalMemoryProperties
	) noexcept {
		const vk::PhysicalDeviceMemoryProperties memProps = global::pDevice->getPhysicalDevice().getMemoryProperties();

		int bestScore = -1;
		uint32_t bestIdx = UINT32_MAX;

		for (uint32_t index = 0; index < memProps.memoryTypeCount; index++) {
			const auto memoryTypePropertyFlags = memProps.memoryTypes[index].propertyFlags;
			
			const bool isValidIndex = (1u << index) & memoryTypeBits;
			const bool hasRequiredProperties = (memoryProperties & memoryTypePropertyFlags) == memoryProperties;

			if (!isValidIndex || !hasRequiredProperties)
				continue;

			const int score = std::popcount(static_cast<uint32_t>(optionalMemoryProperties & memoryTypePropertyFlags));

			if (score > bestScore) {
				bestIdx = index;
				bestScore = score;
			}
		}

		if (bestScore < 0) {
			oslError << "Failed to find a memory type that satisfies"
				<< " memoryTypeBits: " << memoryTypeBits
				<< " and memoryProperties: " << vk::to_string(memoryProperties);
		}

		return bestIdx;
	}

	Allocation allocateDedicatedAllocation(
		const std::variant<vk::Buffer, vk::Image> &resource,
		const vk::MemoryRequirements &memoryRequirements,
		vk::MemoryPropertyFlags memoryProperties,
		vk::MemoryPropertyFlags optionalMemoryProperties,
		bool logThroughAllocator
	) noexcept {
		uint32_t memoryTypeIndex = internal::findMemoryTypeIndex(memoryRequirements.memoryTypeBits, memoryProperties, optionalMemoryProperties);
		if (memoryTypeIndex == UINT32_MAX) {
			return Allocation::unsuccessful();
		}

		vk::MemoryDedicatedAllocateInfo dedicatedAllocInfo{};
		if (std::holds_alternative<vk::Buffer>(resource))
			dedicatedAllocInfo.setBuffer(std::get<vk::Buffer>(resource));
		else 
			dedicatedAllocInfo.setImage(std::get<vk::Image>(resource));

		vk::DeviceMemory dedicatedMemory = logicalDevice.allocateMemory(
			{ memoryRequirements.size, memoryTypeIndex, &dedicatedAllocInfo },
			vulkanAllocator
		);

		void *mappedPointer = nullptr;
		if (memoryProperties & vk::MemoryPropertyFlagBits::eHostVisible) {
			mappedPointer = logicalDevice.mapMemory(dedicatedMemory, 0, vk::WholeSize);
		}

		if (logThroughAllocator) {
			oslVerbose << "Dedicated allocation through an Allocator; size: " << Size(memoryRequirements.size) << "; memoryTypeIndex: " << memoryTypeIndex;
		}
		else {
			oslVerbose << "Dedicated allocation; size: " << Size(memoryRequirements.size) << "; memoryTypeIndex: " << memoryTypeIndex;
		}

		return Allocation::dedicated(dedicatedMemory, mappedPointer);
	}

	void freeDedicatedAllocation(const Allocation &allocation) noexcept {
		if (!allocation.isDedicatedAllocation()) return;

		if (allocation.hostPointer) logicalDevice.unmapMemory(allocation.deviceMemory);
		logicalDevice.freeMemory(allocation.deviceMemory, vulkanAllocator);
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
		}

		// todo: let user choose
		allocator = oyt_FreeListAllocator_create(size, OYT_FREE_LIST_ALLOCATION_STRATEGY_FIRST_FIT);
	}

	void Pool::move(Pool &other) noexcept {
		OVE_MOVE_HELPER(memory);

		poolSize = other.poolSize;
		freeSize = other.freeSize;
		memoryIndex = other.memoryIndex;
		memoryFlags = other.memoryFlags;	
		ptr = other.ptr; other.ptr = NULL;

		allocator = other.allocator; other.allocator = nullptr;
	}

	void Pool::destroy(void) noexcept {
		if (ptr != nullptr) {
			logicalDevice.unmapMemory(memory);
			ptr = nullptr;
		}

		OVE_DESTROY_HELPER(memory, freeMemory);

		oyt_FreeListAllocator_destroy(allocator);
		allocator = NULL;
	}

	Pool& Pool::operator=(Pool&& other) { OVE_MOVE_ASSIGNMENT_HELPER();	}

	bool Pool::validMemoryType(uint32_t memoryTypeBits, vk::MemoryPropertyFlags memoryProperties) const {
		return ((1u << memoryIndex) & memoryTypeBits) && ((memoryFlags & memoryProperties) == memoryProperties);
	}

	Allocation Pool::allocate(vk::DeviceSize allocationSize, vk::DeviceSize alignment) {
		auto allocation = oyt_FreeListAllocator_alloc(allocator, allocationSize, alignment);
		if (!OYT_IS_FREE_LIST_ALLOCATION_VALID(allocation)) {
			return Allocation::unsuccessful();
		}

		return Allocation::fromPool(
			memory,
			(ptr == nullptr) ? nullptr : (static_cast<char*>(ptr) + allocation.offset),
			allocation,
			this
		);
	}

	void Pool::free(const oyt_FreeListAllocation &allocation) {
		oyt_FreeListAllocator_free(allocator, allocation);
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
	const vk::MemoryRequirements &memoryRequirements,
	vk::MemoryPropertyFlags memoryProperties
) {
	for (size_t idx = 0; idx < memoryPools.size(); idx++) {
		auto &pool = memoryPools[idx];

		// Pool isn't the valid memory type
		if (!pool.validMemoryType(memoryRequirements.memoryTypeBits, memoryProperties)) continue;

		internal::Allocation allocation = pool.allocate(memoryRequirements.size, memoryRequirements.alignment);

		// Unable to allocate within this pool
		if (!allocation) continue;

		// Successful allocation
		oslVerbose << "Pool[" << idx << "]; size: " << Size(memoryRequirements.size) << "; poolOffset: " << allocation.getOffset();
		return allocation;
	}

	return internal::Allocation::unsuccessful();
}

internal::Allocation Allocator::allocate(
	const std::variant<vk::Buffer, vk::Image> &resource,
	vk::MemoryPropertyFlags memoryProperties,
	vk::MemoryPropertyFlags optionalMemoryProperties
) noexcept {
	vk::MemoryDedicatedRequirements dedicatedRequirements{};
	vk::MemoryRequirements2 memoryRequirements2{ {}, &dedicatedRequirements };
	vk::MemoryRequirements &memoryRequirements = memoryRequirements2.memoryRequirements;

	if (std::holds_alternative<vk::Buffer>(resource)) {
		vk::BufferMemoryRequirementsInfo2 bufferMemoryRequirements = { std::get<vk::Buffer>(resource) };
		logicalDevice.getBufferMemoryRequirements2(&bufferMemoryRequirements, &memoryRequirements2);
	}
	else {
		vk::ImageMemoryRequirementsInfo2 imageMemoryRequirements = { std::get<vk::Image>(resource) };
		logicalDevice.getImageMemoryRequirements2(&imageMemoryRequirements, &memoryRequirements2);
	}

	// Dedicated allocation
	if (
		memoryRequirements.size > dedicatedAllocationThreshold ||
		dedicatedRequirements.requiresDedicatedAllocation ||
		(listenToDedicatedPreference && dedicatedRequirements.prefersDedicatedAllocation)
	) {
		return internal::allocateDedicatedAllocation(resource, memoryRequirements, memoryProperties, optionalMemoryProperties, true);
	}

	// Pool allocation
	else {
		auto allocation = allocateWithinPools(memoryRequirements, memoryProperties);
		if (allocation) {
			return allocation;
		}

		// Create new pool
		uint32_t memoryTypeIndex = internal::findMemoryTypeIndex(memoryRequirements.memoryTypeBits, memoryProperties, {});
		if (memoryTypeIndex == UINT32_MAX) {
			return internal::Allocation::unsuccessful();
		}
		memoryPools.emplace_back(poolSize, memoryTypeIndex);
		oslVerbose << "Pool[" << memoryPools.size() - 1 << "] created; memoryTypeIndex: " << memoryTypeIndex;

		// Try allocating again
		allocation = allocateWithinPools(memoryRequirements, memoryProperties);
		if (!allocation) {
			oslFatal << "[YOU SHOULD NEVER BE ABLE TO READ THIS] "
				<< "Failed to allocate after creating a new pool."
				<< " allocationSize: " << Size(memoryRequirements.size)
				<< "; poolSize: " << Size(poolSize);
			return internal::Allocation::unsuccessful();
		}

		return allocation;
	}
}

void Allocator::free(const internal::Allocation &allocation) noexcept {
	if (allocation.isDedicatedAllocation()) {
		internal::freeDedicatedAllocation(allocation);
		return;
	}

	allocation.poolAllocation->pAllocatedFrom->free(allocation.poolAllocation->allocation);
	prunePools();
}

}