// Getting at the driver's functions, for vk_compat.cpp and vk_empty_slots.cpp.
#pragma once
#include "vulkan/vulkan.h"

namespace dxvk::vkcompat
{
	struct Driver
	{
		VkDevice device;
		PFN_vkGetDeviceProcAddr get;

		template <class Function>
		void Load(Function& function, const char* name) const
		{
			function = reinterpret_cast<Function>(get(device, name));
		}
	};

	// One of our own, as Vulkan hands functions over.
	template <class Function>
	PFN_vkVoidFunction AsProc(Function* function)
	{
		return reinterpret_cast<PFN_vkVoidFunction>(function);
	}
} // namespace dxvk::vkcompat
