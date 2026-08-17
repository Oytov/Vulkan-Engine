#ifndef ove_internal_hpp
#define ove_internal_hpp
#include <array>
#include <vulkan/vulkan.hpp>

#ifndef OVE_DONT_DEFINE_LOGICAL_DEVICE_HELPER_MACRO
#include "../device.hpp"
#define logicalDevice (global::pDevice->getLogicalDevice())
#endif

// Todo: cross compiler support
#define OVE_ALLOCA(Type, count) reinterpret_cast<Type*>(alloca(sizeof(Type) * count))

namespace ove
{

constexpr auto vulkanApiVersion = vk::ApiVersion13;

constexpr vk::AllocationCallbacks *vulkanAllocator = nullptr;

constexpr std::array validationLayerNames = {"VK_LAYER_KHRONOS_validation"};

static inline size_t roundUp(size_t x, size_t multiple) {
    return ((x + multiple - 1) / multiple) * multiple;
}

}

#endif // ove_internal_hpp