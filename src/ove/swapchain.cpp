#include "ove/Swapchain.hpp"
#include "ove/Device.hpp"
#include "ove/Internal/Internal.hpp"

#include "OytovSimpleLogging.hpp"

namespace ove
{

static constexpr int maxSwapchainRecreateAttempts = 5;

namespace internal
{

// todo: fix this shit
bool chooseSwapchainDetails(
	vk::PhysicalDevice device,
	const Window &window,
	uint32_t numSwapchainImages,
	const vk::ArrayProxy<vk::PresentModeKHR> &preferredPresentModes,
	SwapchainDetails *pDetails
) {
	// Surface capabilities
	pDetails->surfaceCapabilities = device.getSurfaceCapabilitiesKHR(window.getSurface());

	{// Surface formats
	std::vector<vk::SurfaceFormatKHR> surfaceFormats = device.getSurfaceFormatsKHR(window.getSurface());

	bool found = false;
	for (auto &i : surfaceFormats) {
		oslDebug << vk::to_string(i.format) << ", " << vk::to_string(i.colorSpace);

		if (i.format == vk::Format::eB8G8R8A8Srgb && i.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear) {
			pDetails->format = i;
			found = true;
			// break;
		}
	}

	if (!found) {
		return false;	// Todo: support more formats
	}
	}

	{// Present modes
	pDetails->presentMode = vk::PresentModeKHR::eFifo;
	if (!preferredPresentModes.empty()) {
		std::vector<vk::PresentModeKHR> presentModes = device.getSurfacePresentModesKHR(window.getSurface());

		for (vk::PresentModeKHR preference : preferredPresentModes) {
			if (std::find(presentModes.begin(), presentModes.end(), preference) != presentModes.end()) {
				pDetails->presentMode = preference;
				break;
			}
		}
	}
	}

	{// Number of swapchain images
	if (numSwapchainImages) {
		const vk::SurfaceCapabilitiesKHR &surfaceCapabilities = pDetails->surfaceCapabilities;
		uint32_t minSwapchainImages = surfaceCapabilities.minImageCount;
		uint32_t maxSwapchainImages = surfaceCapabilities.maxImageCount == 0 ? UINT32_MAX : surfaceCapabilities.maxImageCount;
		pDetails->swapchainImagesCount = std::clamp(numSwapchainImages, minSwapchainImages, maxSwapchainImages);
	}
	}

	{// Swapchain extent
	vk::Extent2D &currentExtent = pDetails->surfaceCapabilities.currentExtent;
	vk::Extent2D &minExtent = pDetails->surfaceCapabilities.minImageExtent;
	vk::Extent2D &maxExtent = pDetails->surfaceCapabilities.maxImageExtent;

	if (currentExtent.width == UINT32_MAX) {
		vk::Extent2D windowExtent = window.getFramebufferExtent();
		pDetails->extent.setWidth( std::clamp(windowExtent.width,  minExtent.width,  maxExtent.width));
		pDetails->extent.setHeight(std::clamp(windowExtent.height, minExtent.height, maxExtent.height));
	}
	else {
		pDetails->extent = currentExtent;
	}
	}

	return true;
}
}

static vk::ImageView createSwapchainImageView(vk::Image swapchainImage, vk::Format format) {
	return logicalDevice.createImageView(
		{
			{},
			swapchainImage,
			vk::ImageViewType::e2D,
			format,
			{},
			{
				vk::ImageAspectFlagBits::eColor,
				0, 1,
				0, 1
			}
		},
		vulkanAllocator
	);
}


void SwapchainImage::move(SwapchainImage &other) noexcept {
	OVE_MOVE_HELPER(image);
	OVE_MOVE_HELPER(view);
}

void SwapchainImage::destroy(void) noexcept {
	OVE_DESTROY_HELPER(view, destroyImageView);
}

SwapchainImage& SwapchainImage::operator=(SwapchainImage &&other) noexcept {
	OVE_MOVE_ASSIGNMENT_HELPER();
}


void Swapchain::construct(
	uint32_t numSwapchainImages,
	const vk::ArrayProxy<vk::PresentModeKHR> &preferredPresentModes,
	vk::SwapchainKHR oldSwapchain
) {
	{// Create Swapchain
	internal::chooseSwapchainDetails(
		global::pDevice->getPhysicalDevice(),
		window,
		numSwapchainImages,
		preferredPresentModes,
		&_details
	);

	std::array involvedQueueFamilyIndices = {global::pDevice->queues.graphicsFamily, global::pDevice->queues.presentFamily};
	uint32_t queueFamilyIndexCount;
	uint32_t queueFamilyIndices[involvedQueueFamilyIndices.size()], *pQueueFamilyIndexCount;
	vk::SharingMode sharingMode = getSharingMode(involvedQueueFamilyIndices, &queueFamilyIndexCount, queueFamilyIndices, &pQueueFamilyIndexCount);

	swapchain = logicalDevice.createSwapchainKHR(
		{
			{},
			window.getSurface(),
			details.swapchainImagesCount,
			details.format.format,
			details.format.colorSpace,
			details.extent,
			1,
			vk::ImageUsageFlagBits::eColorAttachment,
			sharingMode,
			queueFamilyIndexCount, pQueueFamilyIndexCount,
			details.surfaceCapabilities.currentTransform,
			vk::CompositeAlphaFlagBitsKHR::eOpaque,
			details.presentMode,
			vk::True,
			oldSwapchain
		},
		vulkanAllocator
	);
	}

	// Swapchain Images
	std::vector<vk::Image>images = logicalDevice.getSwapchainImagesKHR(swapchain);
	_details.swapchainImagesCount = images.size();

	{// Create image views and add the image and its views to the vector
	swapchainImages.clear();
	for (const auto &image : images) {
		swapchainImages.emplace_back( image, createSwapchainImageView(image, details.format.format) );
	}
	}

	// Submit semaphores
	submitSemaphores.resize(details.swapchainImagesCount);
}


Swapchain::Swapchain(
	const Window &window,
	uint32_t numSwapchainImages,
	const vk::ArrayProxy<vk::PresentModeKHR> &preferredPresentModes
) : window(window) {
	construct(numSwapchainImages, preferredPresentModes, VK_NULL_HANDLE);
	oslInfo << "Swapchain created";
}


Swapchain::~Swapchain() {
	swapchainImages.clear();
	logicalDevice.destroySwapchainKHR(swapchain, vulkanAllocator);
}


void Swapchain::recreate() {
	window.waitUntilRestored();
	logicalDevice.waitIdle();

	vk::SwapchainKHR oldSwapchain = swapchain;

	construct(details.swapchainImagesCount, details.presentMode, oldSwapchain);

	logicalDevice.destroySwapchainKHR(oldSwapchain, vulkanAllocator);
}


vk::Result Swapchain::tryAcquireImage(vk::Semaphore acquireSemaphore) {
	vk::Result res = logicalDevice.acquireNextImageKHR(swapchain, UINT64_MAX, acquireSemaphore, VK_NULL_HANDLE, &swapchainImageIndex);

	switch (res) {
	case vk::Result::eSuccess:
	case vk::Result::eSuboptimalKHR:
	case vk::Result::eErrorOutOfDateKHR:
		return res;
	default:
		throw vk::SystemError(res, "logicalDevice.acquireNextImageKHR()");
	}
}

bool Swapchain::acquireImage(vk::Semaphore acquireSemaphore) {
	bool recreated = false;
	vk::Result res;
	for (
		int i = 1;
		(res = tryAcquireImage(acquireSemaphore)) == vk::Result::eErrorOutOfDateKHR;
		i++
	) {
		// Some issue as too many swapchain recreation attempts
		if (i > maxSwapchainRecreateAttempts) {
			throw std::runtime_error("Attempted too many swapchain recreations in one Swapchain::acquireImage() call");
		}

		// Recreate swapchain
		recreate();
		recreated = true;
		oslDebug << "Recreated swapchain in Swapchain::acquireImage()";

		// Suspicious amount of swapchain recreations
		if (i > 1) {
			oslWarn << "Recreated swapchain " << i << " times in one Swapchain::acquireImage() call";
		}
	}

	return recreated;
}

bool Swapchain::present(void) {
	const vk::Semaphore waitSemaphores[] = {getCurrentSubmitSemaphore()};

	vk::PresentInfoKHR presentInfo {
		1, waitSemaphores,
		1, &swapchain, &swapchainImageIndex
	};
	vk::Result res = global::pDevice->queues.present[0].presentKHR(&presentInfo);

	// Recreate
	if (res == vk::Result::eSuboptimalKHR || res == vk::Result::eErrorOutOfDateKHR) {
		recreate();
		oslDebug << "Recreated swapchain in Swapchain::present()";
		return true;
	}

	// Success
	if (res == vk::Result::eSuccess) {
		return false;
	}

	throw vk::SystemError(res, "presentQueue.presentKHR()");
}

}