#ifndef ove_engine_hpp
#define ove_engine_hpp

#include <vulkan/vulkan.hpp>

namespace ove
{

/**
 * @brief Vulkan instance wrapper.
 *
 * Wrapper that tracks an instance and a debug messenger
 */
class Instance {
private:
	vk::Instance instance = VK_NULL_HANDLE;
	vk::DebugUtilsMessengerEXT messenger = VK_NULL_HANDLE;

	bool validationLayersEnabled = false;

public:
	/**
	 * @brief Constructs an ove::Instance.
	 *
	 * @param[in]	validationLayersEnabled	Whether validation layers are enabled.
	 */
	Instance(bool validationLayersEnabled);

	/**
	 * @brief Destructs an ove::Instance.
	 */
	~Instance();

	// Delete some operators for RAII
	Instance(const Instance&) = delete;
	Instance& operator=(const Instance&) = delete;

	/**
	 * @brief Returns the associated vulkan instance.
	 *
	 * @return Returns a vk::Instance handle.
	 */
	vk::Instance getInstance(void) const {return instance;}

	/**
	 * @brief Returns whether validation layers are enabled.
	 *
	 * @return Returns true if enabled and vice versa.
	 */
	bool getValidationLayersEnabled(void) const {return validationLayersEnabled;}
};

namespace global
{
//

extern Instance *pInstance;

}

}



#endif // ove_engine_hpp