#ifndef ove_swapchain_hpp
#define ove_swapchain_hpp

#include "ove/window.hpp"
#include "ove/allocator.hpp"
#include "frameResources.hpp"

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
);
}


class Swapchain {
private:
	const Window &window;

	vk::SwapchainKHR swapchain;
	internal::SwapchainDetails details;

	// TODO: unify into one vector to save 32 bytes
	uint32_t swapchainImageIndex = UINT32_MAX;
	std::vector<vk::Image> images;
	std::vector<vk::ImageView> views;
	std::vector<vk::Semaphore> submitSemaphores;

	FrameResourceManager inFlightResources;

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
	Swapchain(
		const Window &window,
		uint32_t numSwapchainImages,
		uint32_t numFramesInFlight,
		vk::PresentModeKHR preferredPresentMode,
		Allocator &allocator
	);

	/**
	 * @brief Destructs an ove::Swapchain.
	 */
	~Swapchain();		// TODO: VK_EXT_swapchain_maintenance1 

	// Delete some operators for RAII
	Swapchain(const Swapchain&) = delete;
	Swapchain& operator=(const Swapchain&) = delete;

	/**
	 * @brief Recreates the resources for the swapchain instance.
	 *
	 * @param[in]	numSwapchainImages		Number of swapchain images
	 * @param[in]	preferredPresentMode	Presentation mode
	 */
	void recreate(
		uint32_t numSwapchainImages,
		vk::PresentModeKHR preferredPresentMode
	);

	/**
	 * @brief Changes maximum number of frames in flight.
	 *
	 * @param[in]	newMaximumFramesInFlight	New value
	 */
	void changeMaximumFramesInFlight(uint32_t newMaximumFramesInFlight) {inFlightResources.changeNumFramesInFlight(newMaximumFramesInFlight);}

	/**
	 * @brief Prepares to render a frame.
	 */
	void beginRendering(void);

	/**
	 * @brief Finishes rendering a frame, and presents it.
	 *
	 * @return true if the frame was presented and vice versa.
	 */
	bool endRendering(void);

	/**
	 * @brief Returns a const reference to the in flight resources handler.
	 *
	 * @return const FrameResourceManager reference.
	 */
	const FrameResourceManager &getInflightResourceHandler(void) const {return inFlightResources;}

	/**
	 * @brief Returns a reference to the in flight resources handler.
	 *
	 * @return FrameResourceManager reference.
	 */
	FrameResourceManager &getInflightResourceHandler(void) {return inFlightResources;}

};

}

#endif // ove_swapchain_hpp