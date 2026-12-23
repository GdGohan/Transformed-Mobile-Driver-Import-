// The Windows functions of kernel32 the game uses: waiting, threads, files, time.
#include "guest.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/futex.h>
#include <map>
#include <memory>
#include <mutex>
#include <pthread.h>
#include <sched.h>
#include <strings.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <vector>
std::string g_gameFolder, g_saveFolder, g_commandLine;
namespace
{
	const u32 kInvalid = 0xFFFFFFFF, kTimeout = 258, kCurrentThread = 0xFFFFFFFE; thread_local u32 t_error;
	i64 Now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return i64(t.tv_sec) * 1000000000 + t.tv_nsec; }
	struct Waiter { pthread_cond_t cond; Waiter() { pthread_condattr_t a; pthread_condattr_init(&a); pthread_condattr_setclock(&a, CLOCK_MONOTONIC); pthread_cond_init(&cond, &a); } ~Waiter() { pthread_cond_destroy(&cond); } };
	enum Kind { kEvent, kSemaphore, kThread, kTimer, kFile, kFind };
	struct Object
	{
		Kind kind; bool manual = false; i32 count = 0; i64 due = 0, period = 0; std::vector<Waiter*> waiters;
		int fd = -1; std::vector<std::string> names; std::string folder; size_t next = 0;
		int tid = 0, nice = 0, priority = 0; u32 exitCode = 259, entry = 0, data = 0; void* stack = 0; size_t stackSize = 0; bool suspended = false;
		explicit Object(Kind k) : kind(k) {} ~Object() { if (fd >= 0) close(fd); }
	};
	typedef std::shared_ptr<Object> Ref; pthread_mutex_t g_sync = PTHREAD_MUTEX_INITIALIZER; std::vector<Ref> g_handles; std::vector<u32> g_freeHandles; thread_local Ref t_thread;
	struct Hold { Hold() { pthread_mutex_lock(&g_sync); } ~Hold() { pthread_mutex_unlock(&g_sync); } };
	gptr Add(const Ref& o) { Hold h; u32 i; if (!g_freeHandles.empty()) { i = g_freeHandles.back(); g_freeHandles.pop_back(); g_handles[i] = o; } else { i = u32(g_handles.size()); g_handles.push_back(o); } return 0x100 + i * 4; }
	Ref FindLocked(u32 h) { if (h == kCurrentThread) return t_thread; const u32 i = (h - 0x100) / 4; return h >= 0x100 && !(h & 3) && i < g_handles.size() ? g_handles[i] : Ref(); }
	Ref Find(u32 h) { Hold hold; return FindLocked(h); }
	void Wake(Object& o) { for (Waiter* w : o.waiters) pthread_cond_signal(&w->cond); }
	bool Ready(const Object& o, i64 now) { switch (o.kind) { case kEvent: case kSemaphore: case kThread: return o.count > 0; case kTimer: return o.count > 0 || (o.due && now >= o.due); default: return true; } }
	void Take(Object& o, i64 now) { if (o.kind == kSemaphore) --o.count; else if (o.kind == kEvent && !o.manual) o.count = 0; else if (o.kind == kTimer) { if (o.manual) { o.count = 1; } else { o.count = 0; if (o.period && o.due) while (o.due <= now) o.due += o.period; else o.due = 0; } } }
	u32 Wait(u32 n, const u32* handles, bool all, u32 ms)
	{
		static thread_local Waiter me; const i64 end = ms == ~0u ? INT64_MAX : Now() + i64(ms) * 1000000; Hold hold; Ref few[64]; if (n > 64) return kInvalid;
		for (u32 i = 0; i < n; ++i) { few[i] = FindLocked(handles[i]); if (!few[i]) { t_error = 6; return kInvalid; } }
		bool listed = false; u32 result = kTimeout;
		for (;;)
		{
			const i64 now = Now(); u32 ready = 0; int first = -1; i64 until = end; for (u32 i = 0; i < n; ++i) { if (Ready(*few[i], now)) { ++ready; if (first < 0) first = i; } else if (few[i]->kind == kTimer && few[i]->due && few[i]->due < until) until = few[i]->due; }
			if (n && (all ? ready == n : ready > 0)) { if (all) { for (u32 i = 0; i < n; ++i) Take(*few[i], now); result = 0; } else { Take(*few[first], now); result = first; } break; }
			if (now >= end) break; if (!listed) { listed = true; for (u32 i = 0; i < n; ++i) few[i]->waiters.push_back(&me); }
			if (until == INT64_MAX) pthread_cond_wait(&me.cond, &g_sync); else { const timespec t = { time_t(until / 1000000000), long(until % 1000000000) }; pthread_cond_timedwait(&me.cond, &g_sync, &t); }
		}
		if (listed) for (u32 i = 0; i < n; ++i) { auto& w = few[i]->waiters; for (size_t k = 0; k < w.size(); ++k) if (w[k] == &me) { w.erase(w.begin() + k); break; } }
		return result;
	}
	void* ThreadBody(void* p)
	{
		Ref o = *(Ref*)p; delete (Ref*)p; t_thread = o; { Hold h; o->tid = gettid(); if (o->nice) setpriority(PRIO_PROCESS, o->tid, o->nice); while (o->suspended) { pthread_mutex_unlock(&g_sync); usleep(1000); pthread_mutex_lock(&g_sync); } }
		const u32 r = u32(((u64 (*)(u64))(uintptr_t(o->entry)))(o->data)); { Hold h; o->exitCode = r; o->count = 1; Wake(*o); } t_thread.reset(); return 0;
	}
	gptr StartThread(u32 stack, u32 entry, u32 data, u32 flags, u32* id)
	{
		Ref o = std::make_shared<Object>(kThread); o->entry = entry; o->data = data; o->suspended = (flags & 4) != 0; o->priority = 0; const gptr h = Add(o); unsigned long t;
		// the game asks for as little as 16 KB: DXVK's calls run on these threads too
		o->stack = RunGuestThread(ThreadBody, new Ref(o), stack < (1u << 20) ? 1u << 20 : stack, &t); if (!o->stack) { Log("no thread"); return 0; }
		pthread_detach(t); if (id) { for (int i = 0; i < 2000 && !*(volatile int*)&o->tid; ++i) usleep(100); *id = o->tid; } return h;
	}
	// files
	std::mutex g_folderLock; std::map<std::string, std::map<std::string, std::string>> g_folders;
	std::string Lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
	const std::map<std::string, std::string>& Folder(const std::string& path)
	{
		auto it = g_folders.find(path); if (it != g_folders.end()) return it->second; auto& f = g_folders[path];
		if (DIR* d = opendir(path.c_str())) { while (dirent* e = readdir(d)) f[Lower(e->d_name)] = e->d_name; closedir(d); } return f;
	}
	void Forget(const std::string& path) { std::lock_guard<std::mutex> hold(g_folderLock); g_folders.erase(path.substr(0, path.rfind('/'))); }
	u64 FileTime(time_t s, long ns) { return (u64(s) + 11644473600ull) * 10000000 + ns / 100; }
	struct FindData { u32 attributes; u32 times[6]; u32 sizeHigh, sizeLow, r0, r1; char name[260], shortName[14]; };
	bool Match(const char* p, const char* s) { for (; *p; ++p, ++s) { if (*p == '*') { while (*++p == '*') {} if (!*p) return true; for (; *s; ++s) if (Match(p, s)) return true; return !strcmp(p, ".*") ? !*s : false; } if (!*s) return false; if (*p != '?' && (*p | 32) != (*s | 32)) return false; } return !*s; }
	bool NextFile(Object& o, FindData* out)
	{
		if (o.next >= o.names.size()) { t_error = 18; return false; } const std::string& name = o.names[o.next++]; struct stat s = {}; stat((o.folder + "/" + name).c_str(), &s); memset(out, 0, sizeof *out);
		out->attributes = S_ISDIR(s.st_mode) ? 0x10 : 0x80; const u64 t = FileTime(s.st_mtime, 0); for (int i = 0; i < 6; i += 2) memcpy(out->times + i, &t, 8); out->sizeHigh = u32(u64(s.st_size) >> 32); out->sizeLow = u32(s.st_size); strncpy(out->name, name.c_str(), 259); return true;
	}
	void FillTime(u16* out, time_t s, long ms, bool local) { tm t; if (local) localtime_r(&s, &t); else gmtime_r(&s, &t); const int v[8] = { t.tm_year + 1900, t.tm_mon + 1, t.tm_wday, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec, int(ms) }; for (int i = 0; i < 8; ++i) out[i] = u16(v[i]); }
	// kernel32
	u32 K_GetLastError() { return t_error; }
	void K_Sleep(u32 ms) { if (!ms) { sched_yield(); return; } const timespec t = { time_t(ms / 1000), long(ms % 1000) * 1000000 }; nanosleep(&t, 0); }
	int K_SwitchToThread() { sched_yield(); return 1; }
	u32 K_GetTickCount() { return u32(Now() / 1000000); }
	int K_QueryPerformanceCounter(i64* t) { *t = Now() / 100; return 1; }
	int K_QueryPerformanceFrequency(i64* t) { *t = 10000000; return 1; }
	gptr K_CreateEvent(void*, u32 manual, u32 set, void*) { Ref o = std::make_shared<Object>(kEvent); o->manual = manual != 0; o->count = set != 0; t_error = 0; return Add(o); }
	int K_SetEvent(u32 h) { Hold hold; Ref o = FindLocked(h); if (!o) return 0; o->count = 1; Wake(*o); return 1; }
	int K_ResetEvent(u32 h) { Hold hold; Ref o = FindLocked(h); if (!o) return 0; o->count = 0; return 1; }
	gptr K_CreateSemaphoreA(void*, i32 count, i32, void*) { Ref o = std::make_shared<Object>(kSemaphore); o->count = count; t_error = 0; return Add(o); }
	int K_ReleaseSemaphore(u32 h, i32 n, i32* before) { Hold hold; Ref o = FindLocked(h); if (!o) return 0; if (before) *before = o->count; o->count += n; Wake(*o); return 1; }
	gptr K_CreateWaitableTimerA(void*, u32 manual, void*) { Ref o = std::make_shared<Object>(kTimer); o->manual = manual != 0; return Add(o); }
	int K_SetWaitableTimer(u32 h, const i64* due, i32 period, void*, void*, u32) { Hold hold; Ref o = FindLocked(h); if (!o) return 0; o->count = 0; o->due = Now() + (*due < 0 ? -*due * 100 : 0); o->period = i64(period) * 1000000; Wake(*o); return 1; }
	int K_CancelWaitableTimer(u32 h) { Hold hold; Ref o = FindLocked(h); if (!o) return 0; o->due = 0; return 1; }
	u32 K_WaitForSingleObject(u32 h, u32 ms) { return Wait(1, &h, true, ms); }
	u32 K_WaitForMultipleObjects(u32 n, const u32* h, u32 all, u32 ms) { return Wait(n, h, all != 0, ms); }
	int K_CloseHandle(u32 h) { Ref o; Hold hold; const u32 i = (h - 0x100) / 4; if (h < 0x100 || i >= g_handles.size() || !g_handles[i]) return 0; o.swap(g_handles[i]); g_freeHandles.push_back(i); return 1; }
	gptr K_CreateThread(void*, u32 stack, u32 entry, u32 data, u32 flags, u32* id) { return StartThread(stack, entry, data, flags, id); }
	int K_GetExitCodeThread(u32 h, u32* code) { Ref o = Find(h); if (!o) return 0; *code = o->exitCode; return 1; }
	int K_SetThreadPriority(u32 h, i32 p) { Hold hold; Ref o = FindLocked(h); if (!o) return 1; o->priority = p; o->nice = p <= -15 ? 15 : p < 0 ? -p * 4 : p == 0 ? 0 : p >= 15 ? -12 : -p * 4; if (o->tid) setpriority(PRIO_PROCESS, o->tid, o->nice); return 1; }
	int K_GetThreadPriority(u32 h) { Ref o = Find(h); return o ? o->priority : 0; }
	u32 K_SetThreadAffinityMask(u32, u32) { return 0xFF; }  // Android places the threads
	gptr K_GetCurrentThread() { return kCurrentThread; }
	gptr K_GetCurrentProcess() { return 0xFFFFFFFF; }
	u32 K_GetCurrentThreadId() { static thread_local u32 id; if (!id) id = u32(gettid()); return id; }
	int K_GetProcessAffinityMask(u32, u32* a, u32* b) { const int n = int(sysconf(_SC_NPROCESSORS_CONF)); *a = *b = n >= 32 ? ~0u : (1u << n) - 1; return 1; }
	int K_QueryThreadCycleTime(u32, u64* out) { timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); *out = u64(t.tv_sec) * 1000000000 + t.tv_nsec; return 1; }
	gptr K_VirtualAlloc(u32 at, u32 size, u32, u32) { if (at) return at; void* const p = low::Map(size, 3); Log("VirtualAlloc %u MB: %p", size >> 20, p); return G(p); }
	u32 K_GetProcessHeaps(u32, u32*) { return 0; } int K_HeapValidate(u32, u32, u32) { return 1; }
	gptr K_CreateFileA(const char* name, u32 access, u32, void*, u32 creation, u32, u32)
	{
		const bool write = (access & 0x40000000) != 0; const std::string path = HostPath(name, write); int flags = write ? access & 0x80000000 ? O_RDWR : O_WRONLY : O_RDONLY; if (creation == 1) flags |= O_CREAT | O_EXCL; else if (creation == 2) flags |= O_CREAT | O_TRUNC; else if (creation == 4) flags |= O_CREAT; else if (creation == 5) flags |= O_TRUNC;
		Ref o = std::make_shared<Object>(kFile); o->fd = open(path.c_str(), flags | O_CLOEXEC, 0660); struct stat s; if (o->fd >= 0 && !fstat(o->fd, &s) && S_ISDIR(s.st_mode)) { t_error = 5; return kInvalid; }
		if (o->fd < 0) { t_error = errno == ENOENT ? 2 : errno == EEXIST ? 80 : 5; static const bool files = getenv("SASRT_FILES") != 0; if (files) Log("no file: %s", name); return kInvalid; } if (flags & O_CREAT) Forget(path); t_error = 0; return Add(o);
	}
	int K_ReadFile(u32 h, void* to, u32 size, u32* done, void*) { Ref o = Find(h); if (done) *done = 0; if (!o || o->fd < 0) return 0; u32 n = 0; while (n < size) { const ssize_t r = read(o->fd, (char*)to + n, size - n); if (r < 0 && errno == EINTR) continue; if (r < 0) return 0; if (!r) break; n += u32(r); } if (done) *done = n; return 1; }
	int K_WriteFile(u32 h, const void* from, u32 size, u32* done, void*) { Ref o = Find(h); if (done) *done = 0; if (!o || o->fd < 0) return 0; u32 n = 0; while (n < size) { const ssize_t r = write(o->fd, (const char*)from + n, size - n); if (r < 0 && errno == EINTR) continue; if (r <= 0) return 0; n += u32(r); } if (done) *done = n; return 1; }
	int K_SetFilePointerEx(u32 h, i64 to, i64* now, u32 how) { Ref o = Find(h); if (!o || o->fd < 0) return 0; const i64 r = lseek64(o->fd, to, int(how)); if (r < 0) return 0; if (now) *now = r; return 1; }
	u32 K_SetFilePointer(u32 h, i32 low, i32* high, u32 how) { i64 r = 0; const i64 to = high ? i64(u64(u32(*high)) << 32 | u32(low)) : low; if (!K_SetFilePointerEx(h, to, &r, how)) { t_error = 87; return ~0u; } if (high) *high = i32(r >> 32); t_error = 0; return u32(r); }
	int K_GetFileSizeEx(u32 h, i64* size) { Ref o = Find(h); struct stat s; if (!o || fstat(o->fd, &s)) return 0; *size = s.st_size; return 1; }
	int K_CreateDirectoryA(const char* name, void*) { const std::string p = HostPath(name, true); if (mkdir(p.c_str(), 0770)) { t_error = errno == EEXIST ? 183 : 3; return 0; } Forget(p); return 1; }
	gptr K_FindFirstFileExA(const char* pattern, u32, FindData* out, u32, void*, u32)
	{
		std::string p = pattern; for (char& c : p) if (c == '\\') c = '/'; const size_t cut = p.rfind('/'); const std::string mask = cut == std::string::npos ? p : p.substr(cut + 1); Ref o = std::make_shared<Object>(kFind); o->folder = HostPath(cut == std::string::npos ? "." : p.substr(0, cut).c_str(), false);
		if (DIR* d = opendir(o->folder.c_str())) { while (dirent* e = readdir(d)) if (Match(mask == "*.*" ? "*" : mask.c_str(), e->d_name)) o->names.push_back(e->d_name); closedir(d); } if (!NextFile(*o, out)) { t_error = 2; return kInvalid; } return Add(o);
	}
	int K_FindNextFileA(u32 h, FindData* out) { Ref o = Find(h); return o && NextFile(*o, out); }
	gptr K_GetCommandLineA() { return G(low::String(g_commandLine.c_str())); }
	u32 K_GetEnvironmentVariableA(const char* name, char* out, u32 size) { const char* v = getenv(name); if (!v) { t_error = 203; return 0; } const u32 n = u32(strlen(v)); if (n + 1 > size) return n + 1; memcpy(out, v, n + 1); return n; }
	u32 K_GetEnvironmentVariableW(const u16* name, u16* out, u32 size) { char n[200]; int i = 0; for (; name[i] && i < 199; ++i) n[i] = char(name[i]); n[i] = 0; char v[1024]; const u32 r = K_GetEnvironmentVariableA(n, v, sizeof v); if (!r || r + 1 > size) return r; for (u32 k = 0; k <= r; ++k) out[k] = u8(v[k]); return r; }
	gptr K_GetModuleHandleA(const char* name) { return !name ? 0x400000 : !strcasecmp(name, "user32.dll") || !strcasecmp(name, "user32") ? 0x500000 : !strncasecmp(name, "kernel32", 8) ? 0x600000 : 0; }
	gptr K_GetModuleHandleW(const u16* name) { return name ? 0x600000 : 0x400000; }
	gptr K_LoadLibraryA(const char* name) { return K_GetModuleHandleA(name); }
	gptr K_GetProcAddress(u32 module, const char* name) { if (module == 0x400000 || !module) return 0; const u32 r = GuestImport((std::string("_") + name).c_str()); if (!r) Log("GetProcAddress: no %s", name); return r; }
	void K_GetSystemInfo(u32* s) { memset(s, 0, 36); s[1] = 4096; s[2] = 0x10000; s[3] = 0xFFFE0000; s[5] = u32(sysconf(_SC_NPROCESSORS_CONF)); s[4] = (1u << s[5]) - 1; s[6] = 586; s[7] = 0x10000; }
	int K_GetVersionExA(u32* v) { v[1] = 6; v[2] = 1; v[3] = 7601; v[4] = 2; v[5] = 0; return 1; }
	void K_GetSystemTime(u16* t) { timespec n; clock_gettime(CLOCK_REALTIME, &n); FillTime(t, n.tv_sec, n.tv_nsec / 1000000, false); }
	void K_GetLocalTime(u16* t) { timespec n; clock_gettime(CLOCK_REALTIME, &n); FillTime(t, n.tv_sec, n.tv_nsec / 1000000, true); }
	void K_GetSystemTimeAsFileTime(u32* t) { timespec n; clock_gettime(CLOCK_REALTIME, &n); const u64 v = FileTime(n.tv_sec, n.tv_nsec); memcpy(t, &v, 8); }
	int K_MultiByteToWideChar(u32 page, u32, const char* s, i32 n, u16* out, i32 size)
	{
		if (n < 0) n = i32(strlen(s)) + 1; int k = 0; auto put = [&](u32 c) { if (out && size) { if (k < size) out[k] = u16(c); } ++k; }; const u8* p = (const u8*)s; const u8* const end = p + n;
		while (p < end) { u32 c = *p++; if (page == 65001 && c >= 0xC0) { int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1; c &= 0x3F >> more; while (more-- && p < end) c = c << 6 | (*p++ & 0x3F); } if (c >= 0x10000) { c -= 0x10000; put(0xD800 | c >> 10); put(0xDC00 | (c & 0x3FF)); } else put(c); } return size && k > size ? 0 : k;
	}
	void K_OutputDebugStringA(const char* s) { size_t n = strlen(s); while (n && (s[n - 1] == '\n' || s[n - 1] == '\r')) --n; if (n) Log("[game] %.*s", int(n), s); }
	void K_OutputDebugStringW(const u16* s) { std::string t; while (*s) t += char(*s++); K_OutputDebugStringA(t.c_str()); }
	int K_IsDebuggerPresent() { return 0; } void K_RaiseException(u32 code, u32, u32, u32) { if (code != 0x406D1388) Log("exception %x raised", code); }
	int K_CreateProcessA() { Log("the game asked for a restart"); return 0; }
	int K_GetUserNameA(char* out, u32* size) { strncpy(out, "Player", *size); *size = 7; return 1; }
	i32 K_SHGetFolderPathW(u32, u32, u32, u32, u16* out) { size_t i = 0; for (; i < g_saveFolder.size() && i < 259; ++i) out[i] = u8(g_saveFolder[i]); out[i] = 0; return 0; }
	u32 K_timeBeginPeriod(u32) { return 0; } i32 K_CoInitialize() { return 0; } void K_CoUninitialize() {} i32 K_CoCreateInstance(void*, u32, u32, void*, u32* out) { if (out) *out = 0; return i32(0x80040154); }
	gptr K_beginthreadex(void*, u32 stack, u32 entry, u32 data, u32 flags, u32* id) { return StartThread(stack, entry, data, flags, id); }
	gptr K_FindResourceA(u32, u32 name, u32) { if (name > 0xFFFF) Log("resource %s: not available", H<char>(name)); return 0; }
	gptr K_Zero() { return 0; }
	void K_ExitProcess(u32 code) { Log("the game ended: %u", code); _exit(int(code)); }
	void h_FutexWait(int* at, i32 value) { syscall(SYS_futex, at, FUTEX_WAIT_PRIVATE, value, 0, 0, 0); }
	void h_FutexWake(int* at, i32 n) { syscall(SYS_futex, at, FUTEX_WAKE_PRIVATE, n, 0, 0, 0); }
	void h_Fatal(const char* t) { Fatal("the game stopped: %s", t); }
