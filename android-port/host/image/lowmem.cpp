// Memory below 4 GB: the only memory the game can hold a pointer to.
//
// low::Map asks Android for whole pages at addresses of its own choice. low::Alloc, also the game's malloc, divides
// them: blocks up to 32 KB have one of a few sizes, and freed ones wait in a list for each size; larger ones are runs
// of pages, and freed runs are joined with their neighbours.
#include "guest.h"
#include <sys/mman.h>
#include <unistd.h>
#include <map>
#include <mutex>

namespace
{
	// ---- pages

	const size_t kMapStep = 0x10000;
	const uintptr_t kLowerStart = 0x1000000, kLowerEnd = 0x40000000;
	const uintptr_t kUpperStart = 0x80000000, kUpperEnd = 0xFFFF0000;

	std::mutex g_mapLock;
	uintptr_t g_nextMap = kUpperStart;

	size_t RoundedForMap(size_t size)
	{
		return (size + kMapStep - 1) & ~(kMapStep - 1);
	}

	void* MapBetween(uintptr_t start, uintptr_t end, size_t size, int protection)
	{
		const size_t kStepWhenTaken = 0x400000;
		for (uintptr_t at = start; at + size < end; at += kStepWhenTaken)
		{
			void* const place = reinterpret_cast<void*>(at);
			void* const got =
				mmap(place, size, protection, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
			if (got == place)
			{
				return got;
			}
			if (got != MAP_FAILED)
			{
				munmap(got, size); // (an older kernel takes the address as no more than a wish)
			}
		}
		return nullptr;
	}

	// ---- blocks

	// Right before every block.
	struct Head
	{
		u32 size;      // what was asked for: for whoever looks at the memory in a debugger
		u32 sizeClass; // or, from kLarge up, the size of the pages of a larger block
		u32 magic;
		u32 back; // from the block to the start of its allocation
	};

	const u32 kMagic = 0x4C4F574D, kFreed = 0xDEADF4EE;
	const u32 kLarge = 0x1000;
	const size_t kLargestSmall = 32768, kChunk = 1u << 20, kPage = 0x1000;

	struct FreeBlock
	{
		FreeBlock* next;
	};

	std::mutex g_lock;
	FreeBlock* g_free[128];              // of each size class
	u8 *g_chunk, *g_chunkEnd;            // where new small blocks come from
	std::map<uintptr_t, size_t> g_holes; // free runs of pages for the larger blocks

	// The sizes go up in steps of 16 to 64, and from there in four steps to each doubling.
	int ClassOf(size_t size)
	{
		if (size <= 64)
		{
			return int((size + 15) / 16);
		}
		const int power = 63 - __builtin_clzll(size - 1);
		return 5 + (power - 6) * 4 + int((size - 1) >> (power - 2) & 3);
	}

	size_t SizeOfClass(int sizeClass)
	{
		if (sizeClass <= 4)
		{
			return sizeClass * 16;
		}
		const int power = (sizeClass - 5) / 4 + 6;
		const int quarter = (sizeClass - 5) & 3;
		return size_t(5 + quarter) << (power - 2);
	}

	u8* TakePages(size_t size)
	{
		for (auto hole = g_holes.begin(); hole != g_holes.end(); ++hole)
		{
			if (hole->second >= size)
			{
				const uintptr_t at = hole->first;
				const size_t left = hole->second - size;
				g_holes.erase(hole);
				if (left)
				{
					g_holes[at + size] = left;
				}
				return reinterpret_cast<u8*>(at);
			}
		}
		const size_t kLeastMapped = 32u << 20;
		const size_t mapped = size > kLeastMapped ? size : kLeastMapped;
		u8* const pages = static_cast<u8*>(low::Map(mapped, PROT_READ | PROT_WRITE));
		if (pages && mapped > size)
		{
			g_holes[uintptr_t(pages) + size] = mapped - size;
		}
		return pages;
	}

	void GiveBackPages(uintptr_t at, size_t size)
	{
		const size_t kWorthTelling = 1u << 20;
		if (size >= kWorthTelling)
		{
			// Only the system's whole pages inside the block. They are 16 KB on newer devices, the blocks here are cut
			// by 4 KB, and the kernel rounds a length up: it would empty the start of the block after this one.
			const uintptr_t page = uintptr_t(sysconf(_SC_PAGESIZE));
			const uintptr_t first = (at + page - 1) & ~(page - 1);
			const uintptr_t end = (at + size) & ~(page - 1);
			if (end > first)
			{
				madvise(reinterpret_cast<void*>(first), end - first, MADV_DONTNEED);
			}
		}
		auto next = g_holes.lower_bound(at);
		if (next != g_holes.end() && at + size == next->first)
		{
			size += next->second;
			next = g_holes.erase(next);
		}
		if (next != g_holes.begin())
		{
			const auto before = std::prev(next);
			if (before->first + before->second == at)
			{
				before->second += size;
				return;
			}
		}
		g_holes[at] = size;
	}

	u8* TakeSmall(u32 sizeClass)
	{
		if (FreeBlock* const block = g_free[sizeClass])
		{
			g_free[sizeClass] = block->next;
			return reinterpret_cast<u8*>(block);
		}
		const size_t size = SizeOfClass(int(sizeClass));
		if (size_t(g_chunkEnd - g_chunk) < size || !g_chunk)
		{
			g_chunk = TakePages(kChunk);
			if (!g_chunk)
			{
				return nullptr;
			}
			g_chunkEnd = g_chunk + kChunk;
		}
		u8* const block = g_chunk;
		g_chunk += size;
		return block;
	}

	Head* HeadOf(void* block)
	{
		return static_cast<Head*>(block) - 1;
	}
} // namespace

void* low::Map(size_t size, int protection)
{
	size = RoundedForMap(size);
	std::lock_guard<std::mutex> hold(g_mapLock);
	// What lies between the two halves is left alone: the emulator's ARM translator needs room of its own there.
	const uintptr_t ranges[][2] = {{g_nextMap, kUpperEnd}, {kUpperStart, kUpperEnd}, {kLowerStart, kLowerEnd}};
	for (const auto& range : ranges)
	{
		if (void* const got = MapBetween(range[0], range[1], size, protection))
		{
			g_nextMap = uintptr_t(got) + size;
			return got;
		}
	}
	g_nextMap = kLowerStart;
	Log("low memory: no room for %zu bytes", size);
	return nullptr;
}

void low::Unmap(void* at, size_t size)
{
	std::lock_guard<std::mutex> hold(g_mapLock);
	munmap(at, RoundedForMap(size));
	if (uintptr_t(at) < g_nextMap && uintptr_t(at) >= kUpperStart)
	{
		g_nextMap = uintptr_t(at);
	}
}

void* low::Alloc(size_t size, size_t alignment)
{
	const size_t total = size + sizeof(Head) + (alignment > 16 ? alignment : 0);
	std::lock_guard<std::mutex> hold(g_lock);
	u8* start;
	u32 sizeClass;
	if (total <= kLargestSmall)
	{
		sizeClass = u32(ClassOf(total));
		start = TakeSmall(sizeClass);
	}
	else
	{
		const size_t pages = (total + kPage - 1) & ~(kPage - 1);
		sizeClass = u32(pages);
		start = TakePages(pages);
	}
	if (!start)
	{
		return nullptr;
	}

	uintptr_t block = uintptr_t(start) + sizeof(Head);
	if (alignment > 16)
	{
		block = (block + alignment - 1) & ~uintptr_t(alignment - 1);
	}
	void* const result = reinterpret_cast<void*>(block);
	*HeadOf(result) = {u32(size), sizeClass, kMagic, u32(block - uintptr_t(start))};
	return result;
}

void low::Free(void* p)
{
	if (!p)
	{
		return;
	}
	Head* const head = HeadOf(p);
	if (head->magic != kMagic)
	{
		Log("free of %p, which is not an allocation (%x)", p, head->magic);
		return;
	}
	std::lock_guard<std::mutex> hold(g_lock);
	head->magic = kFreed;
	u8* const start = static_cast<u8*>(p) - head->back;
	const u32 sizeClass = head->sizeClass; // (what is written next may lie over the head)
	if (sizeClass < kLarge)
	{
		FreeBlock* const block = reinterpret_cast<FreeBlock*>(start);
		block->next = g_free[sizeClass];
		g_free[sizeClass] = block;
	}
	else
	{
		GiveBackPages(uintptr_t(start), sizeClass);
	}
}

const char* low::String(const char* text)
{
	static std::mutex lock;
	static std::map<std::string, const char*> known;
	std::lock_guard<std::mutex> hold(lock);
	const char*& copy = known[text];
	if (!copy)
	{
		char* const made = static_cast<char*>(Alloc(strlen(text) + 1));
		strcpy(made, text);
		copy = made;
	}
	return copy;
}
