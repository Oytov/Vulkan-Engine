#include "OytovSimpleLogging.hpp"

#include <ove/ove.hpp>

#define SPEED (1.0f / 180.0f)

#define DOTS_PER_360 (17.2f * 1000.0f)

struct Vertex {
	glm::vec3 pos;
	glm::vec3 normal;
};

float valueNoise(int64_t seed, double x, double y, glm::vec3 *pNormal = nullptr);

bool doMouseInput = false;

void key_callback(
	GLFWwindow* window,
	int key,
	int scancode,
	int action,
	int mods
);

int main() {
	constexpr bool validationLayersEnabled = true;
	ove::GLFWContext glfwContext;
	ove::Instance instance(validationLayersEnabled);
	ove::Window window(854, 480, "Oytov's Vulkan Engine");
	ove::Device device(window, 3, vk::PresentModeKHR::eFifo);
	ove::Allocator allocator;
	ove::Swapchain swapchain(window, 3, 2, vk::PresentModeKHR::eFifo, allocator);
	ove::InFlightResources &ifr = swapchain.getInflightResourceHandler();

	glfwSetKeyCallback(window.getWindow(), key_callback);

	ove::PipelineManager pipelineManager;
	vk::PipelineLayout layout;
	vk::Pipeline pipeline;
	{// Create pipeline
	vk::PushConstantRange ranges[] = {
		{vk::ShaderStageFlagBits::eVertex, 0, sizeof(glm::mat4)},
		{vk::ShaderStageFlagBits::eFragment, 64, 32},
	};
	layout = pipelineManager.createPipelineLayout(0, nullptr, sizeof(ranges)/sizeof(ranges[0]), ranges);

	ove::ShaderModule vertModule("Shaders/vert.spv");
	ove::ShaderModule fragModule("Shaders/frag.spv");

	vk::VertexInputBindingDescription bindingDescription {
		0,
		sizeof(Vertex),
		vk::VertexInputRate::eVertex
	};

	vk::VertexInputAttributeDescription inputAttributes[] = {
		{
			0,
			0,
			vk::Format::eR32G32B32Sfloat,
			offsetof(Vertex, pos)
		},
		{
			1,
			0,
			vk::Format::eR32G32B32Sfloat,
			offsetof(Vertex, normal)
		}
	};

	pipeline = pipelineManager.createPipeline(
		layout,
		vertModule, fragModule,
		1, &bindingDescription, 2, inputAttributes,
		vk::PrimitiveTopology::eTriangleList, vk::False, vk::PolygonMode::eFill,
		vk::CullModeFlagBits::eNone, vk::FrontFace::eClockwise,
		vk::True, vk::True, vk::CompareOp::eGreater,
		true
	);

	}

	ove::Buffer stagingBuff, vertBuff, indBuff;
	uint32_t vertCount = 0, indicesCount = 0;
	{// Create buffer
	std::vector<Vertex> vertices;
	std::vector<uint32_t> indices;
	constexpr int maxCoord = 32;
	constexpr int halfCoord = maxCoord/2;
	double squish = 5.0f;
	for (int x = 0; x <= maxCoord; x++) {
		for (int y = 0; y <= maxCoord; y++) {
			glm::vec3 N;
			float xf = (x - halfCoord);
			float yf = (y - halfCoord);
			float h = valueNoise(1, xf / squish, yf / squish, &N);

			vertices.push_back({{xf, yf, h}, N});
		}
	}

	for (int x = 0; x <= maxCoord-1; x++) {
		for (int y = 0; y <= maxCoord-1; y++) {
			indices.push_back((x + 0) * (maxCoord + 1) + (y + 0));
			indices.push_back((x + 1) * (maxCoord + 1) + (y + 0));
			indices.push_back((x + 0) * (maxCoord + 1) + (y + 1));

			indices.push_back((x + 1) * (maxCoord + 1) + (y + 0));
			indices.push_back((x + 1) * (maxCoord + 1) + (y + 1));
			indices.push_back((x + 0) * (maxCoord + 1) + (y + 1));
		}
	}

	stagingBuff = allocator.allocateBuffer(
		128000,
		vk::BufferUsageFlagBits::eTransferSrc,
		vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent,
		true
	);
	
	vertCount = vertices.size();
	vertBuff = allocator.allocateBuffer(
		sizeof(Vertex) * vertCount,
		vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst,
		vk::MemoryPropertyFlagBits::eDeviceLocal
	);

	indicesCount = indices.size();
	indBuff = allocator.allocateBuffer(
		sizeof(uint32_t) * indicesCount,
		vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst,
		vk::MemoryPropertyFlagBits::eDeviceLocal
	);


	vk::CommandPool cmdPool = device.getLogicalDevice().createCommandPool(
		{vk::CommandPoolCreateFlagBits::eResetCommandBuffer, device.transferQueueFamily},
		ove::vulkanAllocator
	);

	vk::CommandBufferAllocateInfo allocInfo {cmdPool, vk::CommandBufferLevel::ePrimary, 1};
	vk::CommandBuffer cmdBuff;
	if (device.getLogicalDevice().allocateCommandBuffers(&allocInfo, &cmdBuff) != vk::Result::eSuccess) {
		throw std::runtime_error("Faild to allocate command buffer");
	}

	vk::Fence fence = device.createFence();

	ove::uploadToBuffer(
		cmdBuff,
		fence,
		vertBuff,
		stagingBuff,
		vertices.data(),
		sizeof(Vertex) * vertCount
	);

	ove::uploadToBuffer(
		cmdBuff,
		fence,
		indBuff,
		stagingBuff,
		indices.data(),
		sizeof(uint32_t) * indicesCount
	);

	device.getLogicalDevice().destroyCommandPool(cmdPool, ove::vulkanAllocator);
	device.destroyFence(fence);
	}

	oslDebug << "vertCount: " << vertCount << "; indicesCount: " << indicesCount;

	float aspect = static_cast<float>(window.getFramebufferExtent().width) / window.getFramebufferExtent().height;
	ove::Camera::FirstPerson camera(glm::radians(70.0f), aspect, {-10.0f, 0.0f, 1.0f});

	double xPrev, yPrev;
	glfwGetCursorPos(window.getWindow(), &xPrev, &yPrev);

	float sunTheta = 0;

	while (!window.shouldClose()) {
		window.pollEvents();

		{// Event Handling
		glm::vec3 movement = {0.0f, 0.0f, 0.0f};
		if (glfwGetKey(window.getWindow(), GLFW_KEY_W)) {
			movement.x += SPEED;
		}
		if (glfwGetKey(window.getWindow(), GLFW_KEY_S)) {
			movement.x -= SPEED;
		}
		if (glfwGetKey(window.getWindow(), GLFW_KEY_D)) {
			movement.y += SPEED;
		}
		if (glfwGetKey(window.getWindow(), GLFW_KEY_A)) {
			movement.y -= SPEED;
		}
		if (glfwGetKey(window.getWindow(), GLFW_KEY_SPACE)) {
			movement.z += SPEED;
		}
		if (glfwGetKey(window.getWindow(), GLFW_KEY_LEFT_SHIFT)) {
			movement.z -= SPEED;
		}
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

		camera.aspect = ifr.getRenderTargetAspect();
		glm::mat4 mvp = camera.viewProjection();

		glm::vec3 sun = {0.0f, glm::sin(glm::radians(sunTheta)), glm::cos(glm::radians(sunTheta))};	

		// Rendering
		swapchain.beginRendering();
		vk::CommandBuffer commandBuffer = ifr.getCommandBuffer();
		ove::CommandBuffer ove_commandBuffer = commandBuffer;

		commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, pipeline);
		vk::DeviceSize offsets[1] = {0};
		ove_commandBuffer.bindVertexBuffers(0, 1, &vertBuff, offsets);
		commandBuffer.bindIndexBuffer(indBuff.getBuffer(), 0, vk::IndexType::eUint32);
		commandBuffer.pushConstants(layout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(glm::mat4), &mvp);
		struct {
			glm::vec3 sun;
			float pad0;
			glm::vec3 camPos;
			float pad1;
		} tmp;
		tmp.sun = sun;
		tmp.camPos = camera.pos;
		commandBuffer.pushConstants(layout, vk::ShaderStageFlagBits::eFragment, 64, sizeof(tmp), &tmp);
		commandBuffer.drawIndexed(indicesCount, 1, 0, 0, 0);

		swapchain.endRendering();
	}

	device.waitUntilIdle();
	return 0;
}


