// The Windows functions of user32 the game uses: one window that covers the screen, its messages, touches, keys and pads.
#include "guest.h"
#include <deque>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <strings.h>
#include <time.h>
ANativeWindow* g_window; int g_windowWidth = 1280, g_windowHeight = 720;
void HostKey(int scanCode, bool down); void HostTouch(const int* idXYFlags, int count);
namespace
{
	struct Message { u32 window, message, wParam; i32 lParam; u32 time; i32 x, y; };
	std::mutex g_lock; std::condition_variable g_come; std::deque<Message> g_queue; u32 g_proc; bool g_shown; u8 g_keys[256]; int g_cursor;
	struct Touch { i32 x, y; u32 source, id, flags, mask, time, extra, width, height; }; struct Touches { int count; Touch t[10]; }; Touches g_touches[64]; u32 g_nextTouch;
	u32 Milliseconds() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return u32(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
	i32 Send(u32 message, u32 w, i32 l) { return g_proc ? i32(((u64 (*)(u64, u32, u32, i32))(uintptr_t(g_proc)))(kWindowHandle, message, w, l)) : 0; }
	void Rect(i32* r) { r[0] = r[1] = 0; r[2] = g_windowWidth; r[3] = g_windowHeight; }
	i32 SizeParam() { return i32(u32(g_windowHeight) << 16 | u32(g_windowWidth)); }
	u32 U_RegisterClassA(const u32* c) { g_proc = c[1]; return 1; }
	gptr U_CreateWindowExA(u32, const char*, const char* title, u32, i32, i32, i32 w, i32 h) { Log("window \"%s\" %dx%d asked, %dx%d given", title, w, h, g_windowWidth, g_windowHeight); Send(1, 0, 0); return kWindowHandle; }
	int U_ShowWindow(u32, i32 how) { if (how && !g_shown) { g_shown = true; Send(0x1C, 1, 0); Send(6, 1, 0); Send(7, 0, 0); Send(5, 0, SizeParam()); } return 1; }
	int U_DestroyWindow(u32) { Send(2, 0, 0); return 1; }
	int U_PeekMessageA(Message* m, u32, u32, u32, u32 remove) { std::lock_guard<std::mutex> hold(g_lock); if (g_queue.empty()) return 0; *m = g_queue.front(); if (remove & 1) g_queue.pop_front(); return 1; }
	i32 U_DispatchMessageA(const Message* m) { return Send(m->message, m->wParam, m->lParam); }
	void U_PostQuitMessage(i32 code) { HostPostMessage(0x12, u32(code), 0); }
	u32 U_MsgWaitForMultipleObjects(u32, u32, u32, u32 ms, u32) { std::unique_lock<std::mutex> hold(g_lock); if (g_queue.empty()) g_come.wait_for(hold, std::chrono::milliseconds(ms), [] { return !g_queue.empty(); }); return g_queue.empty() ? 258 : 0; }
	int U_GetClientRect(u32, i32* r) { Rect(r); return 1; }
	int U_Same() { return 1; } gptr U_None() { return 0; } gptr U_Window() { return kWindowHandle; } gptr U_Handle() { return 0x20020; }
	i32 U_GetSystemMetrics(i32 what) { static const bool touch = strstr(g_commandLine.c_str(), "touch") != 0; return what == 0 ? g_windowWidth : what == 1 ? g_windowHeight : what == 94 ? touch ? 0xC1 : 0 : 0; }
	int U_GetCursorInfo(u32* c) { c[1] = 0; c[2] = 0; c[3] = 0; c[4] = 0; return 1; }
	int U_GetGUIThreadInfo(u32, u32* g) { memset(g + 1, 0, 44); g[2] = g[3] = kWindowHandle; return 1; }
	u32 U_GetWindowThreadProcessId(u32, u32* process) { if (process) *process = 1; return 1; }
	int U_ShowCursor(u32 show) { return show ? ++g_cursor : --g_cursor; }
	int U_MessageBoxA(u32, const char* text, const char* title, u32) { Log("message box: %s: %s", title ? title : "", text ? text : ""); return 1; }
	gptr U_BeginPaint(u32, u32* p) { memset(p, 0, 64); return 0; }
	int U_GetTouchInputInfo(u32 h, u32 count, Touch* out, i32) { std::lock_guard<std::mutex> hold(g_lock); const Touches& t = g_touches[(h >> 4) & 63]; if (h < 0x30000 || int(count) > t.count) return 0; memcpy(out, t.t, count * sizeof(Touch)); return 1; }
	u32 U_MapVirtualKeyA(u32, u32) { return 0; }
	struct Pad { u32 packet; u16 buttons; u8 lt, rt; int16_t lx, ly, rx, ry; bool there; u16 pressed; }; Pad g_pads[4];  // (pressed: also what went down and up again between two reads)
	u32 U_XInputGetState(u32 i, void* out) { static u32 asked; if (i < 4 && !(asked >> i & 1)) { asked |= 1u << i; Log("pad %u is read", i); } std::lock_guard<std::mutex> hold(g_lock); if (i > 3 || !g_pads[i].there) return 1167; memcpy(out, &g_pads[i], 16); ((u16*)out)[2] |= g_pads[i].pressed; g_pads[i].pressed = 0; return 0; }
	u32 U_XInputSetState(u32 i, void*) { return i < 4 && g_pads[i].there ? 0 : 1167; }
	int h_PadThere(u32 i) { std::lock_guard<std::mutex> hold(g_lock); return i < 4 && g_pads[i].there; }
	void h_KeyState(u8* keys) { std::lock_guard<std::mutex> hold(g_lock); memcpy(keys, g_keys, 256); }
#define U(n) { "_" #n, (void*)&U_##n }
#define SAME(n) { "_" #n, (void*)&U_Same }
#define NONE(n) { "_" #n, (void*)&U_None }
	const Export user[] = { U(RegisterClassA), U(CreateWindowExA), U(ShowWindow), U(DestroyWindow), U(PeekMessageA), U(DispatchMessageA), U(PostQuitMessage), U(MsgWaitForMultipleObjects), U(GetClientRect), { "_GetWindowRect", (void*)&U_GetClientRect }, U(GetSystemMetrics), U(GetCursorInfo), U(GetGUIThreadInfo), U(GetWindowThreadProcessId), U(ShowCursor), U(MessageBoxA), U(BeginPaint),
		U(GetTouchInputInfo), SAME(CloseTouchInputHandle), SAME(RegisterTouchWindow), U(MapVirtualKeyA), { "_MapVirtualKeyExA", (void*)&U_MapVirtualKeyA }, U(XInputGetState), U(XInputSetState), { "_h_KeyState", (void*)&h_KeyState }, { "_h_PadThere", (void*)&h_PadThere }, SAME(UpdateWindow), SAME(TranslateMessage), SAME(SetWindowPos), SAME(SetWindowTextA), SAME(ScreenToClient), SAME(ClientToScreen), SAME(EndPaint), SAME(FillRect), SAME(InvalidateRect), SAME(ReleaseCapture), SAME(ClipCursor), SAME(SetCursorPos), SAME(IsProcessDPIAware),
		NONE(DefWindowProcA), NONE(IsIconic), NONE(SetCapture), NONE(SetCursor), NONE(SetBkColor), NONE(SetTextColor), NONE(ToAsciiEx), NONE(TranslateAcceleratorA), { "_GetFocus", (void*)&U_Window }, { "_WindowFromPoint", (void*)&U_Window }, { "_LoadCursorA", (void*)&U_Handle }, { "_LoadIconA", (void*)&U_Handle }, { "_LoadIconW", (void*)&U_Handle }, { "_GetStockObject", (void*)&U_Handle }, { "_GetKeyboardLayout", (void*)&U_Handle } };
	EXPORTS(user);
}
void HostPostMessage(u32 message, u32 wParam, i32 lParam) { { std::lock_guard<std::mutex> hold(g_lock); g_queue.push_back({ kWindowHandle, message, wParam, lParam, Milliseconds(), 0, 0 }); } g_come.notify_all(); }
// (buttons below 0: the pad has gone)
void HostPad(int i, int buttons, const float* v)
{
	if (i < 0 || i > 3) return; auto stick = [](float x) { return int16_t(x < -1 ? -32767 : x > 1 ? 32767 : x * 32767); }; auto trigger = [](float x) { return u8(x < 0 ? 0 : x > 1 ? 255 : x * 255); };
	bool was; { std::lock_guard<std::mutex> hold(g_lock); was = g_pads[i].there; g_pads[i].there = buttons >= 0; } if (was != (buttons >= 0)) { Log("pad %d %s", i, was ? "gone" : "there"); HostPostMessage(0x219, 7, 0); }  // WM_DEVICECHANGE
	if (buttons < 0) buttons = 0; static const bool log = getenv("SASRT_PADLOG") != 0; if (log) Log("pad %d: buttons %x, %.2f %.2f, %.2f %.2f %.2f %.2f", i, buttons, v[0], v[1], v[2], v[3], v[4], v[5]);
	std::lock_guard<std::mutex> hold(g_lock); Pad& p = g_pads[i]; ++p.packet; p.buttons = u16(buttons); p.pressed |= p.buttons; p.lt = trigger(v[0]); p.rt = trigger(v[1]); p.lx = stick(v[2]); p.ly = stick(v[3]); p.rx = stick(v[4]); p.ry = stick(v[5]);
}
// a key by its DirectInput number (the PC's scan code)
void HostKey(int code, bool down) { std::lock_guard<std::mutex> hold(g_lock); g_keys[code & 255] = down ? 0x80 : 0; }
// the fingers of one change: id, x, y in the window's pixels, and TOUCHEVENTF_ flags for each
void HostTouch(const int* v, int count)
{
	if (count > 10) count = 10; u32 handle; { std::lock_guard<std::mutex> hold(g_lock); const u32 n = g_nextTouch++ & 63; Touches& t = g_touches[n]; t.count = count; for (int i = 0; i < count; ++i, v += 4) t.t[i] = { v[1] * 100, v[2] * 100, 1, u32(v[0]), u32(v[3]), 0, Milliseconds(), 0, 0, 0 }; handle = 0x30000 + n * 16; }
	HostPostMessage(0x240, u32(count), i32(handle));
}
