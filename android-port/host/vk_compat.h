#pragma once
// Vulkan features DXVK requires but many Android drivers lack, done with what Vulkan 1.3 has (see vk_compat.cpp).
#include "vulkan/vulkan.h"
namespace dxvk::vkcompat {
  struct Missing { bool maintenance5 = false, maintenance6 = false, loadOpNone = false, nullDescriptor = false; uint32_t hostMemoryTypes = 0, graphicsFamily = 0; };
  extern Missing g_missing;  // set when the adapter is checked, before the device is made
  // what an empty texture slot of this kind holds: a black picture, or nothing when the driver takes an empty slot
  VkDescriptorImageInfo nullImage(VkImageViewType type);
  // the function DXVK gets for a name: the driver's own, or one from here that stands in for it
  PFN_vkVoidFunction deviceProc(VkDevice device, PFN_vkGetDeviceProcAddr get, const char* name);
}
