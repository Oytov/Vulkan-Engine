#ifndef ove_swapchain_hpp
#define ove_swapchain_hpp

#include "ove/window.hpp"
#include "ove/allocator.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{

namespace internal
{
/**
* @brief Stores in flight resources required by a single frame.
*/
struct FrameResource {
	vk::Semaphore acquire;				///< Image acquire semaphore
	vk::Fence inFlight;					///< In flight fence
	vk::CommandBuffer commandBuffer;	///< Current command buffer
	Texture depthBuffer;				///< Depth buffer
};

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


/**
 * @brief Class to handle in flight resources.
 */
class InFlightResources {
	private:
	Allocator &allocator;
	uint32_t maxFramesInFlight, currentFrameIndex = 0;
	vk::Extent2D maxRenderTargetSize, renderTargetSize;

	vk::CommandPool commandPool;
	std::vector<internal::FrameResource> frameResources;

	Texture createDepthBuffer(vk::CommandBuffer command, vk::Fence fence);

	public:
	/**
	 * @brief Constructs an ove::InFlightResources.
	 *
	 * @param[in]	numFramesInFlight		Number of frames in flight
	 * @param[in]	graphicsQueueFamily		Family index of the graphics queue
	 */
	InFlightResources(
		Allocator &allocator,
		uint32_t numFramesInFlight,
		uint32_t graphicsQueueFamily,
		vk::Extent2D renderTargetSize
	);

	/**
	 * @brief Destructs an ove::InFlightResources.
	 */
	~InFlightResources();

	// Delete copy operators for RAII
	InFlightResources(const InFlightResources&) = delete;
	InFlightResources& operator=(const InFlightResources&) = delete;

	void waitUntilIdle(void) const;

	/**
	 * @brief Gets the current acquire semaphore.
	 *
	 * @return vk::Semaphore handle.
	 */
	vk::Semaphore getAcquireSemaphore(void)  const {return frameResources[currentFrameIndex].acquire;}

	/**
	 * @brief Gets the current in flight fence.
	 *
	 * @return vk::Fence handle.
	 */
	vk::Fence getInFlightFence(void)		 const {return frameResources[currentFrameIndex].inFlight;}

	/**
	 * @brief Gets the current command buffer.
	 *
	 * @return vk::CommandBuffer handle.
	 */
	vk::CommandBuffer getCommandBuffer(void) const {return frameResources[currentFrameIndex].commandBuffer;}

	const Texture &getDepthBuffer(void)		 const {return frameResources[currentFrameIndex].depthBuffer;}

	vk::Extent2D getRenderTargetSize(void)	 const {return renderTargetSize;}

	float getRenderTargetAspect(void)		 const {return static_cast<float>(renderTargetSize.width) / renderTargetSize.height;}

	/**
	 * @brief Increments the current frame in flight index.
	 */
	void incrementFrameIndex(void) {currentFrameIndex = (currentFrameIndex + 1) % maxFramesInFlight;}

	/**
	 * @brief Changes the maximum number of frames in flight and manages resources.
	 *
	 * @param[in] numFramesInFlight New number of maximum frames in flight.
	 */
	void changeNumFramesInFlight(uint32_t numFramesInFlight);

	void changeRenderTargetSize(vk::Extent2D newSize);
};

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

	InFlightResources inFlightResources;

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
	 * @return const InFlightResources reference.
	 */
	const InFlightResources &getInflightResourceHandler(void) const {return inFlightResources;}

	/**
	 * @brief Returns a reference to the in flight resources handler.
	 *
	 * @return InFlightResources reference.
	 */
	InFlightResources &getInflightResourceHandler(void) {return inFlightResources;}

};

}

#endif // ove_swapchain_hpp