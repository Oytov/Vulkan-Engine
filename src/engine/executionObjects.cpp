#include "ove/executionObjects.hpp"
#include "ove/internal/internal.hpp"

#include <algorithm>
#include <cstdlib>

// Command pools and buffers, fences, semaphores

namespace ove
{

#define OVE_MOVE_CONSTRUCTOR_HELPER(attribName)	\
	attribName = other.attribName;				\
	other.attribName = VK_NULL_HANDLE

#define OVE_MOVE_ASSIGNMENT_HELPER(attribName, destroyFunction)	\
	if (this != &other) {										\
		if (attribName != VK_NULL_HANDLE)						\
			destroyFunction(attribName);						\
		OVE_MOVE_CONSTRUCTOR_HELPER(attribName);				\
	}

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
	return *this;
}

// Reset
void Fence::reset(void) const {
	logicalDevice.resetFences(fence);
}

// Wait
vk::Result Fence::wait(uint64_t timeout) const {
	return logicalDevice.waitForFences(fence, vk::True, timeout);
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
	return *this;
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
	return *this;
}

ove::CommandBuffer CommandPool::allocateCommandBuffer(vk::CommandBufferLevel level) {
	vk::CommandBufferAllocateInfo allocInfo{pool, level, 1};
	vk::CommandBuffer buffer;
	if (logicalDevice.allocateCommandBuffers(&allocInfo, &buffer) != vk::Result::eSuccess) {
		throw std::runtime_error("Failed to allocate command buffer");
	}
	return CommandBuffer(buffer, *this);
}

void CommandPool::freeCommandBuffer(vk::CommandBuffer buffer) noexcept {
	logicalDevice.freeCommandBuffers(pool, buffer);
}


/*------------------------------Command Buffer-------------------------------*/

void CommandBuffer::bindVertexBuffers(
	uint32_t firstBinding,
	uint32_t bindingCount,
	const Buffer *pVertexBuffers,
	const vk::DeviceSize *pOffsets
) noexcept {
	vk::Buffer *buffers = static_cast<vk::Buffer*>(OVE_ALLOCA( sizeof(vk::Buffer) * bindingCount ));
	for (size_t i = 0; i < bindingCount; i++) {
		buffers[i] = pVertexBuffers[i].getBuffer();
	}

	buffer.bindVertexBuffers(firstBinding, bindingCount, buffers, pOffsets);
}

void CommandBuffer::submit(
	const vk::Semaphore *pWaitSemaphore,
	const vk::PipelineStageFlags *pWaitDstStageMask,
	const vk::Semaphore *pSignalSemaphore,
	vk::Fence signalFence
) {
	vk::SubmitInfo submitInfo{
		pWaitSemaphore   ? 1u : 0u, pWaitSemaphore, pWaitDstStageMask,
		1, &buffer,
		pSignalSemaphore ? 1u : 0u, pSignalSemaphore
	};
	pool.queue.submit(submitInfo, signalFence);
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
		vk::ResolveModeFlagBits::eAverage, resolveView, vk::ImageLayout::eAttachmentOptimal,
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

	buffer.beginRendering(&renderingInfo);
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


void uploadToBuffer(
	vk::CommandBuffer commandBuffer,		// from a resettable pool, from the transfer queue family
	vk::Fence fence,
	const Buffer& dest,
	const Buffer& staging,
	const void *pSrc,
	size_t srcSize,
	bool isStagingMemoryCoherent
) {
	size_t totalSize = std::min(srcSize, dest.getSize());
	size_t stagingSize = staging.getSize();

	for (size_t i = 0; i < totalSize; i += stagingSize) {
		// Copy data to staging buffer in CPU memory
		size_t copySize = std::min(stagingSize, srcSize - i);
		std::memcpy(staging.getMappedPointer(), static_cast<const char*>(pSrc) + i, copySize);
		if (!isStagingMemoryCoherent) {
			logicalDevice.flushMappedMemoryRanges(vk::MappedMemoryRange{staging.getMemory(), 0, copySize});
		}

		// Record commands to copy data from the staging buffer to the destination buffer
		commandBuffer.begin(vk::CommandBufferBeginInfo{});
		commandBuffer.copyBuffer(staging.getBuffer(), dest.getBuffer(), vk::BufferCopy{0, i, copySize});
		commandBuffer.end();

		// Submit commands and wait
		vk::SubmitInfo submitInfo {
			0, nullptr, nullptr,
			1, &commandBuffer,
			0, nullptr
		};
		global::pDevice->transferQueue.submit(submitInfo, fence);
		if (logicalDevice.waitForFences(fence, vk::True, UINT64_MAX) != vk::Result::eSuccess) {
			throw std::runtime_error("Failed wait for transfer complete fence");
		}

		logicalDevice.resetFences(fence);
		commandBuffer.reset();
	}
}


#undef OVE_MOVE_ASSIGNMENT_HELPER
#undef OVE_MOVE_CONSTRUCTOR_HELPER
}