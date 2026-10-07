#include "oyt_SimplexFast2D.h"

#include "OytovSimpleLogging.hpp"

#include <ove/ove.hpp>

#define SPEED (10.0f / 180.0f)
#define DOTS_PER_360 (17.2f * 1000.0f)

struct Vertex {
	glm::vec3 pos;
	glm::vec3 normal;
};

bool doMouseInput = false;

void key_callback(
	GLFWwindow* window,
	int key,
	int scancode,
	int action,
	int mods
);

ove::Pipeline createPipeline(const ove::Swapchain &swapchain, vk::PipelineCache pipelineCache, vk::PipelineLayout layout);


int main() {
	constexpr bool validationLayersEnabled = true;
	constexpr vk::Extent2D windowSize = {854, 480};

	ove::GLFWContext glfwContext;
	ove::Instance instance(validationLayersEnabled);
	ove::Window window(windowSize, "Oytov's Vulkan Engine");
	ove::Device device(window.getSurface(), {}, {}, ove::DeviceFeatureFlags::samplerAnisotropy);
	ove::Allocator allocator;
	ove::Swapchain swapchain(window, 3, vk::PresentModeKHR::eFifo);
	ove::FrameResourceManager frameResources(allocator, 2, windowSize, windowSize);

	glfwSetKeyCallback(window, key_callback);

	// Create buffer
	ove::StagingBuffer staging;

	ove::Buffer vertBuff;
	ove::Buffer indBuff;
	uint32_t indicesCount;

	{
	std::vector<Vertex> vertices;
	std::vector<uint32_t> indices;
	constexpr int maxCoord = 128;
	constexpr int halfCoord = maxCoord/2;
	constexpr float scale = 0.03f;
	constexpr float amplitude = 10.0f;

	for (int x = 0; x <= maxCoord; x++) {
		for (int y = 0; y <= maxCoord; y++) {
			// glm::vec3 normal = {0.0f, 0.0f, -1.0f / scale};

			float xf = (x - halfCoord);
			float yf = (y - halfCoord);
			float gx, gy;

			float zf = amplitude * oyt_simplexFast2D_grad(42, xf * scale, yf * scale, &gx, &gy);

			glm::vec3 normal = glm::normalize(glm::vec3{-gx * scale * amplitude, -gy * scale * amplitude, 1.0f});

			vertices.push_back({{xf, yf, zf}, normal});
		}
	}

	for (int x = 0; x <= maxCoord-1; x++) {
		for (int y = 0; y <= maxCoord-1; y++) {
			indices.push_back((x + 1) * (maxCoord + 1) + (y + 0));
			indices.push_back((x + 0) * (maxCoord + 1) + (y + 0));
			indices.push_back((x + 0) * (maxCoord + 1) + (y + 1));

			indices.push_back((x + 1) * (maxCoord + 1) + (y + 0));
			indices.push_back((x + 0) * (maxCoord + 1) + (y + 1));
			indices.push_back((x + 1) * (maxCoord + 1) + (y + 1));
		}
	}
	uint32_t vertCount = vertices.size();
	indicesCount = indices.size();

	vertBuff = ove::Buffer(
		allocator,
		sizeof(Vertex) * vertCount,
		vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst,
		vk::MemoryPropertyFlagBits::eDeviceLocal
	);

	indBuff = ove::Buffer(
		allocator,
		sizeof(uint32_t) * indicesCount,
		vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst,
		vk::MemoryPropertyFlagBits::eDeviceLocal
	);
	
	staging.bufferUpload(vertices.size() * sizeof(vertices[0]), vertices.data(), vertBuff.getBuffer());
	staging.bufferUpload(indices.size() * sizeof(indices[0]), indices.data(), indBuff.getBuffer());

	oslDebug << "vertCount: " << vertCount << "; indicesCount: " << indicesCount;
	}


	// Create pipeline
	std::array<vk::DescriptorSetLayout, 0> descriptorSets;
	vk::PushConstantRange ranges[] = {
		{ vk::ShaderStageFlagBits::eVertex, 0, sizeof(glm::mat4) },
		{ vk::ShaderStageFlagBits::eFragment, 64, 32 },
	};

	ove::PipelineCache pipelineCache("shaders/cache.bin", true);
	ove::PipelineLayout pipeLayout(descriptorSets, ranges);
	ove::Pipeline pipe = createPipeline(swapchain, pipelineCache, pipeLayout);


	float aspect = static_cast<float>(window.getFramebufferExtent().width) / window.getFramebufferExtent().height;
	ove::Camera::FirstPerson camera(glm::radians(70.0f), aspect, {-10.0f, 0.0f, 1.0f});

	double xPrev, yPrev;
	glfwGetCursorPos(window, &xPrev, &yPrev);

	float sunTheta = 0;

	while (!window.shouldClose()) {
		glfwPollEvents();

		{// Event Handling
		glm::vec3 movement = {0.0f, 0.0f, 0.0f};
		if (glfwGetKey(window.getWindow(), GLFW_KEY_W)) 		 movement.x += SPEED;
		if (glfwGetKey(window.getWindow(), GLFW_KEY_S)) 		 movement.x -= SPEED;
		if (glfwGetKey(window.getWindow(), GLFW_KEY_D)) 		 movement.y += SPEED;
		if (glfwGetKey(window.getWindow(), GLFW_KEY_A)) 		 movement.y -= SPEED;
		if (glfwGetKey(window.getWindow(), GLFW_KEY_SPACE)) 	 movement.z += SPEED;
		if (glfwGetKey(window.getWindow(), GLFW_KEY_LEFT_SHIFT)) movement.z -= SPEED;
		camera.moveFreecam(movement.x, movement.y, movement.z);

		if (glfwGetKey(window.getWindow(), GLFW_KEY_UP)) {
			sunTheta += 1.0f;
		}
		if (glfwGetKey(window.getWindow(), GLFW_KEY_DOWN)) {
			sunTheta -= 1.0f;
		}

		if (doMouseInput) {
			double x, y;
			glfwGetCursorPos(window.getWindow(), &x, &y);

			float deltaX = x - xPrev, deltaY = y - yPrev;
			xPrev = x; yPrev = y;

			float pitch = -glm::radians(360.0f) * deltaY / DOTS_PER_360;
			float yaw = -glm::radians(360.0f) * deltaX / DOTS_PER_360;

			camera.turn(pitch, yaw);
		}
		}

		camera.aspect = frameResources.getRenderTargetAspect();
		glm::mat4 mvp = camera.viewProjection();
		glm::vec3 sun = {0.0f, glm::sin(glm::radians(sunTheta)), glm::cos(glm::radians(sunTheta))};	

		{// Rendering
		auto &frame = frameResources.acquireNextFrame();
		if (swapchain.acquireImage(frame.acquire)) {
			frameResources.changeRenderTargetSize(window.getFramebufferExtent());
		}
		auto &swapchainImage = swapchain.getCurrentSwapchainImage();

		frame.command->begin(vk::CommandBufferBeginInfo{});
		frame.command.imageMemoryBarrier(
			swapchainImage.image,
			{}, vk::AccessFlagBits::eColorAttachmentWrite,
			vk::ImageLayout::eUndefined, vk::ImageLayout::eColorAttachmentOptimal,
			{
				vk::ImageAspectFlagBits::eColor,
				0, 1,
				0, 1
			},
			vk::PipelineStageFlagBits::eTopOfPipe, vk::PipelineStageFlagBits::eColorAttachmentOutput
		);

		frame.command.beginBasicRendering(
			frameResources.getRenderTargetSize(),
			frame.renderTarget.getView(),
			frame.depthBuffer.getView(),
			swapchainImage.view
		);
		frame.command.setViewportAndScissor(frameResources.getRenderTargetSize());

		// oslDebug << frame.renderTarget.getView() << frame.depthBuffer.getView() << swapchainImage.view;

		frame.command->bindPipeline(vk::PipelineBindPoint::eGraphics, pipe);
		std::array<vk::DeviceSize, 1> offsets = {0};
		frame.command->bindVertexBuffers(0, vertBuff.getBuffer(), offsets);
		frame.command->bindIndexBuffer(indBuff.getBuffer(), 0, vk::IndexType::eUint32);
		frame.command->pushConstants(pipeLayout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(glm::mat4), &mvp);
		struct {
			glm::vec3 sun;
			float pad0;
			glm::vec3 camPos;
			float pad1;
		} tmp;
		tmp.sun = sun;
		tmp.camPos = camera.pos;
		frame.command->pushConstants(pipeLayout, vk::ShaderStageFlagBits::eFragment, 64, sizeof(tmp), &tmp);
		frame.command->drawIndexed(indicesCount, 1, 0, 0, 0);

		// End dynamic rendering
		frame.command->endRendering();

		// Image layout transition
		frame.command.imageMemoryBarrier(
			swapchainImage.image,
			vk::AccessFlagBits::eColorAttachmentWrite, {},
			vk::ImageLayout::eColorAttachmentOptimal, vk::ImageLayout::ePresentSrcKHR,
			{
				vk::ImageAspectFlagBits::eColor,
				0, 1,
				0, 1
			},
			vk::PipelineStageFlagBits::eColorAttachmentOutput, vk::PipelineStageFlagBits::eBottomOfPipe
		);

		// Submit command buffer to the graphics queue
		frame.command->end();
		const vk::Semaphore waitSemaphores[] = {frame.acquire};
		const vk::PipelineStageFlags waitDstStageMask[] = {vk::PipelineStageFlagBits::eColorAttachmentOutput};
		const vk::Semaphore signalSemaphores[] = {swapchain.getCurrentSubmitSemaphore()};
		frame.command.submit(
			1, waitSemaphores, waitDstStageMask,
			1, signalSemaphores,
			frame.inFlight
		);

		if (swapchain.present()) {
			frameResources.changeRenderTargetSize(window.getFramebufferExtent());
		}
		}
	}

	device.waitUntilIdle();
	return 0;
}


