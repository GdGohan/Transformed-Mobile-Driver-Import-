// Pictures that the game writes or reads itself.
#include "d3d9_picture_locks.h"
#include "astc.h"
#include "d3d9_formats.h"
#include "d3d9_methods.h"
#include "d3d9_objects.h"
#include "d3d9_stats.h"
#include <algorithm>

namespace d3d9
{
	struct LockedRect
	{
		i32 pitch;
		u32 bits;
	};

	struct LockedBox
	{
		i32 pitch, slice;
		u32 bits;
	};

	namespace
	{
		const size_t kAlignment = 64;
		const int kDxtBlockPixels = 4; // across and down
		const int kUnpackedBytes = 4;  // for a pixel

		// ---- between the copy and DXVK's memory

		void CopyToGame(const PictureLock& lock)
		{
			for (int slice = 0; slice < lock.slices; ++slice)
			{
				for (int row = 0; row < lock.rows; ++row)
				{
					memcpy(lock.CopyRow(slice, row), lock.RealRow(slice, row), lock.rowBytes);
				}
			}
		}

		void CopyFromGame(const PictureLock& lock)
		{
			for (int slice = 0; slice < lock.slices; ++slice)
			{
				for (int row = 0; row < lock.rows; ++row)
				{
					memcpy(lock.RealRow(slice, row), lock.CopyRow(slice, row), lock.rowBytes);
				}
			}
		}

		void ConvertRowToAstc(const PictureLock& lock, int slice, int row)
		{
			const dxt::Kind kind = DxtKindOf(lock.dxt);
			const u8* block = lock.CopyRow(slice, row);
			u8* to = lock.RealRow(slice, row);
			for (int x = 0; x < lock.width; x += kDxtBlockPixels)
			{
				astc::FromDxt(kind, block, to);
				block += dxt::BlockBytes(kind);
				to += astc::kBlockBytes;
			}
		}

		void UnpackRow(const PictureLock& lock, int slice, int row)
		{
			const dxt::Kind kind = DxtKindOf(lock.dxt);
			const u8* block = lock.CopyRow(slice, row);
			const int top = row * kDxtBlockPixels;
			const int height = std::min(kDxtBlockPixels, lock.height - top); // a picture can end within a block
			for (int x = 0; x < lock.width; x += kDxtBlockPixels)
			{
				u32 pixels[dxt::kBlockPixels];
				dxt::Unpack(kind, block, pixels);
				block += dxt::BlockBytes(kind);
				const int width = std::min(kDxtBlockPixels, lock.width - x);
				for (int y = 0; y < height; ++y)
				{
					memcpy(lock.RealRow(slice, top + y) + x * kUnpackedBytes, pixels + y * kDxtBlockPixels,
						width * kUnpackedBytes);
				}
			}
		}

		void ConvertFromGame(const PictureLock& lock)
		{
			const auto convertRow = g_dxtStorage == DxtStorage::kAstc ? ConvertRowToAstc : UnpackRow;
			for (int slice = 0; slice < lock.slices; ++slice)
			{
				for (int row = 0; row < lock.rows; ++row)
				{
					convertRow(lock, slice, row);
				}
			}
		}

		// ---- what is locked

		struct Extent
		{
			int width, height, depth;
		};

		// How the game sees rows of these pixels.
		int GamePitch(u32 self, int realPitch, int width)
		{
			const D3DFORMAT dxt = H<Object>(self)->dxt;
			if (!dxt)
			{
				return realPitch;
			}
			const Block block = BlockOf(dxt);
			return CountBlocks(width, block.width) * block.bytes;
		}

		void WarnOfReading()
		{
			static bool isTold;
			if (!isTold)
			{
				isTold = true;
				Log("NOT AVAILABLE: reading back an unpacked DXT picture");
			}
		}

