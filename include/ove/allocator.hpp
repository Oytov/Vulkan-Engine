#ifndef ove_allocator_hpp
#define ove_allocator_hpp
#include <vector>

#include <vulkan/vulkan.hpp>

#include "oyt_Allocators.h"

namespace ove
{

namespace internal {
	/**
	 * @brief Singular chunk/block in the linked list
	 */
	struct Chunk {
		vk::DeviceSize offset;
		vk::DeviceSize size;
		bool occupied;
		Chunk *pNext = nullptr;
	};

	class Pool;

	/**
	 * @brief All required information for an allocation
	 */
	struct Allocation {
		struct PoolAllocationInfo {
			oyt_FreeListAllocation allocation;
			Pool *pAllocatedFrom;
		};

		vk::DeviceMemory deviceMemory = VK_NULL_HANDLE;
		void *hostPointer = nullptr;
		std::optional<PoolAllocationInfo> poolAllocation;

		/**
		 * @brief Return an unsuccessful allocation struct
		 */
		static constexpr Allocation unsuccessful(void) { return Allocation{}; }

		/**
		 * @brief Return a dedicated allocation struct
		 */
		static constexpr Allocation dedicated(vk::DeviceMemory deviceMemory, void *hostPointer) {
			return Allocation{deviceMemory, hostPointer, {}};
		}

		/**
		 * @brief Return a pool allocation struct
		 */
		static constexpr Allocation fromPool(
			vk::DeviceMemory deviceMemory,
			void *hostPointer,
			oyt_FreeListAllocation allocation,
			Pool *allocatedFrom
		) {
			return Allocation{deviceMemory, hostPointer, PoolAllocationInfo{allocation, allocatedFrom}};
		}

		/**
		 * @brief Explicit boolean cast for success checking
		 */
		explicit operator bool() const noexcept { return static_cast<bool>(deviceMemory); }

		/**
		 * @brief Whether the allocation is dedicated
		 */
		bool isDedicatedAllocation(void) const { return !poolAllocation.has_value(); }

		size_t getOffset(void) const {
			if (isDedicatedAllocation()) return 0;
			return poolAllocation.value().allocation.offset;
		}
	};

	// constexpr Allocation failedAllocation{};
	// public:
	// 	vk::DeviceMemory memory = VK_NULL_HANDLE;
	// 	vk::DeviceSize size = 0;
	// 	vk::DeviceSize offset = 0;
	// 	void *mappedPointer = nullptr;
	// 	uint32_t memoryTypeIndex = UINT32_MAX;
	// 	bool isDedicatedAllocation = true;
	// 	oyt_FreeListAllocation allocation;
	// 	/**
	// 	 * @brief Default constructor for failed state
	// 	 */
	// 	consteval Allocation() noexcept {}
	// 	/**
	// 	 * @brief Static factory for failed state
	// 	 */
	// 	static consteval Allocation createFailedAllocation() noexcept { return Allocation(); }
	// 	/**
	// 	 * @brief Static factory for dedicated allocation
	// 	 */
	// 	[[nodiscard]] static constexpr Allocation createDedicatedAllocation(
	// 		vk::DeviceMemory deviceMemory,
	// 		uint32_t memoryTypeIndex,
	// 		vk::DeviceSize allocationSize,
	// 		void *mappedPointer
	// 	) noexcept { return Allocation(true, deviceMemory, memoryTypeIndex, allocationSize, 0, mappedPointer); }
	// 	/**
	// 	 * @brief Static factory for allocation through a pool
	// 	 */
	// 	[[nodiscard]] static constexpr Allocation createPoolAllocation(
	// 		vk::DeviceMemory deviceMemory,
	// 		uint32_t memoryTypeIndex,
	// 		vk::DeviceSize allocationSize,
	// 		vk::DeviceSize memoryOffset,
	// 		void *mappedPointer
	// 	) noexcept { return Allocation(false, deviceMemory, memoryTypeIndex, allocationSize, memoryOffset, mappedPointer); }
	// 	/**
	// 	 * @brief Whether the allocation is successful
	// 	 */
	// 	bool successful() const noexcept { return memory != VK_NULL_HANDLE; }
	// 	/**
	// 	 * @brief Whether this allocation is host mapped
	// 	 */
	// 	bool hostMapped() const noexcept { return mappedPointer != nullptr; }
	// private:
	// 	constexpr Allocation(
	// 		bool isDedicatedAllocation,
	// 		vk::DeviceMemory deviceMemory,
	// 		uint32_t memoryTypeIndex,
	// 		vk::DeviceSize allocationSize,
	// 		vk::DeviceSize memoryOffset,
	// 		void *mappedPointer
	// 	) noexcept {
	// 		this->isDedicatedAllocation = isDedicatedAllocation;
	// 		this->memory = deviceMemory;
	// 		this->memoryTypeIndex = memoryTypeIndex;
	// 		this->size = allocationSize;
	// 		this->offset = memoryOffset;
	// 		this->mappedPointer = mappedPointer;
	// 	}

	/**
	 * @brief Allocates memory for a dedicated allocation
	 *
	 * @param[in]	resource					Buffer or Image to which the allocation will be bound to
	 * @param[in]	memoryRequirements			Memory requirement struct
	 * @param[in]	memoryProperties			Required memory property flags
	 * @param[in]	optionalMemoryProperties	Optional memory property flags
	 * @param[in]	logThroughAllocator			Verbose logging behavior
	 *
	 * @return internal::Allocation struct
	 */
	[[nodiscard]] Allocation allocateDedicatedAllocation(
		const std::variant<vk::Buffer, vk::Image> &resource,
		const vk::MemoryRequirements &memoryRequirements,
		vk::MemoryPropertyFlags memoryProperties,
		vk::MemoryPropertyFlags optionalMemoryProperties,
		bool logThroughAllocator = false
	) noexcept;