ove::Pipeline createPipeline(const ove::Swapchain &swapchain, vk::PipelineCache pipelineCache, vk::PipelineLayout layout) {
	ove::ShaderModule vertModule("Shaders/vert.spv");
	ove::ShaderModule fragModule("Shaders/frag.spv");

	std::array shaderStages = {
		vk::PipelineShaderStageCreateInfo{
			{},
			vk::ShaderStageFlagBits::eVertex,
			vertModule,
			"main"
		},
		vk::PipelineShaderStageCreateInfo{
			{},
			vk::ShaderStageFlagBits::eFragment,
			fragModule,
			"main"
		}
	};

	std::array bindingDescriptions = {
		vk::VertexInputBindingDescription{
			0, sizeof(Vertex), vk::VertexInputRate::eVertex
		}
	};

	std::array inputAttributes = {
		vk::VertexInputAttributeDescription{
			0,
			0,
			vk::Format::eR32G32B32Sfloat,
			offsetof(Vertex, pos)
		},
		vk::VertexInputAttributeDescription{
			1,
			0,
			vk::Format::eR32G32B32Sfloat,
			offsetof(Vertex, normal)
		}
	};

	vk::PipelineVertexInputStateCreateInfo vertexInputState{
		{},
		bindingDescriptions.size(), bindingDescriptions.data(),
		inputAttributes.size(), inputAttributes.data()
	};

	return ove::Pipeline(
		pipelineCache,
		layout,
		shaderStages,
		vertexInputState,
		ove::inputAssemblyState(vk::PrimitiveTopology::eTriangleList),
		ove::rasterizationState({}, vk::CullModeFlagBits::eBack),
		ove::multisampleState(vk::SampleCountFlagBits::e4),
		ove::depthStencilState(vk::True, vk::True),
		ove::colorBlendState(ove::opaqueColorBlendAttachment),
		swapchain.details.format.format
	);
}


void key_callback(
	GLFWwindow* window,
	int key,
	int scancode,
	int action,
	int mods
) {
	(void)window; (void)scancode; (void)mods;

	if (action == GLFW_RELEASE && key == GLFW_KEY_ESCAPE) {
		doMouseInput = !doMouseInput;

		if (doMouseInput) {
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
		}
		else {
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
		}
	}
}