#ifndef ove_Descriptors_hpp
#define ove_Descriptors_hpp
#include <vulkan/vulkan.hpp>

namespace ove
{

class DescriptorSetLayout {
public:
	DescriptorSetLayout(uint32_t bindingCount, const vk::DescriptorSetLayoutBinding *pBindings);

	DescriptorSetLayout(const vk::ArrayProxy<vk::DescriptorSetLayoutBinding> &bindings) : DescriptorSetLayout(bindings.size(), bindings.data()) {}

	~DescriptorSetLayout() { destroy(); }

	// Delete copy operators for RAII
	DescriptorSetLayout(const DescriptorSetLayout&) = delete;
	DescriptorSetLayout& operator=(const DescriptorSetLayout&) = delete;

	// Move constructor
	DescriptorSetLayout(DescriptorSetLayout&& other) noexcept { move(other); }

	// Move assignment
	DescriptorSetLayout& operator=(DescriptorSetLayout&& other) noexcept;

	operator vk::DescriptorSetLayout() const noexcept { return setLayout; }

private:
	vk::DescriptorSetLayout setLayout;

	void move(DescriptorSetLayout &other) noexcept;
	void destroy(void) noexcept;
};


class DescriptorPool {
public:
	DescriptorPool(
		uint32_t maxSets,
		uint32_t poolSizeCount,
		const vk::DescriptorPoolSize *pPoolSizes,
		vk::DescriptorPoolCreateFlags flags = {}
	);

	DescriptorPool(
		uint32_t maxSets,
		const vk::ArrayProxy<vk::DescriptorPoolSize> &poolSizes,
		vk::DescriptorPoolCreateFlags flags = {}
	) : DescriptorPool(maxSets, poolSizes.size(), poolSizes.data(), flags) {}

	~DescriptorPool() { destroy(); }

	// Delete copy operators for RAII
	DescriptorPool(const DescriptorPool&) = delete;
	DescriptorPool& operator=(const DescriptorPool&) = delete;

	// Move constructor
	DescriptorPool(DescriptorPool&& other) noexcept { move(other); }

	// Move assignment
	DescriptorPool& operator=(DescriptorPool&& other) noexcept;


	void reset(void) const;


	vk::DescriptorSet allocate(vk::DescriptorSetLayout setLayout) const;

	void allocate(uint32_t setCount, vk::DescriptorSetLayout setLayout, vk::DescriptorSet *pSets) const;

	std::vector<vk::DescriptorSet> allocate(uint32_t setCount, vk::DescriptorSetLayout setLayout) const;


	// todo free

private:
	vk::DescriptorPool pool;

	void move(DescriptorPool &other) noexcept;
	void destroy(void) noexcept;
};

}

#endif // ove_Descriptors_hpp