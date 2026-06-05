#include "ove/common.hpp"
#include "ove/swapchain.hpp"
#include "ove/device.hpp"

#include <iostream>

namespace ove
{

/**
 * @brief Constructs an ove::InFlightResources.
 *
 * @param[in]	device					Vulkan logical device handle
 * @param[in]	numFramesInFlight		Number of frames in flight
 * @param[in]	graphicsQueueFamily		Family index of the graphics queue
 */
InFlightResources::InFlightResources(
	vk::Device device,
	uint32_t numFramesInFlight,
	uint32_t graphicsQueueFamily
) : device(device), maxFramesInFlight(numFramesInFlight) {
	{// Create command pool
	vk::CommandPoolCreateInfo createInfo{
		vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
		graphicsQueueFamily
	};
	commandPool = device.createCommandPool(createInfo, vulkanAllocator);
	}

	{// Create per frame resources
	frameResources.resize(maxFramesInFlight);

	vk::SemaphoreCreateInfo semaphoreCreateInfo{};
	vk::FenceCreateInfo fenceCreateInfo{vk::FenceCreateFlagBits::eSignaled};
	vk::CommandBufferAllocateInfo allocateInfo{commandPool, vk::CommandBufferLevel::ePrimary, 1};

	for (auto &frame : frameResources) {
		frame.acquire	= device.createSemaphore(semaphoreCreateInfo, vulkanAllocator);
		frame.inFlight	= device.createFence(fenceCreateInfo, vulkanAllocator);
		
		if (device.allocateCommandBuffers(&allocateInfo, &frame.commandBuffer) != vk::Result::eSuccess) {
			throw std::runtime_error("Command buffer allocation failed");
		}
	}
	}
}

/**
 * @brief Destructs an ove::InFlightResources.
 */
InFlightResources::~InFlightResources() {
	device.destroyCommandPool(commandPool, vulkanAllocator);
	for (auto &frame : frameResources) {
		device.destroySemaphore(frame.acquire, vulkanAllocator);
		device.destroyFence(frame.inFlight, vulkanAllocator);
	}
}

/**
 * @brief Changes the maximum number of frames in flight and manages resources.
 *
 * @param[in] numFramesInFlight New number of maximum frames in flight.
 */
void InFlightResources::changeNumFramesInFlight(uint32_t numFramesInFlight) {
	device.waitIdle();

	maxFramesInFlight = numFramesInFlight;
	currentFrameIndex = 0;

	// Need less resources
	while (frameResources.size() > maxFramesInFlight) {
		auto &frame = frameResources.back();

		device.destroySemaphore(frame.acquire);
		device.destroyFence(frame.inFlight);
		device.freeCommandBuffers(commandPool, 1, &frame.commandBuffer);

		frameResources.pop_back();
	}

	// Need more resources
	while (frameResources.size() < maxFramesInFlight) {
		vk::SemaphoreCreateInfo semaphoreCreateInfo{};
		vk::FenceCreateInfo fenceCreateInfo{vk::FenceCreateFlagBits::eSignaled};
		vk::CommandBufferAllocateInfo allocateInfo{commandPool, vk::CommandBufferLevel::ePrimary, 1};

		vk::Semaphore tempSemaphore = device.createSemaphore(semaphoreCreateInfo, vulkanAllocator);
		vk::Fence tempFence = device.createFence(fenceCreateInfo, vulkanAllocator);
		vk::CommandBuffer tempCommandBuffer;
		if (device.allocateCommandBuffers(&allocateInfo, &tempCommandBuffer) != vk::Result::eSuccess) {
			throw std::runtime_error("Command buffer allocation failed");
		}

		frameResources.push_back({tempSemaphore, tempFence, tempCommandBuffer});
	}
}


/**
 * @brief Returns whether a swapchain is supported on the physical device.
 *
 * @param[in]	device					Vulkan physical device handle
 * @param[in]	window					const ove::Window handle
 * @param[in]	numSwapchainImages		Number of swapchain images
 * @param[in]	preferredPresentMode	Presentation mode
 * @param[out]	pSwapchainDetails		Pointer to a struct SwapchainDetails
 *
 * @return true if swapchain is supported and vice versa.
 */
bool _chooseSwapchainDetails(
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
		if (i.format == vk::Format::eB8G8R8A8Srgb && i.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear) {
			pSwapchainDetails->format = i;
			found = true;
			break;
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

/**
 * @brief Creates the resources for the swapchain instance.
 *
 * @param[in]	numSwapchainImages		Number of swapchain images
 * @param[in]	preferredPresentMode	Presentation mode
 * @param[in]	oldSwapchain			vk::SwapchainKHR handle
 */
void Swapchain::_createSwapchain(
	uint32_t numSwapchainImages,
	vk::PresentModeKHR preferredPresentMode,
	vk::SwapchainKHR oldSwapchain
) {
	vk::Device logicalDevice = Global::pDevice->getLogicalDevice();

	{// Create Swapchain
	_chooseSwapchainDetails(Global::pDevice->getPhysicalDevice(), window, numSwapchainImages, preferredPresentMode, &details);

	const uint32_t *pQueueFamilyIndices;
	uint32_t queueFamilyIndexCount;
	vk::SharingMode sharingMode = Global::pDevice->getGPUResourceSharingMode(&queueFamilyIndexCount, &pQueueFamilyIndices);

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

/**
 * @brief Constructs an ove::Swapchain.
 *
 * @param[in]	device					const ove::Device reference
 * @param[in]	window					const ove::Window reference
 * @param[in]	numSwapchainImages		Number of swapchain images
 * @param[in]	numFramesInFlight		Number of frames in flight
 * @param[in]	preferredPresentMode	Presentation mode
 */
Swapchain::Swapchain(
	const Window &window,
	uint32_t numSwapchainImages,
	uint32_t numFramesInFlight,
	vk::PresentModeKHR preferredPresentMode
) :
	window(window),
	inFlightResources(Global::pDevice->getLogicalDevice(), numFramesInFlight, Global::pDevice->graphicsQueueFamily)
{
	_createSwapchain(numSwapchainImages, preferredPresentMode, VK_NULL_HANDLE);
}

/**
 * @brief Destructs an ove::Swapchain.
 */
Swapchain::~Swapchain() {
	vk::Device logicalDevice = Global::pDevice->getLogicalDevice();		// Todo: remove this

	for (auto &i : submitSemaphores) {
		logicalDevice.destroySemaphore(i, vulkanAllocator);
	}

	for (auto &i : views) {
		logicalDevice.destroyImageView(i, vulkanAllocator);
	}

	logicalDevice.destroySwapchainKHR(swapchain, vulkanAllocator);
}

/**
 * @brief Recreates the resources for the swapchain instance.
 *
 * @param[in]	numSwapchainImages		Number of swapchain images
 * @param[in]	preferredPresentMode	Presentation mode
 */
void Swapchain::recreate(
	uint32_t numSwapchainImages,
	vk::PresentModeKHR preferredPresentMode
) {
	vk::Device logicalDevice = Global::pDevice->getLogicalDevice();		// Todo: remove this

	window.waitUntilRestored(Global::pGlfwContext->onMainThread());

	logicalDevice.waitIdle();

	// Cleanup
	for (auto &i : views) {
		logicalDevice.destroyImageView(i, vulkanAllocator);
	}

	vk::SwapchainKHR oldSwapchain = swapchain;

	_createSwapchain(numSwapchainImages, preferredPresentMode, oldSwapchain);

	logicalDevice.destroySwapchainKHR(oldSwapchain, vulkanAllocator);
}

/**
 * @brief Prepares to render a frame.
 */
void Swapchain::beginRendering(void) {
	vk::Device logicalDevice = Global::pDevice->getLogicalDevice();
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

	vk::RenderingInfo renderingInfo{
		{},
		{{0, 0}, details.extent},
		1,
		{},
		1, &colorAttachment,
		nullptr, nullptr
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

/**
 * @brief Finishes rendering a frame, and presents it.
 *
 * @return true if the frame was presented and vice versa.
 */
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
	Global::pDevice->graphicsQueue.submit(submitInfo, inFlightResources.getInFlightFence());
	}

	// Increment frame index
	inFlightResources.incrementFrameIndex();

	{// Present the swapchain image
	vk::Semaphore waitSemaphores[] = {submitSemaphores[swapchainImageIndex]};

	vk::PresentInfoKHR presentInfo {
		1, waitSemaphores,
		1, &swapchain, &swapchainImageIndex
	};

	vk::Result res = Global::pDevice->presentQueue.presentKHR(&presentInfo);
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