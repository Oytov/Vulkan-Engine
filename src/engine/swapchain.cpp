#include "ove/swapchain.hpp"
#include "ove/device.hpp"
#include "ove/internal/internal.hpp"

#include "OytovSimpleLogging.hpp"

namespace ove
{

static constexpr int maxSwapchainRecreateAttempts = 5;

namespace internal
{
bool chooseSwapchainDetails(
	vk::PhysicalDevice device,
	const Window &window,
	uint32_t numSwapchainImages,
	vk::PresentModeKHR preferredPresentMode,
	SwapchainDetails *pSwapchainDetails
) noexcept {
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
	uint32_t count;
	vk::Result res = device.getSurfaceFormatsKHR(window.getSurface(), &count, nullptr);
	if (!(res == vk::Result::eSuccess || res == vk::Result::eIncomplete)) return false;

	std::vector<vk::SurfaceFormatKHR> surfaceFormats(count);
	res = device.getSurfaceFormatsKHR(window.getSurface(), &count, surfaceFormats.data());
	if (!(res == vk::Result::eSuccess || res == vk::Result::eIncomplete)) return false;

	bool found = false;
	for (auto &i : surfaceFormats) {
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


void SwapchainImage::_move(SwapchainImage &other) noexcept {
	image = other.image;
	view  = other.view;
	other.image = VK_NULL_HANDLE;
	other.view  = VK_NULL_HANDLE;
}

void SwapchainImage::_destroy(void) noexcept {
	if (view != VK_NULL_HANDLE) logicalDevice.destroyImageView(view, vulkanAllocator);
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
			queueFamilyIndexCount, pQueueFamilyIndices,
			details.surfaceCapabilities.currentTransform,
			vk::CompositeAlphaFlagBitsKHR::eOpaque,
			details.presentMode,
			vk::True,
			oldSwapchain
		},
		vulkanAllocator
	);
	}

	vk::Image *images = nullptr;
	{// Swapchain Images
	vk::Result res = logicalDevice.getSwapchainImagesKHR(swapchain, &details.swapchainImagesCount, nullptr);
	if (res != vk::Result::eSuccess) {
		throw vk::SystemError(res, "logicalDevice.getSwapchainImagesKHR()");
	}

	images = OVE_ALLOCA(vk::Image, details.swapchainImagesCount);

	res = logicalDevice.getSwapchainImagesKHR(swapchain, &details.swapchainImagesCount, images);
	if (res != vk::Result::eSuccess) {
		throw vk::SystemError(res, "logicalDevice.getSwapchainImagesKHR()");
	}
	}

	{// Create image views and add the image and its views to the vector
	swapchainImages.clear();
	for (size_t i = 0; i < details.swapchainImagesCount; i++) {
		swapchainImages.emplace_back(
			images[i],
			createSwapchainImageView(images[i], details.format.format)
		);
	}
	}

	// Submit semaphores
	submitSemaphores.resize(details.swapchainImagesCount);
}


Swapchain::Swapchain(const Window &window, uint32_t numSwapchainImages, vk::PresentModeKHR preferredPresentMode) : window(window) {
	_createSwapchain(numSwapchainImages, preferredPresentMode, VK_NULL_HANDLE);
	oslInfo << "Swapchain created";
}


Swapchain::~Swapchain() {
	logicalDevice.destroySwapchainKHR(swapchain, vulkanAllocator);
}


void Swapchain::recreate() {
	window.waitUntilRestored();
	logicalDevice.waitIdle();

	vk::SwapchainKHR oldSwapchain = swapchain;

	_createSwapchain(details.swapchainImagesCount, details.presentMode, oldSwapchain);

	logicalDevice.destroySwapchainKHR(oldSwapchain, vulkanAllocator);

	// inFlightResources.changeRenderTargetSize(window.getFramebufferExtent());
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
	vk::Result res = global::pDevice->presentQueue.presentKHR(&presentInfo);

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