	/**
	 * @brief Frees a dedicated allocation
	 *
	 * @param[in]	allocation	Dedicated allocation to free
	 */
	void freeDedicatedAllocation(const Allocation &allocation) noexcept;

	/**
	 * @brief Singular memory pool, uses an implicit list allocator
	 */
	class Pool {
	public:
		/**
		 * @brief Pool constructor
		 *
		 * @param[in]	size			Total memory size of the pool
		 * @param[in]	memoryTypeIndex	The memory type to create the pool with
		 */
		Pool(vk::DeviceSize size, uint32_t memoryTypeIndex);

		/**
		 * @brief Destructor
		 */
		~Pool() { destroy(); }

		// Delete copy operators for RAII
		Pool(const Pool&) = delete;
		Pool& operator=(const Pool&) = delete;

		// Move constructor
		Pool(Pool &&other) noexcept { move(other); }

		// Move assignment
		Pool& operator=(Pool&& other);

		/**
		 * @brief Checks whether the pool is suitable to allocate from
		 *
		 * @param[in]	memoryTypeBits		Valid memory type indices
		 * @param[in]	memoryProperties	Required memory properties
		 *
		 * @return Suitability of the pool
		 */
		[[nodiscard]] bool validMemoryType(uint32_t memoryTypeBits, vk::MemoryPropertyFlags memoryProperties) const;

		/**
		 * @brief Allocates from this pool
		 *
		 * @param[in]	allocationSize	Size required
		 * @param[in]	alignment		Alignment required
		 *
		 * @return Allocation details
		 */
		[[nodiscard]] Allocation allocate(vk::DeviceSize allocationSize, vk::DeviceSize alignment);

		/**
		 * @brief Frees an allocation from the pool
		 *
		 * @param[in]	allocation	Allocation details
		 */
		void free(const oyt_FreeListAllocation &allocation);

		/**
		 * @brief Returns the total free space (bytes) in the pool, may be fragmented
		 */
		vk::DeviceSize getFreeSize(void) const noexcept { return freeSize; }

		/**
		 * @brief Is the pool empty or not
		 */
		bool isEmpty(void) const noexcept { return freeSize == poolSize; }

	private:
		vk::DeviceSize poolSize, freeSize;
		uint32_t memoryIndex;
		vk::MemoryPropertyFlags memoryFlags;
		vk::DeviceMemory memory = VK_NULL_HANDLE;
		// Chunk *pHead = nullptr;
		void *ptr = nullptr;

		oyt_FreeListAllocator *allocator = NULL;

		void move(Pool &other) noexcept;
		void destroy(void) noexcept;
	};
}


/**
 * @brief Contains many Pools. Not thread safe
 */
class Allocator {
public:
	static constexpr vk::DeviceSize defaultPoolSize = 64 << 20;

	/**
	 * @brief Allocator constructor.
	 *
	 * @param[in]	listenToDedicatedPreference		Whether the allocator should listen to a dedicated allocation preference
	 * @param[in]	poolSize						Size of each of the pools the allocator will create
	 * @param[in]	dedicatedAllocationThreshold	Allocations above this size will be dedicated allocations (50% by default)
	 * @param[in]	maximumAllowedEmptyPools		The maximum number of empty pools the allocator can own, to speed up future allocations
	 */
	Allocator(
		bool listenToDedicatedPreference = true,
		vk::DeviceSize poolSize = defaultPoolSize,
		float dedicatedAllocationThreshold = 0.5f,
		size_t maximumAllowedEmptyPools = 1
	) :
		listenToDedicatedPreference(listenToDedicatedPreference),
		poolSize(poolSize),
		dedicatedAllocationThreshold(poolSize * dedicatedAllocationThreshold),
		maximumAllowedEmptyPools(maximumAllowedEmptyPools)
	{}

	/**
	 * @brief Destructs an allocator.
	 */
	~Allocator() = default;

	// Delete copy operators for RAII
	Allocator(const Allocator&) = delete;
	Allocator& operator=(const Allocator&) = delete;

	/**
	 * @brief Allocates memory
	 *
	 * @param[in]	resource					Buffer or Image to which the allocation will be bound to
	 * @param[in]	memoryProperties			Required memory property flags
	 * @param[in]	optionalMemoryProperties	Optional memory property flags
	 *
	 * @return internal::Allocation struct
	 */
	internal::Allocation allocate(
		const std::variant<vk::Buffer, vk::Image> &resource,
		vk::MemoryPropertyFlags memoryProperties,
		vk::MemoryPropertyFlags optionalMemoryProperties
	) noexcept;

	/**
	 * @brief Frees a dedicated allocation.
	 *
	 * @param[in]	allocation	Allocation to free
	 */
	void free(const internal::Allocation &allocation) noexcept;

private:
	const bool listenToDedicatedPreference;
	const vk::DeviceSize poolSize;
	const vk::DeviceSize dedicatedAllocationThreshold;
	const size_t maximumAllowedEmptyPools;

	std::vector<internal::Pool> memoryPools;

	/**
	 * @brief If more than 'maximumAllowedEmptyPools' empty pools exist, then one pool is destroyed
	 *
	 * @return Whether a pool was destroyed or not.
	 */
	bool prunePools(void);

	/**
	 * @brief Satisfies the allocation request with one of the owned pools
	 *
	 * @param[in]	memoryRequirements		Memory requirement struct
	 * @param[in]	memoryProperties		Memory property flags
	 *
	 * @return Allocation details struct
	 */
	internal::Allocation allocateWithinPools(
		const vk::MemoryRequirements &memoryRequirements,
		vk::MemoryPropertyFlags memoryProperties
	);
};

}

#endif // ove_allocator_hpp