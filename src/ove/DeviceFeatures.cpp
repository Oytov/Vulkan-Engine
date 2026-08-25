#include "ove/DeviceFeatures.hpp"

#include <OytovSimpleLogging.hpp>

namespace ove
{

DeviceFeatures::DeviceFeatures(const vk::PhysicalDeviceFeatures& featuresStruct) noexcept {
	#define X(feature) if (featuresStruct.feature) flags |= getFlagBit(DeviceFeatureFlags::feature);
	OVE_DEVICE_FEATURE_FLAGS
	#undef X
}

DeviceFeatures::operator vk::PhysicalDeviceFeatures() const noexcept {
	vk::PhysicalDeviceFeatures out;

	#define X(feature) if (hasFlag(DeviceFeatureFlags::feature)) out.feature = vk::True;
	OVE_DEVICE_FEATURE_FLAGS
	#undef X

	return out;
}

std::ostream& operator<<(std::ostream& os, const DeviceFeatures& deviceFeatures) {
	if (static_cast<uint64_t>(deviceFeatures) == 0) {
		return os << "{}";
	}

	os << "{";

	#define X(feature) if (deviceFeatures.hasFlag(DeviceFeatureFlags::feature)) os << " "#feature" |";
	OVE_DEVICE_FEATURE_FLAGS
	#undef X

	return os << "\b}";
}

}