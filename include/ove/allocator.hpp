#ifndef ove_allocator_hpp
#define ove_allocator_hpp
#include <vector>

#include <vulkan/vulkan.hpp>

#define OVE_DEFAULT_POOL_SIZE (256 * 1024 * 1024)

namespace ove
{

namespace internal {
	/**
	 * @brief Singular chunk/block in the linked list
	 */
	struct Chunk {
		vk::DeviceSize offset, size;
		bool occupied;
		Chunk *pNext;

		Chunk(vk::DeviceSize offset, vk::DeviceSize size, bool occupied, Chunk *pNext) noexcept : offset(offset), size(size), occupied(occupied), pNext(pNext) {}
	};

	/**
	 * @brief All required information for an allocation
	 */
	struct Allocation {
	public:
		bool isDedicatedAllocation = true;
		vk::DeviceMemory memory = VK_NULL_HANDLE;
		vk::DeviceSize size = 0;
		vk::DeviceSize offset = 0;
		void *mappedPointer = nullptr;

		/**
		 * @brief Default constructor for failed state
		 */
		Allocation() noexcept {}

		/**
		 * @brief Static factory for failed state
		 */
		static Allocation createFailedAllocation() noexcept { return Allocation(); }

		/**
		 * @brief Static factory for dedicated allocation
		 */
		static Allocation createDedicatedAllocation(
			vk::DeviceMemory deviceMemory,
			vk::DeviceSize allocationSize,
			vk::DeviceSize memoryOffset,
			void *mappedPointer
		) noexcept {
			return Allocation(true, deviceMemory, allocationSize, memoryOffset, mappedPointer);
		}

		/**
		 * @brief Static factory for allocation through a pool
		 */
		static Allocation createPoolAllocation(
			vk::DeviceMemory deviceMemory,
			vk::DeviceSize allocationSize,
			vk::DeviceSize memoryOffset,
			void *mappedPointer
		) noexcept {
			return Allocation(false, deviceMemory, allocationSize, memoryOffset, mappedPointer);
		}

		/**
		 * @brief Whether the allocation is successful
		 */
		bool successful() const noexcept { return memory != VK_NULL_HANDLE; }

		/**
		 * @brief Whether this allocation is host mapped
		 */
		bool hostMapped() const noexcept { return mappedPointer != nullptr; }

	private:
		Allocation(
			bool isDedicatedAllocation,
			vk::DeviceMemory deviceMemory,
			vk::DeviceSize allocationSize,
			vk::DeviceSize memoryOffset,
			void *mappedPointer
		) noexcept {
			this->isDedicatedAllocation = isDedicatedAllocation;
			this->memory = deviceMemory;
			this->size = allocationSize;
			this->offset = memoryOffset;
			this->mappedPointer = mappedPointer;
		}
	};

	/**
	 * @brief Allocates memory for a dedicated allocation.
	 *
	 * @param[in]	memoryRequirements		Memory requirement struct
	 * @param[in]	memoryProperties		Memory property flags
	 *
	 * @return internal::Allocation struct
	 */
	Allocation allocateDedicatedAllocation(
		const vk::MemoryRequirements &memoryRequirements,
		vk::MemoryPropertyFlags memoryProperties
	) noexcept;

	/**
	 * @brief Frees a dedicated allocation.
	 *
	 * @param[in]	allocation	Allocation to free
	 */
	void freeDedicatedAllocation(const Allocation &allocation) noexcept;

	/**
	 * @brief Singular memory pool, uses a implicit list allocator.
	 */
	class Pool {
	private:
		vk::DeviceSize poolSize, freeSize;
		uint32_t memoryIndex;
		vk::MemoryPropertyFlags memoryFlags;
		vk::DeviceMemory memory = VK_NULL_HANDLE;
		Chunk *pHead = nullptr;
		void *ptr = nullptr;

		/**
		 * @brief Destructs a pool, separate function because of the requirement of a move assignment.
		 */
		void destruct(void);

	public:
		/**
		 * @brief Pool constructor.
		 *
		 * @param[in]	size			Total memory size of the pool
		 * @param[in]	memoryTypeIndex	The memory type to create the pool with
		 */
		Pool(vk::DeviceSize size, uint32_t memoryTypeIndex);

