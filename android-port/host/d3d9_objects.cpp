#include "d3d9_objects.h"
#include "d3d9_picture_locks.h"
#include <unordered_map>

namespace d3d9
{
	std::mutex g_objectLock;

	namespace
	{
		std::unordered_map<void*, Object*> g_objects; // by DXVK's object

		void FreeContents(Object* object)
		{
			low::Free(object->buffer.copy);
			delete object->pictureLocks;
		}
	} // namespace

	u32 WrapAs(void* host, int kind, bool isNew)
	{
		if (!host)
		{
			return 0;
		}
		std::lock_guard<std::mutex> hold(g_objectLock);
		Object*& object = g_objects[host];
		if (object && int(object->kind) == kind && !isNew)
		{
			return G(object);
		}
		// A texture that went away took its surfaces with it, without a word: something else can have got their place.
		if (object)
		{
			FreeContents(object);
			if (int(object->kind) != kind)
			{
				object = nullptr;
			}
		}
		if (!object)
		{
			object = (Object*)low::Alloc(sizeof(Object));
		}
		memset(object, 0, sizeof(Object));
		object->functions = g_functionTables[kind];
		object->kind = kind;
		object->host = u64(uintptr_t(host));
		return G(object);
	}

	template <>
	u32 Wrap(IDirect3DBaseTexture9* texture, bool)
	{
		if (!texture)
		{
			return 0;
		}
		switch (texture->GetType())
		{
		case D3DRTYPE_CUBETEXTURE:
			return WrapAs(texture, kCubeTexture9, false);
		case D3DRTYPE_VOLUMETEXTURE:
			return WrapAs(texture, kVolumeTexture9, false);
		default:
			return WrapAs(texture, kTexture9, false);
		}
	}

	void Forget(Object* object)
	{
		const auto found = g_objects.find(reinterpret_cast<void*>(object->host));
		if (found == g_objects.end() || found->second != object)
		{
			return;
		}
		g_objects.erase(found);
		FreeContents(object);
		object->host = 0;
		low::Free(object);
	}
} // namespace d3d9
