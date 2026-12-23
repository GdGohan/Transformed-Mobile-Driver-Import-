// A-suffix names as macros (CharacterSet is not set in the projects) and the interlocked operations.
#pragma once
#define CreateEvent CreateEventA
#define CreateSemaphore CreateSemaphoreA
#define CreateMutex CreateMutexA
#define CreateFile CreateFileA
#define OutputDebugString OutputDebugStringA
#define MessageBox MessageBoxA
#define DefWindowProc DefWindowProcA
#define PeekMessage PeekMessageA
#define DispatchMessage DispatchMessageA
#define GetModuleHandle GetModuleHandleA
#define LoadLibrary LoadLibraryA
#define GetModuleFileName GetModuleFileNameA
#define FindFirstFile FindFirstFileA
#define FindNextFile FindNextFileA
#define DeleteFile DeleteFileA
#define GetMonitorInfo GetMonitorInfoA
#define PostMessage PostMessageA
#define SendMessage SendMessageA
#define GetWindowLong GetWindowLongA
#define SetWindowLong SetWindowLongA
#define LoadCursor LoadCursorA
#define LoadIcon LoadIconA
#define RegisterClass RegisterClassA
#define SL_ILOCK(T, S) \
 inline T InterlockedIncrement##S(volatile T* p) { return __atomic_add_fetch(p, (T)1, __ATOMIC_SEQ_CST); } \
 inline T InterlockedDecrement##S(volatile T* p) { return __atomic_sub_fetch(p, (T)1, __ATOMIC_SEQ_CST); } \
 inline T InterlockedExchange##S(volatile T* p, T v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); } \
 inline T InterlockedExchangeAdd##S(volatile T* p, T v) { return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); } \
 inline T InterlockedOr##S(volatile T* p, T v) { return __atomic_fetch_or(p, v, __ATOMIC_SEQ_CST); } \
 inline T InterlockedAnd##S(volatile T* p, T v) { return __atomic_fetch_and(p, v, __ATOMIC_SEQ_CST); } \
 inline T InterlockedCompareExchange##S(volatile T* p, T v, T c) { __atomic_compare_exchange_n(p, &c, v, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); return c; }
extern "C" { SL_ILOCK(long, ) SL_ILOCK(long long, 64) }
inline void* InterlockedExchangePointer(void* volatile* p, void* v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
inline void* InterlockedCompareExchangePointer(void* volatile* p, void* v, void* c) { __atomic_compare_exchange_n(p, &c, v, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); return c; }
#define _InterlockedIncrement InterlockedIncrement
#define _InterlockedDecrement InterlockedDecrement
#define _InterlockedExchange InterlockedExchange
#define _InterlockedExchangeAdd InterlockedExchangeAdd
#define _InterlockedCompareExchange InterlockedCompareExchange
#define _InterlockedOr InterlockedOr
#define _InterlockedAnd InterlockedAnd
#define MemoryBarrier() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define YieldProcessor() __asm__ volatile("yield")
#define WM_NULL 0
#define WM_CREATE 1
#define WM_DESTROY 2
#define WM_MOVE 3
#define WM_SIZE 5
#define WM_ACTIVATE 6
#define WM_SETFOCUS 7
#define WM_KILLFOCUS 8
#define WM_PAINT 0xF
#define WM_CLOSE 0x10
#define WM_QUIT 0x12
#define WM_ERASEBKGND 0x14
#define WM_ACTIVATEAPP 0x1C
#define WM_SETCURSOR 0x20
#define WM_DISPLAYCHANGE 0x7E
#define WM_KEYDOWN 0x100
#define WM_KEYUP 0x101
#define WM_CHAR 0x102
#define WM_SYSKEYDOWN 0x104
#define WM_SYSKEYUP 0x105
#define WM_SYSCOMMAND 0x112
#define WM_MOUSEMOVE 0x200
#define WM_LBUTTONDOWN 0x201
#define WM_LBUTTONUP 0x202
#define WM_RBUTTONDOWN 0x204
#define WM_RBUTTONUP 0x205
#define WM_MBUTTONDOWN 0x207
#define WM_MBUTTONUP 0x208
#define WM_MOUSEWHEEL 0x20A
#define WM_DEVICECHANGE 0x219
#define WM_DPICHANGED 0x2E0
#define WM_USER 0x400
#define SC_SCREENSAVE 0xF140
#define SC_MONITORPOWER 0xF170
#define SC_KEYMENU 0xF100
#define WA_INACTIVE 0
#define PM_NOREMOVE 0
#define PM_REMOVE 1
#define WS_OVERLAPPED 0
#define WS_POPUP 0x80000000u
#define WS_VISIBLE 0x10000000
#define WS_CAPTION 0xC00000
#define WS_SYSMENU 0x80000
#define WS_THICKFRAME 0x40000
#define WS_MINIMIZEBOX 0x20000
#define WS_MAXIMIZEBOX 0x10000
#define WS_OVERLAPPEDWINDOW 0xCF0000
#define WS_EX_TOPMOST 8
#define WS_EX_APPWINDOW 0x40000
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define SW_HIDE 0
#define SW_SHOWNORMAL 1
#define SW_SHOW 5
#define SW_RESTORE 9
#define SWP_NOSIZE 1
#define SWP_NOMOVE 2
#define SWP_NOZORDER 4
#define SWP_NOACTIVATE 0x10
#define SWP_FRAMECHANGED 0x20
#define SWP_SHOWWINDOW 0x40
#define HWND_TOP ((HWND)0)
#define HWND_TOPMOST ((HWND)-1)
#define HWND_NOTOPMOST ((HWND)-2)
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define CW_USEDEFAULT ((int)0x80000000)
#define CS_VREDRAW 1
#define CS_HREDRAW 2
#define CS_OWNDC 0x20
#define CS_CLASSDC 0x40
#define IDC_ARROW MAKEINTRESOURCEA(32512)
#define IDI_APPLICATION MAKEINTRESOURCEA(32512)
#define MONITOR_DEFAULTTONEAREST 2
#define MONITOR_DEFAULTTOPRIMARY 1
#define SIZE_RESTORED 0
#define SIZE_MINIMIZED 1
#define SIZE_MAXIMIZED 2
#define MB_OK 0
#define MB_OKCANCEL 1
#define MB_YESNO 4
#define MB_ICONERROR 0x10
#define MB_ICONWARNING 0x30
#define MB_ICONINFORMATION 0x40
#define MB_TOPMOST 0x40000
#define CP_ACP 0
#define CP_UTF8 65001
#define LANG_ENGLISH 9
#define LANG_FRENCH 12
#define LANG_GERMAN 7
#define LANG_ITALIAN 16
#define LANG_SPANISH 10
#define PRIMARYLANGID(l) ((WORD)(l) & 0x3ff)
#define VK_BACK 8
#define VK_TAB 9
#define VK_RETURN 13
#define VK_SHIFT 16
#define VK_CONTROL 17
#define VK_MENU 18
#define VK_ESCAPE 27
#define VK_SPACE 32
#define VK_LEFT 37
#define VK_UP 38
#define VK_RIGHT 39
#define VK_DOWN 40
#define VK_F4 0x73
#define EXCEPTION_EXECUTE_HANDLER 1
#define EXCEPTION_CONTINUE_EXECUTION (-1)
#define EXCEPTION_CONTINUE_SEARCH 0
