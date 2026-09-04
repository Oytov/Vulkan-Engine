#ifndef ove_commandBuffer_hpp
#define ove_commandBuffer_hpp
#include <vulkan/vulkan.hpp>

namespace ove
{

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
	~Fence() { destroy(); }

	// Delete copy operators for RAII
	Fence(const Fence&) = delete;
	Fence& operator=(const Fence&) = delete;

	// Move constructor
	Fence(Fence&& other) { move(other); }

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
	 */
	void reset(void) const;

	/**
	 * @brief Wait on this fence
	 *
	 * @return If wait completed successfully
	 */
	[[nodiscard]] bool wait(uint64_t timeout) const;

	/**
	 * @brief Wait indefinitely on this fence
	 */
	void wait() const { (void)wait(UINT64_MAX); }

	/**
	 * @brief Wait on this fence, reset it if the wait succeeds
	 *
	 * @return If wait completed successfully
	 */
	[[nodiscard]] bool waitAndReset(uint64_t timeout) const;

	/**
	 * @brief Wait indefinitely on this fence, then reset it
	 */
	void waitAndReset(void) const { (void)waitAndReset(UINT64_MAX); }

private:
	vk::Fence fence = VK_NULL_HANDLE;

	void move(Fence &other) noexcept;
	void destroy(void) noexcept;
};


class Semaphore {
public:
	/**
	 * @brief ove::Semaphore constructor
	 *
	 * @param[in]	createInfo		Semaphore create info
	 */
	Semaphore(const vk::SemaphoreCreateInfo &createInfo = {});

	/**
	 * @brief Destructor
	 */
	~Semaphore() { destroy(); }

	// Delete copy operators for RAII
	Semaphore(const Semaphore&) = delete;
	Semaphore& operator=(const Semaphore&) = delete;

	// Move constructor
	Semaphore(Semaphore&& other) { move(other); }

	// Move assignment
	Semaphore& operator=(Semaphore&& other);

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

	void move(Semaphore &other) noexcept;
	void destroy(void) noexcept;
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

	// One render target, optional depth, todo: remove this
	void beginBasicRendering(
		vk::Extent2D renderArea,
		vk::ImageView renderTargetView,
		vk::ImageView depthBufferView,
		vk::ImageView resolveView
	) const noexcept;

	/**
	 * @brief Performs a singular pipeline barrier for an image
	 *
	 * @param[in]	image				Image on which the barrier is performed
	 * @param[in]	srcAccessMask		Source access bitmask
	 * @param[in]	dstAccessMask		Destination access bitmask
	 * @param[in]	oldLayout			Old image layout
	 * @param[in]	newLayout			New image layout
	 * @param[in]	subresourceRange	Subresource range effected
	 * @param[in]	srcStageMask		Source stages
	 * @param[in]	dstStageMask		Destination stages
	 * @param[in]	dependencyFlags		Dependancy flags
	 */
	void imageMemoryBarrier(
		vk::Image image,
		vk::AccessFlags srcAccessMask, vk::AccessFlags dstAccessMask,
		vk::ImageLayout oldLayout, vk::ImageLayout newLayout,
		vk::ImageSubresourceRange subresourceRange,

		vk::PipelineStageFlags srcStageMask, vk::PipelineStageFlags dstStageMask,
		vk::DependencyFlags dependencyFlags = {}
	) const noexcept;

	/**
	 * @brief Sets viewport and scissor
	 *
	 * @param[in]	renderArea		Render area/extent
	 */
	void setViewportAndScissor(vk::Extent2D renderArea) const noexcept;

	/**
	 * @brief Builds remaining mip levels from level 0
	 *
	 * Assumes level 0 has the full resolution texture and is in vk::ImageLayout::eTransferSrcOptimal
	 *
	 * @param[in]	resolution	Resolution of mip level 0
	 * @param[in]	mipLevels	Total number of mip levels (including level 0)
	 * @param[in]	image		The image
	 */
	void buildMipMaps(
		vk::Extent2D resolution,
		uint32_t mipLevels,
		vk::Image image
	);

	void submit(
		uint32_t waitSemaphoreCount, const vk::Semaphore *pWaitSemaphores, const vk::PipelineStageFlags *pWaitDstStageMask,
		uint32_t signalSemaphoreCount, const vk::Semaphore *pSignalSemaphores,
		vk::Fence signalFence,
		uint32_t queueIndex = 0
	) const;

	void submit(
		const vk::ArrayProxy<vk::Semaphore> &waitSemaphores,
		const vk::ArrayProxy<vk::PipelineStageFlags> &waitDstStageMask,
		const vk::ArrayProxy<vk::Semaphore> &signalSemaphores,
		vk::Fence signalFence,
		uint32_t queueIndex = 0
	) const;

	void submit(vk::Fence signalFence, uint32_t queueIndex = 0) { submit(0, nullptr, nullptr, 0, nullptr, signalFence, queueIndex); }

private:
	vk::CommandBuffer buffer;
	const vk::Queue *pQueues = nullptr;

	CommandBuffer(vk::CommandBuffer buffer, const vk::Queue *pQueues) : buffer(buffer), pQueues(pQueues) {}

	friend class CommandPool;
};

enum class QueueFamilyTypes {
	graphics, transfer
};

class CommandPool {
public:
	/**
	 * @brief Command pool constructor
	 *
	 * @param[in]	flags			Command pool create flags
	 * @param[in]	queueFamily		Family type enum
	 */
	CommandPool(vk::CommandPoolCreateFlags flags, QueueFamilyTypes queueFamily);

	/**
	 * @brief Destructor
	 */
	~CommandPool() { destroy(); }
	
	// Delete copy operators for RAII
	CommandPool(const CommandPool&) = delete;
	CommandPool& operator=(const CommandPool&) = delete;

	// Move constructor
	CommandPool(CommandPool&& other) { move(other); }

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

private:
	vk::CommandPoolCreateFlags flags;
	vk::CommandPool pool = VK_NULL_HANDLE;
	const vk::Queue *pQueues = nullptr;

	void move(CommandPool &other) noexcept;
	void destroy(void) noexcept;
};


}

#endif // ove_commandBuffer_hpp