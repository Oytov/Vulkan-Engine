#include "ove/frameResources.hpp"
#include "ove/executionObjects.hpp"
#include "ove/internal/internal.hpp"

#include "OytovSimpleLogging.hpp"

namespace ove
{

namespace internal
{
	static inline Texture createRenderTarget(ove::Allocator &allocator, vk::Extent2D renderTargetSize) {
		return Texture(
			allocator,
			vk::Format::eB8G8R8A8Srgb, vk::ImageTiling::eOptimal,
			vk::ImageType::e2D, {renderTargetSize.width, renderTargetSize.height, 1},
			vk::SampleCountFlagBits::e4,
			vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eTransientAttachment,
			vk::MemoryPropertyFlagBits::eDeviceLocal
		);
	}

	static inline Texture createDepthBuffer(ove::Allocator &allocator, vk::Extent2D renderTargetSize) {
		return Texture(
			allocator,
			global::pDevice->depthStencilFormats.depth, vk::ImageTiling::eOptimal,
			vk::ImageType::e2D, {renderTargetSize.width, renderTargetSize.height},
			vk::SampleCountFlagBits::e4,
			vk::ImageUsageFlagBits::eDepthStencilAttachment | vk::ImageUsageFlagBits::eTransientAttachment,
			vk::MemoryPropertyFlagBits::eDeviceLocal
		);
	}

	void FrameResources::transitionLayouts(void) {
		// Record commands to transition buffer to optimal layout
		command->reset();
		command->begin(vk::CommandBufferBeginInfo{});
		vk::ImageMemoryBarrier barriers[2];
		barriers[0] = {
			{}, vk::AccessFlagBits::eDepthStencilAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentRead,
			vk::ImageLayout::eUndefined, vk::ImageLayout::eDepthAttachmentOptimal,
			VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
			depthBuffer.getImage(),
			{
				vk::ImageAspectFlagBits::eDepth,
				0, 1,
				0, 1
			}
		};
		barriers[1] = {
			{}, vk::AccessFlagBits::eColorAttachmentWrite,
			vk::ImageLayout::eUndefined, vk::ImageLayout::eColorAttachmentOptimal,
			VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
			renderTarget.getImage(),
			{
				vk::ImageAspectFlagBits::eColor,
				0, 1,
				0, 1
			}
		};

		command->pipelineBarrier(
			vk::PipelineStageFlagBits::eTopOfPipe,
			vk::PipelineStageFlagBits::eEarlyFragmentTests | vk::PipelineStageFlagBits::eColorAttachmentOutput,
			{},
			0, nullptr,
			0, nullptr,
			2, barriers
		);
		command->end();

		{// Wait for the commands to execute (fence remains in a signalled state)
		inFlight.waitAndReset();
		command.submit(inFlight);
		inFlight.wait();
		}
	}

	FrameResources::FrameResources(
		ove::CommandPool &commandPool,
		ove::Allocator &allocator,
		vk::Extent2D renderTargetSize
	) :
		pCommandPool(&commandPool),
		pAllocator(&allocator),
		inFlight({vk::FenceCreateFlagBits::eSignaled}),
		acquire(),
		command(pCommandPool->allocateCommandBuffer()),
		depthBuffer(createDepthBuffer(allocator, renderTargetSize)),
		renderTarget(createRenderTarget(allocator, renderTargetSize))
	{ transitionLayouts(); }

	FrameResources::~FrameResources() {
		if (pCommandPool) pCommandPool->freeCommandBuffer(command);
	}

	FrameResources::FrameResources(FrameResources&& other) noexcept :
		pCommandPool(other.pCommandPool),
		pAllocator  (other.pAllocator),
		inFlight    (std::move(other.inFlight)),
		acquire     (std::move(other.acquire)),
		command     (std::move(other.command)),
		depthBuffer (std::move(other.depthBuffer)),
		renderTarget(std::move(other.renderTarget))
	{
		other.pCommandPool = nullptr;
		other.pAllocator   = nullptr;
	}

	void FrameResources::changeRenderTargetSize(vk::Extent2D renderTargetSize) {
		depthBuffer  = createDepthBuffer(*pAllocator, renderTargetSize);
		renderTarget = createRenderTarget(*pAllocator, renderTargetSize);
		transitionLayouts();
	}

}

void FrameResourceManager::waitUntilIdle(void) const {
	vk::Fence *fences = OVE_ALLOCA(vk::Fence, maxFramesInFlight);
	for (size_t i = 0; i < maxFramesInFlight; i++) {
		fences[i] = frameResources[i].inFlight;
	}

	vk::Result res = logicalDevice.waitForFences(maxFramesInFlight, fences, vk::True, UINT64_MAX);
	if (res != vk::Result::eSuccess) {
		throw vk::SystemError(res, "logicalDevice.waitForFences()");
	}
}

const internal::FrameResources &FrameResourceManager::acquireNextFrame(void) {
	currentFrameIndex = (currentFrameIndex + 1) % maxFramesInFlight;
	frameResources[currentFrameIndex].inFlight.waitAndReset();
	frameResources[currentFrameIndex].command->reset();
	return frameResources[currentFrameIndex];
}


// Todo: only graphics queue family is used for both graphics and present. fuck this mean???
FrameResourceManager::FrameResourceManager(
	Allocator &allocator,
	uint32_t numFramesInFlight,
	vk::Extent2D renderTargetSize,
	vk::Extent2D maximumRenderTargetSize
) :
	allocator(allocator),
	maxFramesInFlight(numFramesInFlight),
	maxRenderTargetSize(maximumRenderTargetSize),
	renderTargetSize(renderTargetSize),
	commandPool(vk::CommandPoolCreateFlagBits::eResetCommandBuffer, global::pDevice->queues.graphics[0], global::pDevice->queues.graphicsFamily)
{
	// Create per frame resources
	frameResources.reserve(maxFramesInFlight);
	for (uint32_t frame = 0; frame < maxFramesInFlight; frame++) {
		frameResources.emplace_back(commandPool, allocator, maxRenderTargetSize);
	}
}

void FrameResourceManager::changeNumFramesInFlight(uint32_t numFramesInFlight) {
	waitUntilIdle();

	maxFramesInFlight = numFramesInFlight;
	currentFrameIndex = 0;

	// Need less resources
	while (frameResources.size() > maxFramesInFlight) {
		frameResources.pop_back();
	}

	// Need more resources
	while (frameResources.size() < maxFramesInFlight) {
		frameResources.emplace_back(commandPool, allocator, maxRenderTargetSize);
	}
}

void FrameResourceManager::changeRenderTargetSize(vk::Extent2D newSize) {
	renderTargetSize = newSize;

	if (renderTargetSize.width > maxRenderTargetSize.width || renderTargetSize.height > maxRenderTargetSize.height) {
		maxRenderTargetSize = vk::Extent2D{
			std::max(maxRenderTargetSize.width, renderTargetSize.width),
			std::max(maxRenderTargetSize.height, renderTargetSize.height)
		};

		oslDebug << "Resizing depth buffers to " << maxRenderTargetSize.width << ", " << maxRenderTargetSize.height;

		waitUntilIdle();
		for (auto &frame : frameResources) {
			frame.depthBuffer.destroy();
			frame.renderTarget.destroy();
		}

		for (auto &frame : frameResources) {
			frame.changeRenderTargetSize(maxRenderTargetSize);
		}
	}
}

}