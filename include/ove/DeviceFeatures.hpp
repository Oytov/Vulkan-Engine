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

#define OVE_DEVICE_FEATURE_FLAGS \
	X(robustBufferAccess) \
	X(fullDrawIndexUint32) \
	X(imageCubeArray) \
	X(independentBlend) \
	X(geometryShader) \
	X(tessellationShader) \
	X(sampleRateShading) \
	X(dualSrcBlend) \
	X(logicOp) \
	X(multiDrawIndirect) \
	X(drawIndirectFirstInstance) \
	X(depthClamp) \
	X(depthBiasClamp) \
	X(fillModeNonSolid) \
	X(depthBounds) \
	X(wideLines) \
	X(largePoints) \
	X(alphaToOne) \
	X(multiViewport) \
	X(samplerAnisotropy) \
	X(textureCompressionETC2) \
	X(textureCompressionASTC_LDR) \
	X(textureCompressionBC) \
	X(occlusionQueryPrecise) \
	X(pipelineStatisticsQuery) \
	X(vertexPipelineStoresAndAtomics) \
	X(fragmentStoresAndAtomics) \
	X(shaderTessellationAndGeometryPointSize) \
	X(shaderImageGatherExtended) \
	X(shaderStorageImageExtendedFormats) \
	X(shaderStorageImageMultisample) \
	X(shaderStorageImageReadWithoutFormat) \
	X(shaderStorageImageWriteWithoutFormat) \
	X(shaderUniformBufferArrayDynamicIndexing) \
	X(shaderSampledImageArrayDynamicIndexing) \
	X(shaderStorageBufferArrayDynamicIndexing) \
	X(shaderStorageImageArrayDynamicIndexing) \
	X(shaderClipDistance) \
	X(shaderCullDistance) \
	X(shaderFloat64) \
	X(shaderInt64) \
	X(shaderInt16) \
	X(shaderResourceResidency) \
	X(shaderResourceMinLod) \
	X(sparseBinding) \
	X(sparseResidencyBuffer) \
	X(sparseResidencyImage2D) \
	X(sparseResidencyImage3D) \
	X(sparseResidency2Samples) \
	X(sparseResidency4Samples) \
	X(sparseResidency8Samples) \
	X(sparseResidency16Samples) \
	X(sparseResidencyAliased) \
	X(variableMultisampleRate) \
	X(inheritedQueries)

enum class DeviceFeatureFlags : uint64_t {
	#define X(feature) feature,
	OVE_DEVICE_FEATURE_FLAGS
	#undef X
};

class DeviceFeatures : public FlagHandler<DeviceFeatureFlags, DeviceFeatures> {
	using Base = FlagHandler<DeviceFeatureFlags, DeviceFeatures>;

public:
	using Base::Base;

	DeviceFeatures(const vk::PhysicalDeviceFeatures& featuresStruct) noexcept;

	operator vk::PhysicalDeviceFeatures() const noexcept;

	friend std::ostream& operator<<(std::ostream& os, const DeviceFeatures& deviceFeatures);
};

}

#endif // ove_DeviceFeatures_hpp