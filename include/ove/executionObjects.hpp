#ifndef ove_commandBuffer_hpp
#define ove_commandBuffer_hpp
#include "ove/resourceObjects.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{
//

class Fence {
public:
	/**
	 * @brief ove::Fence constructor
	 *
	 * @param[in]	createInfo		Fence create info
	 */
	Fence(const vk::FenceCreateInfo &createInfo = {});

	/**
	 * @brief Destructor
	 */
	~Fence();

	// Delete copy operators for RAII
	Fence(const Fence&) = delete;
	Fence& operator=(const Fence&) = delete;

	// Move constructor
	Fence(Fence&& other);

	// Move assignment
	Fence& operator=(Fence&& other);

	/**
	 * @brief Implicit cast to vk::Fence
	 */
	operator vk::Fence() const noexcept { return fence; }

	/**
	 * @brief Get address of underlying vk::Fence
	 */
	const vk::Fence *operator&() const noexcept { return &fence; }

	/**
	 * @brief Reset this fence
	 *
	 * @note Will throw exceptions on errors
	 */
	void reset(void) const;

	/**
	 * @brief Wait on this fence
	 *
	 * @return If wait completed successfully
	 *
	 * @note Will throw exceptions on errors
	 */
	[[nodiscard]] bool wait(uint64_t timeout) const;

	/**
	 * @brief Wait indefinitely on this fence
	 *
	 * @note Will throw exceptions on errors
	 */
	void wait() const { (void)wait(UINT64_MAX); }

	/**
	 * @brief Wait on this fence, reset it if the wait succeeds
	 *
	 * @return If wait completed successfully
	 *
	 * @note Will throw exceptions on errors
	 */
	[[nodiscard]] bool waitAndReset(uint64_t timeout) const;

	/**
	 * @brief Wait indefinitely on this fence, then reset it
	 *
	 * @note Will throw exceptions on errors
	 */
	void waitAndReset() const { (void)waitAndReset(UINT64_MAX); }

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

	/**
	 * @brief Implicit cast to vk::Semaphore
	 */
	operator vk::Semaphore() const { return sem; }

	/**
	 * @brief Get address of underlying vk::Semaphore
	 */
	const vk::Semaphore *operator&() const { return &sem; }

private:
	vk::Semaphore sem = VK_NULL_HANDLE;
};


enum class QueueFamily {
	graphics,
	transfer,
	present
};

class CommandBuffer;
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

	/**
	 * @brief Implicit cast to vk::CommandPool
	 */
	operator vk::CommandPool() const noexcept { return pool; }

	/**
	 * @brief Allocate a singular command buffer
	 *
	 * @param[in]	level	Command buffer level
	 *
	 * @return ove::CommandBuffer
	 */
	ove::CommandBuffer allocateCommandBuffer(vk::CommandBufferLevel level = vk::CommandBufferLevel::ePrimary);

	/**
	 * @brief Frees a command buffer
	 *
	 * @param[in]	buffer		ove::CommandBuffer
	 */
	void freeCommandBuffer(ove::CommandBuffer buffer) noexcept;

	/**
	 * @brief Get the vk::Queue associated with this command pool
	 */
	vk::Queue getQueue(void) const noexcept { return queue; }

private:
	vk::Queue queue;
	vk::CommandPoolCreateFlags flags;
	vk::CommandPool pool = VK_NULL_HANDLE;
};

class CommandBuffer {
public:
	~CommandBuffer() = default;

	/**
	 * @brief Implicit cast to vk::CommandBuffer
	 */
	operator vk::CommandBuffer() const noexcept { return buffer; }

	/**
	 * @brief Get address of underlying vk::CommandBuffer
	 */
	const vk::CommandBuffer *operator&() const noexcept { return &buffer; }

	/**
	 * @brief To access underlying vk::CommandBuffer methods
	 */
	const vk::CommandBuffer *operator->() const noexcept { return &buffer; }

	/**
	 * @brief Submit this command buffer
	 *
	 * https://registry.khronos.org/vulkan/specs/latest/man/html/vkQueueSubmit.html
	 *
	 * @note Will throw exceptions on errors
	 */	
	void submit(
		uint32_t waitSemaphoreCount,
		const vk::Semaphore *pWaitSemaphores,
		const vk::PipelineStageFlags *pWaitDstStageMask,
		uint32_t signalSemaphoreCount,
		const vk::Semaphore *pSignalSemaphores,
		vk::Fence fence
	) const;

	/**
	 * @brief Submit this command buffer
	 *
	 * @param[in]	fence	Fence to be signaled after command buffer completes execution
	 *
	 * @note Will throw exceptions on errors
	 */	
	void submit(vk::Fence fence) const { submit(0, nullptr, nullptr, 0, nullptr, fence); }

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
	) const noexcept;

	// One render target, optional depth, todo: remove this
	void beginBasicRendering(
		vk::Extent2D renderArea,
		vk::ImageView renderTargetView,
		vk::ImageView depthBufferView,
		vk::ImageView resolveView
	) const noexcept;

	void imageMemoryBarrier(
		vk::Image image,
		vk::AccessFlags srcAccessMask, vk::AccessFlags dstAccessMask,
		vk::ImageLayout oldLayout, vk::ImageLayout newLayout,
		vk::ImageSubresourceRange subresourceRange,

		vk::PipelineStageFlags srcStageMask, vk::PipelineStageFlags dstStageMask,
		vk::DependencyFlags dependencyFlags = {}
	) const noexcept;

	void setViewportAndScissor(vk::Extent2D renderArea) const noexcept;

private:
	vk::Queue queue;
	vk::CommandBuffer buffer;

	CommandBuffer(vk::Queue queue, vk::CommandBuffer buffer) : queue(queue), buffer(buffer) {}

	friend class CommandPool;
};

}

#endif // ove_commandBuffer_hpp