#include "ove/executionObjects.hpp"
#include "ove/internal/internal.hpp"

#include <memory>

// Command pools and buffers, fences, semaphores

namespace ove
{

#define OVE_MOVE_CONSTRUCTOR_HELPER(attribName)	\
	attribName = other.attribName;				\
	other.attribName = VK_NULL_HANDLE

#define OVE_MOVE_ASSIGNMENT_HELPER(attribName, destroyFunction)	\
	if (this != std::addressof(other)) {						\
		if (attribName != VK_NULL_HANDLE)						\
			destroyFunction(attribName);						\
		OVE_MOVE_CONSTRUCTOR_HELPER(attribName);				\
	} return *this


/*-----------------------------------Fence-----------------------------------*/

Fence::Fence(const vk::FenceCreateInfo &createInfo) {
	if (global::pDevice == nullptr) throw std::runtime_error("Vulkan device hasn't been initialized yet");
	fence = logicalDevice.createFence(createInfo, vulkanAllocator);
}

Fence::~Fence() {
	if (fence != VK_NULL_HANDLE) logicalDevice.destroyFence(fence, vulkanAllocator);
}

// Move constructor
Fence::Fence(Fence&& other) {
	OVE_MOVE_CONSTRUCTOR_HELPER(fence);
}

// Move assignment
Fence& Fence::operator=(Fence&& other) {
	OVE_MOVE_ASSIGNMENT_HELPER(fence, logicalDevice.destroyFence);
}

// Reset
void Fence::reset(void) const {
	logicalDevice.resetFences(fence);
}

// Wait
bool Fence::wait(uint64_t timeout) const {
	return logicalDevice.waitForFences(fence, vk::True, timeout) == vk::Result::eSuccess;
}

// Wait and reset or throw
bool Fence::waitAndReset(uint64_t timeout) const {
	if (wait(timeout)) {
		reset();
		return true;
	}
	return false;
}



/*---------------------------------Semaphore---------------------------------*/

Semaphore::Semaphore(const vk::SemaphoreCreateInfo &createInfo) {
	if (global::pDevice == nullptr) throw std::runtime_error("Vulkan device hasn't been initialized yet");
	sem = logicalDevice.createSemaphore(createInfo, vulkanAllocator);
}

Semaphore::~Semaphore() {
	if (sem != VK_NULL_HANDLE) logicalDevice.destroySemaphore(sem, vulkanAllocator);
}

// Move constructor
Semaphore::Semaphore(Semaphore&& other) {
	OVE_MOVE_CONSTRUCTOR_HELPER(sem);
}

// Move assignment
Semaphore& Semaphore::operator=(Semaphore&& other) {
	OVE_MOVE_ASSIGNMENT_HELPER(sem, logicalDevice.destroySemaphore);
}


/*-------------------------------Command Pool--------------------------------*/

CommandPool::CommandPool(vk::CommandPoolCreateFlags flags, QueueFamily family) : flags(flags) {
	if (global::pDevice == nullptr) throw std::runtime_error("Vulkan device hasn't been initialized yet");

	vk::CommandPoolCreateInfo createInfo{};
	createInfo.flags = flags;

	switch (family) {
	case QueueFamily::graphics:
		queue = global::pDevice->graphicsQueue;
		createInfo.queueFamilyIndex = global::pDevice->graphicsQueueFamily;
		break;
	case QueueFamily::transfer:
		queue = global::pDevice->transferQueue;
		createInfo.queueFamilyIndex = global::pDevice->transferQueueFamily;
		break;
	case QueueFamily::present:
		queue = global::pDevice->presentQueue;
		createInfo.queueFamilyIndex = global::pDevice->presentQueueFamily;
		break;
	}

	pool = logicalDevice.createCommandPool(createInfo, vulkanAllocator);
}

CommandPool::~CommandPool() {
	if (pool != VK_NULL_HANDLE) logicalDevice.destroyCommandPool(pool, vulkanAllocator);
}

// Move constructor
CommandPool::CommandPool(CommandPool&& other) {
	OVE_MOVE_CONSTRUCTOR_HELPER(pool);
}

// Move assignment
CommandPool& CommandPool::operator=(CommandPool&& other) {
	OVE_MOVE_ASSIGNMENT_HELPER(pool, logicalDevice.destroyCommandPool);
}

ove::CommandBuffer CommandPool::allocateCommandBuffer(vk::CommandBufferLevel level) {
	vk::CommandBufferAllocateInfo allocInfo{pool, level, 1};
	vk::CommandBuffer buffer;
	if (logicalDevice.allocateCommandBuffers(&allocInfo, &buffer) != vk::Result::eSuccess) {
		throw std::runtime_error("Failed to allocate command buffer");
	}
	return CommandBuffer(queue, buffer);
}

void CommandPool::freeCommandBuffer(ove::CommandBuffer buffer) noexcept {
	logicalDevice.freeCommandBuffers(pool, static_cast<vk::CommandBuffer>(buffer));
}


/*------------------------------Command Buffer-------------------------------*/

void CommandBuffer::bindVertexBuffers(
	uint32_t firstBinding,
	uint32_t bindingCount,
	const Buffer *pVertexBuffers,
	const vk::DeviceSize *pOffsets
) const noexcept {
	vk::Buffer *buffers = OVE_ALLOCA(vk::Buffer, bindingCount);
	for (size_t i = 0; i < bindingCount; i++) {
		buffers[i] = pVertexBuffers[i].getBuffer();
	}

	buffer.bindVertexBuffers(firstBinding, bindingCount, buffers, pOffsets);
}

void CommandBuffer::submit(
	uint32_t waitSemaphoreCount,
	const vk::Semaphore *pWaitSemaphores,
	const vk::PipelineStageFlags *pWaitDstStageMask,
	uint32_t signalSemaphoreCount,
	const vk::Semaphore *pSignalSemaphores,
	vk::Fence fence
) const {
	queue.submit(
		vk::SubmitInfo{
			waitSemaphoreCount, pWaitSemaphores, pWaitDstStageMask,
			1, &buffer,
			signalSemaphoreCount, pSignalSemaphores
		},
		fence
	);
}

void CommandBuffer::beginBasicRendering(
	vk::Extent2D renderArea,
	vk::ImageView renderTargetView,
	vk::ImageView depthBufferView,
	vk::ImageView resolveView
) const noexcept {
	vk::RenderingAttachmentInfo colorAttachment {
		renderTargetView,
		vk::ImageLayout::eColorAttachmentOptimal,
		vk::ResolveModeFlagBits::eAverage, resolveView, vk::ImageLayout::eColorAttachmentOptimal,
		vk::AttachmentLoadOp::eClear,
		vk::AttachmentStoreOp::eDontCare,
		{{0.0f, 0.0f, 0.0f, 1.0f}}
	};

	vk::RenderingAttachmentInfo depthAttachment {
		depthBufferView,
		vk::ImageLayout::eDepthAttachmentOptimal,
		{}, {}, {},
		vk::AttachmentLoadOp::eClear,
		vk::AttachmentStoreOp::eDontCare,
		{vk::ClearDepthStencilValue(0.0f)}
	};

	vk::RenderingInfo renderingInfo{
		{},
		{{0, 0}, renderArea},
		1,
		{},
		1, &colorAttachment,
		&depthAttachment,
		nullptr
	};

	buffer.beginRendering(renderingInfo);
}

void CommandBuffer::setViewportAndScissor(vk::Extent2D renderArea) const noexcept {
	vk::Viewport viewport {
		0.0f, 0.0f,
		(float)renderArea.width, (float)renderArea.height,
		0.0f, 1.0f
	};
	buffer.setViewport(0, viewport);

	vk::Rect2D scissor { {0, 0}, renderArea };
	buffer.setScissor(0, scissor);
}

void CommandBuffer::imageMemoryBarrier(
	vk::Image image,
	vk::AccessFlags srcAccessMask, vk::AccessFlags dstAccessMask,
	vk::ImageLayout oldLayout, vk::ImageLayout newLayout,
	vk::ImageSubresourceRange subresourceRange,

	vk::PipelineStageFlags srcStageMask, vk::PipelineStageFlags dstStageMask,
	vk::DependencyFlags dependencyFlags
) const noexcept {
	vk::ImageMemoryBarrier barrier {
		srcAccessMask, dstAccessMask,
		oldLayout, newLayout,
		VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
		image,
		subresourceRange
	};

	buffer.pipelineBarrier(
		srcStageMask, dstStageMask,
		dependencyFlags,
		0, nullptr,
		0, nullptr,
		1, &barrier
	);
}


#undef OVE_MOVE_ASSIGNMENT_HELPER
#undef OVE_MOVE_CONSTRUCTOR_HELPER
}