		// Gives the address of the copy that the game may use, or 0 when DXVK gave no memory.
		u32 AddLock(u32 self, u32 part, void* real, int pitch, int slice, D3DFORMAT format, Extent extent, u32 flags)
		{
			if (!real)
			{
				return 0;
			}
			const D3DFORMAT dxt = H<Object>(self)->dxt;
			const Block block = BlockOf(dxt ? dxt : format);
			PictureLock lock = {};
			lock.part = part;
			lock.real = (u8*)real;
			lock.realPitch = pitch;
			lock.realSlice = slice;
			lock.copyPitch = GamePitch(self, pitch, extent.width);
			lock.rows = CountBlocks(extent.height, block.height);
			lock.slices = extent.depth;
			lock.rowBytes = std::min(CountBlocks(extent.width, block.width) * block.bytes, lock.copyPitch);
			lock.width = extent.width;
			lock.height = extent.height;
			lock.dxt = dxt;
			lock.isReadOnly = flags & D3DLOCK_READONLY;
			lock.copy = (u8*)low::Alloc(lock.CopyBytes(), kAlignment);
			if (!lock.copy)
			{
				Fatal("no memory for a picture of %dx%dx%d", extent.width, extent.height, extent.depth);
			}
			if (dxt)
			{
				memset(lock.copy, 0, lock.CopyBytes()); // what is there isn't converted back
				if (lock.isReadOnly)
				{
					WarnOfReading();
				}
			}
			else if (!(flags & D3DLOCK_DISCARD))
			{
				CopyToGame(lock);
			}

			std::lock_guard<std::mutex> hold(g_objectLock);
			Object* const object = H<Object>(self);
			if (!object->pictureLocks)
			{
				object->pictureLocks = new std::vector<PictureLock>;
			}
			object->pictureLocks->push_back(lock);
			return G(lock.copy);
		}

		// False: it isn't locked.
		bool TakeLock(u32 self, u32 part, PictureLock& lock)
		{
			std::lock_guard<std::mutex> hold(g_objectLock);
			std::vector<PictureLock>* const locks = H<Object>(self)->pictureLocks;
			if (!locks)
			{
				return false;
			}
			const auto found = std::find_if(
				locks->begin(), locks->end(), [part](const PictureLock& candidate) { return candidate.part == part; });
			if (found == locks->end())
			{
				return false;
			}
			lock = *found;
			locks->erase(found);
			return true;
		}

		void EndLock(u32 self, u32 part)
		{
			static Stat stat("EndLock");
			Timer timer(stat);
			PictureLock lock;
			if (!TakeLock(self, part, lock))
			{
				return;
			}
			if (!lock.isReadOnly)
			{
				if (lock.dxt)
				{
					ConvertFromGame(lock);
				}
				else
				{
					CopyFromGame(lock);
				}
			}
			low::Free(lock.copy);
		}

		// ---- the same for every kind of picture. lockReal: DXVK's own method. rect and box: nullptr for all of it.

		template <class LockReal>
		i32 LockRect(u32 self, u32 part, const D3DSURFACE_DESC& description, LockedRect* out, const RECT* rect,
			u32 flags, LockReal lockReal)
		{
			static Stat stat("LockPicture");
			Timer timer(stat);
			D3DLOCKED_RECT locked = {};
			const HRESULT result = lockReal(&locked);
			Extent extent = {int(description.Width), int(description.Height), 1};
			if (rect)
			{
				extent.width = rect->right - rect->left;
				extent.height = rect->bottom - rect->top;
			}
			out->pitch = GamePitch(self, locked.Pitch, extent.width);
			out->bits = 0;
			if (SUCCEEDED(result))
			{
				out->bits = AddLock(self, part, locked.pBits, locked.Pitch, 0, description.Format, extent, flags);
			}
			return i32(result);
		}

		template <class LockReal>
		i32 LockBox(u32 self, u32 part, const D3DVOLUME_DESC& description, LockedBox* out, const D3DBOX* box, u32 flags,
			LockReal lockReal)
		{
			D3DLOCKED_BOX locked = {};
			const HRESULT result = lockReal(&locked);
			Extent extent = {int(description.Width), int(description.Height), int(description.Depth)};
			if (box)
			{
				extent = {int(box->Right - box->Left), int(box->Bottom - box->Top), int(box->Back - box->Front)};
			}
			const D3DFORMAT dxt = H<Object>(self)->dxt;
			const Block block = BlockOf(dxt ? dxt : description.Format);
			out->pitch = GamePitch(self, locked.RowPitch, extent.width);
			out->slice = out->pitch * CountBlocks(extent.height, block.height); // as the copy has them
			out->bits = 0;
			if (SUCCEEDED(result))
			{
				out->bits = AddLock(
					self, part, locked.pBits, locked.RowPitch, locked.SlicePitch, description.Format, extent, flags);
			}
			return i32(result);
		}

