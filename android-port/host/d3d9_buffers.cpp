// Vertex and index buffers. While the game has one locked it writes to a copy below 4 GB, which goes to DXVK's memory
// when it is unlocked.
#include "d3d9_methods.h"
#include "d3d9_objects.h"
#include "d3d9_stats.h"

namespace d3d9
{
	namespace
	{
		const size_t kAlignment = 64;

		// Gives the place in the copy for a part of the buffer, or nullptr when there is no memory. isFilled: whether
		// what the buffer holds is there already.
		//
		// A dynamic buffer is locked again and again, so its copy stays, as large as the buffer. Of another one the
		// copy is only as large as the part that is locked, and goes away when it is unlocked.
		u8* PrepareCopy(Buffer& buffer, u32 at, u32 size, bool& isFilled)
		{
			buffer.isCopyKept = buffer.usage & D3DUSAGE_DYNAMIC;
			isFilled = buffer.isCopyKept && buffer.copy;
			if (!isFilled)
			{
				low::Free(buffer.copy);
				buffer.copy = (u8*)low::Alloc(buffer.isCopyKept ? buffer.size : size, kAlignment);
			}
			buffer.lockedAt = buffer.isCopyKept ? at : 0;
			return buffer.copy ? buffer.copy + buffer.lockedAt : nullptr;
		}

		// size 0: from there to the end.
		template <class Interface, class Description>
		i32 Lock(u32 self, u32 at, u32 size, u32* out, u32 flags)
		{
			static Stat stat("LockBuffer");
			Timer timer(stat);
			Buffer& buffer = H<Object>(self)->buffer;
			Interface* const host = Host<Interface>(self);
			if (!buffer.size)
			{
				Description description;
				host->GetDesc(&description);
				buffer.size = description.Size;
				buffer.usage = description.Usage;
			}
			void* real = nullptr;
			const HRESULT result = host->Lock(at, size, &real, flags);
			if (FAILED(result) || !real)
			{
				*out = 0;
				return i32(result);
			}
			if (!size || at + size > buffer.size)
			{
				size = buffer.size - at;
			}
			if (g_isCounting)
			{
				const char* const kind = KindOf<Interface>::value == kVertexBuffer9 ? "vertices" : "indices";
				CountBufferLock(kind, !at && size >= buffer.size, buffer.size, buffer.usage, flags, size);
			}
			bool isFilled;
			u8* const copy = PrepareCopy(buffer, at, size, isFilled);
			if (!copy)
			{
				host->Unlock();
				*out = 0;
				return i32(E_OUTOFMEMORY);
			}
			if (!isFilled && !(flags & D3DLOCK_DISCARD))
			{
				memcpy(copy, real, size);
			}
			buffer.real = (u8*)real;
			buffer.lockedSize = size;
			buffer.isReadOnly = flags & D3DLOCK_READONLY;
			*out = G(copy);
			return i32(result);
		}

		template <class Interface>
		i32 Unlock(u32 self)
		{
			static Stat stat("UnlockBuffer");
			Timer timer(stat);
			Buffer& buffer = H<Object>(self)->buffer;
			if (buffer.real)
			{
				if (!buffer.isReadOnly)
				{
					memcpy(buffer.real, buffer.copy + buffer.lockedAt, buffer.lockedSize);
				}
				buffer.real = nullptr;
				if (!buffer.isCopyKept)
				{
					low::Free(buffer.copy);
					buffer.copy = nullptr;
				}
			}
			return i32(Host<Interface>(self)->Unlock());
		}

		// The game locks more than it writes: it says how many bytes it was, so that only those are copied.
		void h_BufferUsed(u32 object, u32 bytes)
		{
			if (!object)
			{
				return;
			}
			Buffer& buffer = H<Object>(object)->buffer;
			if (buffer.real && bytes < buffer.lockedSize)
			{
				buffer.lockedSize = bytes;
			}
		}

		const Export buffers[] = {{"_h_BufferUsed", (void*)&h_BufferUsed}};
		EXPORTS(buffers);
	} // namespace

	i32 VertexBuffer9_Lock(u32 self, u32 at, u32 size, u32* out, u32 flags)
	{
		return Lock<IDirect3DVertexBuffer9, D3DVERTEXBUFFER_DESC>(self, at, size, out, flags);
	}

	i32 VertexBuffer9_Unlock(u32 self)
	{
		return Unlock<IDirect3DVertexBuffer9>(self);
	}

	i32 IndexBuffer9_Lock(u32 self, u32 at, u32 size, u32* out, u32 flags)
	{
		return Lock<IDirect3DIndexBuffer9, D3DINDEXBUFFER_DESC>(self, at, size, out, flags);
	}

	i32 IndexBuffer9_Unlock(u32 self)
	{
		return Unlock<IDirect3DIndexBuffer9>(self);
	}
} // namespace d3d9
