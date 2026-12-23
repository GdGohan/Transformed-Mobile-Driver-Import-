// What the shell program (main.cpp) and the app (app.cpp) share: the log, the crash report and starting the game.
#include "guest.h"
#include "loader.h"
#include "run.h"
#include <atomic>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>
void RegisterStreams();
int g_logFile = 1;
double Seconds() { static timespec s; timespec t; clock_gettime(CLOCK_MONOTONIC, &t); if (!s.tv_sec) s = t; return double(t.tv_sec - s.tv_sec) + double(t.tv_nsec - s.tv_nsec) / 1e9; }
void Log(const char* f, ...) { char t[4096]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); char line[4200]; const int n = snprintf(line, sizeof line, "%8.3f %5d  %s\n", Seconds(), gettid(), t); write(g_logFile, line, size_t(n)); }
void Fatal(const char* f, ...) { char t[4096]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); Log("STOPPED: %s", t); raise(SIGTRAP); _exit(3); }
static bool Readable(uintptr_t at) { static int p[2]; if (!p[1]) pipe(p); if (write(p[1], (void*)at, 8) != 8) return false; char t[8]; read(p[0], t, 8); return true; }
static void Crash(int signal, siginfo_t* info, void* context)
{
	static std::atomic<int> once; if (once++) { sleep(2); _exit(4); }
	const mcontext_t& m = ((ucontext_t*)context)->uc_mcontext; char n[600]; Log("CRASH: signal %d at address %p, code at %s", signal, info->si_addr, GuestSymbol(u32(m.pc), n, sizeof n)); Log("  called from %s", GuestSymbol(u32(m.regs[30]), n, sizeof n));
	for (int i = 0; i < 28; i += 7) Log("  x%-2d %llx %llx %llx %llx %llx %llx %llx", i, m.regs[i], m.regs[i + 1], m.regs[i + 2], m.regs[i + 3], m.regs[i + 4], m.regs[i + 5], m.regs[i + 6]);
	uintptr_t f = m.regs[29]; for (int i = 0; i < 40 && f && !(f & 7) && Readable(f); ++i) { const uintptr_t* p = (uintptr_t*)f; if (p[1] >> 32) { Log("  #%d host %p", i, (void*)p[1]); } else Log("  #%d %s", i, GuestSymbol(u32(p[1]), n, sizeof n)); if (p[0] <= f) break; f = p[0]; }
	if (g_constructor) Log("  last constructor: %s", GuestSymbol(g_constructor, n, sizeof n)); _exit(5);
}
int g_gameThread;  // the game's main thread
static void* Game(void*) { g_gameThread = gettid(); stack_t s = {}; s.ss_size = 256 << 10; s.ss_sp = malloc(s.ss_size); sigaltstack(&s, 0); RunGameConstructors(); g_constructor = 0; Log("constructors done"); const int r = RunGameMain(); Log("the game ended: %d", r); _exit(0); }
void StartGame(const char* image, const std::vector<std::string>& arguments)
{
	const char* save = getenv("SASRT_SAVE"); g_saveFolder = save ? save : g_gameFolder + "/save"; mkdir(g_saveFolder.c_str(), 0770); mkdir((g_saveFolder + "/../shaders").c_str(), 0770); setenv("SASRT_SAVE", g_saveFolder.c_str(), 1);
	g_commandLine = "sasrt"; for (const std::string& a : arguments) g_commandLine += " " + a; chdir(g_gameFolder.c_str());
	struct sigaction a = {}; a.sa_sigaction = Crash; a.sa_flags = SA_SIGINFO | SA_ONSTACK; for (int s : { SIGSEGV, SIGBUS, SIGILL, SIGTRAP, SIGFPE, SIGABRT }) sigaction(s, &a, 0); signal(SIGPIPE, SIG_IGN);
	RegisterStreams(); LoadGame(image, (std::string(image) + ".map").c_str()); unsigned long t; if (!RunGuestThread(Game, 0, 8 << 20, &t)) Fatal("no thread for the game");
}
