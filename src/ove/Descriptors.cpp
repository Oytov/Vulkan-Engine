#include "ove/Descriptors.hpp"
#include "ove/Internal/Internal.hpp"

namespace ove
{

DescriptorSetLayout::DescriptorSetLayout(uint32_t bindingCount, const vk::DescriptorSetLayoutBinding *pBindings) {
	setLayout = logicalDevice.createDescriptorSetLayout({ {}, bindingCount, pBindings }, vulkanAllocator);
}

void DescriptorSetLayout::move(DescriptorSetLayout &other) noexcept {
	OVE_MOVE_HELPER(setLayout);
}

void DescriptorSetLayout::destroy(void) noexcept {
	OVE_DESTROY_HELPER(setLayout, destroyDescriptorSetLayout);
}

DescriptorSetLayout& DescriptorSetLayout::operator=(DescriptorSetLayout&& other) noexcept {
	OVE_MOVE_ASSIGNMENT_HELPER();
}


DescriptorPool::DescriptorPool(
	uint32_t maxSets,
	uint32_t poolSizeCount,
	const vk::DescriptorPoolSize *pPoolSizes,
	vk::DescriptorPoolCreateFlags flags
) {
	pool = logicalDevice.createDescriptorPool(
		{
			flags,
			maxSets,
			poolSizeCount, pPoolSizes
		},
		vulkanAllocator
	);
}

void DescriptorPool::move(DescriptorPool &other) noexcept {
	OVE_MOVE_HELPER(pool);
}

void DescriptorPool::destroy(void) noexcept {
	OVE_DESTROY_HELPER(pool, destroyDescriptorPool);
}

DescriptorPool& DescriptorPool::operator=(DescriptorPool&& other) noexcept {
	OVE_MOVE_ASSIGNMENT_HELPER();
}

void DescriptorPool::reset(void) const {
	logicalDevice.resetDescriptorPool(pool);
}

vk::DescriptorSet DescriptorPool::allocate(vk::DescriptorSetLayout setLayout) const {
	vk::DescriptorSet out;

	vk::DescriptorSetAllocateInfo allocInfo { pool, 1, &setLayout };
	vk::Result res = logicalDevice.allocateDescriptorSets(&allocInfo, &out);
	if (res != vk::Result::eSuccess) {
		throw vk::SystemError(res, "logicalDevice.allocateDescriptorSets()");
	}

	return out;
}

void DescriptorPool::allocate(uint32_t setCount, vk::DescriptorSetLayout setLayout, vk::DescriptorSet *pSets) const {
	vk::DescriptorSetLayout *pSetLayouts = OVE_ALLOCA(vk::DescriptorSetLayout, setCount);
	for (uint32_t i = 0; i < setCount; i++)
		pSetLayouts[i] = setLayout;

	vk::DescriptorSetAllocateInfo allocInfo { pool, setCount, pSetLayouts };
	vk::Result res = logicalDevice.allocateDescriptorSets(&allocInfo, pSets);
	if (res != vk::Result::eSuccess) {
		throw vk::SystemError(res, "logicalDevice.allocateDescriptorSets()");
	}
}

std::vector<vk::DescriptorSet> DescriptorPool::allocate(uint32_t setCount, vk::DescriptorSetLayout setLayout) const {
	vk::DescriptorSetLayout *pSetLayouts = OVE_ALLOCA(vk::DescriptorSetLayout, setCount);
	for (uint32_t i = 0; i < setCount; i++)
		pSetLayouts[i] = setLayout;

	return logicalDevice.allocateDescriptorSets({ pool, setCount, pSetLayouts });
}

void DescriptorPool::free(uint32_t setCount, vk::DescriptorSet *pSets) const {
	vk::Result res = logicalDevice.freeDescriptorSets(pool, setCount, pSets);
	if (res != vk::Result::eSuccess) throw vk::SystemError(res, "logicalDevice.freeDescriptorSets()");
}

void DescriptorPool::free(const vk::ArrayProxy<vk::DescriptorSet> &sets) const {
	logicalDevice.freeDescriptorSets(pool, sets);
}


}