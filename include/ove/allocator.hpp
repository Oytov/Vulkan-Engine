#ifndef ove_allocator_hpp
#define ove_allocator_hpp
#include <mutex>
#include <vector>
#include <set>

#include <vulkan/vulkan.hpp>

#ifndef OVE_DEFAULT_POOL_SIZE
#define OVE_DEFAULT_POOL_SIZE (256 * 1024 * 1024)
#endif // OVE_DEFAULT_POOL_SIZE

namespace ove
{
//

namespace internal {
	/**
	 * @brief Singular chunk/block in the linked list.
	 */
	struct Chunk {
		vk::DeviceSize offset, size;
		bool occupied;					// Todo: wasting 7 bytes
		Chunk *pNext;

		Chunk(vk::DeviceSize offset, vk::DeviceSize size, bool occupied, Chunk *pNext) : offset(offset), size(size), occupied(occupied), pNext(pNext) {}
	};

	/**
	 * @brief All required information for an allocation.
	 */
	class Allocation {
	private:
		bool dedicatedAllocation = false;
		vk::DeviceMemory memory = VK_NULL_HANDLE;
		vk::DeviceSize size = 0, offset = 0;
		void *ptr = nullptr;
	
	public:
		constexpr Allocation(
			bool dedicatedAllocation,
			vk::DeviceMemory memory,
			vk::DeviceSize size,
			vk::DeviceSize offset,
			void *ptr
		) : dedicatedAllocation(dedicatedAllocation), memory(memory), size(size), offset(offset), ptr(ptr) {}

		constexpr Allocation(void) {}

		const Allocation &getAllocation(void) const {
			return *this;
		}

		bool successful(void) const {return memory != VK_NULL_HANDLE;}

		bool isDedicatedAllocation(void) const {return dedicatedAllocation;}
		vk::DeviceMemory getMemory(void) const {return memory;}
		vk::DeviceSize getSize(void) const {return size;}
		vk::DeviceSize getMemoryOffset(void) const {return offset;}
		bool isMapped(void) const {return ptr != nullptr;}
		void *getMappedPointer(void) const {return ptr;}
	};

	static constexpr Allocation failedPoolAllocationResult{false, VK_NULL_HANDLE, 0, 0, nullptr};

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

		// Move assignment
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
		 * @param[in]	memoryPropertyFlags	Required memory properties
		 *
		 * @return Suitability of the pool
		 */
		bool validMemoryType(uint32_t memoryTypeBits, vk::MemoryPropertyFlags memoryPropertyFlags) const;

		/**
		 * @brief Allocates from the pool with.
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


class Buffer : public internal::Allocation {
private:
	vk::Buffer buffer = VK_NULL_HANDLE;

public:
	constexpr Buffer(vk::Buffer buffer, internal::Allocation allocation) : internal::Allocation(allocation), buffer(buffer) {}

	constexpr Buffer(void) {}

	vk::Buffer getBuffer(void) const {return buffer;}
};

class Texture : public internal::Allocation {
private:
	vk::Image image = VK_NULL_HANDLE;
	vk::ImageView view = VK_NULL_HANDLE;

public:
	constexpr Texture(vk::Image image, vk::ImageView view, internal::Allocation allocation) : internal::Allocation(allocation), image(image), view(view) {}

	constexpr Texture(void) {}

	vk::Image getImage(void) const {return image;}

	vk::ImageView getView(void) const {return view;}
};

/**
 * @brief Contains many Pools. Is thread safe by a mutex
 */
class Allocator {
	private:
	const vk::DeviceSize poolSize;
	const vk::DeviceSize dedicatedAllocationThreshold;
	const size_t maximumAllowedEmptyPools;

	std::vector<internal::Pool> memoryPools;
	std::set<vk::Buffer> buffers;
	std::set<vk::Image> images;
	std::set<vk::ImageView> views;
	std::set<vk::DeviceMemory> dedicatedAllocations;

	std::mutex mtx;

	/**
	 * @brief If more than 'maximumAllowedEmptyPools' empty pools exist, then one pool is destroyed.
	 *
	 * @return Whether a pool was destroyed or not.
	 */
	bool prunePools(void);	// Todo: make it wise to different memory types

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
	internal::Allocation allocateWithinPools(
		vk::DeviceSize allocationSize,
		vk::DeviceSize alignment,
		uint32_t memoryTypeBits,
		vk::MemoryPropertyFlags memoryPropertyFlags
	);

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
	~Allocator();

	// Delete copy operators for RAII
	Allocator(const Allocator&) = delete;
	Allocator& operator=(const Allocator&) = delete;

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
	Buffer allocateBuffer(
		vk::DeviceSize size,
		vk::BufferUsageFlags bufferUsage,

		vk::MemoryPropertyFlags memoryFlags,
		bool forceDedicatedAllocation = false
	);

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
	Texture allocateTexture(
		vk::ImageType imageType,
		vk::Format format,
		vk::Extent3D dimensions,
		vk::SampleCountFlagBits samples,
		vk::ImageTiling imageTiling,
		vk::ImageUsageFlags imageUsage,

		vk::ImageAspectFlags imageViewAspectFlags,

		vk::MemoryPropertyFlags memoryFlags,
		bool forceDedicatedAllocation = false
	);

	/**
	 * @brief Frees and destroyes the buffer.
	 *
	 * @param[in]	buffer	Reference to the buffer
	 */
	void freeBuffer(Buffer &buffer);

	/**
	 * @brief Frees and destroyes the texture.
	 *
	 * @param[in]	texture	Reference to the texture
	 */
	void freeTexture(Texture &texture);
};

}

#endif // ove_allocator_hpp