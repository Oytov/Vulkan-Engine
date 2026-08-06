#include "ove/frameResources.hpp"
#include "ove/internal/internal.hpp"

#include "OytovSimpleLogging.hpp"

namespace ove
{

namespace internal
{

void FrameResources::createDepthBuffer(vk::Extent2D renderTargetSize) {
	{// Allocate the textures
	depthBuffer = pAllocator->allocateTexture(
		vk::ImageType::e2D,
		vk::Format::eD32Sfloat,
		{renderTargetSize.width, renderTargetSize.height, 1},
		vk::SampleCountFlagBits::e4,
		vk::ImageTiling::eOptimal,
		vk::ImageUsageFlagBits::eDepthStencilAttachment,
		vk::ImageAspectFlagBits::eDepth,
		vk::MemoryPropertyFlagBits::eDeviceLocal
	);

	renderTarget = pAllocator->allocateTexture(
		vk::ImageType::e2D,
		vk::Format::eB8G8R8A8Srgb,
		{renderTargetSize.width, renderTargetSize.height, 1},
		vk::SampleCountFlagBits::e4,
		vk::ImageTiling::eOptimal,
		vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eTransientAttachment,
		vk::ImageAspectFlagBits::eColor,
		vk::MemoryPropertyFlagBits::eDeviceLocal
	);
	}

	// Record commands to transition buffer to optimal layout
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
	inFlight.reset();
	command.submit(
		nullptr, nullptr,
		nullptr,
		inFlight
	);
	if (inFlight.wait(UINT64_MAX) != vk::Result::eSuccess) {
		throw std::runtime_error("Failed to wait for fence");
	}
	command->reset();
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
	command(pCommandPool->allocateCommandBuffer())
{
	createDepthBuffer(renderTargetSize);
}

FrameResources::~FrameResources() {
	if (pCommandPool)
		pCommandPool->freeCommandBuffer(command);

	if (pAllocator) {
		pAllocator->freeTexture(depthBuffer);
		pAllocator->freeTexture(renderTarget);
	}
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
	pAllocator->freeTexture(depthBuffer);
	pAllocator->freeTexture(renderTarget);
	createDepthBuffer(renderTargetSize);
}

}

void FrameResourceManager::waitUntilIdle(void) const {
	vk::Fence *fences = static_cast<vk::Fence*>(OVE_ALLOCA(sizeof(vk::Fence) * maxFramesInFlight));
	for (size_t i = 0; i < maxFramesInFlight; i++) {
		fences[i] = frameResources[i].inFlight;
	}

	if (logicalDevice.waitForFences(maxFramesInFlight, fences, vk::True, UINT64_MAX) != vk::Result::eSuccess) {
		throw std::runtime_error("Failed to wait for fences");
	}
}

// Todo: only graphics queue family is used for both graphics and present
FrameResourceManager::FrameResourceManager(
	Allocator &allocator,
	uint32_t numFramesInFlight,
	vk::Extent2D renderTargetSize
) :
	allocator(allocator),
	maxFramesInFlight(numFramesInFlight),
	maxRenderTargetSize(renderTargetSize),
	renderTargetSize(renderTargetSize),
	commandPool(vk::CommandPoolCreateFlagBits::eResetCommandBuffer, QueueFamily::graphics)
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
		maxRenderTargetSize = renderTargetSize;

		oslDebug << "Resizing depth buffers to " << maxRenderTargetSize.width << ", " << maxRenderTargetSize.height;

		waitUntilIdle();
		for (auto &frame : frameResources) {
			frame.changeRenderTargetSize(maxRenderTargetSize);
		}
	}
}

}