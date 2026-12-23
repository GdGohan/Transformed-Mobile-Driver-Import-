// Runs arm64_32 machine code (the game's own kind) from memory below 4 GB in this 64-bit process.
#include <sys/mman.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "../build/test/lowguest_code.h"
static float s_sum;
static unsigned Host(unsigned a, float b) { s_sum = b; printf("host called from guest: %u %.1f\n", a, b); return a + 1; }
int main()
{
	uint8_t* low = 0;
	for (uintptr_t at = 0x20000000; at < 0xF0000000u && !low; at += 0x1000000)
	{
		void* p = mmap((void*)at, 0x100000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
		if (p == (void*)at) low = (uint8_t*)p; else if (p != MAP_FAILED) munmap(p, 0x100000);
	}
	printf("below 4 GB: %p\n", low); if (!low) return 1;
	memcpy(low, kGuestCode, sizeof kGuestCode);
	// a thunk: jumps to the host function's full 64-bit address
	uint32_t* thunk = (uint32_t*)(low + 0x8000); const uint32_t code[2] = { 0x58000050 /* ldr x16, +8 */, 0xD61F0200 /* br x16 */ };
	memcpy(thunk, code, 8); void* host = (void*)&Host; memcpy(thunk + 2, &host, 8);
	uint32_t* data = (uint32_t*)(low + 0x40000);
	for (int i = 0; i < 3; ++i) { uint32_t* n = data + i * 8; n[0] = i < 2 ? uint32_t(uintptr_t(n + 8)) : 0; for (int k = 0; k < 4; ++k) { float f = float(i + 1); memcpy(n + 1 + k, &f, 4); } }
	__builtin___clear_cache((char*)low, (char*)low + 0x10000);
	if (mprotect(low, 0x10000, PROT_READ | PROT_EXEC)) { perror("mprotect"); return 1; }
	const unsigned r = ((unsigned (*)(uintptr_t, uintptr_t))(low + kGuestEntry))(uintptr_t(data), uintptr_t(thunk));
	const bool ok = r == 361 && s_sum == 24.0f;
	printf("%s: result %u (want 361), sum %.1f (want 24.0)\n", ok ? "ok" : "FAIL", r, s_sum); return !ok;
}
