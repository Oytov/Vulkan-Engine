#include "engine/swapchain.hpp"
#include "engine/common.hpp"

#include <thread>

namespace ove
{

// Swapchain support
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

void Swapchain::_createSwapchain(
	uint32_t numSwapchainImages,
	vk::PresentModeKHR preferredPresentMode,
	vk::SwapchainKHR oldSwapchain
) {
	{// Create Swapchain
	_chooseSwapchainDetails(device.getPhysicalDevice(), window, numSwapchainImages, preferredPresentMode, &details);

	vk::SharingMode sharingMode;
	uint32_t queueFamilyIndexCount, *pQueueFamilyIndices;
	uint32_t families[2] = {device.graphicsQueueFamily, device.presentQueueFamily};
	if (device.graphicsQueueFamily == device.presentQueueFamily) {
		sharingMode = vk::SharingMode::eExclusive;
		queueFamilyIndexCount = 0;
		pQueueFamilyIndices = nullptr;
	}
	else {
		sharingMode = vk::SharingMode::eConcurrent;
		queueFamilyIndexCount = 2;
		pQueueFamilyIndices = families;
	}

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

	if (device.getLogicalDevice().createSwapchainKHR(&createInfo, vulkanAllocator, &swapchain) != vk::Result::eSuccess) {
		throw std::runtime_error("Swapchain creation failed");
	}
	}

	{// Images and image views
	images = device.getLogicalDevice().getSwapchainImagesKHR(swapchain);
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

		if (device.getLogicalDevice().createImageView(&createInfo, vulkanAllocator, &views[i]) != vk::Result::eSuccess) {
			throw std::runtime_error("Swapchain image views creation failed");
		}
	}
	}

	{// Submit semaphores
	// More semaphores are required
	while (details.swapchainImagesCount > submitSemaphores.size()) {
		submitSemaphores.push_back(device.getLogicalDevice().createSemaphore(vk::SemaphoreCreateInfo{}, vulkanAllocator));
	}

	// Less semaphores are required
	while (details.swapchainImagesCount < submitSemaphores.size()) {
		device.getLogicalDevice().destroySemaphore(submitSemaphores.back(), vulkanAllocator);
		submitSemaphores.pop_back();
	}
	}
}

void Swapchain::_createInFlightResources(uint32_t numFramesInFlight) {
	{// Acquire semaphores
	// More semaphores are required
	while (numFramesInFlight > acquireSemaphores.size()) {
		acquireSemaphores.push_back(device.getLogicalDevice().createSemaphore(vk::SemaphoreCreateInfo{}, vulkanAllocator));
	}

	// Less semaphores are required
	while (numFramesInFlight < acquireSemaphores.size()) {
		device.getLogicalDevice().destroySemaphore(acquireSemaphores.back(), vulkanAllocator);
		acquireSemaphores.pop_back();
	}
	}

	{// In flight fences
	// More fences are required
	while (numFramesInFlight > inFlightFences.size()) {
		inFlightFences.push_back(device.getLogicalDevice().createFence(vk::FenceCreateInfo{vk::FenceCreateFlagBits::eSignaled}, vulkanAllocator));
	}

	// TODO: check that all fences are signaled
	for (auto &fence : inFlightFences) {
		if (device.getLogicalDevice().getFenceStatus(fence) != vk::Result::eSuccess) {
			std::runtime_error("Unsignaled fence");
		}
	}

	// Less fences are required
	while (numFramesInFlight < inFlightFences.size()) {
		device.getLogicalDevice().destroyFence(inFlightFences.back(), vulkanAllocator);
		inFlightFences.pop_back();
	}
	}

	{// Command buffers
	if (commandBuffers.empty()) {
		vk::CommandPoolCreateInfo createInfo{
			vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
			device.graphicsQueueFamily
		};
		cmdPool = device.getLogicalDevice().createCommandPool(createInfo, vulkanAllocator);
	}
	else {
		device.getLogicalDevice().freeCommandBuffers(cmdPool, commandBuffers);
		commandBuffers.clear();
	}

	vk::CommandBufferAllocateInfo allocateInfo {
		cmdPool,
		vk::CommandBufferLevel::ePrimary,
		numFramesInFlight
	};
	commandBuffers.resize(numFramesInFlight);
	if (device.getLogicalDevice().allocateCommandBuffers(&allocateInfo, commandBuffers.data()) != vk::Result::eSuccess) {
		throw std::runtime_error("Command buffer allocation failed");
	}
	}
}

Swapchain::Swapchain(
	const Device &device,
	const Window &window,
	uint32_t numSwapchainImages,
	uint32_t numFramesInFlight,
	vk::PresentModeKHR preferredPresentMode
) : device(device), window(window), maxFramesInFlight(numFramesInFlight), frameInFlightIndex(0) {
	_createSwapchain(numSwapchainImages, preferredPresentMode, VK_NULL_HANDLE);
	_createInFlightResources(numFramesInFlight);
}