#define K(n) { "_" #n, (void*)&K_##n }
	const Export kernel[] = { K(ExitProcess), K(GetLastError), K(Sleep), K(SwitchToThread), K(GetTickCount), K(QueryPerformanceCounter), K(QueryPerformanceFrequency), { "_CreateEventA", (void*)&K_CreateEvent }, { "_CreateEventW", (void*)&K_CreateEvent }, K(SetEvent), K(ResetEvent), K(CreateSemaphoreA), K(ReleaseSemaphore),
		K(CreateWaitableTimerA), K(SetWaitableTimer), K(CancelWaitableTimer), K(WaitForSingleObject), K(WaitForMultipleObjects), K(CloseHandle), K(CreateThread), K(GetExitCodeThread), K(SetThreadPriority), K(GetThreadPriority), K(SetThreadAffinityMask), K(GetCurrentThread), K(GetCurrentProcess), K(GetCurrentThreadId),
		K(GetProcessAffinityMask), K(QueryThreadCycleTime), K(VirtualAlloc), K(GetProcessHeaps), K(HeapValidate), K(CreateFileA), K(ReadFile), K(WriteFile), K(SetFilePointer), K(SetFilePointerEx), K(GetFileSizeEx), K(CreateDirectoryA), K(FindFirstFileExA), K(FindNextFileA), { "_FindClose", (void*)&K_CloseHandle }, K(GetCommandLineA),
		K(GetEnvironmentVariableA), K(GetEnvironmentVariableW), K(GetModuleHandleA), K(GetModuleHandleW), K(LoadLibraryA), K(GetProcAddress), K(GetSystemInfo), K(GetVersionExA), K(GetSystemTime), K(GetLocalTime), K(GetSystemTimeAsFileTime), K(MultiByteToWideChar), K(OutputDebugStringA), K(OutputDebugStringW), K(IsDebuggerPresent),
		K(RaiseException), K(CreateProcessA), K(GetUserNameA), K(SHGetFolderPathW), K(timeBeginPeriod), K(CoInitialize), { "_CoInitializeEx", (void*)&K_CoInitialize }, K(CoUninitialize), K(CoCreateInstance), { "__beginthreadex", (void*)&K_beginthreadex }, K(FindResourceA), { "_LoadResource", (void*)&K_Zero }, { "_LockResource", (void*)&K_Zero }, { "_SizeofResource", (void*)&K_Zero },
		{ "_h_FutexWait", (void*)&h_FutexWait }, { "_h_FutexWake", (void*)&h_FutexWake }, { "_h_Fatal", (void*)&h_Fatal } };
	EXPORTS(kernel);
}
std::string HostPath(const char* name, bool create)
{
	std::string p = name; for (char& c : p) if (c == '\\') c = '/'; if (p.size() > 1 && p[1] == ':') p = p.substr(2); while (p.size() > 1 && p[0] == '/' && p[1] == '/') p = p.substr(1);
	if (p.size() > 8 && !p.compare(p.size() - 8, 4, "_ios") && p.find('/') == std::string::npos) { const std::string own = g_saveFolder + "/../" + p; if (!access(own.c_str(), F_OK)) return own; }  // (the port's own files, from the app)
	if (p.empty() || p[0] != '/') p = g_gameFolder + "/" + p; if (!access(p.c_str(), F_OK)) return p;
	const bool inGame = !p.compare(0, g_gameFolder.size(), g_gameFolder); std::string at = inGame ? g_gameFolder : ""; size_t i = at.size(); std::lock_guard<std::mutex> hold(g_folderLock);
	while (i < p.size()) { while (i < p.size() && p[i] == '/') ++i; const size_t e = std::min(p.find('/', i), p.size()); const std::string part = p.substr(i, e - i); i = e; if (part.empty() || part == ".") continue; if (part == "..") { at = at.substr(0, at.rfind('/')); continue; } const auto& f = Folder(at.empty() ? "/" : at); const auto it = f.find(Lower(part)); at += "/" + (it == f.end() ? part : it->second); }
	(void)create; return at;
}