void key_callback(
	GLFWwindow* window,
	int key,
	int scancode,
	int action,
	int mods
) {
	(void)window;
	(void)scancode;
	(void)mods;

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

// x c1 mul 32 xsr c2 mul 32 xsr c2 mul
// https://jonkagstrom.com/bit-mixer-construction/index.html
uint64_t bitMix(uint64_t x) {
	x *= 0xbf58476d1ce4e5b9ull;
	x ^= x >> 32;
	x *= 0x94d049bb133111ebull;
	x ^= x >> 32;
	x *= 0x94d049bb133111ebull;
	return x;
}

// [0, 1)
float latticePointValue(int64_t seed, int64_t x, int64_t y) {
	return bitMix(y ^ bitMix(x ^ bitMix(seed))) / (double)UINT64_MAX;
}

float lerp(float a, float b, float x) {
	return a + (b - a) * x;
}

// y = 6x^5 - 15x^4 + 10x^3
float quintic(float x) {
	return x * x * x * (x * (x * 6.0f - 15.0f) + 10.0f);
}

// y = 30x^4 - 60x^3 + 30x^2
float quinticDerivative(float x) {
	return x * x * (30.0f + x * (-60.0f + 30.0f * x));
}

float valueNoise(int64_t seed, double x, double y, glm::vec3 *pNormal) {
	int64_t x0 = std::floor(x), x1 = x0 + 1;
	int64_t y0 = std::floor(y), y1 = y0 + 1;

	float p00 = latticePointValue(seed, x0, y0);
	float p01 = latticePointValue(seed, x0, y1);
	float p10 = latticePointValue(seed, x1, y0);
	float p11 = latticePointValue(seed, x1, y1);

	float sx = quintic(x - x0);
	float sy = quintic(y - y0);

	if (pNormal != nullptr) {
		float dsx = quinticDerivative(x - x0);
		float dsy = quinticDerivative(y - y0);

		float dx = dsx * (
			sy			* (p11 - p10) +
			(1.0f - sy)	* (p10 - p00)
		);

		float dy = dsy * (
			(1.0f - sx)	* (p01 - p00) +
			sx			* (p11 - p10)
		);

		*pNormal = glm::normalize(glm::vec3{-dx, -dy, 1.0f});
	}

	return lerp(lerp(p00, p10, sx), lerp(p01, p11, sx), sy);
}


/* Notes:

Tasks in order:
1. Depth buffering
2. Decouple ove::Swapchain and ove::InFlightResources
3. MSAA

Also aspect ratio should be taken from "render target size" from ove::'IFR' once all three above are done
*/