Swapchain::~Swapchain() {
	for (auto &i : submitSemaphores) {
		device.getLogicalDevice().destroySemaphore(i, vulkanAllocator);
	}

	for (auto &i : acquireSemaphores) {
		device.getLogicalDevice().destroySemaphore(i, vulkanAllocator);
	}

	for (auto &i : inFlightFences) {
		device.getLogicalDevice().destroyFence(i, vulkanAllocator);
	}

	for (auto &i : views) {
		device.getLogicalDevice().destroyImageView(i, vulkanAllocator);
	}

	device.getLogicalDevice().destroyCommandPool(cmdPool, vulkanAllocator);

	device.getLogicalDevice().destroySwapchainKHR(swapchain, vulkanAllocator);
}


uint32_t Swapchain::getFrameInFlightIndex(void) const {
	return frameInFlightIndex;
}

// Private getters
vk::Semaphore Swapchain::getCurrentAcquireSemaphore(void) const{
	return acquireSemaphores[frameInFlightIndex];
}

vk::Semaphore Swapchain::getCurrentSubmitSemaphore(void) const {
	return submitSemaphores[swapchainImageIndex];
}

vk::Fence Swapchain::getCurrentInFlightFence(void) const{
	return inFlightFences[frameInFlightIndex];
}

vk::CommandBuffer Swapchain::getCurrentCommandBuffer(void) const {
	return commandBuffers[frameInFlightIndex];
}

// Recreate swapchain
void Swapchain::recreate(
	uint32_t numSwapchainImages,
	vk::PresentModeKHR preferredPresentMode
) {
	vk::Extent2D extent = window.getFramebufferExtent();
	while (extent.width == 0 || extent.height == 0) {
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
		window.pollEvents();
		extent = window.getFramebufferExtent();
	}

	device.getLogicalDevice().waitIdle();

	// Cleanup
	for (auto &i : views) {
		device.getLogicalDevice().destroyImageView(i, vulkanAllocator);
	}

	vk::SwapchainKHR oldSwapchain = swapchain;

	_createSwapchain(numSwapchainImages, preferredPresentMode, oldSwapchain);

	device.getLogicalDevice().destroySwapchainKHR(oldSwapchain, vulkanAllocator);
}

void Swapchain::changeMaxFramesInFlight(uint32_t newMaxFramesInFlight) {
	device.getLogicalDevice().waitIdle();

	maxFramesInFlight = newMaxFramesInFlight;
	_createInFlightResources(newMaxFramesInFlight);
}

bool Swapchain::beginRendering(void) {
	vk::CommandBuffer commandBuffer = getCurrentCommandBuffer();

	{// Acquire frame resources and swapchain image
	if (device.getLogicalDevice().waitForFences(getCurrentInFlightFence(), vk::True, UINT64_MAX) != vk::Result::eSuccess) {
		throw std::runtime_error("Acquiring frame fence failed");
	}

	if (device.getLogicalDevice().acquireNextImageKHR(
		swapchain,
		UINT64_MAX,
		getCurrentAcquireSemaphore(),
		VK_NULL_HANDLE,
		&swapchainImageIndex
	) != vk::Result::eSuccess) {
		recreate(details.swapchainImagesCount, details.presentMode);
		return false;
	}

	device.getLogicalDevice().resetFences(getCurrentInFlightFence());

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

	return true;
}

bool Swapchain::endRendering(void) {
	vk::CommandBuffer commandBuffer = getCurrentCommandBuffer();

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

	vk::Semaphore waitSemaphores[] = {getCurrentAcquireSemaphore()};
	vk::PipelineStageFlags waitStages[] = {vk::PipelineStageFlagBits::eColorAttachmentOutput};
	vk::Semaphore signalSemaphores[] = {getCurrentSubmitSemaphore()};

	vk::SubmitInfo submitInfo {
		1, waitSemaphores, waitStages,
		1, &commandBuffer,
		1, signalSemaphores
	};
	device.graphicsQueue.submit(submitInfo, getCurrentInFlightFence());
	}

	// Increment frame index
	frameInFlightIndex = (frameInFlightIndex + 1) % maxFramesInFlight;

	{// Present the swapchain image
	vk::Semaphore waitSemaphores[] = {getCurrentSubmitSemaphore()};

	vk::PresentInfoKHR presentInfo {
		1, waitSemaphores,
		1, &swapchain, &swapchainImageIndex
	};

	vk::Result res = device.presentQueue.presentKHR(&presentInfo);
	if (res == vk::Result::eSuccess || res == vk::Result::eSuboptimalKHR) {
		return true;
	}

	recreate(details.swapchainImagesCount, details.presentMode);
	}

	return false;
}

}