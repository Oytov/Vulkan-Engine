#include "ove/swapchain.hpp"
#include "ove/device.hpp"
#include "ove/internal/internal.hpp"

#include "OytovSimpleLogging.hpp"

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
		if (i.format == vk::Format::eR8G8B8A8Srgb && i.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear) {
			oslDebug << "Found an RGB format";
		}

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
) : window(window), inFlightResources(allocator, numFramesInFlight, window.getFramebufferExtent()) {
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

	// auto t = window.getFramebufferExtent();
	// oslDebug << "Swapchain details: " << details.extent.width << ", " << details.extent.height;
	// oslDebug << "Framebuffer: " << t.width << ", " << t.height;
}


void Swapchain::beginRendering(void) {
	// Minimising causing viewport set to size (0, 0). This started happening randomly one day, some bs happening here TODO
	// window.waitUntilRestored(global::pGlfwContext->onMainThread());

	ove::CommandBuffer commandBuffer = inFlightResources.getCommandBuffer();

	{// Acquire frame resources and swapchain image
	if (logicalDevice.waitForFences(inFlightResources.getInFlightFence(), vk::True, UINT64_MAX) != vk::Result::eSuccess) {
		throw std::runtime_error("Acquiring frame fence failed");
	}
	logicalDevice.resetFences(inFlightResources.getInFlightFence());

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

	commandBuffer->reset();
	commandBuffer->begin(vk::CommandBufferBeginInfo{});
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

	commandBuffer->pipelineBarrier(
		vk::PipelineStageFlagBits::eTopOfPipe,
		vk::PipelineStageFlagBits::eColorAttachmentOutput,
		{},
		0, nullptr,
		0, nullptr,
		1, &barrier
	);
	}

	commandBuffer.beginBasicRendering(
		details.extent,
		inFlightResources.getCurrentFrameResources().renderTarget.getView(),
		inFlightResources.getDepthBuffer().getView(),
		views[swapchainImageIndex]
	);

	commandBuffer.setViewportAndScissor(details.extent);
}


bool Swapchain::endRendering(void) {
	ove::CommandBuffer commandBuffer = inFlightResources.getCommandBuffer();

	// End dynamic rendering
	commandBuffer->endRendering();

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

	commandBuffer->pipelineBarrier(
		vk::PipelineStageFlagBits::eColorAttachmentOutput,
		vk::PipelineStageFlagBits::eBottomOfPipe,
		{},
		0, nullptr,
		0, nullptr,
		1, &barrier
	);
	}

	{// Submit command buffer to the graphics queue
	commandBuffer->end();

	vk::Semaphore waitSemaphore = inFlightResources.getAcquireSemaphore();
	vk::PipelineStageFlags waitStage = vk::PipelineStageFlagBits::eColorAttachmentOutput;
	vk::Semaphore signalSemaphore = submitSemaphores[swapchainImageIndex];
	commandBuffer.submit(
		&waitSemaphore, &waitStage,
		&signalSemaphore,
		inFlightResources.getInFlightFence()
	);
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