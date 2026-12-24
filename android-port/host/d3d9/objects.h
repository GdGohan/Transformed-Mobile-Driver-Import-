// The game's Direct3D 9 objects. The game holds pointers of 32 bits, and DXVK's objects lie anywhere: so for each of
// those that it gets there is an Object below 4 GB, whose table of functions leads here (d3d9.cpp).
#pragma once
#include "guest.h"
#include <d3d9.h>
#include <mutex>
#include <vector>

namespace d3d9
{
	template <class Interface>
	struct KindOf;
#include "../build/gen/d3d9_kinds.inl" // InterfaceKind, and KindOf for each interface

	struct PictureLock; // picture_locks.h

	// A vertex or index buffer, and the part that the game is writing.
	struct Buffer
	{
		u32 size, usage; // 0 until its first lock
		u8* copy;        // below 4 GB: what the game writes to, until it is unlocked
		u32 lockedAt;    // in the copy
		u32 lockedSize;
		u8* real; // DXVK's own memory for the locked part; nullptr: not locked
		bool isReadOnly;
		bool isCopyKept; // for the next lock
	};

	struct Object
	{
		u32 functions; // the table of them, which is all that the game itself looks at
		u32 kind;      // InterfaceKind
		u64 host;      // DXVK's object
		std::vector<PictureLock>* pictureLocks;
		Buffer buffer;
		D3DFORMAT dxt; // the format that the game asked for, when the picture is stored in another one; else 0
	};

	// Guards which objects there are, and their picture locks.
	extern std::mutex g_objectLock;

	template <class Interface>
	Interface* Host(u32 object)
	{
		return object ? reinterpret_cast<Interface*>(H<Object>(object)->host) : nullptr;
	}

	// The game's object for one of DXVK's: always the same one, unless isNew says that DXVK just made it.
	u32 WrapAs(void* host, int kind, bool isNew);

	template <class Interface>
	u32 Wrap(Interface* host, bool isNew = false)
	{
		return WrapAs(host, KindOf<Interface>::value, isNew);
	}

	template <>
	u32 Wrap(IDirect3DBaseTexture9* texture, bool isNew);

	// The last reference is gone. The caller holds g_objectLock.
	void Forget(Object* object);

	// DXVK's window handle for the game's: the place where the app keeps its ANativeWindow (dxvk/wsi_android.cpp).
	inline HWND Window(u32 handle)
	{
		return handle ? reinterpret_cast<HWND>(&g_window) : nullptr;
	}

	// The game's tables of functions, by InterfaceKind (d3d9.cpp).
	extern u32 g_functionTables[kKinds];
} // namespace d3d9
