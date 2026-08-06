#ifndef ove_commandBuffer_hpp
#define ove_commandBuffer_hpp
#include "ove/allocator.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{
//

class Fence {
public:
	Fence(const vk::FenceCreateInfo &createInfo = {});
	~Fence();

	// Delete copy operators for RAII
	Fence(const Fence&) = delete;
	Fence& operator=(const Fence&) = delete;

	// Move constructor
	Fence(Fence&& other);

	// Move assignment
	Fence& operator=(Fence&& other);

	// Cast to a vk::Fence
	operator vk::Fence() const { return fence; }

	// Reset
	void reset(void) const;

	// Wait
	vk::Result wait(uint64_t timeout) const;

private:
	vk::Fence fence = VK_NULL_HANDLE;
};

class Semaphore {
public:
	Semaphore(const vk::SemaphoreCreateInfo &createInfo = {});
	~Semaphore();

	// Delete copy operators for RAII
	Semaphore(const Semaphore&) = delete;
	Semaphore& operator=(const Semaphore&) = delete;

	// Move constructor
	Semaphore(Semaphore&& other);

	// Move assignment
	Semaphore& operator=(Semaphore&&);

	// Cast to a vk::Semaphore
	operator vk::Semaphore() const { return sem; }

private:
	vk::Semaphore sem = VK_NULL_HANDLE;
};


enum class QueueFamily {
	graphics,
	transfer,
	present
};

class CommandPool;

class CommandBuffer {
public:
	CommandBuffer(const vk::CommandBuffer &other, CommandPool &pool) : pool(pool) { buffer = other; }

	// Cast to a vk::CommandBuffer
	operator vk::CommandBuffer() const { return buffer; }

	const vk::CommandBuffer *operator->() const { return &buffer; }

	/**
	 * @brief Binds vertex buffers to a command buffer using ove::Buffers.
	 *
	 * @param[in]	firstBinding		Index of the first vertex input binding to be updated (within the command buffer)
	 * @param[in]	bindingCount		Number of vertex buffers being bound
	 * @param[in]	pVertexBuffers		Pointer to buffers as an ove::Buffer array
	 * @param[in]	pOffsets			Pointer to an array of offsets within each buffer
	 */
	void bindVertexBuffers(
		uint32_t firstBinding,
		uint32_t bindingCount,
		const Buffer *pVertexBuffers,
		const vk::DeviceSize *pOffsets
	) noexcept;

	// Singular wait and signal semaphore
	void submit(
		const vk::Semaphore *pWaitSemaphore,
		const vk::PipelineStageFlags *pWaitDstStageMask,
		const vk::Semaphore *pSignalSemaphore,
		vk::Fence signalFence
	);

	// One render target, optional depth
	void beginBasicRendering(
		vk::Extent2D renderArea,
		vk::ImageView renderTargetView,
		vk::ImageView depthBufferView,
		vk::ImageView resolveView
	) const noexcept;

	void setViewportAndScissor(vk::Extent2D renderArea) const noexcept;

private:
	const CommandPool &pool;
	vk::CommandBuffer buffer;
};

class CommandPool {
public:
	CommandPool(vk::CommandPoolCreateFlags flags, QueueFamily family);
	~CommandPool();
	
	// Delete copy operators for RAII
	CommandPool(const CommandPool&) = delete;
	CommandPool& operator=(const CommandPool&) = delete;

	// Move constructor
	CommandPool(CommandPool&& other);

	// Move assignment
	CommandPool& operator=(CommandPool&&);

	// Cast to a vk::CommandPool
	operator vk::CommandPool() const noexcept { return pool; }

	ove::CommandBuffer allocateCommandBuffer(vk::CommandBufferLevel level = vk::CommandBufferLevel::ePrimary);

	void freeCommandBuffer(vk::CommandBuffer buffer) noexcept;
private:
	vk::Queue queue;
	vk::CommandPoolCreateFlags flags;
	vk::CommandPool pool = VK_NULL_HANDLE;

	friend class CommandBuffer;
};



void uploadToBuffer(
	vk::CommandBuffer commandBuffer,		// from a resettable pool, from the transfer queue family
	vk::Fence fence,
	const Buffer& dest, 
	const Buffer& staging,
	const void *pSrc,
	size_t srcSize,
	bool isStagingMemoryCoherent = true
);

}

#endif // ove_commandBuffer_hpp