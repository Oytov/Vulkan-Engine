#include "ove/common.hpp"
#include "ove/swapchain.hpp"
#include "ove/device.hpp"

#include "OytovSimpleLogging.hpp"

#include <iostream>

#define logicalDevice (global::pDevice->getLogicalDevice())

namespace ove
{

namespace internal
{
bool chooseSwapchainDetails(
	vk::PhysicalDevice device,
	const Window &window,
	uint32_t numSwapchainImages,
	vk::PresentModeKHR preferredPresentMode,
	SwapchainDetails *pSwapchainDetails
) {
	{// Surface capabilities
	vk::SurfaceCapabilitiesKHR surfaceCapabilities;
	try {
		surfaceCapabilities = device.getSurfaceCapabilitiesKHR(window.getSurface());
	} catch (std::exception const &e) {
		return false;
	}

	pSwapchainDetails->surfaceCapabilities = surfaceCapabilities;
	}

	{// Surface formats
	std::vector<vk::SurfaceFormatKHR> surfaceFormats;
	try {
		surfaceFormats = device.getSurfaceFormatsKHR(window.getSurface());
	} catch (std::exception const &e) {
		return false;
	}
	
	bool found = false;
	for (auto &i : surfaceFormats) {
		// oslDebug << "Surface format: " << static_cast<int>(i.format);
		if (i.format == vk::Format::eB8G8R8A8Srgb && i.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear) {
			pSwapchainDetails->format = i;
			found = true;
			// break;
		}
	}

	if (!found) {
		return false;	// Todo: support more formats
	}
	}

	{// Present modes
	std::vector<vk::PresentModeKHR> presentModes;
	try {
		presentModes = device.getSurfacePresentModesKHR(window.getSurface());
	} catch (std::exception const &e) {
		return false;
	}
	
	pSwapchainDetails->presentMode = vk::PresentModeKHR::eFifo;
	for (auto &i : presentModes) {
		if (i == preferredPresentMode) {
			pSwapchainDetails->presentMode = i;
			break;
		}
	}
	}

	{// Number of swapchain images
	vk::SurfaceCapabilitiesKHR &surfaceCapabilities = pSwapchainDetails->surfaceCapabilities;
	uint32_t minSwapchainImages = surfaceCapabilities.minImageCount;
	uint32_t maxSwapchainImages = surfaceCapabilities.maxImageCount == 0 ? UINT32_MAX : surfaceCapabilities.maxImageCount;
	pSwapchainDetails->swapchainImagesCount = std::clamp(numSwapchainImages, minSwapchainImages, maxSwapchainImages);
	}

	{// Swapchain extent
	vk::Extent2D &currentExtent = pSwapchainDetails->surfaceCapabilities.currentExtent;
	vk::Extent2D &minExtent = pSwapchainDetails->surfaceCapabilities.minImageExtent;
	vk::Extent2D &maxExtent = pSwapchainDetails->surfaceCapabilities.maxImageExtent;

	if (currentExtent.width == UINT32_MAX) {
		vk::Extent2D windowExtent = window.getFramebufferExtent();
		pSwapchainDetails->extent.setWidth( std::clamp(windowExtent.width,  minExtent.width,  maxExtent.width));
		pSwapchainDetails->extent.setHeight(std::clamp(windowExtent.height, minExtent.height, maxExtent.height));
	}
	else {
		pSwapchainDetails->extent = currentExtent;
	}
	}

	return true;
}
}

void InFlightResources::waitUntilIdle(void) const {
	vk::Fence *fences = static_cast<vk::Fence*>(OVE_ALLOCA(sizeof(vk::Fence) * maxFramesInFlight));
	for (size_t i = 0; i < maxFramesInFlight; i++) {
		fences[i] = frameResources[i].inFlight;
	}

	if (logicalDevice.waitForFences(maxFramesInFlight, fences, vk::True, UINT64_MAX) != vk::Result::eSuccess) {
		throw std::runtime_error("Failed to wait for fences");
	}
}

Texture InFlightResources::createDepthBuffer(vk::CommandBuffer command, vk::Fence fence) {
	Texture depthBuffer = allocator.allocateTexture(
		vk::ImageType::e2D,
		vk::Format::eD32Sfloat,
		{maxRenderTargetSize.width, maxRenderTargetSize.height, 1},
		vk::SampleCountFlagBits::e1,
		vk::ImageTiling::eOptimal,
		vk::ImageUsageFlagBits::eDepthStencilAttachment,
		vk::ImageAspectFlagBits::eDepth,
		vk::MemoryPropertyFlagBits::eDeviceLocal
	);

	command.begin(vk::CommandBufferBeginInfo{});

	vk::ImageMemoryBarrier barrier {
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

	command.pipelineBarrier(
		vk::PipelineStageFlagBits::eTopOfPipe,
		vk::PipelineStageFlagBits::eEarlyFragmentTests,
		{},
		0, nullptr,
		0, nullptr,
		1, &barrier
	);

	command.end();

	logicalDevice.resetFences(fence);

	global::pDevice->graphicsQueue.submit(
		vk::SubmitInfo{
			0, nullptr, nullptr,
			1, &command,
			0, nullptr
		},
		fence
	);

	if (logicalDevice.waitForFences(fence, vk::True, UINT64_MAX) != vk::Result::eSuccess) {
		throw std::runtime_error("Failed to wait for fence");
	}

	command.reset();

	return depthBuffer;
}

InFlightResources::InFlightResources(
	Allocator &allocator,
	uint32_t numFramesInFlight,
	uint32_t graphicsQueueFamily,
	vk::Extent2D renderTargetSize
) : allocator(allocator), maxFramesInFlight(numFramesInFlight), maxRenderTargetSize(renderTargetSize), renderTargetSize(renderTargetSize) {
	// Create command pool
	commandPool = logicalDevice.createCommandPool(
		{
			vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
			graphicsQueueFamily
		},
		vulkanAllocator
	);

	// Create per frame resources
	frameResources.resize(maxFramesInFlight);

	vk::SemaphoreCreateInfo semaphoreCreateInfo{};
	vk::FenceCreateInfo fenceCreateInfo{vk::FenceCreateFlagBits::eSignaled};
	vk::CommandBufferAllocateInfo allocateInfo{commandPool, vk::CommandBufferLevel::ePrimary, 1};

	for (auto &frame : frameResources) {
		frame.acquire  = logicalDevice.createSemaphore(semaphoreCreateInfo, vulkanAllocator);
		frame.inFlight = logicalDevice.createFence(fenceCreateInfo, vulkanAllocator);
		
		if (logicalDevice.allocateCommandBuffers(&allocateInfo, &frame.commandBuffer) != vk::Result::eSuccess) {
			throw std::runtime_error("Command buffer allocation failed");
		}

		frame.depthBuffer = createDepthBuffer(frame.commandBuffer, frame.inFlight);
	}
}


InFlightResources::~InFlightResources() {
	logicalDevice.destroyCommandPool(commandPool, vulkanAllocator);
	for (auto &frame : frameResources) {
		logicalDevice.destroySemaphore(frame.acquire, vulkanAllocator);
		logicalDevice.destroyFence(frame.inFlight, vulkanAllocator);
	}
}


void InFlightResources::changeNumFramesInFlight(uint32_t numFramesInFlight) {
	waitUntilIdle();

	maxFramesInFlight = numFramesInFlight;
	currentFrameIndex = 0;

	// Need less resources
	while (frameResources.size() > maxFramesInFlight) {
		auto &frame = frameResources.back();

		logicalDevice.destroySemaphore(frame.acquire);
		logicalDevice.destroyFence(frame.inFlight);
		logicalDevice.freeCommandBuffers(commandPool, 1, &frame.commandBuffer);
		allocator.freeTexture(frame.depthBuffer);

		// TODO: remove an actual depth texture

		frameResources.pop_back();
	}

	// Need more resources
	while (frameResources.size() < maxFramesInFlight) {
		vk::SemaphoreCreateInfo semaphoreCreateInfo{};
		vk::FenceCreateInfo fenceCreateInfo{vk::FenceCreateFlagBits::eSignaled};
		vk::CommandBufferAllocateInfo allocateInfo{commandPool, vk::CommandBufferLevel::ePrimary, 1};

		vk::Semaphore tempSemaphore = logicalDevice.createSemaphore(semaphoreCreateInfo, vulkanAllocator);
		vk::Fence tempFence = logicalDevice.createFence(fenceCreateInfo, vulkanAllocator);
		vk::CommandBuffer tempCommandBuffer;
		if (logicalDevice.allocateCommandBuffers(&allocateInfo, &tempCommandBuffer) != vk::Result::eSuccess) {
			throw std::runtime_error("Command buffer allocation failed");
		}
		Texture tempDepthBuffer = createDepthBuffer(tempCommandBuffer, tempFence);

		frameResources.push_back({tempSemaphore, tempFence, tempCommandBuffer, tempDepthBuffer});		// TODO: add an actual depth texture
	}
}

void InFlightResources::changeRenderTargetSize(vk::Extent2D newSize) {
	renderTargetSize = newSize;

	if (renderTargetSize.width > maxRenderTargetSize.width || renderTargetSize.height > maxRenderTargetSize.height) {
		maxRenderTargetSize = renderTargetSize;

		oslDebug << "Resizing depth buffers to " << maxRenderTargetSize.width << ", " << maxRenderTargetSize.height;

		waitUntilIdle();
		for (auto &frame : frameResources) {
			allocator.freeTexture(frame.depthBuffer);
			frame.depthBuffer = createDepthBuffer(frame.commandBuffer, frame.inFlight);
		}
	}
}


void Swapchain::_createSwapchain(
	uint32_t numSwapchainImages,
	vk::PresentModeKHR preferredPresentMode,
	vk::SwapchainKHR oldSwapchain
) {
	{// Create Swapchain
	internal::chooseSwapchainDetails(global::pDevice->getPhysicalDevice(), window, numSwapchainImages, preferredPresentMode, &details);

	const uint32_t *pQueueFamilyIndices;
	uint32_t queueFamilyIndexCount;
	vk::SharingMode sharingMode = global::pDevice->getGPUResourceSharingMode(&queueFamilyIndexCount, &pQueueFamilyIndices);

	vk::SwapchainCreateInfoKHR createInfo {
		{},
		window.getSurface(),
		details.swapchainImagesCount,
		details.format.format,
		details.format.colorSpace,
		details.extent,
		1,
		vk::ImageUsageFlagBits::eColorAttachment,
		sharingMode,
		queueFamilyIndexCount, pQueueFamilyIndices,
		details.surfaceCapabilities.currentTransform,
		vk::CompositeAlphaFlagBitsKHR::eOpaque,
		details.presentMode,
		vk::True,
		oldSwapchain
	};

	if (logicalDevice.createSwapchainKHR(&createInfo, vulkanAllocator, &swapchain) != vk::Result::eSuccess) {
		throw std::runtime_error("Swapchain creation failed");
	}
	}

	{// Images and image views
	images = logicalDevice.getSwapchainImagesKHR(swapchain);
	details.swapchainImagesCount = images.size();
	views.resize(images.size());

	for (size_t i = 0; i < images.size(); i++) {
		vk::ImageViewCreateInfo createInfo {
			{},
			images[i],
			vk::ImageViewType::e2D,
			details.format.format,
			{},
			{
				vk::ImageAspectFlagBits::eColor,
				0, 1,
				0, 1
			}
		};

		if (logicalDevice.createImageView(&createInfo, vulkanAllocator, &views[i]) != vk::Result::eSuccess) {
			throw std::runtime_error("Swapchain image views creation failed");
		}
	}
	}

	{// Submit semaphores
	// More semaphores are required
	while (details.swapchainImagesCount > submitSemaphores.size()) {
		submitSemaphores.push_back(logicalDevice.createSemaphore(vk::SemaphoreCreateInfo{}, vulkanAllocator));
	}

	// Less semaphores are required
	while (details.swapchainImagesCount < submitSemaphores.size()) {
		logicalDevice.destroySemaphore(submitSemaphores.back(), vulkanAllocator);
		submitSemaphores.pop_back();
	}
	}
}


Swapchain::Swapchain(
	const Window &window,
	uint32_t numSwapchainImages,
	uint32_t numFramesInFlight,
	vk::PresentModeKHR preferredPresentMode,
	Allocator &allocator
) : window(window), inFlightResources(allocator, numFramesInFlight, global::pDevice->graphicsQueueFamily, window.getFramebufferExtent()) {
	_createSwapchain(numSwapchainImages, preferredPresentMode, VK_NULL_HANDLE);
	oslInfo << "Swapchain created";
}


Swapchain::~Swapchain() {
	for (auto &i : submitSemaphores) {
		logicalDevice.destroySemaphore(i, vulkanAllocator);
	}

	for (auto &i : views) {
		logicalDevice.destroyImageView(i, vulkanAllocator);
	}

	logicalDevice.destroySwapchainKHR(swapchain, vulkanAllocator);
}


void Swapchain::recreate(
	uint32_t numSwapchainImages,
	vk::PresentModeKHR preferredPresentMode
) {
	window.waitUntilRestored(global::pGlfwContext->onMainThread());

	logicalDevice.waitIdle();

	// Cleanup
	for (auto &i : views) {
		logicalDevice.destroyImageView(i, vulkanAllocator);
	}

	vk::SwapchainKHR oldSwapchain = swapchain;

	_createSwapchain(numSwapchainImages, preferredPresentMode, oldSwapchain);

	logicalDevice.destroySwapchainKHR(oldSwapchain, vulkanAllocator);

	inFlightResources.changeRenderTargetSize(window.getFramebufferExtent());
}


void Swapchain::beginRendering(void) {
	vk::CommandBuffer commandBuffer = inFlightResources.getCommandBuffer();

	{// Acquire frame resources and swapchain image
	if (logicalDevice.waitForFences(inFlightResources.getInFlightFence(), vk::True, UINT64_MAX) != vk::Result::eSuccess) {
		throw std::runtime_error("Acquiring frame fence failed");
	}

	vk::Result res;
	while ( (res = logicalDevice.acquireNextImageKHR(
		swapchain,
		UINT64_MAX,
		inFlightResources.getAcquireSemaphore(),
		VK_NULL_HANDLE,
		&swapchainImageIndex
	)) != vk::Result::eSuccess ) {
		if (res == vk::Result::eSuboptimalKHR || res == vk::Result::eErrorOutOfDateKHR) {
			recreate(details.swapchainImagesCount, details.presentMode);
			std::cout << "Recreated swapchain in beginRendering()\n";
		}
		else {
			throw std::runtime_error("acquireNextImageKHR() failed");
		}
	}

	logicalDevice.resetFences(inFlightResources.getInFlightFence());

	commandBuffer.reset();
	commandBuffer.begin(vk::CommandBufferBeginInfo{});
	}

	{// Image layout transition
	vk::Image swapchainImage = images[swapchainImageIndex];

	vk::ImageMemoryBarrier barrier {
		{}, vk::AccessFlagBits::eColorAttachmentWrite,
		vk::ImageLayout::eUndefined, vk::ImageLayout::eColorAttachmentOptimal,
		VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
		swapchainImage,
		{
			vk::ImageAspectFlagBits::eColor,
			0, 1,
			0, 1
		}
	};

	commandBuffer.pipelineBarrier(
		vk::PipelineStageFlagBits::eTopOfPipe,
		vk::PipelineStageFlagBits::eColorAttachmentOutput,
		{},
		0, nullptr,
		0, nullptr,
		1, &barrier
	);
	}

	{// Begin dynamic rendering
	vk::ImageView swapchainImageView = views[swapchainImageIndex];

	vk::RenderingAttachmentInfo colorAttachment {
		swapchainImageView,
		vk::ImageLayout::eColorAttachmentOptimal,
		{}, {}, {},
		vk::AttachmentLoadOp::eClear,
		vk::AttachmentStoreOp::eStore,
		{{0.0f, 0.0f, 0.0f, 1.0f}}
	};

	vk::RenderingAttachmentInfo depthAttachment {
		inFlightResources.getDepthBuffer().getView(),
		vk::ImageLayout::eDepthAttachmentOptimal,
		{}, {}, {},
		vk::AttachmentLoadOp::eClear,
		vk::AttachmentStoreOp::eDontCare,
		{vk::ClearDepthStencilValue(0.0f)}		// Todo
	};

	vk::RenderingInfo renderingInfo{
		{},
		{{0, 0}, details.extent},
		1,
		{},
		1, &colorAttachment,
		&depthAttachment,
		nullptr
	};

	commandBuffer.beginRendering(&renderingInfo);
	}

	{// Viewport and scissor
	VkExtent2D renderTargetSize = window.getFramebufferExtent();

	vk::Viewport viewport {
		0.0f, 0.0f,
		(float)renderTargetSize.width, (float)renderTargetSize.height,
		0.0f, 1.0f
	};
	commandBuffer.setViewport(0, 1, &viewport);

	vk::Rect2D scissor {
		{0, 0}, renderTargetSize
	};
	commandBuffer.setScissor(0, 1, &scissor);
	}
}


bool Swapchain::endRendering(void) {
	vk::CommandBuffer commandBuffer = inFlightResources.getCommandBuffer();

	// End dynamic rendering
	commandBuffer.endRendering();

	{// Image layout transition
	vk::Image swapchainImage = images[swapchainImageIndex];

	vk::ImageMemoryBarrier barrier {
		vk::AccessFlagBits::eColorAttachmentWrite, {},
		vk::ImageLayout::eColorAttachmentOptimal, vk::ImageLayout::ePresentSrcKHR,
		VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
		swapchainImage,
		{
			vk::ImageAspectFlagBits::eColor,
			0, 1,
			0, 1
		}
	};

	commandBuffer.pipelineBarrier(
		vk::PipelineStageFlagBits::eColorAttachmentOutput,
		vk::PipelineStageFlagBits::eBottomOfPipe,
		{},
		0, nullptr,
		0, nullptr,
		1, &barrier
	);
	}

	{// Submit command buffer to the graphics queue
	commandBuffer.end();

	vk::Semaphore waitSemaphores[] = {inFlightResources.getAcquireSemaphore()};
	vk::PipelineStageFlags waitStages[] = {vk::PipelineStageFlagBits::eColorAttachmentOutput};
	vk::Semaphore signalSemaphores[] = {submitSemaphores[swapchainImageIndex]};

	vk::SubmitInfo submitInfo {
		1, waitSemaphores, waitStages,
		1, &commandBuffer,
		1, signalSemaphores
	};
	global::pDevice->graphicsQueue.submit(submitInfo, inFlightResources.getInFlightFence());
	}

	// Increment frame index
	inFlightResources.incrementFrameIndex();

	{// Present the swapchain image
	vk::Semaphore waitSemaphores[] = {submitSemaphores[swapchainImageIndex]};

	vk::PresentInfoKHR presentInfo {
		1, waitSemaphores,
		1, &swapchain, &swapchainImageIndex
	};

	vk::Result res = global::pDevice->presentQueue.presentKHR(&presentInfo);
	if (res == vk::Result::eSuccess || res == vk::Result::eSuboptimalKHR) {
		return true;
	}
	else if (res == vk::Result::eErrorOutOfDateKHR) {
		recreate(details.swapchainImagesCount, details.presentMode);
		std::cout << "Recreated swapchain in endRendering()\n";
	}
	else {
		throw std::runtime_error("presentKHR() failed.");
	}
	}

	return false;
}

}

#undef logicalDevice