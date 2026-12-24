// Making textures, and telling about them: a picture whose format the video chip doesn't know is stored in another one
// (d3d9_formats.h), which the game doesn't notice.
#include "d3d9_formats.h"
#include "d3d9_methods.h"
#include "d3d9_objects.h"
#include "d3d9_stats.h"

namespace d3d9
{
	namespace
	{
		// Remembers what the game asked for.
		u32 WithFormat(u32 texture, u32 format)
		{
			if (texture && IsConverted(D3DFORMAT(format)))
			{
				H<Object>(texture)->dxt = D3DFORMAT(format);
			}
			return texture;
		}

		// A surface or volume of a texture has the same format.
		u32 WithFormatOf(u32 texture, u32 part)
		{
			if (part)
			{
				H<Object>(part)->dxt = H<Object>(texture)->dxt;
			}
			return part;
		}

		// Puts the game's own format in a description.
		template <class Description>
		i32 WithOwnFormat(u32 self, HRESULT result, Description* description)
		{
			const D3DFORMAT dxt = H<Object>(self)->dxt;
			if (SUCCEEDED(result) && description && dxt)
			{
				description->Format = dxt;
			}
			return i32(result);
		}
	} // namespace

	i32 Interface9_CheckDeviceFormat(u32 self, u32 adapter, u32 type, u32 display, u32 usage, u32 resource, u32 format)
	{
		return i32(Host<IDirect3D9>(self)->CheckDeviceFormat(adapter, D3DDEVTYPE(type), D3DFORMAT(display), usage,
			D3DRESOURCETYPE(resource), StoredFormat(D3DFORMAT(format))));
	}

	// ---- making them

	i32 Device9_CreateTexture(u32 self, u32 width, u32 height, u32 levels, u32 usage, u32 format, u32 pool, u32 out)
	{
		static Stat stat("CreateTexture");
		Timer timer(stat);
		IDirect3DTexture9* texture = nullptr;
		const HRESULT result = Host<IDirect3DDevice9>(self)->CreateTexture(
			width, height, levels, usage, StoredFormat(D3DFORMAT(format)), D3DPOOL(pool), &texture, nullptr);
		*H<u32>(out) = WithFormat(Wrap(texture, true), format);
		return i32(result);
	}

	i32 Device9_CreateCubeTexture(u32 self, u32 edge, u32 levels, u32 usage, u32 format, u32 pool, u32 out)
	{
		IDirect3DCubeTexture9* texture = nullptr;
		const HRESULT result = Host<IDirect3DDevice9>(self)->CreateCubeTexture(
			edge, levels, usage, StoredFormat(D3DFORMAT(format)), D3DPOOL(pool), &texture, nullptr);
		*H<u32>(out) = WithFormat(Wrap(texture, true), format);
		return i32(result);
	}

	i32 Device9_CreateVolumeTexture(
		u32 self, u32 width, u32 height, u32 depth, u32 levels, u32 usage, u32 format, u32 pool, u64 outAndShared)
	{
		IDirect3DVolumeTexture9* texture = nullptr;
		const HRESULT result = Host<IDirect3DDevice9>(self)->CreateVolumeTexture(
			width, height, depth, levels, usage, StoredFormat(D3DFORMAT(format)), D3DPOOL(pool), &texture, nullptr);
		*H<u32>(u32(outAndShared)) = WithFormat(Wrap(texture, true), format);
		return i32(result);
	}

	// ---- telling about them

	i32 Texture9_GetLevelDesc(u32 self, u32 level, D3DSURFACE_DESC* out)
	{
		return WithOwnFormat(self, Host<IDirect3DTexture9>(self)->GetLevelDesc(level, out), out);
	}

	i32 CubeTexture9_GetLevelDesc(u32 self, u32 level, D3DSURFACE_DESC* out)
	{
		return WithOwnFormat(self, Host<IDirect3DCubeTexture9>(self)->GetLevelDesc(level, out), out);
	}

	i32 VolumeTexture9_GetLevelDesc(u32 self, u32 level, D3DVOLUME_DESC* out)
	{
		return WithOwnFormat(self, Host<IDirect3DVolumeTexture9>(self)->GetLevelDesc(level, out), out);
	}

	i32 Surface9_GetDesc(u32 self, D3DSURFACE_DESC* out)
	{
		return WithOwnFormat(self, Host<IDirect3DSurface9>(self)->GetDesc(out), out);
	}

	i32 Volume9_GetDesc(u32 self, D3DVOLUME_DESC* out)
	{
		return WithOwnFormat(self, Host<IDirect3DVolume9>(self)->GetDesc(out), out);
	}

	// ---- their parts

	i32 Texture9_GetSurfaceLevel(u32 self, u32 level, u32* out)
	{
		IDirect3DSurface9* surface = nullptr;
		const HRESULT result = Host<IDirect3DTexture9>(self)->GetSurfaceLevel(level, &surface);
		*out = WithFormatOf(self, Wrap(surface));
		return i32(result);
	}

	i32 CubeTexture9_GetCubeMapSurface(u32 self, u32 face, u32 level, u32* out)
	{
		IDirect3DSurface9* surface = nullptr;
		const HRESULT result =
			Host<IDirect3DCubeTexture9>(self)->GetCubeMapSurface(D3DCUBEMAP_FACES(face), level, &surface);
		*out = WithFormatOf(self, Wrap(surface));
		return i32(result);
	}

	i32 VolumeTexture9_GetVolumeLevel(u32 self, u32 level, u32* out)
	{
		IDirect3DVolume9* volume = nullptr;
		const HRESULT result = Host<IDirect3DVolumeTexture9>(self)->GetVolumeLevel(level, &volume);
		*out = WithFormatOf(self, Wrap(volume));
		return i32(result);
	}
} // namespace d3d9
