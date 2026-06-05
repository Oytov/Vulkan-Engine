// #include <iostream>

#include <ove/ove.hpp>

#include <windows.h>

double pythonLikeTime(void) {
	FILETIME ft;
	ULARGE_INTEGER ull;

	GetSystemTimePreciseAsFileTime(&ft);
	ull.LowPart = ft.dwLowDateTime;
	ull.HighPart = ft.dwHighDateTime;

	return ull.QuadPart / 10000000.0 - 11644473600.0;		// Windows file time to unix time conversion
}

int main() {
	constexpr bool validationLayersEnabled = true;
	ove::GLFWContext glfwContext;
	ove::Instance instance(validationLayersEnabled);
	ove::Window window(854, 480, "Oytov's Vulkan Engine");
	ove::Device device(window, 3, vk::PresentModeKHR::eFifo);
	ove::Swapchain swapchain(window, 3, 2, vk::PresentModeKHR::eFifo);
	ove::InFlightResources &ifr = swapchain.getInflightResourceHandler();
	ove::PipelineManager pipelineManager;

	vk::PipelineLayout layout = pipelineManager.createPipelineLayout(0, nullptr, 0, nullptr);

	vk::Pipeline pipeline;
	{// Create pipeline
	ove::ShaderModule vertModule("Shaders/vert.spv");
	ove::ShaderModule fragModule("Shaders/frag.spv");

	pipeline = pipelineManager.createPipeline(
		layout,
		vertModule, fragModule,
		0, nullptr, 0, nullptr,
		vk::PrimitiveTopology::eTriangleList, vk::False, vk::PolygonMode::eFill,
		vk::CullModeFlagBits::eBack, vk::FrontFace::eClockwise,
		vk::False, vk::False, vk::CompareOp::eLess,
		true
	);
	}



	{
		ove::Allocator allocator;
		allocator.allocateBuffer(100, vk::BufferUsageFlagBits::eVertexBuffer, {});
	}

	

	while (!window.shouldClose()) {
		window.pollEvents();

		swapchain.beginRendering();
		vk::CommandBuffer commandBuffer = ifr.getCommandBuffer();
		ove::CommandBuffer ove_commandBuffer = commandBuffer;

		commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, pipeline);
		commandBuffer.draw(3, 1, 0, 0);

		swapchain.endRendering();
	}

	device.waitUntilIdle();
	return 0;
}