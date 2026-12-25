// The functions of Windows and of the C++ library that need nothing of the host, or only its waiting: compiled with the
// game, so that a call to them doesn't leave the guest.
#include <windows.h>
#include <string>
#include <algorithm>
#include <chrono>
#include <mutex>

// ---- the host's part (host/windows/kernel_threads.cpp, host/windows/kernel_system.cpp)

extern "C"
{
	void h_FutexWait(int* at, int value); // sleeps while the number is this value
	void h_FutexWake(int* at, int count);
	void h_Fatal(const char* text); // stops the game, with this text in the log
}

extern "C"
{
	// ---- numbers that several threads change, for the files of the game that have them from its own SlInterlocked.h.
	// (In windows.h they are inline functions. This file includes that, so here they need another name, and theirs only
	// for the linker.)

	LONG rt_Increment(volatile LONG* at) __asm("_InterlockedIncrement");

	LONG rt_Increment(volatile LONG* at)
	{
		return __atomic_add_fetch(at, 1, __ATOMIC_SEQ_CST);
	}

	LONG rt_Decrement(volatile LONG* at) __asm("_InterlockedDecrement");

	LONG rt_Decrement(volatile LONG* at)
	{
		return __atomic_sub_fetch(at, 1, __ATOMIC_SEQ_CST);
	}

	LONG rt_Exchange(volatile LONG* at, LONG value) __asm("_InterlockedExchange");

	LONG rt_Exchange(volatile LONG* at, LONG value)
	{
		return __atomic_exchange_n(at, value, __ATOMIC_SEQ_CST);
	}

	LONG rt_ExchangeAdd(volatile LONG* at, LONG value) __asm("_InterlockedExchangeAdd");

	LONG rt_ExchangeAdd(volatile LONG* at, LONG value)
	{
		return __atomic_fetch_add(at, value, __ATOMIC_SEQ_CST);
	}

	LONG rt_CompareExchange(volatile LONG* at, LONG value, LONG expected) __asm("_InterlockedCompareExchange");

	LONG rt_CompareExchange(volatile LONG* at, LONG value, LONG expected)
	{
		__atomic_compare_exchange_n(at, &expected, value, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
		return expected;
	}

	// ---- locks: a number that a thread can sleep on (a futex). A free one is 0, as Windows' SRWLOCK is.

	const int kFree = 0, kHeld = 1, kHeldWithWaiters = 2;

	static void Lock(int* lock)
	{
		// most are held for a moment only: tried for a while before the thread goes to sleep
		for (int i = 0; i < 200; ++i)
		{
			int found = kFree;
			if (__atomic_compare_exchange_n(lock, &found, kHeld, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
			{
				return;
			}
			__builtin_arm_yield();
		}
		while (__atomic_exchange_n(lock, kHeldWithWaiters, __ATOMIC_ACQUIRE) != kFree)
		{
			h_FutexWait(lock, kHeldWithWaiters);
		}
	}

	static void Unlock(int* lock)
	{
		if (__atomic_exchange_n(lock, kFree, __ATOMIC_RELEASE) == kHeldWithWaiters)
		{
			h_FutexWake(lock, 1);
		}
	}

	void AcquireSRWLockExclusive(SRWLOCK* lock)
	{
		Lock((int*)&lock->Ptr);
	}

	void ReleaseSRWLockExclusive(SRWLOCK* lock)
	{
		Unlock((int*)&lock->Ptr);
	}

	// ---- critical sections: LockCount is the lock

	void InitializeCriticalSection(CRITICAL_SECTION* section)
	{
		section->DebugInfo = 0;
		section->LockCount = kFree;
		section->RecursionCount = 0;
		section->OwningThread = 0;
		section->LockSemaphore = 0;
		section->SpinCount = 0;
	}

	void DeleteCriticalSection(CRITICAL_SECTION*) {}

	void EnterCriticalSection(CRITICAL_SECTION* section)
	{
		const HANDLE self = (HANDLE)GetCurrentThreadId();
		if (__atomic_load_n(&section->OwningThread, __ATOMIC_RELAXED) == self)
		{
			++section->RecursionCount;
			return;
		}

		Lock((int*)&section->LockCount);
		__atomic_store_n(&section->OwningThread, self, __ATOMIC_RELAXED);
		section->RecursionCount = 1;
	}

	void LeaveCriticalSection(CRITICAL_SECTION* section)
	{
		if (--section->RecursionCount > 0)
		{
			return;
		}
		__atomic_store_n(&section->OwningThread, (HANDLE)0, __ATOMIC_RELAXED);
		Unlock((int*)&section->LockCount);
	}

	// ---- small ones

	// Puts one backslash between the two. path has room for MAX_PATH characters.
	BOOL PathAppendW(LPWSTR path, LPCWSTR more)
	{
		size_t length = wcslen(path);
		while (length && path[length - 1] == '\\')
		{
			--length;
		}
		path[length++] = '\\';
		while (*more == '\\')
		{
			++more;
		}
		while (*more && length + 1 < MAX_PATH)
		{
			path[length++] = *more++;
		}
		path[length] = 0;
		return TRUE;
	}

	HRESULT PropVariantClear(void*)
	{
		return S_OK;
	}

	unsigned int _set_abort_behavior(unsigned int, unsigned int)
	{
		return 0;
	}

	_invalid_parameter_handler _set_invalid_parameter_handler(_invalid_parameter_handler)
	{
		return 0;
	}

	// ---- what the compiler itself calls

	// (what has to be done at the end of the program: nothing, as the host ends the process at once)
	int __cxa_atexit(void (*)(void*), void*, void*)
	{
		return 0;
	}

	void __cxa_pure_virtual()
	{
		h_Fatal("pure virtual function called");
	}

	// The guard is against mistakes and not against attackers, as nothing but the game's own files gets here: a fixed
	// value is enough.
	extern const unsigned int __stack_chk_guard;
	const unsigned int __stack_chk_guard = 0x5A3C7E19;

	void __stack_chk_fail()
	{
		h_Fatal("stack overwritten");
	}

	// The tables that the description of every class points to. The game compares the descriptions but never calls
	// anything through them (no dynamic_cast), so only their addresses matter.
	char ti0[64] __asm("__ZTVN10__cxxabiv117__class_type_infoE");
	char ti1[64] __asm("__ZTVN10__cxxabiv120__si_class_type_infoE");
	char ti2[64] __asm("__ZTVN10__cxxabiv121__vmi_class_type_infoE");
}

// ---- the parts of the C++ library that are not in its headers

_LIBCPP_BEGIN_NAMESPACE_STD
template void string::__grow_by_and_replace(
	size_type, size_type, size_type, size_type, size_type, size_type, const char*);
template string& string::append(const char*);
template string& string::append(const char*, size_t);

// the sizes of hash tables
size_t __next_prime(size_t number)
{
	if (number < 3)
	{
		return number ? 2 : 0;
	}
	for (number |= 1;; number += 2)
	{
		bool isPrime = true;
		for (size_t divisor = 3; divisor * divisor <= number; divisor += 2)
		{
			if (number % divisor == 0)
			{
				isPrime = false;
				break;
			}
		}
		if (isPrime)
		{
			return number;
		}
	}
}

void __libcpp_verbose_abort(const char* format, ...) _NOEXCEPT
{
	va_list arguments;
	va_start(arguments, format);
	char text[512];
	vsnprintf(text, sizeof text, format, arguments);
	h_Fatal(text);
	__builtin_trap();
}

namespace chrono
{
	steady_clock::time_point steady_clock::now() _NOEXCEPT
	{
		LARGE_INTEGER time; // in steps of 100 nanoseconds
		QueryPerformanceCounter(&time);
		return time_point(nanoseconds(time.QuadPart * 100));
	}
} // namespace chrono

// The C++ library's lock, which Re-Transformed guards its list of racing line trackers with. What it is made of is
// Android's lock for a process with 32-bit pointers: one number, free at 0, as the locks above are.
static_assert(sizeof(mutex) == sizeof(int), "std::mutex is one number here");

void mutex::lock()
{
	::Lock(reinterpret_cast<int*>(this));
}

void mutex::unlock() _NOEXCEPT
{
	::Unlock(reinterpret_cast<int*>(this));
}

mutex::~mutex() _NOEXCEPT {}

_LIBCPP_END_NAMESPACE_STD

// std::sort for unsigned int, which libc++ has ready-made: this is the name that its header calls
extern "C" void rt_SortUnsigned(unsigned* first, unsigned* last, void*) __asm(
	"__ZNSt6__ndk16__sortIRNS_6__lessIjjEEPjEEvT0_S5_T_");

static int CompareUnsigned(const void* first, const void* second)
{
	const unsigned a = *(const unsigned*)first, b = *(const unsigned*)second;
	return a < b ? -1 : a > b;
}

extern "C" void rt_SortUnsigned(unsigned* first, unsigned* last, void*)
{
	qsort(first, last - first, sizeof(unsigned), CompareUnsigned);
}
