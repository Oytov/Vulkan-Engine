#include "ove/DeviceFeatures.hpp"

#include <OytovSimpleLogging.hpp>

namespace ove
{

DeviceFeatureFlags::DeviceFeatureFlags(const vk::PhysicalDeviceFeatures& featuresStruct) {
	if (featuresStruct.robustBufferAccess)
		flags |= getFlagBit(DeviceFeatureFlagBits::robustBufferAccess);
	if (featuresStruct.fullDrawIndexUint32)
		flags |= getFlagBit(DeviceFeatureFlagBits::fullDrawIndexUint32);
	if (featuresStruct.imageCubeArray)
		flags |= getFlagBit(DeviceFeatureFlagBits::imageCubeArray);
	if (featuresStruct.independentBlend)
		flags |= getFlagBit(DeviceFeatureFlagBits::independentBlend);
	if (featuresStruct.geometryShader)
		flags |= getFlagBit(DeviceFeatureFlagBits::geometryShader);
	if (featuresStruct.tessellationShader)
		flags |= getFlagBit(DeviceFeatureFlagBits::tessellationShader);
	if (featuresStruct.sampleRateShading)
		flags |= getFlagBit(DeviceFeatureFlagBits::sampleRateShading);
	if (featuresStruct.dualSrcBlend)
		flags |= getFlagBit(DeviceFeatureFlagBits::dualSrcBlend);
	if (featuresStruct.logicOp)
		flags |= getFlagBit(DeviceFeatureFlagBits::logicOp);
	if (featuresStruct.multiDrawIndirect)
		flags |= getFlagBit(DeviceFeatureFlagBits::multiDrawIndirect);
	if (featuresStruct.drawIndirectFirstInstance)
		flags |= getFlagBit(DeviceFeatureFlagBits::drawIndirectFirstInstance);
	if (featuresStruct.depthClamp)
		flags |= getFlagBit(DeviceFeatureFlagBits::depthClamp);
	if (featuresStruct.depthBiasClamp)
		flags |= getFlagBit(DeviceFeatureFlagBits::depthBiasClamp);
	if (featuresStruct.fillModeNonSolid)
		flags |= getFlagBit(DeviceFeatureFlagBits::fillModeNonSolid);
	if (featuresStruct.depthBounds)
		flags |= getFlagBit(DeviceFeatureFlagBits::depthBounds);
	if (featuresStruct.wideLines)
		flags |= getFlagBit(DeviceFeatureFlagBits::wideLines);
	if (featuresStruct.largePoints)
		flags |= getFlagBit(DeviceFeatureFlagBits::largePoints);
	if (featuresStruct.alphaToOne)
		flags |= getFlagBit(DeviceFeatureFlagBits::alphaToOne);
	if (featuresStruct.multiViewport)
		flags |= getFlagBit(DeviceFeatureFlagBits::multiViewport);
	if (featuresStruct.samplerAnisotropy)
		flags |= getFlagBit(DeviceFeatureFlagBits::samplerAnisotropy);
	if (featuresStruct.textureCompressionETC2)
		flags |= getFlagBit(DeviceFeatureFlagBits::textureCompressionETC2);
	if (featuresStruct.textureCompressionASTC_LDR)
		flags |= getFlagBit(DeviceFeatureFlagBits::textureCompressionASTC_LDR);
	if (featuresStruct.textureCompressionBC)
		flags |= getFlagBit(DeviceFeatureFlagBits::textureCompressionBC);
	if (featuresStruct.occlusionQueryPrecise)
		flags |= getFlagBit(DeviceFeatureFlagBits::occlusionQueryPrecise);
	if (featuresStruct.pipelineStatisticsQuery)
		flags |= getFlagBit(DeviceFeatureFlagBits::pipelineStatisticsQuery);
	if (featuresStruct.vertexPipelineStoresAndAtomics)
		flags |= getFlagBit(DeviceFeatureFlagBits::vertexPipelineStoresAndAtomics);
	if (featuresStruct.fragmentStoresAndAtomics)
		flags |= getFlagBit(DeviceFeatureFlagBits::fragmentStoresAndAtomics);
	if (featuresStruct.shaderTessellationAndGeometryPointSize)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderTessellationAndGeometryPointSize);
	if (featuresStruct.shaderImageGatherExtended)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderImageGatherExtended);
	if (featuresStruct.shaderStorageImageExtendedFormats)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderStorageImageExtendedFormats);
	if (featuresStruct.shaderStorageImageMultisample)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderStorageImageMultisample);
	if (featuresStruct.shaderStorageImageReadWithoutFormat)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderStorageImageReadWithoutFormat);
	if (featuresStruct.shaderStorageImageWriteWithoutFormat)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderStorageImageWriteWithoutFormat);
	if (featuresStruct.shaderUniformBufferArrayDynamicIndexing)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderUniformBufferArrayDynamicIndexing);
	if (featuresStruct.shaderSampledImageArrayDynamicIndexing)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderSampledImageArrayDynamicIndexing);
	if (featuresStruct.shaderStorageBufferArrayDynamicIndexing)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderStorageBufferArrayDynamicIndexing);
	if (featuresStruct.shaderStorageImageArrayDynamicIndexing)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderStorageImageArrayDynamicIndexing);
	if (featuresStruct.shaderClipDistance)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderClipDistance);
	if (featuresStruct.shaderCullDistance)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderCullDistance);
	if (featuresStruct.shaderFloat64)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderFloat64);
	if (featuresStruct.shaderInt64)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderInt64);
	if (featuresStruct.shaderInt16)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderInt16);
	if (featuresStruct.shaderResourceResidency)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderResourceResidency);
	if (featuresStruct.shaderResourceMinLod)
		flags |= getFlagBit(DeviceFeatureFlagBits::shaderResourceMinLod);
	if (featuresStruct.sparseBinding)
		flags |= getFlagBit(DeviceFeatureFlagBits::sparseBinding);
	if (featuresStruct.sparseResidencyBuffer)
		flags |= getFlagBit(DeviceFeatureFlagBits::sparseResidencyBuffer);
	if (featuresStruct.sparseResidencyImage2D)
		flags |= getFlagBit(DeviceFeatureFlagBits::sparseResidencyImage2D);
	if (featuresStruct.sparseResidencyImage3D)
		flags |= getFlagBit(DeviceFeatureFlagBits::sparseResidencyImage3D);
	if (featuresStruct.sparseResidency2Samples)
		flags |= getFlagBit(DeviceFeatureFlagBits::sparseResidency2Samples);
	if (featuresStruct.sparseResidency4Samples)
		flags |= getFlagBit(DeviceFeatureFlagBits::sparseResidency4Samples);
	if (featuresStruct.sparseResidency8Samples)
		flags |= getFlagBit(DeviceFeatureFlagBits::sparseResidency8Samples);
	if (featuresStruct.sparseResidency16Samples)
		flags |= getFlagBit(DeviceFeatureFlagBits::sparseResidency16Samples);
	if (featuresStruct.sparseResidencyAliased)
		flags |= getFlagBit(DeviceFeatureFlagBits::sparseResidencyAliased);
	if (featuresStruct.variableMultisampleRate)
		flags |= getFlagBit(DeviceFeatureFlagBits::variableMultisampleRate);
	if (featuresStruct.inheritedQueries)
		flags |= getFlagBit(DeviceFeatureFlagBits::inheritedQueries);
}

