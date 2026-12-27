#include "vk_sampler_table.h"
#include "spirv/unified1/spirv.hpp"
#include <initializer_list>
#include <type_traits>

namespace dxvk::vkcompat
{
	void SamplerTable::Start(
		VkDevice device, const std::function<PFN_vkVoidFunction(const char*)>& get, VkDescriptorSetLayout layout)
	{
		m_device = device;
		m_layout = layout;
		const auto load = [&](auto& function, const char* name)
		{
			function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(get(name));
		};
		load(m_createPool, "vkCreateDescriptorPool");
		load(m_destroyPool, "vkDestroyDescriptorPool");
		load(m_allocateSets, "vkAllocateDescriptorSets");
		load(m_updateSets, "vkUpdateDescriptorSets");
		load(m_destroySampler, "vkDestroySampler");
	}

	void SamplerTable::Stop()
	{
		for (const VkDescriptorPool pool : m_pools)
		{
			m_destroyPool(m_device, pool, nullptr);
		}
		for (const VkSampler sampler : m_all)
		{
			m_destroySampler(m_device, sampler, nullptr);
		}
		m_pools.clear();
		m_all.clear();
	}

	VkDescriptorSet SamplerTable::MakeSet()
	{
		constexpr uint32_t kSetsInPool = 64;
		if (!m_setsLeft)
		{
			const VkDescriptorPoolSize size = {VK_DESCRIPTOR_TYPE_SAMPLER, kSetsInPool * kSamplersInTable};
			VkDescriptorPoolCreateInfo info = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
			info.maxSets = kSetsInPool;
			info.poolSizeCount = 1;
			info.pPoolSizes = &size;
			VkDescriptorPool pool = VK_NULL_HANDLE;
			if (m_createPool(m_device, &info, nullptr, &pool) != VK_SUCCESS)
			{
				return VK_NULL_HANDLE;
			}
			m_pools.push_back(pool);
			m_setsLeft = kSetsInPool;
		}
		VkDescriptorSetAllocateInfo info = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
		info.descriptorPool = m_pools.back();
		info.descriptorSetCount = 1;
		info.pSetLayouts = &m_layout;
		VkDescriptorSet set = VK_NULL_HANDLE;
		if (m_allocateSets(m_device, &info, &set) != VK_SUCCESS)
		{
			return VK_NULL_HANDLE;
		}
		m_setsLeft--;
		return set;
	}

	bool SamplerTable::Add(uint32_t index, VkSampler sampler)
	{
		m_all.push_back(sampler);
		if (m_samplers.empty())
		{
			m_samplers.assign(kSamplersInTable, {sampler}); // (no place may be empty)
		}
		m_samplers.at(index) = {sampler};
		const VkDescriptorSet set = MakeSet();
		if (!set)
		{
			return false;
		}
		VkWriteDescriptorSet write = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
		write.dstSet = set;
		write.descriptorCount = kSamplersInTable;
		write.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
		write.pImageInfo = m_samplers.data();
		m_updateSets(m_device, 1, &write, 0, nullptr);
		m_set.store(set, std::memory_order_release);
		return true;
	}

	std::vector<uint32_t> withTableSize(const uint32_t* code, size_t words)
	{
		constexpr size_t kHeaderWords = 5, kBound = 3; // (the bound: one more than the highest number in use)
		uint32_t samplerType = 0, table = 0, number = 0;
		const auto forEach = [&](auto&& act)
		{
			for (size_t at = kHeaderWords; at < words && code[at] >> 16; at += code[at] >> 16)
			{
				act(spv::Op(code[at] & 0xFFFF), code + at, code[at] >> 16);
			}
		};
		const auto isNumberType = [](spv::Op op, const uint32_t* is)
		{
			return op == spv::OpTypeInt && is[2] == 32 && is[3] == 0;
		};
		forEach(
			[&](spv::Op op, const uint32_t* is, uint32_t)
			{
				if (op == spv::OpTypeSampler)
				{
					samplerType = is[1];
				}
				else if (op == spv::OpTypeRuntimeArray && samplerType && is[2] == samplerType)
				{
					table = is[1];
				}
				else if (isNumberType(op, is))
				{
					number = is[1];
				}
			});
		if (!table)
		{
			return {};
		}

		std::vector<uint32_t> out(code, code + kHeaderWords);
		const uint32_t size = out[kBound]++;
		const uint32_t numberType = number ? number : out[kBound]++;
		bool isSizeThere = false, isCapabilityThere = false;
		const auto add = [&out](spv::Op op, std::initializer_list<uint32_t> values)
		{
			out.push_back(uint32_t(values.size() + 1) << 16 | op);
			out.insert(out.end(), values);
		};
		forEach(
			[&](spv::Op op, const uint32_t* is, uint32_t count)
			{
				if (op == spv::OpCapability && !isCapabilityThere)
				{
					// needed for a number that the program works out, also in a table of a fixed size; DXVK leaves it out
					isCapabilityThere = true;
					add(op, {spv::CapabilitySampledImageArrayDynamicIndexing});
				}
				if (op == spv::OpCapability && (is[1] == spv::CapabilityRuntimeDescriptorArray ||
												   is[1] == spv::CapabilitySampledImageArrayDynamicIndexing))
				{
					return;
				}
				if (!isSizeThere && op >= spv::OpTypeVoid && op <= spv::OpTypeForwardPointer)
				{
					// before all other types, as those may be made of it; a type may be there only once
					isSizeThere = true;
					add(spv::OpTypeInt, {numberType, 32, 0});
					add(spv::OpConstant, {numberType, size, kSamplersInTable});
				}
				if (isNumberType(op, is))
				{
					return;
				}
				if (op == spv::OpTypeRuntimeArray && is[1] == table)
				{
					add(spv::OpTypeArray, {table, samplerType, size});
					return;
				}
				out.insert(out.end(), is, is + count);
			});
		return out;
	}
} // namespace dxvk::vkcompat
