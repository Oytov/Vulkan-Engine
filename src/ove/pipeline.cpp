#include "ove/pipeline.hpp"
#include "ove/internal/internal.hpp"

#include "OytovSimpleLogging.hpp"

#include <fstream>

#include <vulkan/vulkan.hpp>

namespace ove
{
ShaderModule::ShaderModule(size_t codeSize, const uint32_t *pCode) {
	shaderModule = logicalDevice.createShaderModule({{}, codeSize, pCode}, vulkanAllocator);
}

ShaderModule::ShaderModule(const char *fileName) {
	std::ifstream file(fileName, std::ios::binary | std::ios::ate);
	if (!file) {
		throw std::runtime_error("Failed to open shader file");
	}

	// Get size
	uint32_t fileSize = file.tellg();
	if (fileSize % sizeof(uint32_t) != 0) {
		throw std::runtime_error("Not an spv file");
	}
	file.seekg(0, std::ios::beg);
	uint32_t fileWordCount = fileSize / sizeof(uint32_t);

	std::unique_ptr<uint32_t[]> buf = std::make_unique<uint32_t[]>(fileWordCount);
	file.read(reinterpret_cast<char*>(buf.get()), fileSize);
	shaderModule = logicalDevice.createShaderModule({{}, fileSize, buf.get()}, vulkanAllocator);
}

void ShaderModule::move(ShaderModule &other) noexcept { OVE_MOVE_HELPER(shaderModule); }

void ShaderModule::destroy(void) noexcept { OVE_DESTROY_HELPER(shaderModule, destroyShaderModule); }

// Move assignment
ShaderModule& ShaderModule::operator=(ShaderModule&& other) noexcept { OVE_MOVE_ASSIGNMENT_HELPER(); }


PipelineCache::PipelineCache(const char *pipelineCachePath, bool writeOutPipelineCache)
: pipelineCachePath(pipelineCachePath), writeOutPipelineCache(writeOutPipelineCache) {
	size_t initialDataSize = 0;
	std::unique_ptr<char[]> pInitialData = nullptr;

	if (pipelineCachePath) {
		std::ifstream file;

		try {
			file.exceptions(std::ios::failbit | std::ios::badbit);
			file.open(pipelineCachePath, std::ios::binary | std::ios::ate);

			initialDataSize = file.tellg();
			file.seekg(0, std::ios::beg);
			pInitialData = std::make_unique<char[]>(initialDataSize);
			file.read(pInitialData.get(), initialDataSize);
			
			oslInfo << "Loaded previous pipeline cache '" << pipelineCachePath << "'";
		}
		catch (const std::exception& e) {
			oslError << "Failed to load previous pipeline cache '" << pipelineCachePath << "'";		// todo proper error reporting
		}
	}

	pipelineCache = logicalDevice.createPipelineCache(
		{{}, initialDataSize, pInitialData.get()},
		vulkanAllocator
	);
}

PipelineLayout& PipelineLayout::operator=(PipelineLayout&& other) noexcept { OVE_MOVE_ASSIGNMENT_HELPER(); }


PipelineCache::~PipelineCache() {
	if (writeOutPipelineCache) {
		if (!pipelineCachePath) {
			oslWarn << "Writeout is true while path provided is (null)";
		}
		else {
			auto pipelineCacheData = logicalDevice.getPipelineCacheData(pipelineCache);
			std::ofstream file;

			try {
				file.exceptions(std::ios::failbit | std::ios::badbit);
				file.open(pipelineCachePath, std::ios::binary | std::ios::trunc);
				file.write(reinterpret_cast<char*>(pipelineCacheData.data()), pipelineCacheData.size());

				oslInfo << "Wrote out pipeline cache to '" << pipelineCachePath << "'";
			} catch (const std::exception& e) {
				oslError << "Failed to write out pipeline cache to '" << pipelineCachePath << "'";		// Todo
			}
		}
	}

	if (pipelineCache != VK_NULL_HANDLE) logicalDevice.destroyPipelineCache(pipelineCache, vulkanAllocator);
}


PipelineLayout::PipelineLayout(
	uint32_t setLayoutCount, const vk::DescriptorSetLayout *pSetLayouts,
	uint32_t pushConstantRangeCount, const vk::PushConstantRange *pPushConstantRanges
) {
	pipelineLayout = logicalDevice.createPipelineLayout(
		{{},
			setLayoutCount, pSetLayouts,
			pushConstantRangeCount, pPushConstantRanges
		},
		vulkanAllocator
	);
}

void PipelineLayout::move(PipelineLayout &other) noexcept {
	pipelineLayout = other.pipelineLayout;
	other.pipelineLayout = VK_NULL_HANDLE;
}

void PipelineLayout::destroy(void) noexcept {
	if (pipelineLayout) {
		logicalDevice.destroyPipelineLayout(pipelineLayout, vulkanAllocator);
		pipelineLayout = VK_NULL_HANDLE;
	}
}


Pipeline::Pipeline(
	vk::PipelineCache pipelineCache,
	vk::PipelineLayout pipelineLayout,

	uint32_t shaderStageCount, const vk::PipelineShaderStageCreateInfo pStages[],
	const vk::PipelineVertexInputStateCreateInfo &vertexInputState,
	const vk::PipelineInputAssemblyStateCreateInfo &inputAssemblyState,
	const vk::PipelineRasterizationStateCreateInfo &rasterizationState,
	const vk::PipelineMultisampleStateCreateInfo &multisampleState,
	const vk::PipelineDepthStencilStateCreateInfo &depthStencilState,
	const vk::PipelineColorBlendStateCreateInfo &colorBlendState,
	const vk::Format pColorAttachmentFormats[],

	bool useCombinedDepthStencilFormat,
	const vk::PipelineTessellationStateCreateInfo *pTessellationState
) {
	// Dynamic states related
	constexpr vk::PipelineViewportStateCreateInfo viewportState {
		{},
		1, nullptr,
		1, nullptr
	};
	constexpr std::array dynamicStates = {vk::DynamicState::eViewport, vk::DynamicState::eScissor};
	const vk::PipelineDynamicStateCreateInfo dynamicState {{}, dynamicStates.size(), dynamicStates.data()};

	// Dynamic rendering
	vk::Format depthFormat = vk::Format::eUndefined;
	if (depthStencilState.depthTestEnable || depthStencilState.depthWriteEnable) {
		if (useCombinedDepthStencilFormat)
			depthFormat = global::pDevice->getDepthStencilFormats().depthStencil;
		else 
			depthFormat = global::pDevice->getDepthStencilFormats().depth;
	}

	vk::Format stencilFormat = vk::Format::eUndefined;
	if (depthStencilState.stencilTestEnable) {
		if (useCombinedDepthStencilFormat)
			depthFormat = global::pDevice->getDepthStencilFormats().depthStencil;
		else 
			depthFormat = global::pDevice->getDepthStencilFormats().stencil;
	}		

	const vk::PipelineRenderingCreateInfo renderingInfo {
		0,
		colorBlendState.attachmentCount, pColorAttachmentFormats,
		depthFormat, stencilFormat
	};

	vk::GraphicsPipelineCreateInfo createInfo {
		{},
		shaderStageCount, pStages,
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
		VK_NULL_HANDLE, 0, VK_NULL_HANDLE, -1,
		&renderingInfo
	};

	vk::Result res = logicalDevice.createGraphicsPipelines(pipelineCache, 1, &createInfo, vulkanAllocator, &pipeline);
	if (res != vk::Result::eSuccess) {
		throw vk::SystemError(res, "logicalDevice.createGraphicsPipelines");
	}
}

Pipeline& Pipeline::operator=(Pipeline&& other) noexcept { OVE_MOVE_ASSIGNMENT_HELPER(); }

void Pipeline::move(Pipeline &other) noexcept {
	pipeline = other.pipeline;
	other.pipeline = VK_NULL_HANDLE;
}

void Pipeline::destroy(void) noexcept {
	if (pipeline) {
		logicalDevice.destroyPipeline(pipeline, vulkanAllocator);
		pipeline = VK_NULL_HANDLE;
	}
}

}