DeviceFeatureFlags::operator vk::PhysicalDeviceFeatures() const noexcept {
	vk::PhysicalDeviceFeatures out;

	if (hasFlag(DeviceFeatureFlagBits::robustBufferAccess))
		out.robustBufferAccess = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::fullDrawIndexUint32))
		out.fullDrawIndexUint32 = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::imageCubeArray))
		out.imageCubeArray = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::independentBlend))
		out.independentBlend = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::geometryShader))
		out.geometryShader = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::tessellationShader))
		out.tessellationShader = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::sampleRateShading))
		out.sampleRateShading = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::dualSrcBlend))
		out.dualSrcBlend = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::logicOp))
		out.logicOp = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::multiDrawIndirect))
		out.multiDrawIndirect = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::drawIndirectFirstInstance))
		out.drawIndirectFirstInstance = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::depthClamp))
		out.depthClamp = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::depthBiasClamp))
		out.depthBiasClamp = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::fillModeNonSolid))
		out.fillModeNonSolid = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::depthBounds))
		out.depthBounds = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::wideLines))
		out.wideLines = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::largePoints))
		out.largePoints = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::alphaToOne))
		out.alphaToOne = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::multiViewport))
		out.multiViewport = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::samplerAnisotropy))
		out.samplerAnisotropy = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::textureCompressionETC2))
		out.textureCompressionETC2 = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::textureCompressionASTC_LDR))
		out.textureCompressionASTC_LDR = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::textureCompressionBC))
		out.textureCompressionBC = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::occlusionQueryPrecise))
		out.occlusionQueryPrecise = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::pipelineStatisticsQuery))
		out.pipelineStatisticsQuery = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::vertexPipelineStoresAndAtomics))
		out.vertexPipelineStoresAndAtomics = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::fragmentStoresAndAtomics))
		out.fragmentStoresAndAtomics = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderTessellationAndGeometryPointSize))
		out.shaderTessellationAndGeometryPointSize = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderImageGatherExtended))
		out.shaderImageGatherExtended = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderStorageImageExtendedFormats))
		out.shaderStorageImageExtendedFormats = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderStorageImageMultisample))
		out.shaderStorageImageMultisample = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderStorageImageReadWithoutFormat))
		out.shaderStorageImageReadWithoutFormat = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderStorageImageWriteWithoutFormat))
		out.shaderStorageImageWriteWithoutFormat = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderUniformBufferArrayDynamicIndexing))
		out.shaderUniformBufferArrayDynamicIndexing = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderSampledImageArrayDynamicIndexing))
		out.shaderSampledImageArrayDynamicIndexing = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderStorageBufferArrayDynamicIndexing))
		out.shaderStorageBufferArrayDynamicIndexing = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderStorageImageArrayDynamicIndexing))
		out.shaderStorageImageArrayDynamicIndexing = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderClipDistance))
		out.shaderClipDistance = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderCullDistance))
		out.shaderCullDistance = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderFloat64))
		out.shaderFloat64 = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderInt64))
		out.shaderInt64 = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderInt16))
		out.shaderInt16 = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderResourceResidency))
		out.shaderResourceResidency = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::shaderResourceMinLod))
		out.shaderResourceMinLod = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::sparseBinding))
		out.sparseBinding = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::sparseResidencyBuffer))
		out.sparseResidencyBuffer = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::sparseResidencyImage2D))
		out.sparseResidencyImage2D = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::sparseResidencyImage3D))
		out.sparseResidencyImage3D = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::sparseResidency2Samples))
		out.sparseResidency2Samples = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::sparseResidency4Samples))
		out.sparseResidency4Samples = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::sparseResidency8Samples))
		out.sparseResidency8Samples = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::sparseResidency16Samples))
		out.sparseResidency16Samples = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::sparseResidencyAliased))
		out.sparseResidencyAliased = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::variableMultisampleRate))
		out.variableMultisampleRate = vk::True;
	if (hasFlag(DeviceFeatureFlagBits::inheritedQueries))
		out.inheritedQueries = vk::True;

	return out;
}

}