// The host side of the port: a normal 64-bit Android program that runs the game's image, whose pointers have 32 bits.
// Calls from the game arrive with the 64-bit Android convention, except that arguments beyond the eighth are packed
// (4 bytes each) and sizes and longs have 32 bits; so every size is a u32 here. Whatever the game gets a pointer to is
// allocated with low::Alloc.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
typedef uint32_t u32; typedef int32_t i32; typedef uint64_t u64; typedef int64_t i64; typedef uint16_t u16; typedef uint8_t u8;
typedef u64 gptr;  // a guest pointer or handle that is returned: the upper half must be 0
inline u32 G(const void* p) { return u32(uintptr_t(p)); }
template <class T> inline T* H(u32 p) { return reinterpret_cast<T*>(uintptr_t(p)); }
void Log(const char* format, ...) __attribute__((format(printf, 1, 2)));
[[noreturn]] void Fatal(const char* format, ...) __attribute__((format(printf, 1, 2)));
namespace low
{
	void* Map(size_t size, int protection);  // whole pages below 4 GB, or 0
	void Unmap(void* at, size_t size);
	void* Alloc(size_t size, size_t alignment = 16);
	void Free(void* p);
	size_t Size(void* p);
	const char* String(const char* text);  // a copy that stays
}
struct Export { const char* name; void* address; };
struct ExportList { ExportList(const Export* list, size_t count); };  // registers a file's functions with the loader
#define EXPORTS(list) static const ExportList s_exports_##list(list, sizeof(list) / sizeof(list[0]))
u32 GuestThunk(void* host);  // a guest-callable address below 4 GB for a host function
u32 GuestImport(const char* name);  // the same by name; 0 when the host has no such function
const char* GuestSymbol(u32 address, char* out, size_t size);
void* RunGuestThread(void* (*body)(void*), void* data, size_t stack, unsigned long* thread);  // a thread whose stack is below 4 GB
std::string HostPath(const char* windowsPath, bool create);  // a path the game uses, as a file here (any upper or lower case)
extern std::string g_gameFolder, g_saveFolder, g_commandLine;
struct ANativeWindow; extern ANativeWindow* g_window; extern int g_windowWidth, g_windowHeight; const u32 kWindowHandle = 0x10010;
void HostPostMessage(u32 message, u32 wParam, i32 lParam);
