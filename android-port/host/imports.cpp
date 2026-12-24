// The functions of the host that the game can call: by name, and through thunks.
//
// The game's code jumps to 32-bit addresses, and the host's code lies above 4 GB. So the game gets the address of a
// thunk: a few instructions below 4 GB that go on to the real function and leave all arguments as they are.
#include "guest.h"
#include "loader.h"
#include <mutex>
#include <sys/mman.h>
#include <unordered_map>

namespace
{
	std::map<std::string, void*>& Exports()
	{
		static std::map<std::string, void*> all; // in here: files register theirs before main, in any order
		return all;
	}

	const size_t kThunkMemory = 0x40000;

	std::mutex g_thunkLock;
	u32 *g_thunks, *g_thunksEnd;                // the part of the memory for thunks that is free
	std::unordered_map<void*, u32> g_thunkOf;   // by the host's function
	std::map<std::string, u32> g_missingThunks; // by the name of the function that isn't there

	u32 Finished(u32* thunk, u32* end)
	{
		__builtin___clear_cache(reinterpret_cast<char*>(thunk), reinterpret_cast<char*>(end));
		return G(thunk);
	}

	// What the game calls instead of a function the host doesn't have. (A result with a fraction is left undefined.)
	u64 Missing(const char* name)
	{
		static std::mutex lock;
		static std::map<std::string, int> calls;
		std::lock_guard<std::mutex> hold(lock);
		if (calls[name]++ == 0)
		{
			Log("NOT AVAILABLE: the game called %s (returns 0)", name);
		}
		return 0;
	}
} // namespace

ExportList::ExportList(const Export* list, size_t count)
{
	for (size_t i = 0; i < count; ++i)
	{
		Exports()[list[i].name] = list[i].address;
	}
}

void MakeRoomForThunks()
{
	g_thunks = static_cast<u32*>(low::Map(kThunkMemory, PROT_READ | PROT_WRITE | PROT_EXEC));
	if (!g_thunks)
	{
		Fatal("no memory for thunks");
	}
	g_thunksEnd = g_thunks + kThunkMemory / sizeof(u32);
}

u32 GuestThunk(void* host)
{
	if (uintptr_t(host) < 0x100000000ull)
	{
		return G(host);
	}
	std::lock_guard<std::mutex> hold(g_thunkLock);
	u32& known = g_thunkOf[host];
	if (known)
	{
		return known;
	}
	const int kWords = 4;
	if (g_thunks + kWords > g_thunksEnd)
	{
		Fatal("no more room for thunks");
	}
	u32* const thunk = g_thunks;
	g_thunks += kWords;
	thunk[0] = 0x58000050; // ldr x16, the address in words 2 and 3
	thunk[1] = 0xD61F0200; // br x16
	memcpy(thunk + 2, &host, 8);
	known = Finished(thunk, thunk + kWords);
	return known;
}

u32 GuestImport(const char* name)
{
	const auto found = Exports().find(name);
	return found == Exports().end() ? 0 : GuestThunk(found->second);
}

u32 MissingThunk(const char* name)
{
	u32& known = g_missingThunks[name];
	if (known)
	{
		return known;
	}
	std::lock_guard<std::mutex> hold(g_thunkLock);
	const int kWords = 8;
	u32* const thunk = g_thunks;
	g_thunks += kWords;
	thunk[0] = 0x58000080; // ldr x0, the name in words 4 and 5
	thunk[1] = 0x580000B0; // ldr x16, the address in words 6 and 7
	thunk[2] = 0xD61F0200; // br x16
	thunk[3] = 0xD503201F; // nop
	const char* const nameToTell = strdup(name);
	void* const function = reinterpret_cast<void*>(&Missing);
	memcpy(thunk + 4, &nameToTell, 8);
	memcpy(thunk + 6, &function, 8);
	known = Finished(thunk, thunk + kWords);
	return known;
}

const std::map<std::string, u32>& MissingImports()
{
	return g_missingThunks;
}
