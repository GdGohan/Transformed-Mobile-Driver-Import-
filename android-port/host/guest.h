// What every file of the host side builds on.
//
// The host is an ordinary 64-bit Android program or library. The game inside it is ARM64 code as well, but compiled as
// arm64_32: its pointers and longs have 32 bits, as in the original program. Both run in the same process and call each
// other directly.
//
// From the game to the host. The game's image has a list of functions it wants, by their C name with a "_" in front.
// Each file here has a table of the functions it offers (Export, EXPORTS); the loader puts the address of a small thunk
// (GuestThunk) in the image, because the host's own code lies above 4 GB. What the game hands over arrives as in any
// ARM64 call, with these differences:
//   - pointers, sizes and longs have 32 bits. A pointer comes with its upper half 0, so that it can be declared as a
//     pointer; every size and long is a u32 or i32.
//   - arguments beyond the eighth are packed on the stack, 4 bytes each, where the host's convention has 8: a function
//     that needs them reads two from each u64. (Most leave them out of their declaration.)
//   - variable arguments are all on the stack and not in registers. Functions such as printf are therefore
//     compiled with the game (guest/src), not offered here.
//   - a pointer or handle that is returned is a gptr, to have its upper half 0.
// The names of those functions have a letter for where they come from: K_ kernel32 and the like, U_ user32, C_ the C
// library, h_ the port's own.
//
// From the host to the game. An address the game gives (the start of a thread, its window procedure) can be called as
// it is, but only on a thread whose stack is below 4 GB (RunGuestThread): the game takes 32-bit pointers to its
// variables.
//
// Whatever the game gets a pointer to has to be allocated with low::Alloc.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int32_t i32;
typedef int64_t i64;
typedef u64 gptr; // a pointer or handle of the game that is returned: the upper half must be 0

// A pointer of the host as the game has it, and the other way round.
inline u32 G(const void* pointer)
{
	return u32(uintptr_t(pointer));
}

template <class T>
inline T* H(u32 pointer)
{
	return reinterpret_cast<T*>(uintptr_t(pointer));
}

// ---- run.cpp

void Log(const char* format, ...) __attribute__((format(printf, 1, 2)));
[[noreturn]] void Fatal(const char* format, ...) __attribute__((format(printf, 1, 2)));

extern std::string g_gameFolder, g_saveFolder, g_commandLine;

// ---- image/lowmem.cpp: memory below 4 GB

namespace low
{
	void* Map(size_t size, int protection); // whole pages, or 0
	void Unmap(void* at, size_t size);

	void* Alloc(size_t size, size_t alignment = 16);
	void Free(void* p);

	const char* String(const char* text); // a copy that stays
} // namespace low

// ---- image/imports.cpp: the functions the game can call

struct Export
{
	const char* name;
	void* address;
};

// Makes a file's functions known to the loader.
struct ExportList
{
	ExportList(const Export* list, size_t count);
};

#define EXPORTS(list) static const ExportList s_exports_##list(list, sizeof(list) / sizeof(list[0]))

u32 GuestThunk(void* host);        // an address below 4 GB where the game can call this function of the host
u32 GuestImport(const char* name); // the same by name; 0 when the host has no such function

// ---- image/function_names.cpp

// Which function of the game an address is in, for the log.
const char* GuestSymbol(u32 address, char* out, size_t size);

// ---- image/guest_threads.cpp

// Starts a thread that can run the game's code: its stack is below 4 GB. Returns that stack, or 0.
void* RunGuestThread(void* (*body)(void*), void* data, size_t stack, unsigned long* thread);

// ---- windows/host_path.cpp

// A path the game uses, as a file here, in whatever upper and lower case it is there.
std::string HostPath(const char* windowsPath, bool create);

// ---- windows/user.cpp: the window

struct ANativeWindow;
extern ANativeWindow* g_window;
extern int g_windowWidth, g_windowHeight;
const u32 kWindowHandle = 0x10010; // the one window, as the game knows it

void HostPostMessage(u32 message, u32 wParam, i32 lParam);
