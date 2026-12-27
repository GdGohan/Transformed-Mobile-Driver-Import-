// DXVK's table of all samplers, for chips on which it can't be written while the chip uses it, such as a Mali-G52.
#pragma once
#include "vulkan/vulkan.h"
#include <atomic>
#include <cstddef>
#include <functional>
#include <vector>

namespace dxvk::vkcompat
{
	// How many samplers such a table holds: what every driver takes. The game has a few dozen.
	constexpr uint32_t kSamplersInTable = 128;

	// Each new sampler makes a new set, with all that there are; draws that are under way keep the set they have.
	// Nothing is taken away before the end, as an older set may still hold it. One thread at a time adds.
	class SamplerTable
	{
	public:
		void Start(VkDevice device, const std::function<PFN_vkVoidFunction(const char*)>& get,
			VkDescriptorSetLayout layout);
		void Stop();

		// False when the driver has no room for another set.
		bool Add(uint32_t index, VkSampler sampler);

		// The newest set.
		VkDescriptorSet Set() const { return m_set.load(std::memory_order_acquire); }

	private:
		VkDescriptorSet MakeSet();

		VkDevice m_device = VK_NULL_HANDLE;
		VkDescriptorSetLayout m_layout = VK_NULL_HANDLE;
		PFN_vkCreateDescriptorPool m_createPool = nullptr;
		PFN_vkDestroyDescriptorPool m_destroyPool = nullptr;
		PFN_vkAllocateDescriptorSets m_allocateSets = nullptr;
		PFN_vkUpdateDescriptorSets m_updateSets = nullptr;
		PFN_vkDestroySampler m_destroySampler = nullptr;

		std::vector<VkDescriptorPool> m_pools;
		uint32_t m_setsLeft = 0; // in the last pool
		std::vector<VkDescriptorImageInfo> m_samplers;
		std::vector<VkSampler> m_all;
		std::atomic<VkDescriptorSet> m_set = VK_NULL_HANDLE;
	};

	// The same program with a table of that size in place of one without a size, which such chips don't take. Empty when
	// there is no such table in it.
	std::vector<uint32_t> withTableSize(const uint32_t* code, size_t words);
} // namespace dxvk::vkcompat
