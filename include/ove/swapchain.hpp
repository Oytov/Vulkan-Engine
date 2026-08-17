#ifndef ove_swapchain_hpp
#define ove_swapchain_hpp
#include "ove/window.hpp"
#include "ove/executionObjects.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{

namespace internal
{
/**
* @brief Stores details about a swapchain.
*/
struct SwapchainDetails {
	vk::SurfaceCapabilitiesKHR surfaceCapabilities;		///< Capabilities
	vk::SurfaceFormatKHR format;						///< Format and colorspace
	vk::PresentModeKHR presentMode;						///< Presentation mode
	uint32_t swapchainImagesCount;						///< Swapchain image count
	vk::Extent2D extent;								///< Framebuffer dimensions
};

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
bool chooseSwapchainDetails(
	vk::PhysicalDevice device,
	const Window &window,
	uint32_t numSwapchainImages,
	vk::PresentModeKHR preferredPresentMode,
	SwapchainDetails *pSwapchainDetails
) noexcept;
}


// Manages a swapchain image and it's view
struct SwapchainImage {
public:
	vk::Image image;
	vk::ImageView view;

	SwapchainImage(vk::Image image, vk::ImageView view) : image(image), view(view) {}

	~SwapchainImage() { _destroy(); }

	// Delete copy operators for RAII
	SwapchainImage(const SwapchainImage&) = delete;
	SwapchainImage& operator=(const SwapchainImage&) = delete;

	// Move constructor
	SwapchainImage(SwapchainImage &&other) noexcept { _move(other); }

	// Move assignment
	SwapchainImage& operator=(SwapchainImage &&other) noexcept {
		if (this != &other) {
			_destroy();
			_move(other);
		}
		return *this;
	}

private:
	void _move(SwapchainImage &) noexcept;
	void _destroy(void) noexcept;
};

class Swapchain {
private:
	const Window &window;

	vk::SwapchainKHR swapchain;
	internal::SwapchainDetails details;

	uint32_t swapchainImageIndex = UINT32_MAX;
	std::vector<ove::Semaphore> submitSemaphores;
	std::vector<ove::SwapchainImage> swapchainImages;

	/**
	 * @brief Creates the resources for the swapchain instance.
	 *
	 * @param[in]	numSwapchainImages		Number of swapchain images
	 * @param[in]	preferredPresentMode	Presentation mode
	 * @param[in]	oldSwapchain			vk::SwapchainKHR handle
	 */
	void _createSwapchain(
		uint32_t numSwapchainImages,
		vk::PresentModeKHR preferredPresentMode,
		vk::SwapchainKHR oldSwapchain
	);

public:
	/**
	 * @brief Constructs an ove::Swapchain.
	 *
	 * @param[in]	window					const ove::Window reference
	 * @param[in]	numSwapchainImages		Number of swapchain images
	 * @param[in]	numFramesInFlight		Number of frames in flight
	 * @param[in]	preferredPresentMode	Presentation mode
	 */
	Swapchain(const Window &window, uint32_t numSwapchainImages, vk::PresentModeKHR preferredPresentMode);

	/**
	 * @brief Destructs an ove::Swapchain.
	 */
	~Swapchain();		// TODO: VK_EXT_swapchain_maintenance1 

	// Delete copy operators for RAII
	Swapchain(const Swapchain&) = delete;
	Swapchain& operator=(const Swapchain&) = delete;

	/**
	 * @brief Recreates the resources for the swapchain instance.
	 */
	void recreate();

	vk::Result tryAcquireImage(vk::Semaphore acquireSemaphore);

	// Returns if the swapchain was recreated
	bool acquireImage(vk::Semaphore acquireSemaphore);

	const SwapchainImage &getCurrentSwapchainImage(void) const noexcept { return swapchainImages[swapchainImageIndex]; }

	vk::Semaphore getCurrentSubmitSemaphore(void) const noexcept { return submitSemaphores[swapchainImageIndex]; }

	// Returns if the swapchain was recreated
	bool present(void);

};

}

#endif // ove_swapchain_hpp