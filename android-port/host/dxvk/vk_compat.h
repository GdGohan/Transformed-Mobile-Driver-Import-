// Vulkan features that DXVK requires but many Android drivers lack, done with what every driver of Vulkan 1.3 has.
// DXVK's own sources call this; scripts/build_dxvk.py builds it into DXVK.
#pragma once
#include "vulkan/vulkan.h"

namespace dxvk::vkcompat
{
	// What the driver lacks. Set when the adapter is checked, before the device is made (dxvk_device_info.cpp).
	struct Missing
	{
		bool maintenance5 = false;    // VK_KHR_maintenance5
		bool maintenance6 = false;    // VK_KHR_maintenance6
		bool loadOpNone = false;      // VK_KHR_load_store_op_none
		bool nullDescriptor = false;  // of VK_EXT_robustness2: leaving a slot of a shader empty
		bool depthClip = false;       // VK_EXT_depth_clip_enable: done in DXVK's own sources (dxvk_graphics.cpp)
		bool int64 = false;           // whole numbers of 64 bits in shaders: nothing the game uses needs them
		uint32_t hostMemoryTypes = 0; // a bit for each kind of memory that the processor can write to
		uint32_t graphicsFamily = 0;  // of the queue that draws
	};

	extern Missing g_missing;

	// What an empty texture slot of this kind holds: a black picture, or nothing when the driver takes an empty slot.
	VkDescriptorImageInfo nullImage(VkImageViewType type);

	// The function that DXVK gets for a name: the driver's own, or one from here that stands in for it.
	PFN_vkVoidFunction deviceProc(VkDevice device, PFN_vkGetDeviceProcAddr get, const char* name);
} // namespace dxvk::vkcompat
