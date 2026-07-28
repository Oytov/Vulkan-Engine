#ifndef ove_pipeline_hpp
#define ove_pipeline_hpp

#include <set>

#include <vulkan/vulkan.hpp>

namespace ove
{
//

class ShaderModule {
	private:
	vk::ShaderModule shaderModule = VK_NULL_HANDLE;

	public:
	/**
 	 * @brief Creates a shader module from code in memory using C-style pointers.
 	 */
	ShaderModule(const uint32_t *pCode, size_t codeSize);

	/**
 	 * @brief Creates a shader module from code in memory using vulkan array proxy.
 	 */
	ShaderModule(const vk::ArrayProxy<uint32_t> &code);

	/**
 	 * @brief Creates a shader module from a file on disk.
 	 */
	ShaderModule(const char *fileName);

	/**
 	 * @brief Destructs the shader module.
 	 */
	~ShaderModule();

	// Delete copy operators for RAII
	ShaderModule(const ShaderModule&) = delete;
	ShaderModule& operator=(const ShaderModule&) = delete;

	// Move assignment
	ShaderModule& operator=(ShaderModule&& other) noexcept;

	/**
 	 * @brief Type conversion to vk::ShaderModule.
 	 */
	operator vk::ShaderModule() const noexcept {return shaderModule;}
};

class PipelineManager {
	private:
	vk::PipelineCache pipelineCache = VK_NULL_HANDLE;
	std::set<vk::Pipeline> pipelines;
	std::set<vk::PipelineLayout> pipelineLayouts;

	public:
	/**
 	 * @brief Constructs an ove::PipelineManager.
 	 */
	PipelineManager();

	/**
	 * @brief Deconstructs an ove::PipelineManager.
	 */
	~PipelineManager();

	// Delete copy operators for RAII
	PipelineManager(const PipelineManager&) = delete;
	PipelineManager& operator=(const PipelineManager&) = delete;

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
	vk::Pipeline createPipeline(
		vk::PipelineLayout pipelineLayout,

		vk::ShaderModule vertexShaderModule, vk::ShaderModule fragmentShaderModule,

		uint32_t vertexBindingDescriptionCount, const vk::VertexInputBindingDescription* pVertexBindingDescriptions,
		uint32_t vertexAttributeDescriptionCount, const vk::VertexInputAttributeDescription* pVertexAttributeDescriptions,

		vk::PrimitiveTopology topology, vk::Bool32 primitiveRestart,
		vk::PolygonMode polygonMode,
		vk::CullModeFlags cullMode, vk::FrontFace frontFace,

		vk::Bool32 depthTest, vk::Bool32 depthWrite, vk::CompareOp depthCompareOp,

		bool onlyOpaqueGeometry
	);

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
	vk::PipelineLayout createPipelineLayout(
		uint32_t setLayoutCount,
		const vk::DescriptorSetLayout* pSetLayouts,
		uint32_t pushConstantRangeCount,
		const vk::PushConstantRange* pPushConstantRanges
	);

	/**
	 * @brief Destroys a pipeline.
	 *
	 * @param[in]	pipeline	Pipeline creates with this manager
	 */
	void destroyPipeline(vk::Pipeline pipeline);

	/**
	 * @brief Destroys a pipeline layout.
	 *
	 * @param[in]	pipelineLayout	Pipeline layout creates with this manager
	 */
	void destroyPipelineLayout(vk::PipelineLayout pipelineLayout);
};

}

#endif // ove_pipeline_hpp