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
	 * @param[out]	pDetails				Pointer to a struct SwapchainDetails
	 *
	 * @return true if swapchain is supported and vice versa.
	 */
	bool chooseSwapchainDetails(
		vk::PhysicalDevice device,
		const Window &window,
		uint32_t numSwapchainImages,
		const vk::ArrayProxy<vk::PresentModeKHR> &preferredPresentModes,
		SwapchainDetails *pDetails
	);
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

constexpr std::array vsyncPresentModes = {vk::PresentModeKHR::eFifo};

constexpr std::array noVsyncPresentModes = {vk::PresentModeKHR::eMailbox, vk::PresentModeKHR::eImmediate};

class Swapchain {
public:
	const internal::SwapchainDetails &details = _details;

	/**
	 * @brief Constructs an ove::Swapchain.
	 *
	 * @param[in]	window					const ove::Window reference
	 * @param[in]	numSwapchainImages		Number of swapchain images
	 * @param[in]	preferredPresentModes	Array proxy of preferred present modes in descending preference
	 */
	Swapchain(
		const Window &window,
		uint32_t numSwapchainImages,
		const vk::ArrayProxy<vk::PresentModeKHR> &preferredPresentModes = {}
	);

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

	// Returns true if the swapchain was recreated
	bool present(void);

private:
	const Window &window;

	vk::SwapchainKHR swapchain;
	internal::SwapchainDetails _details;

	uint32_t swapchainImageIndex = UINT32_MAX;
	std::vector<ove::Semaphore> submitSemaphores;
	std::vector<ove::SwapchainImage> swapchainImages;

	/**
	 * @brief Creates the resources for the swapchain instance.
	 *
	 * @param[in]	numSwapchainImages		Number of swapchain images
	 * @param[in]	preferredPresentModes	Array proxy of preferred present modes in descending preference
	 * @param[in]	oldSwapchain			vk::SwapchainKHR handle
	 */
	void construct(
		uint32_t numSwapchainImages,
		const vk::ArrayProxy<vk::PresentModeKHR> &preferredPresentModes,
		vk::SwapchainKHR oldSwapchain
	);
};

}

#endif // ove_swapchain_hpp