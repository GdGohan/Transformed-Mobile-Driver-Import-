// Windows' threads, and the waiting that the game's critical sections do.
#include "kernel.h"
#include <algorithm>
#include <linux/futex.h>
#include <sched.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace
{
	// The first function of every thread that the game starts. data: an ObjectRef of its own.
	void* RunThread(void* data)
	{
		ObjectRef thread = *static_cast<ObjectRef*>(data);
		delete static_cast<ObjectRef*>(data);
		t_thisThread = thread;
		{
			KernelLock lock;
			thread->threadId = gettid();
			if (thread->nice)
			{
				setpriority(PRIO_PROCESS, thread->threadId, thread->nice);
			}
		}

		typedef u64 ThreadFunction(u64 data);
		const u32 exitCode = u32(H<ThreadFunction>(thread->entry)(thread->data));
		{
			KernelLock lock;
			thread->exitCode = exitCode;
			thread->count = 1;
			WakeWaiters(*thread);
		}
		t_thisThread.reset();
		return nullptr;
	}

	// The number that the game asks for is Android's, which the thread itself has to tell.
	u32 WaitForThreadId(const KernelObject& thread)
	{
		const volatile int& threadId = thread.threadId;
		for (int i = 0; i < 2000 && !threadId; ++i)
		{
			usleep(100);
		}
		return thread.threadId;
	}

	gptr StartThread(u32 stack, u32 entry, u32 data, u32* threadId)
	{
		const ObjectRef thread = std::make_shared<KernelObject>(KernelObject::kThread);
		thread->entry = entry;
		thread->data = data;
		const gptr handle = AddHandle(thread);
		// the game asks for as little as 16 KB: DXVK's calls run on these threads too
		const u32 kSmallestStack = 1u << 20;
		unsigned long started;
		if (!RunGuestThread(RunThread, new ObjectRef(thread), std::max(stack, kSmallestStack), &started))
		{
			Log("no thread");
			return 0;
		}
		pthread_detach(started);
		if (threadId)
		{
			*threadId = WaitForThreadId(*thread);
		}
		return handle;
	}

	gptr K_CreateThread(void*, u32 stack, u32 entry, u32 data, u32, u32* threadId)
	{
		return StartThread(stack, entry, data, threadId);
	}

	int K_GetExitCodeThread(u32 handle, u32* code)
	{
		const ObjectRef thread = FindObject(handle);
		if (!thread)
		{
			return 0;
		}
		*code = thread->exitCode;
		return 1;
	}

	// With Windows' priorities the highest goes first: -15 (idle), -2 to 2, 15 (time critical). With Android's nice
	// values the lowest does: -20 to 19.
	int NiceFor(i32 priority)
	{
		const int kIdle = -15, kTimeCritical = 15;
		if (priority <= kIdle)
		{
			return 15;
		}
		if (priority >= kTimeCritical)
		{
			return -12;
		}
		return -priority * 4;
	}

	int K_SetThreadPriority(u32 handle, i32 priority)
	{
		KernelLock lock;
		const ObjectRef thread = FindObjectLocked(handle);
		if (!thread)
		{
			return 1;
		}
		thread->priority = priority;
		thread->nice = NiceFor(priority);
		if (thread->threadId)
		{
			setpriority(PRIO_PROCESS, thread->threadId, thread->nice);
		}
		return 1;
	}

	int K_GetThreadPriority(u32 handle)
	{
		const ObjectRef thread = FindObject(handle);
		return thread ? thread->priority : 0;
	}

	u32 K_SetThreadAffinityMask(u32, u32)
	{
		return 0xFF; // Android places the threads
	}

	gptr K_GetCurrentThread()
	{
		return kCurrentThreadHandle;
	}

	u32 K_GetCurrentThreadId()
	{
		static thread_local u32 threadId;
		if (!threadId)
		{
			threadId = u32(gettid());
		}
		return threadId;
	}

	int K_SwitchToThread()
	{
		sched_yield();
		return 1;
	}

	// The game's critical sections are compiled with the game (guest/src); only a thread that finds one taken comes
	// here.
	void h_FutexWait(int* at, i32 value)
	{
		syscall(SYS_futex, at, FUTEX_WAIT_PRIVATE, value, 0, 0, 0);
	}

	void h_FutexWake(int* at, i32 count)
	{
		syscall(SYS_futex, at, FUTEX_WAKE_PRIVATE, count, 0, 0, 0);
	}

	const Export kernelThreads[] = {
		KERNEL_EXPORT(CreateThread),
		{"__beginthreadex", (void*)&K_CreateThread}, // the C library's has the same arguments
		KERNEL_EXPORT(GetExitCodeThread),
		KERNEL_EXPORT(SetThreadPriority),
		KERNEL_EXPORT(GetThreadPriority),
		KERNEL_EXPORT(SetThreadAffinityMask),
		KERNEL_EXPORT(GetCurrentThread),
		KERNEL_EXPORT(GetCurrentThreadId),
		KERNEL_EXPORT(SwitchToThread),
		{"_h_FutexWait", (void*)&h_FutexWait},
		{"_h_FutexWake", (void*)&h_FutexWake},
	};
	EXPORTS(kernelThreads);
} // namespace
