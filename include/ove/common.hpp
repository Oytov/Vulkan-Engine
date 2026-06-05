#ifndef ove_common_hpp
#define ove_common_hpp

#include <array>

#include <vulkan/vulkan.hpp>

namespace ove
{

constexpr auto vulkanApiVersion = vk::ApiVersion13;

constexpr vk::AllocationCallbacks *vulkanAllocator = nullptr;

constexpr std::array validationLayerNames = {"VK_LAYER_KHRONOS_validation"};

}



#endif // ove_common_hpp