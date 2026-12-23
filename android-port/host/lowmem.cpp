// Memory below 4 GB: the only memory the game can hold a pointer to.
#include "guest.h"
#include <sys/mman.h>
#include <map>
#include <mutex>
namespace
{
	std::mutex g_mapLock, g_lock; uintptr_t g_next = 0x80000000;
	struct Head { u32 size, cls, magic, back; };  // before every block; back: from the block to the start of its allocation
	const u32 kMagic = 0x4C4F574D, kFreed = 0xDEADF4EE, kLarge = 0x1000;  // cls: a size class, or the size of a larger block's pages
	struct Node { Node* next; }; Node* g_free[128]; u8 *g_chunk, *g_chunkEnd;
	std::map<uintptr_t, size_t> g_holes;  // free runs of pages for the larger blocks
	int Class(size_t n) { if (n <= 64) return int((n + 15) / 16); int e = 63 - __builtin_clzll(n - 1); return 5 + (e - 6) * 4 + int((n - 1) >> (e - 2) & 3); }
	size_t ClassSize(int c) { if (c <= 4) return c * 16; const int e = (c - 5) / 4 + 6, k = (c - 5) & 3; return (size_t(5 + k)) << (e - 2); }
	u8* Large(size_t n)
	{
		for (auto it = g_holes.begin(); it != g_holes.end(); ++it) if (it->second >= n) { const uintptr_t at = it->first; const size_t left = it->second - n; g_holes.erase(it); if (left) g_holes[at + n] = left; return (u8*)at; }
		const size_t grow = n > (32u << 20) ? n : 32u << 20; u8* const p = (u8*)low::Map(grow, PROT_READ | PROT_WRITE); if (p && grow > n) g_holes[uintptr_t(p) + n] = grow - n; return p;
	}
	void LargeFree(uintptr_t at, size_t n)
	{
		if (n >= (1u << 20)) madvise((void*)at, n, MADV_DONTNEED);
		auto next = g_holes.lower_bound(at); if (next != g_holes.end() && at + n == next->first) { n += next->second; next = g_holes.erase(next); }
		if (next != g_holes.begin()) { auto before = std::prev(next); if (before->first + before->second == at) { before->second += n; return; } } g_holes[at] = n;
	}
}
void* low::Map(size_t size, int protection)
{
	size = (size + 0xFFFF) & ~size_t(0xFFFF); std::lock_guard<std::mutex> hold(g_mapLock);
	// 0x40000000 to 0x80000000 is left alone: the emulator's ARM translator needs room of its own there
	for (int round = 0; round < 3; ++round, g_next = round == 1 ? 0x80000000 : 0x1000000) for (uintptr_t at = g_next; at + size < (round == 2 ? 0x40000000u : 0xFFFF0000u);)
	{
		void* const p = mmap((void*)at, size, protection, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
		if (p == (void*)at) { g_next = at + size; return p; } if (p != MAP_FAILED) munmap(p, size); at += 0x400000;
	}
	Log("low memory: no room for %zu bytes", size); return 0;
}
void low::Unmap(void* at, size_t size) { std::lock_guard<std::mutex> hold(g_mapLock); munmap(at, (size + 0xFFFF) & ~size_t(0xFFFF)); if (uintptr_t(at) < g_next && uintptr_t(at) >= 0x80000000) g_next = uintptr_t(at); }
void* low::Alloc(size_t size, size_t alignment)
{
	const size_t extra = sizeof(Head) + (alignment > 16 ? alignment : 0); const size_t total = size + extra; u8* start; u32 cls; std::lock_guard<std::mutex> hold(g_lock);
	if (total <= 32768)
	{
		cls = Class(total);
		if (g_free[cls]) { start = (u8*)g_free[cls]; g_free[cls] = g_free[cls]->next; }
		else { const size_t n = ClassSize(cls); if (size_t(g_chunkEnd - g_chunk) < n || !g_chunk) { g_chunk = Large(1u << 20); if (!g_chunk) return 0; g_chunkEnd = g_chunk + (1u << 20); } start = g_chunk; g_chunk += n; }
	}
	else { const size_t whole = (total + 0xFFF) & ~size_t(0xFFF); cls = u32(whole); start = Large(whole); if (!start) return 0; }
	uintptr_t p = uintptr_t(start) + sizeof(Head); if (alignment > 16) p = (p + alignment - 1) & ~uintptr_t(alignment - 1);
	Head* const h = (Head*)p - 1; h->size = u32(size); h->cls = cls; h->magic = kMagic; h->back = u32(p - uintptr_t(start)); return (void*)p;
}
void low::Free(void* p)
{
	if (!p) return; Head* const h = (Head*)p - 1; if (h->magic != kMagic) { Log("free of %p, which is not an allocation (%x)", p, h->magic); return; }
	std::lock_guard<std::mutex> hold(g_lock); h->magic = kFreed; u8* const start = (u8*)p - h->back;
	if (h->cls < kLarge) { const u32 c = h->cls; ((Node*)start)->next = g_free[c]; g_free[c] = (Node*)start; }
	else LargeFree(uintptr_t(start), h->cls);
}
size_t low::Size(void* p) { return p ? ((Head*)p - 1)->size : 0; }
const char* low::String(const char* text)
{
	static std::mutex lock; static std::map<std::string, const char*> known; std::lock_guard<std::mutex> hold(lock); auto& s = known[text]; if (!s) { char* c = (char*)Alloc(strlen(text) + 1); strcpy(c, text); s = c; } return s;
}
