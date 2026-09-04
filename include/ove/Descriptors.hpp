#ifndef ove_Descriptors_hpp
#define ove_Descriptors_hpp
#include <vulkan/vulkan.hpp>

namespace ove
{

class DescriptorSetLayout {
public:
	/**
	 * @brief Creates an empty/invalid buffer
	 *
	 * @param[in]	bindingCount	Number of bindings in the set
	 * @param[in]	pBindings		Pointer to the array of binding structs
	 */
	DescriptorSetLayout(uint32_t bindingCount, const vk::DescriptorSetLayoutBinding *pBindings);

	/**
	 * @brief Creates an empty/invalid buffer
	 *
	 * @param[in]	pBindings		Array of binding structs
	 */
	DescriptorSetLayout(const vk::ArrayProxy<vk::DescriptorSetLayoutBinding> &bindings) : DescriptorSetLayout(bindings.size(), bindings.data()) {}

	// Destructor
	~DescriptorSetLayout() { destroy(); }

	// Delete copy operators for RAII
	DescriptorSetLayout(const DescriptorSetLayout&) = delete;
	DescriptorSetLayout& operator=(const DescriptorSetLayout&) = delete;

	// Move constructor
	DescriptorSetLayout(DescriptorSetLayout&& other) noexcept { move(other); }

	// Move assignment
	DescriptorSetLayout& operator=(DescriptorSetLayout&& other) noexcept;

	/**
	 * @brief Implicit cast to vk::DescriptorSetLayout
	 */
	operator vk::DescriptorSetLayout() const noexcept { return setLayout; }

private:
	vk::DescriptorSetLayout setLayout;

	void move(DescriptorSetLayout &other) noexcept;
	void destroy(void) noexcept;
};

class DescriptorPool {
public:
	/**
	 * @brief Creates an empty/invalid buffer
	 *
	 * @param[in]	maxSets				Maximum number of sets that will be allocated from the pool
	 * @param[in]	poolSizeCount		Length of pool sizes array
	 * @param[in]	pPoolSizes			Pointer to the pool sizes array (resources stored by the pool)
	 * @param[in]	flags				vk::DescriptorPoolCreateFlags
	 */
	DescriptorPool(
		uint32_t maxSets,
		uint32_t poolSizeCount,
		const vk::DescriptorPoolSize *pPoolSizes,
		vk::DescriptorPoolCreateFlags flags = {}
	);

	/**
	 * @brief Creates an empty/invalid buffer
	 *
	 * @param[in]	maxSets				Maximum number of sets that will be allocated from the pool
	 * @param[in]	pPoolSizes			Pool sizes array (resources stored by the pool)
	 * @param[in]	flags				vk::DescriptorPoolCreateFlags
	 */
	DescriptorPool(
		uint32_t maxSets,
		const vk::ArrayProxy<vk::DescriptorPoolSize> &poolSizes,
		vk::DescriptorPoolCreateFlags flags = {}
	) : DescriptorPool(maxSets, poolSizes.size(), poolSizes.data(), flags) {}

	// Destructor
	~DescriptorPool() { destroy(); }

	// Delete copy operators for RAII
	DescriptorPool(const DescriptorPool&) = delete;
	DescriptorPool& operator=(const DescriptorPool&) = delete;

	// Move constructor
	DescriptorPool(DescriptorPool&& other) noexcept { move(other); }

	// Move assignment
	DescriptorPool& operator=(DescriptorPool&& other) noexcept;

	/**
	 * @brief Frees all allocated descriptor sets
	 */
	void reset(void) const;

	/**
	 * @brief Allocates a singular descriptor set
	 *
	 * @param[in]	setLayout	Descriptor set layout
	 *
	 * @return vk::DescriptorSet
	 */
	vk::DescriptorSet allocate(vk::DescriptorSetLayout setLayout) const;

	/**
	 * @brief Allocates descriptor sets (all having the same layout) into a provided array
	 *
	 * @param[in]	setCount	Number of sets to allocate
	 * @param[in]	setLayout	Descriptor set layout
	 * @param[in]	pSets		Pointer to the array where the allocated sets are stored
	 */
	void allocate(uint32_t setCount, vk::DescriptorSetLayout setLayout, vk::DescriptorSet *pSets) const;

	/**
	 * @brief Allocates descriptor sets (all having the same layout)
	 *
	 * @param[in]	setCount	Number of sets to allocate
	 * @param[in]	setLayout	Descriptor set layout
	 *
	 * @return	Vector of the allocated sets
	 */
	std::vector<vk::DescriptorSet> allocate(uint32_t setCount, vk::DescriptorSetLayout setLayout) const;

	/**
	 * @brief Frees descriptor sets
	 *
	 * @param[in]	setCount	Number of sets
	 * @param[in]	pSets		Pointer to the array of sets
	 */
	void free(uint32_t setCount, vk::DescriptorSet *pSets) const;

	/**
	 * @brief Frees descriptor sets
	 *
	 * @param[in]	pSets		Array of sets
	 */
	void free(const vk::ArrayProxy<vk::DescriptorSet> &sets) const;

private:
	vk::DescriptorPool pool;

	void move(DescriptorPool &other) noexcept;
	void destroy(void) noexcept;
};

}

#endif // ove_Descriptors_hpp