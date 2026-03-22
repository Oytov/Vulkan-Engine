#ifndef ove_engine_hpp
#define ove_engine_hpp

#include <vulkan/vulkan.hpp>

#include "engine/window.hpp"
#include "engine/device.hpp"
#include "engine/swapchain.hpp"

namespace ove
{
//

class Instance {
	private:
	vk::Instance instance;
	vk::DebugUtilsMessengerEXT messenger;

	public:
	explicit Instance(bool validationLayers);
	~Instance();

	// Delete some operators for RAII
	Instance(const Instance&) = delete;
	Instance& operator=(const Instance&) = delete;

	// Getters
	vk::Instance getInstance(void) const;
};

class CleanupHelp {
	private:
	vk::Device logicalDevice;

	public:
	CleanupHelp(vk::Device logicalDevice) : logicalDevice(logicalDevice) {}
	~CleanupHelp() {
		logicalDevice.waitIdle();
	}

	// Delete some operators for RAII
	CleanupHelp(const CleanupHelp&) = delete;
	CleanupHelp& operator=(const CleanupHelp&) = delete;
};

class Engine {
	private:
	GLFWContext glfwCtx;
	Instance inst;
	Window window;
	Device device;
	Swapchain swapchain;

	CleanupHelp cleanup;

	public:
	Engine(
		int width,
		int height,
		const char *title,
		bool validationLayers,
		uint32_t numSwapchainImages,
		uint32_t numFramesInFlight,
		vk::PresentModeKHR preferredPresentMode
	);

	// Delete some operators for RAII
	Engine(const Engine&) = delete;
	Engine& operator=(const Engine&) = delete;

	// Getters
	const Window &getWindow(void) const;

	// Rendering
	bool beginRendering(void) {return swapchain.beginRendering();}
	bool endRendering(void) {return swapchain.endRendering();}

	// Change frames in flight count
	void changeMaxFramesInFlight(uint32_t newMaxFramesInFlight) {swapchain.changeMaxFramesInFlight(newMaxFramesInFlight);}
};

}



#endif // ove_engine_hpp