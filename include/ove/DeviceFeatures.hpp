#ifndef ove_DeviceFeatures_hpp
#define ove_DeviceFeatures_hpp
#include <cstdint>

#include <vulkan/vulkan.hpp>

namespace ove
{

template<typename FlagBitsType, typename Derived>
class FlagHandler {
public:
	// Empty constructor
	constexpr FlagHandler(void) noexcept : flags(0) {}

	// Singular flag constructor
	constexpr FlagHandler(FlagBitsType flag) noexcept : flags(getFlagBit(flag)) {}

	// Cast to uint64_t
	constexpr explicit operator uint64_t() const noexcept {
		return flags;
	}

	// Has flag
	constexpr bool hasFlag(FlagBitsType flag) const noexcept {
		return flags & getFlagBit(flag);
	}

	// Equality comparison operators
	constexpr bool operator==(const Derived& other) const noexcept {
		return flags == other.flags;
	}

	constexpr bool operator!=(const Derived& other) const noexcept {
		return !(*this == other);
	}

	// Bitwise OR
	constexpr Derived operator|(const Derived& other) const noexcept {
		return Derived(flags | other.flags);
	}

	constexpr Derived operator|(FlagBitsType other) const noexcept {
		return Derived(flags | getFlagBit(other));
	}

	// Bitwise OR assignment
	constexpr Derived& operator|=(const Derived& other) noexcept {
		flags |= other.flags;
		return static_cast<Derived&>(*this);
	}

	constexpr Derived& operator|=(FlagBitsType other) noexcept {
		flags |= getFlagBit(other);
		return static_cast<Derived&>(*this);
	}

	// Bitwise AND
	constexpr Derived operator&(const Derived& other) const noexcept {
		return Derived(flags & other.flags);
	}

	constexpr Derived operator&(FlagBitsType other) const noexcept {
		return Derived(flags & getFlagBit(other));
	}

	// Bitwise OR between two individual flags
	friend constexpr Derived operator|(FlagBitsType lhs, FlagBitsType rhs) noexcept {
		return Derived(getFlagBit(lhs) | getFlagBit(rhs));
	}

protected:
	uint64_t flags = 0;

	constexpr FlagHandler(uint64_t flags) noexcept : flags(flags) {}

	static constexpr uint64_t getFlagBit(FlagBitsType flag) noexcept {
		return static_cast<uint64_t>(1) << static_cast<uint64_t>(flag);
	}

	friend Derived;
};

enum class DeviceFeatureFlagBits : uint64_t {
	robustBufferAccess,
	fullDrawIndexUint32,
	imageCubeArray,
	independentBlend,
	geometryShader,
	tessellationShader,
	sampleRateShading,
	dualSrcBlend,
	logicOp,
	multiDrawIndirect,
	drawIndirectFirstInstance,
	depthClamp,
	depthBiasClamp,
	fillModeNonSolid,
	depthBounds,
	wideLines,
	largePoints,
	alphaToOne,
	multiViewport,
	samplerAnisotropy,
	textureCompressionETC2,
	textureCompressionASTC_LDR,
	textureCompressionBC,
	occlusionQueryPrecise,
	pipelineStatisticsQuery,
	vertexPipelineStoresAndAtomics,
	fragmentStoresAndAtomics,
	shaderTessellationAndGeometryPointSize,
	shaderImageGatherExtended,
	shaderStorageImageExtendedFormats,
	shaderStorageImageMultisample,
	shaderStorageImageReadWithoutFormat,
	shaderStorageImageWriteWithoutFormat,
	shaderUniformBufferArrayDynamicIndexing,
	shaderSampledImageArrayDynamicIndexing,
	shaderStorageBufferArrayDynamicIndexing,
	shaderStorageImageArrayDynamicIndexing,
	shaderClipDistance,
	shaderCullDistance,
	shaderFloat64,
	shaderInt64,
	shaderInt16,
	shaderResourceResidency,
	shaderResourceMinLod,
	sparseBinding,
	sparseResidencyBuffer,
	sparseResidencyImage2D,
	sparseResidencyImage3D,
	sparseResidency2Samples,
	sparseResidency4Samples,
	sparseResidency8Samples,
	sparseResidency16Samples,
	sparseResidencyAliased,
	variableMultisampleRate,
	inheritedQueries
};

class DeviceFeatureFlags : public FlagHandler<DeviceFeatureFlagBits, DeviceFeatureFlags> {
	using Base = FlagHandler<DeviceFeatureFlagBits, DeviceFeatureFlags>;

public:
	using Base::Base;

	DeviceFeatureFlags(const vk::PhysicalDeviceFeatures& featuresStruct);

	operator vk::PhysicalDeviceFeatures() const noexcept;
};

// constexpr DeviceFeatureFlags getPresentDeviceFeatures(const vk::PhysicalDeviceFeatures& available, DeviceFeatureFlags requested) noexcept;

}

#endif // ove_DeviceFeatures_hpp