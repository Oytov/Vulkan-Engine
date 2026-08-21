#ifndef ove_pipeline_hpp
#define ove_pipeline_hpp
#include <vulkan/vulkan.hpp>

namespace ove
{

class ShaderModule {
public:
	/**
 	 * @brief Creates a shader module from code in memory using C-style pointers
 	 */
	ShaderModule(size_t codeSize, const uint32_t *pCode);

	/**
 	 * @brief Creates a shader module from code in memory using vulkan array proxy
 	 */
	ShaderModule(const vk::ArrayProxy<uint32_t> &code) : ShaderModule(code.size(), code.data()) {}

	/**
 	 * @brief Creates a shader module from a file on disk
 	 */
	ShaderModule(const char *fileName);

	/**
 	 * @brief Destructs the shader module
 	 */
	~ShaderModule() { destroy(); }

	// Delete copy operators for RAII
	ShaderModule(const ShaderModule&) = delete;
	ShaderModule& operator=(const ShaderModule&) = delete;

	// Move constructor
	ShaderModule(ShaderModule&& other) noexcept { move(other); }

	// Move assignment
	ShaderModule& operator=(ShaderModule&& other) noexcept;

	/**
 	 * @brief Type conversion to vk::ShaderModule
 	 */
	operator vk::ShaderModule() const noexcept {return shaderModule;}

private:
	vk::ShaderModule shaderModule = VK_NULL_HANDLE;

	void move(ShaderModule &other) noexcept;
	void destroy(void) noexcept;
};

class PipelineCache {
public:
	/**
 	 * @brief Constructs an ove::PipelineCache.
 	 */
	PipelineCache(const char *pipelineCachePath = nullptr, bool writeOutPipelineCache = false);

	/**
	 * @brief Deconstructs an ove::PipelineCache.
	 */
	~PipelineCache();

	// Delete copy operators for RAII
	PipelineCache(const PipelineCache&) = delete;
	PipelineCache& operator=(const PipelineCache&) = delete;

	operator vk::PipelineCache() const noexcept { return pipelineCache; }

private:
	const char *pipelineCachePath = nullptr;
	vk::PipelineCache pipelineCache = VK_NULL_HANDLE;
	bool writeOutPipelineCache = false;
};

class PipelineLayout {
public:
	PipelineLayout(
		uint32_t setLayoutCount, const vk::DescriptorSetLayout *pSetLayouts,
		uint32_t pushConstantRangeCount, const vk::PushConstantRange *pPushConstantRanges
	);

	PipelineLayout(
		const vk::ArrayProxy<vk::DescriptorSetLayout> &setLayouts,
		const vk::ArrayProxy<vk::PushConstantRange> &pushConstantRanges
	) :	PipelineLayout(setLayouts.size(), setLayouts.data(), pushConstantRanges.size(), pushConstantRanges.data()) {}

	~PipelineLayout() { destroy(); }

	// Delete copy operators for RAII
	PipelineLayout(const PipelineLayout&) = delete;
	PipelineLayout& operator=(const PipelineLayout&) = delete;

	// Move constructor
	PipelineLayout(PipelineLayout&& other) noexcept { move(other); }

	// Move assignment
	PipelineLayout& operator=(PipelineLayout&& other) noexcept;

	operator vk::PipelineLayout() const noexcept { return pipelineLayout; }

private:
	vk::PipelineLayout pipelineLayout = VK_NULL_HANDLE;

	void move(PipelineLayout &other) noexcept;
	void destroy(void) noexcept;
};

class Pipeline {
public:
	Pipeline(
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

		bool useCombinedDepthStencilFormat = false,
		const vk::PipelineTessellationStateCreateInfo *pTessellationState = nullptr
	);

	Pipeline(
		vk::PipelineCache pipelineCache,
		vk::PipelineLayout pipelineLayout,

		const vk::ArrayProxy<vk::PipelineShaderStageCreateInfo> &shaderStages,
		const vk::PipelineVertexInputStateCreateInfo &vertexInputState,
		const vk::PipelineInputAssemblyStateCreateInfo &inputAssemblyState,
		const vk::PipelineRasterizationStateCreateInfo &rasterizationState,
		const vk::PipelineMultisampleStateCreateInfo &multisampleState,
		const vk::PipelineDepthStencilStateCreateInfo &depthStencilState,
		const vk::PipelineColorBlendStateCreateInfo &colorBlendState,
		const vk::ArrayProxy<vk::Format> &colorAttachmentFormats,

		bool useCombinedDepthStencilFormat = false,
		const vk::PipelineTessellationStateCreateInfo *pTessellationState = nullptr
	) : Pipeline(
		pipelineCache, pipelineLayout,
		shaderStages.size(), shaderStages.data(),
		vertexInputState,
		inputAssemblyState,
		rasterizationState,
		multisampleState,
		depthStencilState,
		colorBlendState,
		colorAttachmentFormats.data(),
		useCombinedDepthStencilFormat,
		pTessellationState
	) {}

