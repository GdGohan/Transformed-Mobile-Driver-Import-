// The native side of the app (app/java/nl/sasrt/GameActivity.java): the window, coming and going, fingers, keys and pads.
#include "guest.h"
#include "run.h"
#include "tilt.h"
#include <android/native_window_jni.h>
#include <atomic>
#include <condition_variable>
#include <algorithm>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <string.h>
#include <time.h>
#include <vector>
#include <mutex>
#include <pthread.h>
#include <sstream>
#include <stdlib.h>
#include <unistd.h>
static std::mutex g_lock; static std::condition_variable g_come; static bool g_front = true; static double g_backAt = -10; static std::atomic<int> g_frames;
// Android is told what a frame costs and that 60 a second are wanted (its performance hints), so that it runs the chips fast enough for that
// and no faster. SASRT_HINT=0 leaves it out. Called on the drawing thread after each frame.
// The cost is the work alone, the busiest thread's processor time and the video chip's busy time: with the waiting for the 60 a second counted in,
// every frame would look like a full one, and the chips would be run faster (and warmer) for nothing.
extern u64 (*g_gpuIdleTime)(); extern int g_gameThread;  // (d3d9.cpp, run.cpp) the video chip's idle microseconds so far; the game's main thread
static std::vector<int32_t> WorkThreads()  // the drawing thread, the game's main thread and DXVK's two
{
	std::vector<int32_t> threads = { int32_t(gettid()) }; if (g_gameThread) threads.push_back(g_gameThread);
	if (DIR* d = opendir("/proc/self/task")) { while (dirent* e = readdir(d)) { char name[64] = {}; const int c = open((std::string("/proc/self/task/") + e->d_name + "/comm").c_str(), O_RDONLY | O_CLOEXEC); if (c < 0) continue; read(c, name, 63); close(c); if (!strncmp(name, "dxvk-cs", 7) || !strncmp(name, "dxvk-submit", 11)) threads.push_back(atoi(e->d_name)); } closedir(d); }
	return threads;
}
static int64_t ThreadTime(int32_t thread) { timespec c; return clock_gettime(clockid_t((~unsigned(thread) << 3) | 6), &c) ? 0 : int64_t(c.tv_sec) * 1000000000 + c.tv_nsec; }  // (that clock is the thread's own processor time)
// The start screen's test (LauncherActivity, Options): SASRT_TEST names the file for its result. Once the race has gone on for some seconds it takes, over 25 s,
// what a frame costs the video chip and the busiest thread; then the game ends.
static std::atomic<int> g_racing; static void h_Racing() { ++g_racing; }
static void Test()
{
	static const char* const path = getenv("SASRT_TEST"); static double from; static int64_t idle; static int frames; static std::vector<int32_t> threads; static std::vector<int64_t> used; if (!path || !g_racing) return;
	const double now = Seconds(); if (from == 0) { from = now + 8; return; } if (now < from) return;
	if (threads.empty()) { from = now; threads = WorkThreads(); for (int32_t i : threads) used.push_back(ThreadTime(i)); idle = g_gpuIdleTime ? g_gpuIdleTime() : 0; return; }
	++frames; if (now - from < 25) return;
	double cpu = 0; for (size_t i = 0; i < threads.size(); ++i) cpu = std::max(cpu, (ThreadTime(threads[i]) - used[i]) / 1e6 / frames);
	const double frame = (now - from) * 1000 / frames, gpu = g_gpuIdleTime ? frame - (g_gpuIdleTime() - idle) / 1e3 / frames : frame; Log("the test: a frame %.2f ms, the video chip %.2f, the busiest thread %.2f", frame, gpu, cpu);
	if (FILE* f = fopen(path, "w")) { fprintf(f, "frame=%.2f\ngpu=%.2f\ncpu=%.2f\n", frame, gpu, cpu); fclose(f); } _exit(0);
}
static void Hint()
{
	static int state; static int64_t last, lastIdle; static void* manager; static void* session; static void* work; if (state < 0) return; static std::vector<int32_t> threads; static std::vector<int64_t> used;
	static int64_t (*report)(void*, void*); static void (*set[4])(void*, int64_t); timespec t; clock_gettime(CLOCK_MONOTONIC, &t); const int64_t now = int64_t(t.tv_sec) * 1000000000 + t.tv_nsec, start = last; last = now;
	if (state < 100) { ++state; return; }
	if (state == 100)
	{
		state = -1; if (const char* off = getenv("SASRT_HINT")) if (*off == '0') return; void* const lib = dlopen("libandroid.so", RTLD_NOW); auto f = [&](const char* n) { return dlsym(lib, n); };
		auto getManager = (void* (*)())f("APerformanceHint_getManager"); auto create = (void* (*)(void*, const int32_t*, size_t, int64_t))f("APerformanceHint_createSession"); report = (int64_t (*)(void*, void*))f("APerformanceHint_reportActualWorkDuration2");
		auto newWork = (void* (*)())f("AWorkDuration_create"); const char* names[4] = { "AWorkDuration_setWorkPeriodStartTimestampNanos", "AWorkDuration_setActualTotalDurationNanos", "AWorkDuration_setActualCpuDurationNanos", "AWorkDuration_setActualGpuDurationNanos" };
		for (int i = 0; i < 4; ++i) { set[i] = (void (*)(void*, int64_t))f(names[i]); if (!set[i]) return; } if (!getManager || !create || !report || !newWork || !g_gpuIdleTime) return;
		threads = WorkThreads();
		// (the start screen's frames a second; without a limit, as in its test, as many as a fast screen shows)
		const char* const cap = getenv("SART_FRAMECAP"); const int rate = !cap ? 60 : atoi(cap) <= 0 ? 144 : std::max(60, atoi(cap));
		manager = getManager(); session = manager ? create(manager, threads.data(), threads.size(), 1000000000 / rate) : 0; work = newWork(); Log("performance hints: %s, %zu threads", session ? "on" : "not given", threads.size()); if (!session) return; state = 101; used.assign(threads.size(), 0); lastIdle = g_gpuIdleTime(); return;
	}
	const int64_t frame = now - start, idle = g_gpuIdleTime(), gpu = std::max<int64_t>(frame - (idle - lastIdle) * 1000, 100000), none = 100000; lastIdle = idle; int64_t cpu = none;
	for (size_t i = 0; i < threads.size(); ++i) { const int64_t n = ThreadTime(threads[i]); if (!n) continue; if (used[i]) cpu = std::max(cpu, n - used[i]); used[i] = n; }
	static int64_t sums[3]; static int frames; if (frame < 200000000) { sums[0] += frame; sums[1] += cpu; sums[2] += gpu; if (++frames == 600) { Log("a frame: %.1f ms, the busiest thread %.1f, the video chip %.1f", sums[0] / 6e8, sums[1] / 6e8, sums[2] / 6e8); frames = 0; sums[0] = sums[1] = sums[2] = 0; } }
	 if (frame > 200000000) return;  // (loading)
	set[0](work, start); set[1](work, std::max(gpu, cpu)); set[2](work, cpu); set[3](work, gpu); report(session, work);
}
void HostFrameShown() { ++g_frames; Hint(); Test(); }
// The game's thread stops here while the app is away or has no window, so nothing is drawn or counted meanwhile
void HostFrameWait() { std::unique_lock<std::mutex> hold(g_lock); if (g_front && g_window) return; Log("away"); g_come.wait(hold, [] { return g_front && g_window; }); g_backAt = Seconds(); Log("back"); }
// whether the app came back just now; told once. The game then does what it does when Steam's overlay opens: a race is paused.
static int h_CameBack() { const double at = g_backAt; g_backAt = -10; return Seconds() - at < 2; }
// Android's back key or gesture; also told once
static std::atomic<double> g_backKeyAt{ -10 };
static int h_BackKey() { return Seconds() - g_backKeyAt.exchange(-10) < 1; }
static const Export app[] = { { "_h_CameBack", (void*)&h_CameBack }, { "_h_BackKey", (void*)&h_BackKey }, { "_h_Racing", (void*)&h_Racing } };
EXPORTS(app);
bool HostInFront() { std::lock_guard<std::mutex> hold(g_lock); return g_front && g_window; }
static void* Report(void*) { for (int before = 0;; ) { sleep(5); const int f = g_frames; Log("frames: %d (%.1f a second)", f, (f - before) / 5.0); HostD3DReport(f - before); before = f; } }
static std::string Text(JNIEnv* e, jstring s) { const char* c = e->GetStringUTFChars(s, 0); std::string t = c; e->ReleaseStringUTFChars(s, c); return t; }
#define JAVA(type, name) extern "C" JNIEXPORT type JNICALL Java_nl_sasrt_GameActivity_##name
JAVA(void, start)(JNIEnv* e, jclass, jstring game, jstring save, jstring cache, jstring image, jstring, jstring options)
{
	Seconds(); g_gameFolder = Text(e, game); setenv("SASRT_SAVE", Text(e, save).c_str(), 1); const std::string log = g_gameFolder + "/run.log"; const int f = open(log.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0660); if (f >= 0) { g_logFile = f; dup2(f, 1); dup2(f, 2); }
	std::vector<std::string> arguments = { "-touch" }; std::istringstream all(Text(e, options)); for (std::string word; all >> word; ) { const size_t is = word.find('='); if (word[0] == '-') arguments.push_back(word); else if (is != std::string::npos) setenv(word.substr(0, is).c_str(), word.c_str() + is + 1, 1); }
	pthread_t t; pthread_create(&t, 0, Report, 0); StartGame(Text(e, image).c_str(), arguments);
}
JAVA(void, surface)(JNIEnv* e, jclass, jobject surface, jint width, jint height, jfloat)
{
	// (the old window is left as it is: DXVK may still hold a surface on it)
	ANativeWindow* const w = surface ? ANativeWindow_fromSurface(e, surface) : 0; { std::lock_guard<std::mutex> hold(g_lock); g_window = w; if (w) { g_windowWidth = width; g_windowHeight = height; } } g_come.notify_all(); Log("window %p, %dx%d", w, width, height);
}
JAVA(void, turned)(JNIEnv*, jclass, jint quarterTurns) { SetPictureTurns(quarterTurns); }
JAVA(jboolean, tilting)(JNIEnv*, jclass) { return SteersByTilting(); }
JAVA(void, active)(JNIEnv*, jclass, jboolean on) { { std::lock_guard<std::mutex> hold(g_lock); g_front = on; } g_come.notify_all(); }
JAVA(void, touch)(JNIEnv* e, jclass, jintArray v, jint n) { int all[40]; if (n > 10) n = 10; e->GetIntArrayRegion(v, 0, n * 4, all); HostTouch(all, n); }
JAVA(void, key)(JNIEnv*, jclass, jint code, jboolean down)
{
	const int escape = 0x01;
	if (code == escape && down) g_backKeyAt = Seconds();
	HostKey(code, down);
}
JAVA(void, pad)(JNIEnv*, jclass, jint i, jint buttons, jfloat lt, jfloat rt, jfloat lx, jfloat ly, jfloat rx, jfloat ry) { const float v[6] = { lt, rt, lx, ly, rx, ry }; HostPad(i, buttons, v); }
