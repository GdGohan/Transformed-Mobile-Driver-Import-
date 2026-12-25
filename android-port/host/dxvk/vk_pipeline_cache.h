// Keeps what the driver's compiler makes, so that it is not made again at every start. On a PC the driver does so by
// itself; on Android it is the app's work.
#pragma once
#include "vk_functions.h"

namespace dxvk::vkcompat
{
	// The function that DXVK gets for a name, or null when it has nothing to do with this. next: what DXVK would get
	// otherwise, which the function from here calls.
	PFN_vkVoidFunction PipelineCacheProc(const Driver& driver, const char* name, PFN_vkVoidFunction next);
} // namespace dxvk::vkcompat
