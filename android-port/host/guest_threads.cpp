// Threads that can run the game's code.
//
// They differ from other threads in two ways. Their stack is below 4 GB, because the game takes 32-bit pointers to its
// variables. And they have a block with the game's thread-local variables: for each of those the image holds a
// descriptor of 12 bytes (a function, room for a key, the variable's offset in the block). To get at a variable the
// game calls the function with the descriptor's address; the loader puts GuestTlsAddress there.
#include "guest.h"
#include "loader.h"
#include <algorithm>
#include <pthread.h>
#include <sys/mman.h>

extern "C"
{
	thread_local u64 t_guestTls; // this thread's block
	void GuestTlsAddress();
}

// Takes the descriptor in x0 and returns the variable's address in it. The compiler counts on this call changing no
// other registers than x0, x16 and x17, which no C++ function would promise.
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

namespace
{
	const u8* g_startValues;
	u32 g_startValuesSize, g_storageSize;

	struct ThreadStart
	{
		void* (*body)(void*);
		void* data;
	};

	void* ThreadMain(void* data)
	{
		const ThreadStart start = *static_cast<ThreadStart*>(data);
		delete static_cast<ThreadStart*>(data);

		void* const storage = low::Alloc(g_storageSize ? g_storageSize : 16, 64);
		memset(storage, 0, g_storageSize);
		if (g_startValuesSize)
		{
			memcpy(storage, g_startValues, g_startValuesSize);
		}
		t_guestTls = u64(uintptr_t(storage));
		void* const result = start.body(start.data);
		low::Free(storage);
		return result; // (the stack stays mapped: this thread still stands on it)
	}

	const Export threadStorage[] = {{"__tlv_bootstrap", (void*)&GuestTlsAddress}};
	EXPORTS(threadStorage);
} // namespace

void SetThreadStorage(const u8* startValues, u32 startValuesSize, u32 size)
{
	g_startValues = startValues;
	g_startValuesSize = startValuesSize;
	g_storageSize = size;
}

void* RunGuestThread(void* (*body)(void*), void* data, size_t stack, unsigned long* thread)
{
	const size_t kSmallestStack = 512 << 10;
	stack = std::max(stack, kSmallestStack);
	void* const memory = low::Map(stack, PROT_READ | PROT_WRITE);
	if (!memory)
	{
		return nullptr;
	}
	pthread_attr_t attributes;
	pthread_attr_init(&attributes);
	pthread_attr_setstack(&attributes, memory, stack);
	pthread_t made;
	if (pthread_create(&made, &attributes, ThreadMain, new ThreadStart{body, data}))
	{
		low::Unmap(memory, stack);
		return nullptr;
	}
	*thread = made;
	return memory;
}
