// The methods of Direct3D 9 that do more than pass the call on to DXVK; the others are generated (scripts/gen_d3d9.py,
// whose CUSTOM names these). d3d9.cpp puts both in the tables that the game calls through.
//
// self is the game's object, and out where the game wants its answer: both addresses of 32 bits. The first eight
// arguments come one by one, and those after them packed, two in a u64.
#pragma once
#include "guest.h"
#include <d3d9.h>

namespace d3d9
{
	// ---- d3d9_device.cpp

	struct PresentParameters; // the game's D3DPRESENT_PARAMETERS

	i32 Interface9_CreateDevice(
		u32 self, u32 adapter, u32 type, u32 window, u32 flags, PresentParameters* parameters, u32* out);
	i32 Device9_Reset(u32 self, PresentParameters* parameters);
	i32 Device9_CreateAdditionalSwapChain(u32 self, PresentParameters* parameters, u32* out);
	i32 Device9_GetCreationParameters(u32 self, u32* out);
	i32 Device9_Present(u32 self, const RECT* from, const RECT* to, u32 window, u32 changed);
	i32 SwapChain9_GetPresentParameters(u32 self, PresentParameters* parameters);
	i32 SwapChain9_Present(u32 self, const RECT* from, const RECT* to, u32 window, u32 changed, u32 flags);

	// ---- d3d9_buffers.cpp

	i32 VertexBuffer9_Lock(u32 self, u32 at, u32 size, u32* out, u32 flags);
	i32 VertexBuffer9_Unlock(u32 self);
	i32 IndexBuffer9_Lock(u32 self, u32 at, u32 size, u32* out, u32 flags);
	i32 IndexBuffer9_Unlock(u32 self);

	// ---- d3d9_textures.cpp: a picture's format

	i32 Interface9_CheckDeviceFormat(u32 self, u32 adapter, u32 type, u32 display, u32 usage, u32 resource, u32 format);
	i32 Device9_CreateTexture(u32 self, u32 width, u32 height, u32 levels, u32 usage, u32 format, u32 pool, u32 out);
	i32 Device9_CreateCubeTexture(u32 self, u32 edge, u32 levels, u32 usage, u32 format, u32 pool, u32 out);
	i32 Device9_CreateVolumeTexture(
		u32 self, u32 width, u32 height, u32 depth, u32 levels, u32 usage, u32 format, u32 pool, u64 outAndShared);
	i32 Texture9_GetLevelDesc(u32 self, u32 level, D3DSURFACE_DESC* out);
	i32 CubeTexture9_GetLevelDesc(u32 self, u32 level, D3DSURFACE_DESC* out);
	i32 VolumeTexture9_GetLevelDesc(u32 self, u32 level, D3DVOLUME_DESC* out);
	i32 Surface9_GetDesc(u32 self, D3DSURFACE_DESC* out);
	i32 Volume9_GetDesc(u32 self, D3DVOLUME_DESC* out);
	i32 Texture9_GetSurfaceLevel(u32 self, u32 level, u32* out);
	i32 CubeTexture9_GetCubeMapSurface(u32 self, u32 face, u32 level, u32* out);
	i32 VolumeTexture9_GetVolumeLevel(u32 self, u32 level, u32* out);

	// ---- d3d9_picture_locks.cpp: writing and reading its pixels

	struct LockedRect; // the game's D3DLOCKED_RECT and D3DLOCKED_BOX
	struct LockedBox;

	i32 Texture9_LockRect(u32 self, u32 level, LockedRect* out, const RECT* rect, u32 flags);
	i32 Texture9_UnlockRect(u32 self, u32 level);
	i32 CubeTexture9_LockRect(u32 self, u32 face, u32 level, LockedRect* out, const RECT* rect, u32 flags);
	i32 CubeTexture9_UnlockRect(u32 self, u32 face, u32 level);
	i32 Surface9_LockRect(u32 self, LockedRect* out, const RECT* rect, u32 flags);
	i32 Surface9_UnlockRect(u32 self);
	i32 VolumeTexture9_LockBox(u32 self, u32 level, LockedBox* out, const D3DBOX* box, u32 flags);
	i32 VolumeTexture9_UnlockBox(u32 self, u32 level);
	i32 Volume9_LockBox(u32 self, LockedBox* out, const D3DBOX* box, u32 flags);
	i32 Volume9_UnlockBox(u32 self);
} // namespace d3d9