	~Pipeline() { destroy(); }

	// Delete copy operators for RAII
	Pipeline(const Pipeline&) = delete;
	Pipeline& operator=(const Pipeline&) = delete;

	// Move constructor
	Pipeline(Pipeline&& other) noexcept { move(other); }

	// Move assignment
	Pipeline& operator=(Pipeline&& other) noexcept;

	operator vk::Pipeline() const noexcept { return pipeline; }

private:
	vk::Pipeline pipeline = VK_NULL_HANDLE;

	void move(Pipeline &other) noexcept;
	void destroy(void) noexcept;
};


// Helpers for pipeline creation

// Functions
constexpr vk::PipelineInputAssemblyStateCreateInfo inputAssemblyState(
	vk::PrimitiveTopology topology
) noexcept {
	switch (topology) {
	case vk::PrimitiveTopology::eLineStrip:
	case vk::PrimitiveTopology::eTriangleStrip:
	case vk::PrimitiveTopology::eTriangleFan:
	case vk::PrimitiveTopology::eLineStripWithAdjacency:
	case vk::PrimitiveTopology::eTriangleStripWithAdjacency:
		return {{}, topology, vk::True};
	default:
		return {{}, topology, vk::False};
	}
}

constexpr vk::PipelineRasterizationStateCreateInfo rasterizationState(
	vk::PolygonMode polygonMode = vk::PolygonMode::eFill,
	vk::CullModeFlags cullModeFlags = vk::CullModeFlagBits::eNone,
	vk::FrontFace frontFace = vk::FrontFace::eClockwise
) noexcept {
	return {
		{}, vk::False, vk::False,
		polygonMode, cullModeFlags, frontFace,
		vk::False, 0.0f, 0.0f, 0.0f,
		1.0f
	};
}

constexpr vk::PipelineMultisampleStateCreateInfo multisampleState(
	vk::SampleCountFlagBits samples,
	float sampleShadingRate = 0.0f,
	vk::Bool32 alphaToCoverageEnable = vk::False
) noexcept {
	vk::Bool32 sampleShadingEnable = (sampleShadingRate == 0.0f) ? vk::False : vk::True;
	return {
		{},
		samples,
		sampleShadingEnable, sampleShadingRate,
		nullptr,
		alphaToCoverageEnable, vk::False
	};
}

constexpr vk::PipelineDepthStencilStateCreateInfo depthStencilState(
	vk::Bool32 depthTest,
	vk::Bool32 depthWrite,
	vk::CompareOp compareOp = vk::CompareOp::eGreater
) noexcept {
	return {
		{},
		depthTest, depthWrite, compareOp,
		vk::False,
		vk::False, {}, {},
		0.0f, 1.0f
	};
}

constexpr vk::PipelineColorBlendStateCreateInfo colorBlendState(
	const vk::ArrayProxy<vk::PipelineColorBlendAttachmentState> &colorBlendAttachments
) noexcept {
	return {
		{},
		vk::False, {},
		colorBlendAttachments.size(), colorBlendAttachments.data(),
		{0.0f, 0.0f, 0.0f, 0.0f}
	};
}


// Structs
constexpr vk::PipelineColorBlendAttachmentState opaqueColorBlendAttachment {
	vk::False,
	{}, {}, {}, {}, {}, {},
	vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
};

constexpr vk::PipelineColorBlendAttachmentState transparentColorBlendAttachment {
	vk::True,
	vk::BlendFactor::eSrcAlpha, vk::BlendFactor::eOneMinusSrcAlpha,
	vk::BlendOp::eAdd,
	vk::BlendFactor::eOne, vk::BlendFactor::eOneMinusSrcAlpha,
	vk::BlendOp::eAdd,
	vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
};

}

#endif // ove_pipeline_hpp