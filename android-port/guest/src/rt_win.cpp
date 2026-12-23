// Windows and C++ runtime functions that need no host: compiled with the game.
#include <windows.h>
#include <string>
#include <algorithm>
#include <chrono>
extern "C" void h_FutexWait(int* at, int value); extern "C" void h_FutexWake(int* at, int count); extern "C" void h_Fatal(const char* text);
extern "C" {
LONG rt_Increment(volatile LONG* p) __asm("_InterlockedIncrement"); LONG rt_Increment(volatile LONG* p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
LONG rt_Decrement(volatile LONG* p) __asm("_InterlockedDecrement"); LONG rt_Decrement(volatile LONG* p) { return __atomic_sub_fetch(p, 1, __ATOMIC_SEQ_CST); }
LONG rt_Exchange(volatile LONG* p, LONG v) __asm("_InterlockedExchange"); LONG rt_Exchange(volatile LONG* p, LONG v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
LONG rt_ExchangeAdd(volatile LONG* p, LONG v) __asm("_InterlockedExchangeAdd"); LONG rt_ExchangeAdd(volatile LONG* p, LONG v) { return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); }
LONG rt_CompareExchange(volatile LONG* p, LONG v, LONG c) __asm("_InterlockedCompareExchange"); LONG rt_CompareExchange(volatile LONG* p, LONG v, LONG c) { __atomic_compare_exchange_n(p, &c, v, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); return c; }
// LockCount: 0 free, 1 held, 2 held with waiters
void InitializeCriticalSection(CRITICAL_SECTION* s) { s->DebugInfo = 0; s->LockCount = 0; s->RecursionCount = 0; s->OwningThread = 0; s->LockSemaphore = 0; s->SpinCount = 0; }
void DeleteCriticalSection(CRITICAL_SECTION*) {}
void EnterCriticalSection(CRITICAL_SECTION* s)
{
	const HANDLE me = (HANDLE)GetCurrentThreadId(); if (__atomic_load_n(&s->OwningThread, __ATOMIC_RELAXED) == me) { ++s->RecursionCount; return; }
	int* const lock = (int*)&s->LockCount; int was = 0;
	for (int i = 0; i < 200; ++i) { was = 0; if (__atomic_compare_exchange_n(lock, &was, 1, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) break; __builtin_arm_yield(); }
	if (was != 0) while (__atomic_exchange_n(lock, 2, __ATOMIC_ACQUIRE) != 0) h_FutexWait(lock, 2);
	__atomic_store_n(&s->OwningThread, me, __ATOMIC_RELAXED); s->RecursionCount = 1;
}
void LeaveCriticalSection(CRITICAL_SECTION* s)
{
	if (--s->RecursionCount > 0) return; __atomic_store_n(&s->OwningThread, (HANDLE)0, __ATOMIC_RELAXED);
	if (__atomic_exchange_n((int*)&s->LockCount, 0, __ATOMIC_RELEASE) == 2) h_FutexWake((int*)&s->LockCount, 1);
}
BOOL PathAppendW(LPWSTR path, LPCWSTR more) { size_t n = wcslen(path); while (n && path[n - 1] == '\\') --n; path[n++] = '\\'; while (*more == '\\') ++more; while (*more && n + 1 < MAX_PATH) path[n++] = *more++; path[n] = 0; return TRUE; }
HRESULT PropVariantClear(void*) { return S_OK; }
unsigned int _set_abort_behavior(unsigned int, unsigned int) { return 0; }
_invalid_parameter_handler _set_invalid_parameter_handler(_invalid_parameter_handler) { return 0; }
int __cxa_atexit(void (*)(void*), void*, void*) { return 0; }
void __cxa_pure_virtual() { h_Fatal("pure virtual function called"); }
// nothing outside the game's own file is touched by the guard: a fixed value is enough
extern const unsigned int __stack_chk_guard; const unsigned int __stack_chk_guard = 0x5A3C7E19; void __stack_chk_fail() { h_Fatal("stack overwritten"); }
char ti0[64] __asm("__ZTVN10__cxxabiv117__class_type_infoE"); char ti1[64] __asm("__ZTVN10__cxxabiv120__si_class_type_infoE"); char ti2[64] __asm("__ZTVN10__cxxabiv121__vmi_class_type_infoE");
}
_LIBCPP_BEGIN_NAMESPACE_STD
template void string::__grow_by_and_replace(size_type, size_type, size_type, size_type, size_type, size_type, const char*);
template string& string::append(const char*); template string& string::append(const char*, size_t);
size_t __next_prime(size_t n) { if (n < 3) return n ? 2 : 0; for (n |= 1;; n += 2) { bool prime = true; for (size_t d = 3; d * d <= n; d += 2) if (n % d == 0) { prime = false; break; } if (prime) return n; } }
void __libcpp_verbose_abort(const char* f, ...) _NOEXCEPT { va_list a; va_start(a, f); char t[512]; vsnprintf(t, sizeof t, f, a); h_Fatal(t); __builtin_trap(); }
namespace chrono { steady_clock::time_point steady_clock::now() _NOEXCEPT { LARGE_INTEGER t; QueryPerformanceCounter(&t); return time_point(nanoseconds(t.QuadPart * 100)); } }
_LIBCPP_END_NAMESPACE_STD
// libc++'s ready-made sort for unsigned int
extern "C" void rt_SortUnsigned(unsigned* a, unsigned* b, void*) __asm("__ZNSt6__ndk16__sortIRNS_6__lessIjjEEPjEEvT0_S5_T_");
static int CompareUnsigned(const void* a, const void* b) { const unsigned x = *(const unsigned*)a, y = *(const unsigned*)b; return x < y ? -1 : x > y; }
extern "C" void rt_SortUnsigned(unsigned* a, unsigned* b, void*) { qsort(a, b - a, 4, CompareUnsigned); }
