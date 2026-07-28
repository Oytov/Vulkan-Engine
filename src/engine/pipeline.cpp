#include "ove/pipeline.hpp"
#include "ove/device.hpp"
#include "ove/common.hpp"

#include <fstream>

#include <vulkan/vulkan.hpp>

#define logicalDevice (global::pDevice->getLogicalDevice())

namespace ove
{
ShaderModule::ShaderModule(const uint32_t *pCode, size_t codeSize) {
	shaderModule = logicalDevice.createShaderModule({{}, codeSize, pCode}, vulkanAllocator);
}

ShaderModule::ShaderModule(const vk::ArrayProxy<uint32_t> &code) {
	shaderModule = logicalDevice.createShaderModule({{}, code.size(), code.data()}, vulkanAllocator);
}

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



PipelineManager::PipelineManager() {
	pipelineCache = logicalDevice.createPipelineCache({}, vulkanAllocator);
}


PipelineManager::~PipelineManager() {
	for (auto & i : pipelineLayouts) {
		logicalDevice.destroyPipelineLayout(i, vulkanAllocator);
	}

	for (auto & i : pipelines) {
		logicalDevice.destroyPipeline(i, vulkanAllocator);
	}

	if (pipelineCache != VK_NULL_HANDLE) logicalDevice.destroyPipelineCache(pipelineCache, vulkanAllocator);
}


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
		vk::Format::eD32Sfloat, {}		// Todo depth format choosing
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

	vk::Pipeline pipeline = global::pDevice->getLogicalDevice().createGraphicsPipeline(pipelineCache, createInfo, vulkanAllocator).value;	//todo return value check
	pipelines.insert(pipeline);

	return pipeline;
}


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


void PipelineManager::destroyPipeline(vk::Pipeline pipeline) {
	if (pipelines.erase(pipeline) == 1) {
		logicalDevice.destroyPipeline(pipeline, vulkanAllocator);
	}
}


void PipelineManager::destroyPipelineLayout(vk::PipelineLayout pipelineLayout) {
	if (pipelineLayouts.erase(pipelineLayout) == 1) {
		logicalDevice.destroyPipelineLayout(pipelineLayout, vulkanAllocator);
	}
}

}

#undef logicalDevice