		u32 PartOfCube(u32 face, u32 level)
		{
			return face << 8 | level;
		}
	} // namespace

	// ---- textures

	i32 Texture9_LockRect(u32 self, u32 level, LockedRect* out, const RECT* rect, u32 flags)
	{
		IDirect3DTexture9* const texture = Host<IDirect3DTexture9>(self);
		D3DSURFACE_DESC description;
		if (FAILED(texture->GetLevelDesc(level, &description)))
		{
			return i32(D3DERR_INVALIDCALL);
		}
		return LockRect(self, level, description, out, rect, flags,
			[&](D3DLOCKED_RECT* locked) { return texture->LockRect(level, locked, rect, flags); });
	}

	i32 Texture9_UnlockRect(u32 self, u32 level)
	{
		EndLock(self, level);
		return i32(Host<IDirect3DTexture9>(self)->UnlockRect(level));
	}

	i32 CubeTexture9_LockRect(u32 self, u32 face, u32 level, LockedRect* out, const RECT* rect, u32 flags)
	{
		IDirect3DCubeTexture9* const texture = Host<IDirect3DCubeTexture9>(self);
		D3DSURFACE_DESC description;
		if (FAILED(texture->GetLevelDesc(level, &description)))
		{
			return i32(D3DERR_INVALIDCALL);
		}
		return LockRect(self, PartOfCube(face, level), description, out, rect, flags, [&](D3DLOCKED_RECT* locked)
			{ return texture->LockRect(D3DCUBEMAP_FACES(face), level, locked, rect, flags); });
	}

	i32 CubeTexture9_UnlockRect(u32 self, u32 face, u32 level)
	{
		EndLock(self, PartOfCube(face, level));
		return i32(Host<IDirect3DCubeTexture9>(self)->UnlockRect(D3DCUBEMAP_FACES(face), level));
	}

	i32 VolumeTexture9_LockBox(u32 self, u32 level, LockedBox* out, const D3DBOX* box, u32 flags)
	{
		IDirect3DVolumeTexture9* const texture = Host<IDirect3DVolumeTexture9>(self);
		D3DVOLUME_DESC description;
		if (FAILED(texture->GetLevelDesc(level, &description)))
		{
			return i32(D3DERR_INVALIDCALL);
		}
		return LockBox(self, level, description, out, box, flags,
			[&](D3DLOCKED_BOX* locked) { return texture->LockBox(level, locked, box, flags); });
	}

	i32 VolumeTexture9_UnlockBox(u32 self, u32 level)
	{
		EndLock(self, level);
		return i32(Host<IDirect3DVolumeTexture9>(self)->UnlockBox(level));
	}

	// ---- a single picture of a texture, or a surface of its own

	i32 Surface9_LockRect(u32 self, LockedRect* out, const RECT* rect, u32 flags)
	{
		IDirect3DSurface9* const surface = Host<IDirect3DSurface9>(self);
		D3DSURFACE_DESC description;
		if (FAILED(surface->GetDesc(&description)))
		{
			return i32(D3DERR_INVALIDCALL);
		}
		return LockRect(self, 0, description, out, rect, flags,
			[&](D3DLOCKED_RECT* locked) { return surface->LockRect(locked, rect, flags); });
	}

	i32 Surface9_UnlockRect(u32 self)
	{
		EndLock(self, 0);
		return i32(Host<IDirect3DSurface9>(self)->UnlockRect());
	}

	i32 Volume9_LockBox(u32 self, LockedBox* out, const D3DBOX* box, u32 flags)
	{
		IDirect3DVolume9* const volume = Host<IDirect3DVolume9>(self);
		D3DVOLUME_DESC description;
		if (FAILED(volume->GetDesc(&description)))
		{
			return i32(D3DERR_INVALIDCALL);
		}
		return LockBox(self, 0, description, out, box, flags,
			[&](D3DLOCKED_BOX* locked) { return volume->LockBox(locked, box, flags); });
	}

	i32 Volume9_UnlockBox(u32 self)
	{
		EndLock(self, 0);
		return i32(Host<IDirect3DVolume9>(self)->UnlockBox());
	}
} // namespace d3d9
