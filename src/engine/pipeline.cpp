#include "ove/pipeline.hpp"
#include "ove/device.hpp"
#include "ove/common.hpp"

#include <fstream>

#include <vulkan/vulkan.hpp>

#define logicalDevice (Global::pDevice->getLogicalDevice())

namespace ove
{

/**
 * @brief Creates a shader module from code in memory using C-style pointers.
 */
ShaderModule::ShaderModule(const uint32_t *pCode, size_t codeSize) {
	shaderModule = logicalDevice.createShaderModule({{}, codeSize, pCode}, vulkanAllocator);
}

/**
 * @brief Creates a shader module from code in memory using vulkan array proxy.
 */
ShaderModule::ShaderModule(const  vk::ArrayProxy<uint32_t> &code) {
	shaderModule = logicalDevice.createShaderModule({{}, code.size(), code.data()}, vulkanAllocator);
}

/**
 * @brief Creates a shader module from a file on disk.
 */
ShaderModule::ShaderModule(const char *fileName) {
	std::ifstream file(fileName, std::ios::binary);
	if (!file) {
		throw std::runtime_error("Failed to open shader file");
	}

	// Get size
	file.seekg(0, std::ios::end);
	uint32_t fileSize = file.tellg();
	if (fileSize % sizeof(uint32_t) != 0) {
		throw std::runtime_error("Not an spv file");
	}
	file.seekg(0, std::ios::beg);

	uint32_t *buf = new uint32_t[fileSize / sizeof(uint32_t)];
	file.read(reinterpret_cast<char*>(buf), fileSize);
	shaderModule = logicalDevice.createShaderModule({{}, fileSize, buf}, vulkanAllocator);	
	delete [] buf;
}

/**
 * @brief Destructs the shader module.
 */
ShaderModule::~ShaderModule() {
	if (shaderModule != VK_NULL_HANDLE) logicalDevice.destroyShaderModule(shaderModule, vulkanAllocator);
}

// Move assignment
ShaderModule& ShaderModule::operator=(ShaderModule&& other) noexcept {
	logicalDevice.destroyShaderModule(shaderModule, vulkanAllocator);
	shaderModule = other.shaderModule;
	other.shaderModule = VK_NULL_HANDLE;
	return *this;
}


/**
 * @brief Constructs an ove::PipelineManager.
 */
PipelineManager::PipelineManager() {
	pipelineCache = logicalDevice.createPipelineCache({}, vulkanAllocator);
}

/**
 * @brief Deconstructs an ove::PipelineManager.
 */
PipelineManager::~PipelineManager() {
	for (auto & i : pipelineLayouts) {
		logicalDevice.destroyPipelineLayout(i, vulkanAllocator);
	}

	for (auto & i : pipelines) {
		logicalDevice.destroyPipeline(i, vulkanAllocator);
	}

	if (pipelineCache != VK_NULL_HANDLE) logicalDevice.destroyPipelineCache(pipelineCache, vulkanAllocator);
}

/**
 * @brief Creates a vertex and fragment shader only pipeline.
 *
 * @param[in]	pipelineLayout					vk::PipelineLayout handle
 * @param[in]	vertexShaderModule				vk::ShaderModule handle for the vertex shader
 * @param[in]	fragmentShaderModule			vk::ShaderModule handle for the fragment shader
 * @param[in]	vertexBindingDescriptionCount						
 * @param[in]	pVertexBindingDescriptions					
 * @param[in]	vertexAttributeDescriptionCount					
 * @param[in]	pVertexAttributeDescriptions					
 * @param[in]	topology						Topology that the vertices form
 * @param[in]	primitiveRestart				Whether primitive restart is enabled (for strips/fans)
 * @param[in]	polygonMode						How each polygon is rendered
 * @param[in]	cullMode						Which face is culled
 * @param[in]	frontFace						Which face is considered the front face
 * @param[in]	depthTest						If depth testing is enabled
 * @param[in]	depthWrite						If depth test results are written to the depth buffer
 * @param[in]	depthCompareOp					Depth test compare operation
 * @param[in]	onlyOpaqueGeometry				If only opaque geometry is rendered (color blending)
 *
 * @return vk::Pipeline handle
 */
vk::Pipeline PipelineManager::createPipeline(
	vk::PipelineLayout pipelineLayout,

	vk::ShaderModule vertexShaderModule, vk::ShaderModule fragmentShaderModule,

	uint32_t vertexBindingDescriptionCount, const vk::VertexInputBindingDescription* pVertexBindingDescriptions,
	uint32_t vertexAttributeDescriptionCount, const vk::VertexInputAttributeDescription* pVertexAttributeDescriptions,

	vk::PrimitiveTopology topology, vk::Bool32 primitiveRestart,
	vk::PolygonMode polygonMode,
	vk::CullModeFlags cullMode, vk::FrontFace frontFace,

	vk::Bool32 depthTest, vk::Bool32 depthWrite, vk::CompareOp depthCompareOp,

	bool onlyOpaqueGeometry
) {
	constexpr uint32_t stageCount = 2;
	vk::PipelineShaderStageCreateInfo stages[stageCount];
	{stages[0]
		.setStage(vk::ShaderStageFlagBits::eVertex)
		.setModule(vertexShaderModule)
		.setPName("main");
	}
	{stages[1]
		.setStage(vk::ShaderStageFlagBits::eFragment)
		.setModule(fragmentShaderModule)
		.setPName("main");
	}

	vk::PipelineVertexInputStateCreateInfo vertexInputState {
		{},
		vertexBindingDescriptionCount, pVertexBindingDescriptions,
		vertexAttributeDescriptionCount, pVertexAttributeDescriptions
	};

	vk::PipelineInputAssemblyStateCreateInfo inputAssemblyState {
		{},
		topology,
		primitiveRestart
	};

	vk::PipelineTessellationStateCreateInfo *pTessellationState = nullptr;

	vk::PipelineViewportStateCreateInfo viewportState {
		{},
		1, nullptr,
		1, nullptr
	};

	vk::PipelineRasterizationStateCreateInfo rasterizationState {
		{},
		vk::False, vk::False,
		polygonMode,
		cullMode, frontFace,
		vk::False,
		0.0f, 0.0f, 0.0f,
		1.0f
	};

	vk::PipelineMultisampleStateCreateInfo multisampleState {
		{},
		vk::SampleCountFlagBits::e1,
		vk::False, 1.0f, nullptr,
		vk::False,
		vk::False
	};

	vk::PipelineDepthStencilStateCreateInfo depthStencilState {
		{},
		depthTest, depthWrite, depthCompareOp,
		vk::False,
		vk::False, {}, {},	// Todo: stencil tests
		0.0f, 1.0f
	};

	vk::PipelineColorBlendAttachmentState colorBlendAttachment {
		!onlyOpaqueGeometry,
		vk::BlendFactor::eSrcAlpha, vk::BlendFactor::eOneMinusSrcAlpha,
		vk::BlendOp::eAdd,
		vk::BlendFactor::eOne, vk::BlendFactor::eOneMinusSrcAlpha,
		vk::BlendOp::eAdd,
		vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
	};
	vk::PipelineColorBlendStateCreateInfo colorBlendState {
		{},
		vk::False, {},
		1, &colorBlendAttachment,
		{0.0f, 0.0f, 0.0f, 0.0f}
	};

	constexpr std::array dynamicStates = {vk::DynamicState::eViewport, vk::DynamicState::eScissor};
	vk::PipelineDynamicStateCreateInfo dynamicState {
		{},
		dynamicStates.size(), dynamicStates.data()
	};

	constexpr std::array colorAttachmentFormats = {vk::Format::eB8G8R8A8Srgb};
	vk::PipelineRenderingCreateInfo renderingInfo {
		0,
		colorAttachmentFormats.size(), colorAttachmentFormats.data(),		// Todo: formats
		{}, {}
	};

	vk::PipelineCreateFlags flags = {};
	vk::GraphicsPipelineCreateInfo createInfo {
		flags,
		stageCount,
		stages,
		&vertexInputState,
		&inputAssemblyState,
		pTessellationState,
		&viewportState,
		&rasterizationState,
		&multisampleState,
		&depthStencilState,
		&colorBlendState,
		&dynamicState,
		pipelineLayout,
		VK_NULL_HANDLE,
		0,
		VK_NULL_HANDLE, -1,
		&renderingInfo
	};

	vk::Pipeline pipeline = Global::pDevice->getLogicalDevice().createGraphicsPipeline(pipelineCache, createInfo, vulkanAllocator).value;	//todo return value check
	pipelines.insert(pipeline);

	return pipeline;
}

/**
 * @brief Creates a pipeline layout.
 *
 * @param[in]	setLayoutCount			Number of descriptor sets
 * @param[in]	pSetLayouts				Layouts of the descriptor sets
 * @param[in]	pushConstantRangeCount	Number of push constant ranges
 * @param[in]	pPushConstantRanges		Push constant ranges details
 *
 * @return vk::PipelineLayout handle
 */
vk::PipelineLayout PipelineManager::createPipelineLayout(
    uint32_t setLayoutCount,
    const vk::DescriptorSetLayout* pSetLayouts,
    uint32_t pushConstantRangeCount,
    const vk::PushConstantRange* pPushConstantRanges
) {
	vk::PipelineLayoutCreateInfo createInfo {
		{},
		setLayoutCount, pSetLayouts,
		pushConstantRangeCount, pPushConstantRanges
	};

	vk::PipelineLayout layout = logicalDevice.createPipelineLayout(createInfo, vulkanAllocator);
	pipelineLayouts.insert(layout);

	return layout;
}

/**
 * @brief Destroys a pipeline.
 *
 * @param[in]	pipeline	Pipeline creates with this manager
 */
void PipelineManager::destroyPipeline(vk::Pipeline pipeline) {
	if (pipelines.erase(pipeline) == 1) {
		logicalDevice.destroyPipeline(pipeline, vulkanAllocator);
	}
}

/**
 * @brief Destroys a pipeline layout.
 *
 * @param[in]	pipelineLayout	Pipeline layout creates with this manager
 */
void PipelineManager::destroyPipelineLayout(vk::PipelineLayout pipelineLayout) {
	if (pipelineLayouts.erase(pipelineLayout) == 1) {
		logicalDevice.destroyPipelineLayout(pipelineLayout, vulkanAllocator);
	}
}

}

#undef logicalDevice