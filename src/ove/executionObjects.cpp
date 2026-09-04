#include <algorithm>

#include "ove/ExecutionObjects.hpp"
#include "ove/Internal/Internal.hpp"

// Command pools and buffers, fences, semaphores

namespace ove
{

/*-----------------------------------Fence-----------------------------------*/

// Construct
Fence::Fence(const vk::FenceCreateInfo &createInfo) {
	if (global::pDevice == nullptr) throw std::runtime_error("Vulkan device hasn't been initialized yet");
	fence = logicalDevice.createFence(createInfo, vulkanAllocator);
}

// Move from other to this
void Fence::move(Fence &other) noexcept { OVE_MOVE_HELPER(fence); }

// Destroy
void Fence::destroy(void) noexcept { OVE_DESTROY_HELPER(fence, destroyFence); }

// Move assignment
Fence& Fence::operator=(Fence&& other) { OVE_MOVE_ASSIGNMENT_HELPER(); }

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

// Construct
Semaphore::Semaphore(const vk::SemaphoreCreateInfo &createInfo) {
	if (global::pDevice == nullptr) throw std::runtime_error("Vulkan device hasn't been initialized yet");
	sem = logicalDevice.createSemaphore(createInfo, vulkanAllocator);
}

// Move from other to this
void Semaphore::move(Semaphore &other) noexcept { OVE_MOVE_HELPER(sem); }

// Destroy
void Semaphore::destroy(void) noexcept { OVE_DESTROY_HELPER(sem, destroySemaphore); }

// Move assignment
Semaphore& Semaphore::operator=(Semaphore&& other) { OVE_MOVE_ASSIGNMENT_HELPER(); }


/*-------------------------------Command Pool--------------------------------*/

CommandPool::CommandPool(vk::CommandPoolCreateFlags flags, QueueFamilyTypes queueFamily) : flags(flags) {
	if (global::pDevice == nullptr) throw std::runtime_error("Vulkan device hasn't been initialized yet");

	uint32_t queueFamilyIndex = UINT32_MAX;
	switch (queueFamily) {
	case QueueFamilyTypes::graphics:
		queueFamilyIndex = global::pDevice->queues.graphicsFamily;
		pQueues = global::pDevice->queues.graphics.data();
		break;
	case QueueFamilyTypes::transfer:
		queueFamilyIndex = global::pDevice->queues.transferFamily;
		pQueues = global::pDevice->queues.transfer.data();
		break;
	}

	pool = logicalDevice.createCommandPool({ flags, queueFamilyIndex }, vulkanAllocator);
}

void CommandPool::move(CommandPool &other) noexcept {
	pQueues = other.pQueues;
	flags = other.flags;
	OVE_MOVE_HELPER(pool);
}

void CommandPool::destroy(void) noexcept { OVE_DESTROY_HELPER(pool, destroyCommandPool); }

// Move assignment
CommandPool& CommandPool::operator=(CommandPool&& other) { OVE_MOVE_ASSIGNMENT_HELPER(); }

ove::CommandBuffer CommandPool::allocateCommandBuffer(vk::CommandBufferLevel level) {
	vk::CommandBufferAllocateInfo allocInfo{pool, level, 1};
	vk::CommandBuffer buffer;
	if (logicalDevice.allocateCommandBuffers(&allocInfo, &buffer) != vk::Result::eSuccess) {
		throw std::runtime_error("Failed to allocate command buffer");
	}
	return CommandBuffer(buffer, pQueues);
}

void CommandPool::freeCommandBuffer(ove::CommandBuffer buffer) noexcept {
	logicalDevice.freeCommandBuffers(pool, static_cast<vk::CommandBuffer>(buffer));
}


/*------------------------------Command Buffer-------------------------------*/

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

void CommandBuffer::buildMipMaps(
	vk::Extent2D resolution,
	uint32_t mipLevels,
	vk::Image image
) {
	// Set lod1 to n to transfer destination layout
	buffer.pipelineBarrier(
		vk::PipelineStageFlagBits::eTopOfPipe, vk::PipelineStageFlagBits::eTransfer,
		{}, {}, {},
		vk::ImageMemoryBarrier{
			vk::AccessFlagBits::eNone, vk::AccessFlagBits::eTransferWrite,
			vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal,
			VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
			image,
			{
				vk::ImageAspectFlagBits::eColor,
				1, mipLevels-1,
				0, 1
			}
		}
	);

	for (uint32_t level = 1; level < mipLevels; level++) {
		vk::Extent2D levelResolution = {std::max(1u, resolution.width / 2), std::max(1u, resolution.height / 2)};

		buffer.blitImage(
			image, vk::ImageLayout::eTransferSrcOptimal,
			image, vk::ImageLayout::eTransferDstOptimal,
			vk::ImageBlit{
				{
					vk::ImageAspectFlagBits::eColor,
					level-1,
					0, 1
				},
				{ vk::Offset3D{0, 0, 0}, vk::Offset3D(resolution.width, resolution.height, 1) },
				{
					vk::ImageAspectFlagBits::eColor,
					level,
					0, 1
				},
				{ vk::Offset3D{0, 0, 0}, vk::Offset3D(levelResolution.width, levelResolution.height, 1) }
			},
			vk::Filter::eLinear
		);

		// level to transfer read or shader read in case of last mip
		if (level == mipLevels - 1) {
			imageMemoryBarrier(
				image,
				vk::AccessFlagBits::eTransferWrite, vk::AccessFlagBits::eShaderRead,
				vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eShaderReadOnlyOptimal,
				{
					vk::ImageAspectFlagBits::eColor,
					level, 1,
					0, 1
				},
				vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eFragmentShader
			);
		}
		else {
			imageMemoryBarrier(
				image,
				vk::AccessFlagBits::eTransferWrite, vk::AccessFlagBits::eTransferRead,
				vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eTransferSrcOptimal,
				{
					vk::ImageAspectFlagBits::eColor,
					level, 1,
					0, 1
				},
				vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eTransfer
			);
		}

		resolution = levelResolution;
	}

	buffer.pipelineBarrier(
		vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eFragmentShader,
		{}, {}, {},
		vk::ImageMemoryBarrier{
			vk::AccessFlagBits::eTransferRead, vk::AccessFlagBits::eShaderRead,
			vk::ImageLayout::eTransferSrcOptimal, vk::ImageLayout::eShaderReadOnlyOptimal,
			VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
			image,
			{
				vk::ImageAspectFlagBits::eColor,
				0, mipLevels-1,
				0, 1
			}
		}
	);
}

void CommandBuffer::submit(
	uint32_t waitSemaphoreCount, const vk::Semaphore *pWaitSemaphores, const vk::PipelineStageFlags *pWaitDstStageMask,
	uint32_t signalSemaphoreCount, const vk::Semaphore *pSignalSemaphores,
	vk::Fence signalFence,

	uint32_t queueIndex
) const {
	pQueues[queueIndex].submit(
		vk::SubmitInfo{
			waitSemaphoreCount, pWaitSemaphores, pWaitDstStageMask,
			1, &buffer,
			signalSemaphoreCount, pSignalSemaphores
		},
		signalFence
	);
}

void CommandBuffer::submit(
	const vk::ArrayProxy<vk::Semaphore> &waitSemaphores,
	const vk::ArrayProxy<vk::PipelineStageFlags> &waitDstStageMask,
	const vk::ArrayProxy<vk::Semaphore> &signalSemaphores,
	vk::Fence signalFence,
	uint32_t queueIndex
) const {
	submit(
		waitSemaphores.size(), waitSemaphores.data(), waitDstStageMask.data(),
		signalSemaphores.size(), signalSemaphores.data(),
		signalFence,
		queueIndex
	);
}

}