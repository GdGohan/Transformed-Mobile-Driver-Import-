// Loads the game's image (a Mach-O file with ARM64 code and 32-bit pointers) below 4 GB and connects its imports.
#include "guest.h"
#include "loader.h"
#include <algorithm>
#include <map>
#include <mutex>
#include <unordered_map>
#include <vector>
#include <pthread.h>
#include <sys/mman.h>
namespace
{
	std::map<std::string, void*>& Exports() { static std::map<std::string, void*> all; return all; }
	u8* g_image; u32 g_imageSize; std::mutex g_thunkLock; u32 *g_thunks, *g_thunksEnd; std::unordered_map<void*, u32> g_thunkOf;
	struct Symbol { u32 at; std::string name; }; std::vector<Symbol> g_symbols; std::map<std::string, u32> g_missing;
	struct Section { u32 at, size; }; Section g_init, g_tlsData, g_tlsZero; u32 g_entry; u32 g_tlsStart, g_tlsSize;
	u64 Uleb(const u8*& p) { u64 v = 0; for (int s = 0;; s += 7) { const u8 b = *p++; v |= u64(b & 0x7F) << s; if (!(b & 0x80)) return v; } }
	i64 Sleb(const u8*& p) { i64 v = 0; int s = 0; u8 b; do { b = *p++; v |= i64(b & 0x7F) << s; s += 7; } while (b & 0x80); if (b & 0x40 && s < 64) v |= -(i64(1) << s); return v; }
	u64 Missing(const char* name) { static std::mutex lock; static std::map<std::string, int> seen; std::lock_guard<std::mutex> hold(lock); if (seen[name]++ == 0) Log("NOT AVAILABLE: the game called %s (returns 0)", name); return 0; }
	u32 MissingThunk(const char* name)
	{
		u32& at = g_missing[name]; if (at) return at; std::lock_guard<std::mutex> hold(g_thunkLock); u32* const t = g_thunks; g_thunks += 8;
		// ldr x0, name; ldr x16, function; br x16
		const u32 code[4] = { 0x58000080, 0x580000B0, 0xD61F0200, 0xD503201F }; memcpy(t, code, 16); const char* const n = strdup(name); void* const f = (void*)&Missing; memcpy(t + 4, &n, 8); memcpy(t + 6, &f, 8);
		__builtin___clear_cache((char*)t, (char*)(t + 8)); return at = G(t);
	}
	void Bind(const u8* p, const u8* end, const std::vector<u32>& segments, bool lazy)
	{
		const char* name = ""; i64 addend = 0; u32 at = 0;
		auto set = [&] { u32 target = GuestImport(name); if (!target) target = MissingThunk(name); *(u32*)(g_image + at) = target + u32(addend); at += 4; };
		while (p < end)
		{
			const u8 op = *p & 0xF0, imm = *p & 0x0F; ++p;
			switch (op)
			{
			case 0x00: if (!lazy) return; break;
			case 0x10: case 0x30: break; case 0x20: Uleb(p); break; case 0x50: break;
			case 0x40: name = (const char*)p; p += strlen(name) + 1; break;
			case 0x60: addend = Sleb(p); break;
			case 0x70: at = segments[imm] + u32(Uleb(p)); break; case 0x80: at += u32(Uleb(p)); break;
			case 0x90: set(); break; case 0xA0: set(); at += u32(Uleb(p)); break; case 0xB0: set(); at += imm * 4; break;
			case 0xC0: { const u32 n = u32(Uleb(p)), skip = u32(Uleb(p)); for (u32 i = 0; i < n; ++i) { set(); at += skip; } break; }
			default: Fatal("bind opcode %x", op);
			}
		}
	}
	void Rebase(const u8* p, const u8* end, const std::vector<u32>& segments)
	{
		u32 at = 0; const u32 slide = G(g_image); auto add = [&](u32 n, u32 skip) { for (u32 i = 0; i < n; ++i) { *(u32*)(g_image + at) += slide; at += 4 + skip; } };
		while (p < end)
		{
			const u8 op = *p & 0xF0, imm = *p & 0x0F; ++p;
			switch (op)
			{
			case 0x00: return; case 0x10: break;
			case 0x20: at = segments[imm] + u32(Uleb(p)); break; case 0x30: at += u32(Uleb(p)); break; case 0x40: at += imm * 4; break;
			case 0x50: add(imm, 0); break; case 0x60: add(u32(Uleb(p)), 0); break; case 0x70: add(1, u32(Uleb(p))); break;
			case 0x80: { const u32 n = u32(Uleb(p)), skip = u32(Uleb(p)); add(n, skip); break; }
			default: Fatal("rebase opcode %x", op);
			}
		}
	}
	struct ThreadStart { void* (*body)(void*); void* data; void* stack; size_t size; };
	void* ThreadMain(void* p)
	{
		const ThreadStart start = *(ThreadStart*)p; delete (ThreadStart*)p; void* const tls = low::Alloc(g_tlsSize ? g_tlsSize : 16, 64); memset(tls, 0, g_tlsSize); if (g_tlsData.size) memcpy(tls, g_image + g_tlsData.at, g_tlsData.size);
		t_guestTls = u64(uintptr_t(tls)); void* const r = start.body(start.data); low::Free(tls); return r;  // (the stack stays mapped: this thread still stands on it)
	}
}
extern "C" { thread_local u64 t_guestTls; void GuestTlsAddress(); }
// The image's thread-local variables: x0 is the variable's descriptor (12 bytes, its offset last); only x0, x16 and x17 may change.
asm(R"(
	.text
	.globl GuestTlsAddress
	.p2align 2
GuestTlsAddress:
	stp x1, x30, [sp, #-32]!
	str x2, [sp, #16]
	ldr w2, [x0, #8]
	adrp x0, :tlsdesc:t_guestTls
	ldr x1, [x0, #:tlsdesc_lo12:t_guestTls]
	add x0, x0, #:tlsdesc_lo12:t_guestTls
	.tlsdesccall t_guestTls
	blr x1
	mrs x1, tpidr_el0
	ldr x0, [x1, x0]
	add x0, x0, x2
	ldr x2, [sp, #16]
	ldp x1, x30, [sp], #32
	ret
)");
ExportList::ExportList(const Export* list, size_t count) { for (size_t i = 0; i < count; ++i) Exports()[list[i].name] = list[i].address; }
u32 GuestThunk(void* host)
{
	if (uintptr_t(host) < 0x100000000ull) return G(host); std::lock_guard<std::mutex> hold(g_thunkLock); u32& at = g_thunkOf[host]; if (at) return at;
	if (g_thunks + 4 > g_thunksEnd) Fatal("no more room for thunks"); u32* const t = g_thunks; g_thunks += 4; t[0] = 0x58000050; t[1] = 0xD61F0200; memcpy(t + 2, &host, 8); __builtin___clear_cache((char*)t, (char*)(t + 4)); return at = G(t);
}
u32 GuestImport(const char* name) { const auto it = Exports().find(name); return it == Exports().end() ? 0 : GuestThunk(it->second); }
const char* GuestSymbol(u32 address, char* out, size_t size)
{
	const u32 at = address - G(g_image); if (address < G(g_image) || at >= g_imageSize) { snprintf(out, size, "%08x", address); return out; }
	auto it = std::upper_bound(g_symbols.begin(), g_symbols.end(), at, [](u32 a, const Symbol& s) { return a < s.at; }); if (it == g_symbols.begin()) { snprintf(out, size, "game+%x", at); return out; } --it;
	snprintf(out, size, "%s+%x", it->name.c_str(), at - it->at); return out;
}
void* RunGuestThread(void* (*body)(void*), void* data, size_t stack, unsigned long* thread)
{
	stack = std::max<size_t>(stack, 512 << 10); void* const memory = low::Map(stack, PROT_READ | PROT_WRITE); if (!memory) return 0;
	pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstack(&a, memory, stack); pthread_t t; if (pthread_create(&t, &a, ThreadMain, new ThreadStart{ body, data, memory, stack })) { low::Unmap(memory, stack); return 0; } *thread = t; return memory;
}
void LoadGame(const char* path, const char* map)
{
	FILE* f = fopen(path, "rb"); if (!f) Fatal("no game image at %s", path); fseek(f, 0, SEEK_END); std::vector<u8> file(ftell(f)); fseek(f, 0, SEEK_SET); if (fread(file.data(), 1, file.size(), f) != file.size()) Fatal("reading %s", path); fclose(f);
	auto at = [&](size_t o) { u32 v; memcpy(&v, &file[o], 4); return v; }; if (at(0) != 0xFEEDFACE) Fatal("not a 32-bit image: %x", at(0));
	std::vector<u32> segments; u32 dyld[10] = {}; size_t o = 28; struct Copy { u32 to, from, size; char name[17]; }; std::vector<Copy> copies;
	for (u32 i = 0; i < at(16); ++i, o += at(o + 4))
	{
		const u32 cmd = at(o) & 0x7FFFFFFF;
		if (cmd == 1)
		{
			Copy c = { at(o + 24), at(o + 32), at(o + 36), {} }; memcpy(c.name, &file[o + 8], 16); segments.push_back(c.to); g_imageSize = std::max(g_imageSize, c.to + at(o + 28)); copies.push_back(c);
			for (u32 s = 0; s < at(o + 48); ++s)
			{
				const size_t q = o + 56 + s * 68; const char* const n = (const char*)&file[q]; const Section where = { at(q + 32), at(q + 36) };
				if (!strncmp(n, "__mod_init_func", 16)) g_init = where; else if (!strncmp(n, "__thread_data", 16)) g_tlsData = where; else if (!strncmp(n, "__thread_bss", 16)) g_tlsZero = where;
			}
		}
		else if (cmd == 0x22) for (int k = 0; k < 10; ++k) dyld[k] = at(o + 8 + k * 4);
	}
	g_image = (u8*)low::Map(g_imageSize + 0x80000, PROT_READ | PROT_WRITE); if (!g_image) Fatal("no room below 4 GB");
	for (const Copy& c : copies) if (c.size) memcpy(g_image + c.to, &file[c.from], c.size);
	g_thunks = (u32*)low::Map(0x40000, PROT_READ | PROT_WRITE | PROT_EXEC); if (!g_thunks) Fatal("no memory for thunks"); g_thunksEnd = g_thunks + 0x10000;
	g_tlsStart = g_tlsData.size ? g_tlsData.at : g_tlsZero.at; g_tlsSize = g_tlsZero.size ? g_tlsZero.at + g_tlsZero.size - g_tlsStart : g_tlsData.size;
	Exports()["__tlv_bootstrap"] = (void*)&GuestTlsAddress;
	Rebase(&file[dyld[0]], &file[dyld[0]] + dyld[1], segments); Bind(&file[dyld[2]], &file[dyld[2]] + dyld[3], segments, false); Bind(&file[dyld[6]], &file[dyld[6]] + dyld[7], segments, true);
	// the one exported symbol: a trie of one path
	const u8* p = &file[dyld[8]]; for (;;) { if (*p) { ++p; Uleb(p); g_entry = u32(Uleb(p)); break; } ++p; if (!*p++) Fatal("no entry point"); while (*p++) {} const u32 next = u32(Uleb(p)); p = &file[dyld[8]] + next; }
	const u32 code = copies[0].size; __builtin___clear_cache((char*)g_image, (char*)g_image + code); if (mprotect(g_image, code, PROT_READ | PROT_EXEC)) Fatal("the code can't be made executable");
	if (FILE* m = map ? fopen(map, "r") : 0)
	{
		char line[2048], name[1800]; while (fgets(line, sizeof line, m)) { u32 a, n, k; if (sscanf(line, "0x%x 0x%x [%u] %1799[^\n]", &a, &n, &k, name) == 4) g_symbols.push_back({ a, name }); }
		fclose(m); std::stable_sort(g_symbols.begin(), g_symbols.end(), [](const Symbol& a, const Symbol& b) { return a.at < b.at; });
	}
	Log("image at %p, %u KB, entry %x, %zu imports missing, %zu symbols, thread storage %u", g_image, g_imageSize >> 10, g_entry, g_missing.size(), g_symbols.size(), g_tlsSize);
	std::string all; for (auto& x : g_missing) all += " " + x.first; if (!all.empty()) Log("missing:%s", all.c_str());
}
void RunGameConstructors() { const u32* const list = (u32*)(g_image + g_init.at); char n[256]; for (u32 i = 0; i < g_init.size / 4; ++i) { g_constructor = list[i]; ((void (*)(int, void*, void*, void*))(uintptr_t(list[i])))(0, 0, 0, 0); } (void)n; }
u32 g_constructor;
int RunGameMain() { return ((int (*)(u64, u64, u64, int))(g_image + g_entry))(0x400000, 0, G(low::String("")), 5); }