		/**
		 * @brief Official pool destructor, calls Pool::destruct().
		 */
		~Pool();

		// Delete copy operators for RAII
		Pool(const Pool&) = delete;
		Pool& operator=(const Pool&) = delete;

		// Move constructor
		Pool(Pool &&other) {
			this->poolSize = other.poolSize;
			this->freeSize = other.freeSize;
			this->memoryIndex = other.memoryIndex;
			this->memoryFlags = other.memoryFlags;
			this->memory = other.memory;
			this->pHead = other.pHead;
			this->ptr = other.ptr;

			other.memory = nullptr;
			other.pHead = nullptr;
			other.ptr = nullptr;
		}

		// Move assignment		todo: i dont like this
		Pool& operator=(Pool&& other) {
			if (this == &other) return *this;
			destruct();
			this->poolSize = other.poolSize;
			this->freeSize = other.freeSize;
			this->memoryIndex = other.memoryIndex;
			this->memoryFlags = other.memoryFlags;
			this->memory = other.memory;
			this->pHead = other.pHead;
			this->ptr = other.ptr;
			other.memory = nullptr;
			other.pHead = nullptr;
			other.ptr = nullptr;
			return *this;
		}

		/**
		 * @brief Checks whether the pool is suitable to allocate from.
		 *
		 * @param[in]	memoryTypeBits		Valid memory type indices
		 * @param[in]	memoryProperties	Required memory properties
		 *
		 * @return Suitability of the pool
		 */
		bool validMemoryType(uint32_t memoryTypeBits, vk::MemoryPropertyFlags memoryProperties) const;

		/**
		 * @brief Allocates from this pool.
		 *
		 * @param[in]	allocationSize	Size required
		 * @param[in]	alignment		Alignment required
		 *
		 * @return Allocation details
		 */
		Allocation allocate(vk::DeviceSize allocationSize, vk::DeviceSize alignment);

		/**
		 * @brief Frees an allocation from the pool.
		 *
		 * @param[in]	allocation	Allocation details
		 *
		 * @return Whether a de-allocation occurred in the pool
		 */
		bool free(const Allocation &allocation);

		/**
		 * @brief Gets the total free space in the pool, may be fragmented.
		 *
		 * @return Free space in bytes
		 */
		vk::DeviceSize getFreeSize(void) const {return freeSize;}

		/**
		 * @brief Is the pool empty or not.
		 *
		 * @return Boolean result
		 */
		bool isEmpty(void) const {return freeSize == poolSize;}
	};
}

/**
 * @brief Contains many Pools. Not thread safe
 */
class Allocator {
public:
	/**
	 * @brief Allocator constructor.
	 *
	 * @param[in]	poolSize						Size of each of the pools the allocator will create
	 * @param[in]	dedicatedAllocationThreshold	Allocations above this size will be dedicated allocations (50% by default)
	 * @param[in]	maximumAllowedEmptyPools		The maximum number of empty pools the allocator can own, to speed up future allocations
	 */
	Allocator(
		vk::DeviceSize poolSize = OVE_DEFAULT_POOL_SIZE,
		vk::DeviceSize dedicatedAllocationThreshold = OVE_DEFAULT_POOL_SIZE * 0.5,
		size_t maximumAllowedEmptyPools = 1
	) : poolSize(poolSize), dedicatedAllocationThreshold(dedicatedAllocationThreshold), maximumAllowedEmptyPools(maximumAllowedEmptyPools) {};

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
	 * @param[in]	memoryRequirements		Memory requirement struct
	 * @param[in]	memoryProperties		Memory property flags
	 *
	 * @return internal::Allocation struct
	 */
	internal::Allocation allocate(
		const vk::MemoryRequirements &memoryRequirements,
		vk::MemoryPropertyFlags memoryProperties
	) noexcept;

	/**
	 * @brief Frees a dedicated allocation.
	 *
	 * @param[in]	allocation	Allocation to free
	 */
	void free(const internal::Allocation &allocation) noexcept;

private:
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