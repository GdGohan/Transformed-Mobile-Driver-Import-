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
		bool depthClamp = false;      // depth past the near and far plane: always cut off, as the game always asks
		bool samplerTable = false;    // of descriptorIndexing: writing DXVK's table of samplers while it is in use
		bool strideAtDraw = false;    // the distance between vertices given while drawing: some Mali drivers read it wrong
		bool overlap = false;         // the vertices of a step while the pixels of the step before are being drawn
		bool tileWays = false;        // the ways DXVK has for the chips of phones (drawsPlainly)
		bool int64 = false;           // whole numbers of 64 bits in shaders: nothing the game uses needs them
		uint32_t hostMemoryTypes = 0; // a bit for each kind of memory that the processor can write to
		uint32_t graphicsFamily = 0;  // of the queue that draws
	};

	extern Missing g_missing;

	// Whether a program can blend by a second colour of its own (D3DBLEND_SRCCOLOR2). An Adreno 740 says that it does,
	// and then refuses the programs, so only trying tells. The game asks (SasrtBlendsTwo): it draws its light in the
	// original's way when it can't be done, and in both ways as long as that isn't known.
	enum class BlendsTwo : uint32_t
	{
		no,
		yes,
		unknown
	};

	// What the driver says about it at the start, and what an earlier start found out.
	void startBlendsTwo(bool isSupported, const VkPhysicalDeviceProperties& chip);

	// Such a program has been made, or was refused. The latter is kept for the next starts, until the driver is another.
	void triedBlendsTwo(VkResult result);

	// For testing: SASRT_REFUSE=1 refuses those programs, as that chip does; 2 leaves it unknown.
	bool refusesTwo();

	// The graphics chip hung: the next start notes what it is given to draw, so that its log tells where it hangs
	// (dxvk_hang.cpp). For testing: SASRT_HANG=<seconds> looks at once, and calls the work of that moment a hang.
	void keepHang();
	bool startLookingForHang();
	bool isHangAsked();

	// From then on, until the driver is another, DXVK draws as it does on a PC. What it does for the chips of phones
	// (a second list of commands for each step, only the part of the picture that is drawn to) may be what it hung on.
	// An Adreno 740 is drawn on like that from its first start. For testing: SASRT_PLAIN=1 on any chip, 0 on none.
	bool drawsPlainly();

	// What an empty texture slot of this kind holds: a black picture, or nothing when the driver takes an empty slot.
	VkDescriptorImageInfo nullImage(VkImageViewType type);

	// The function that DXVK gets for a name: the driver's own, or one from here that stands in for it.
	PFN_vkVoidFunction deviceProc(VkDevice device, PFN_vkGetDeviceProcAddr get, const char* name);
} // namespace dxvk::vkcompat
