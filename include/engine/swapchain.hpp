#ifndef ove_swapchain_hpp
#define ove_swapchain_hpp

#include "engine/window.hpp"
#include "engine/device.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{

struct SwapchainDetails {
	vk::SurfaceCapabilitiesKHR surfaceCapabilities;
	vk::SurfaceFormatKHR format;
	vk::PresentModeKHR presentMode;
	uint32_t swapchainImagesCount;
	vk::Extent2D extent;
};

bool _chooseSwapchainDetails(
	vk::PhysicalDevice device,
	const Window &window,
	uint32_t numSwapchainImages,
	vk::PresentModeKHR preferredPresentMode,
	SwapchainDetails *pSwapchainDetails
);

class Swapchain {
	private:
	const Device &device;
	const Window &window;

	vk::SwapchainKHR swapchain;
	SwapchainDetails details;
	std::vector<vk::Image> images;
	std::vector<vk::ImageView> views;
	
	// Todo: when recreating swapchain/changing frame in flight count
	std::vector<vk::Semaphore> submitSemaphores;
	std::vector<vk::Semaphore> acquireSemaphores;
	std::vector<vk::Fence> inFlightFences;
	vk::CommandPool cmdPool;
	std::vector<vk::CommandBuffer> commandBuffers;

	uint32_t maxFramesInFlight, swapchainImageIndex, frameInFlightIndex;

	void _createSwapchain(
		uint32_t numSwapchainImages,
		vk::PresentModeKHR preferredPresentMode,
		vk::SwapchainKHR oldSwapchain
	);
	void _createInFlightResources(uint32_t numFramesInFlight);

	// Private getters
	vk::Semaphore getCurrentSubmitSemaphore(void) const;
	vk::Semaphore getCurrentAcquireSemaphore(void) const;
	vk::Fence getCurrentInFlightFence(void) const;

	public:
	Swapchain(
		const Device &device,
		const Window &window,
		uint32_t numSwapchainImages,
		uint32_t numFramesInFlight,
		vk::PresentModeKHR preferredPresentMode
	);

	~Swapchain();		// TODO: VK_EXT_swapchain_maintenance1 

	// Delete some operators for RAII
	Swapchain(const Swapchain&) = delete;
	Swapchain& operator=(const Swapchain&) = delete;

	// Getters
	uint32_t getFrameInFlightIndex(void) const;
	vk::CommandBuffer getCurrentCommandBuffer(void) const;		// Should only be called after a successful beginRendering()

	// Recreate swapchain
	void recreate(
		uint32_t numSwapchainImages,
		vk::PresentModeKHR preferredPresentMode
	);

	void changeMaxFramesInFlight(uint32_t newMaxFramesInFlight);

	// Rendering related
	bool beginRendering(void);
	bool endRendering(void);
};

}

#endif // ove_swapchain_hpp