// The parts of <windows.h> the game uses, for the 32-bit-pointer ARM64 ("guest") build. The types have the sizes and
// identities of the real x86 header (LONG is long, DWORD unsigned long). Functions are implemented by the host layer.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdarg.h>
#include <wchar.h>
#include "guiddef.h"
#define WINAPI
#define CALLBACK
#define APIENTRY
#define STDMETHODCALLTYPE
#define STDMETHODVCALLTYPE
#define STDAPICALLTYPE
#define WINAPIV
#define PASCAL
#define FAR
#define NEAR
#define IN
#define OUT
#define CONST const
#define CONST_VTBL const
#define VOID void
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define INFINITE 0xFFFFFFFFu
#define DECLSPEC_SELECTANY __attribute__((weak))
#define __MSABI_LONG(x) x
typedef int BOOL, INT, WINBOOL, INT32, *LPINT, *PINT; typedef BOOL* LPBOOL; typedef BOOL* PBOOL;
typedef unsigned int UINT, UINT32, *PUINT;
typedef long LONG, *PLONG, *LPLONG; typedef unsigned long ULONG, DWORD, *PULONG, *PDWORD, *LPDWORD, COLORREF, DWORD32, ULONG32;
typedef long HRESULT, SCODE, NTSTATUS;
typedef short SHORT, INT16; typedef unsigned short USHORT, WORD, UINT16, ATOM, *PWORD, *LPWORD, LANGID;
typedef char CHAR, *LPSTR, *PSTR; typedef const char *LPCSTR, *PCSTR; typedef signed char INT8;
typedef unsigned char BYTE, UCHAR, UINT8, BOOLEAN, *PBYTE, *LPBYTE;
typedef wchar_t WCHAR, *LPWSTR, *PWSTR, *LPOLESTR, OLECHAR, *BSTR; typedef const wchar_t *LPCWSTR, *PCWSTR, *LPCOLESTR;
typedef char TCHAR; typedef LPSTR LPTSTR; typedef LPCSTR LPCTSTR;
typedef long long LONGLONG, INT64, LONG64; typedef unsigned long long ULONGLONG, UINT64, DWORD64, DWORDLONG, ULONG64;
typedef float FLOAT; typedef double DOUBLE;
typedef void *PVOID, *LPVOID, *HANDLE, **PHANDLE, **LPHANDLE; typedef const void* LPCVOID;
typedef int INT_PTR; typedef unsigned int UINT_PTR; typedef long LONG_PTR; typedef unsigned long ULONG_PTR, DWORD_PTR, SIZE_T, *PDWORD_PTR, *PULONG_PTR; typedef long SSIZE_T;
typedef UINT_PTR WPARAM; typedef LONG_PTR LPARAM, LRESULT;
#define DECLARE_HANDLE(n) typedef struct n##__ { int unused; } *n
DECLARE_HANDLE(HWND); DECLARE_HANDLE(HINSTANCE); typedef HINSTANCE HMODULE; DECLARE_HANDLE(HDC); DECLARE_HANDLE(HMONITOR);
DECLARE_HANDLE(HICON); typedef HICON HCURSOR; DECLARE_HANDLE(HBRUSH); DECLARE_HANDLE(HMENU); DECLARE_HANDLE(HKEY); typedef HKEY* PHKEY;
DECLARE_HANDLE(HKL); DECLARE_HANDLE(HRAWINPUT); DECLARE_HANDLE(HHOOK); DECLARE_HANDLE(HBITMAP); DECLARE_HANDLE(HRGN);
typedef void* HGDIOBJ; typedef HANDLE HGLOBAL, HLOCAL; DECLARE_HANDLE(HRSRC);
typedef LRESULT (CALLBACK* WNDPROC)(HWND, UINT, WPARAM, LPARAM); typedef int (WINAPI* FARPROC)(); typedef int (WINAPI* PROC)();
typedef DWORD (WINAPI* LPTHREAD_START_ROUTINE)(LPVOID); typedef LPTHREAD_START_ROUTINE PTHREAD_START_ROUTINE;
#define INVALID_HANDLE_VALUE ((HANDLE)(LONG_PTR)-1)
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define INVALID_FILE_SIZE ((DWORD)0xFFFFFFFF)
#define INVALID_SET_FILE_POINTER ((DWORD)-1)
typedef struct tagPOINT { LONG x, y; } POINT, *PPOINT, *LPPOINT; typedef struct tagSIZE { LONG cx, cy; } SIZE, *PSIZE, *LPSIZE;
typedef struct tagRECT { LONG left, top, right, bottom; } RECT, *PRECT, *LPRECT; typedef const RECT* LPCRECT;
typedef union _LARGE_INTEGER { struct { DWORD LowPart; LONG HighPart; }; struct { DWORD LowPart; LONG HighPart; } u; LONGLONG QuadPart; } LARGE_INTEGER, *PLARGE_INTEGER;
typedef union _ULARGE_INTEGER { struct { DWORD LowPart, HighPart; }; struct { DWORD LowPart, HighPart; } u; ULONGLONG QuadPart; } ULARGE_INTEGER, *PULARGE_INTEGER;
typedef struct _LUID { DWORD LowPart; LONG HighPart; } LUID, *PLUID;
typedef struct _FILETIME { DWORD dwLowDateTime, dwHighDateTime; } FILETIME, *PFILETIME, *LPFILETIME;
typedef struct _SYSTEMTIME { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME, *PSYSTEMTIME, *LPSYSTEMTIME;
typedef struct _OVERLAPPED { ULONG_PTR Internal, InternalHigh; union { struct { DWORD Offset, OffsetHigh; }; PVOID Pointer; }; HANDLE hEvent; } OVERLAPPED, *LPOVERLAPPED;
typedef struct _SECURITY_ATTRIBUTES { DWORD nLength; LPVOID lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;
typedef struct _RTL_CRITICAL_SECTION { PVOID DebugInfo; LONG LockCount, RecursionCount; HANDLE OwningThread, LockSemaphore; ULONG_PTR SpinCount; } CRITICAL_SECTION, *PCRITICAL_SECTION, *LPCRITICAL_SECTION;
typedef struct tagMSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG, *LPMSG;
typedef struct tagWNDCLASSA { UINT style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; LPCSTR lpszMenuName, lpszClassName; } WNDCLASSA, WNDCLASS;
typedef struct tagWNDCLASSEXA { UINT cbSize, style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; LPCSTR lpszMenuName, lpszClassName; HICON hIconSm; } WNDCLASSEXA, WNDCLASSEX;
typedef struct tagPALETTEENTRY { BYTE peRed, peGreen, peBlue, peFlags; } PALETTEENTRY, *LPPALETTEENTRY;
typedef struct _RGNDATAHEADER { DWORD dwSize, iType, nCount, nRgnSize; RECT rcBound; } RGNDATAHEADER; typedef struct _RGNDATA { RGNDATAHEADER rdh; char Buffer[1]; } RGNDATA, *PRGNDATA, *LPRGNDATA;
typedef struct tagMONITORINFO { DWORD cbSize; RECT rcMonitor, rcWork; DWORD dwFlags; } MONITORINFO, *LPMONITORINFO;
typedef struct _SYSTEM_INFO { union { DWORD dwOemId; struct { WORD wProcessorArchitecture, wReserved; }; }; DWORD dwPageSize; LPVOID lpMinimumApplicationAddress, lpMaximumApplicationAddress; DWORD_PTR dwActiveProcessorMask; DWORD dwNumberOfProcessors, dwProcessorType, dwAllocationGranularity; WORD wProcessorLevel, wProcessorRevision; } SYSTEM_INFO, *LPSYSTEM_INFO;
typedef struct _MEMORYSTATUS { DWORD dwLength, dwMemoryLoad; SIZE_T dwTotalPhys, dwAvailPhys, dwTotalPageFile, dwAvailPageFile, dwTotalVirtual, dwAvailVirtual; } MEMORYSTATUS, *LPMEMORYSTATUS;
typedef struct _MEMORYSTATUSEX { DWORD dwLength, dwMemoryLoad; DWORDLONG ullTotalPhys, ullAvailPhys, ullTotalPageFile, ullAvailPageFile, ullTotalVirtual, ullAvailVirtual, ullAvailExtendedVirtual; } MEMORYSTATUSEX, *LPMEMORYSTATUSEX;
typedef struct _WIN32_FIND_DATAA { DWORD dwFileAttributes; FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime; DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1; CHAR cFileName[MAX_PATH]; CHAR cAlternateFileName[14]; } WIN32_FIND_DATAA, WIN32_FIND_DATA, *LPWIN32_FIND_DATAA;
#define S_OK ((HRESULT)0L)
#define S_FALSE ((HRESULT)1L)
#define NOERROR 0
#define E_FAIL ((HRESULT)0x80004005L)
#define E_INVALIDARG ((HRESULT)0x80070057L)
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#define E_NOTIMPL ((HRESULT)0x80004001L)
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define E_POINTER ((HRESULT)0x80004003L)
#define E_ACCESSDENIED ((HRESULT)0x80070005L)
#define E_ABORT ((HRESULT)0x80004004L)
#define E_PENDING ((HRESULT)0x8000000AL)
#define FAILED(hr) (((HRESULT)(hr)) < 0)
#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)
#define MAKE_HRESULT(s,f,c) ((HRESULT)(((unsigned long)(s)<<31)|((unsigned long)(f)<<16)|((unsigned long)(c))))
#define ERROR_SUCCESS 0L
#define NO_ERROR 0L
#define ERROR_FILE_NOT_FOUND 2L
#define ERROR_PATH_NOT_FOUND 3L
#define ERROR_ACCESS_DENIED 5L
#define ERROR_HANDLE_EOF 38L
#define ERROR_ALREADY_EXISTS 183L
#define ERROR_IO_PENDING 997L
#define ERROR_IO_INCOMPLETE 996L
#define ERROR_DEVICE_NOT_CONNECTED 1167L
#define WAIT_OBJECT_0 0u
#define WAIT_ABANDONED 0x80u
#define WAIT_TIMEOUT 258u
#define WAIT_FAILED 0xFFFFFFFFu
#define STATUS_PENDING ((NTSTATUS)0x103)
#define STILL_ACTIVE STATUS_PENDING
#define LOWORD(l) ((WORD)(((DWORD_PTR)(l)) & 0xffff))
#define HIWORD(l) ((WORD)((((DWORD_PTR)(l)) >> 16) & 0xffff))
#define LOBYTE(w) ((BYTE)(((DWORD_PTR)(w)) & 0xff))
#define HIBYTE(w) ((BYTE)((((DWORD_PTR)(w)) >> 8) & 0xff))
#define MAKEWORD(a,b) ((WORD)(((BYTE)(a))|((WORD)((BYTE)(b)))<<8))
#define MAKELONG(a,b) ((LONG)(((WORD)(a))|((DWORD)((WORD)(b)))<<16))
#define RGB(r,g,b) ((COLORREF)(((BYTE)(r)|((WORD)((BYTE)(g))<<8))|(((DWORD)(BYTE)(b))<<16)))
#define ARRAYSIZE(a) (sizeof(a)/sizeof((a)[0]))
#define ZeroMemory(d,n) memset((d),0,(n))
#define CopyMemory(d,s,n) memcpy((d),(s),(n))
#define FillMemory(d,n,v) memset((d),(v),(n))
#define UNREFERENCED_PARAMETER(p) (void)(p)
#define MAKEINTRESOURCEA(i) ((LPSTR)((ULONG_PTR)((WORD)(i))))
#define MAKEINTRESOURCE MAKEINTRESOURCEA
#define CONTAINING_RECORD(a,t,f) ((t*)((char*)(a)-offsetof(t,f)))
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define FILE_SHARE_DELETE 4
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define TRUNCATE_EXISTING 5
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define FILE_ATTRIBUTE_READONLY 1
#define FILE_ATTRIBUTE_HIDDEN 2
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_FLAG_OVERLAPPED 0x40000000
#define FILE_FLAG_NO_BUFFERING 0x20000000
#define FILE_FLAG_RANDOM_ACCESS 0x10000000
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000
#define FILE_FLAG_WRITE_THROUGH 0x80000000
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_DECOMMIT 0x4000
#define MEM_RELEASE 0x8000
#define MEM_TOP_DOWN 0x100000
#define PAGE_NOACCESS 1
#define PAGE_READONLY 2
#define PAGE_READWRITE 4
#define PAGE_WRITECOMBINE 0x400
#define HEAP_ZERO_MEMORY 8
#define CREATE_SUSPENDED 4
#define STACK_SIZE_PARAM_IS_A_RESERVATION 0x10000
#define THREAD_PRIORITY_IDLE (-15)
#define THREAD_PRIORITY_LOWEST (-2)
#define THREAD_PRIORITY_BELOW_NORMAL (-1)
#define THREAD_PRIORITY_NORMAL 0
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#define THREAD_PRIORITY_HIGHEST 2
#define THREAD_PRIORITY_TIME_CRITICAL 15
#define THREAD_PRIORITY_ERROR_RETURN 0x7fffffff
#define TLS_OUT_OF_INDEXES 0xFFFFFFFFu
#define EVENT_ALL_ACCESS 0x1F0003
#define SYNCHRONIZE 0x100000
#define DUPLICATE_SAME_ACCESS 2
extern "C" {
DWORD GetLastError(); void SetLastError(DWORD); DWORD GetTickCount(); ULONGLONG GetTickCount64(); void Sleep(DWORD); DWORD SleepEx(DWORD, BOOL); BOOL SwitchToThread();
BOOL QueryPerformanceCounter(LARGE_INTEGER*); BOOL QueryPerformanceFrequency(LARGE_INTEGER*);
HANDLE CreateEventA(LPSECURITY_ATTRIBUTES, BOOL, BOOL, LPCSTR); HANDLE CreateEventW(LPSECURITY_ATTRIBUTES, BOOL, BOOL, LPCWSTR); BOOL SetEvent(HANDLE); BOOL ResetEvent(HANDLE); BOOL PulseEvent(HANDLE);
HANDLE CreateSemaphoreA(LPSECURITY_ATTRIBUTES, LONG, LONG, LPCSTR); HANDLE CreateSemaphoreW(LPSECURITY_ATTRIBUTES, LONG, LONG, LPCWSTR); BOOL ReleaseSemaphore(HANDLE, LONG, LPLONG);
HANDLE CreateMutexA(LPSECURITY_ATTRIBUTES, BOOL, LPCSTR); BOOL ReleaseMutex(HANDLE);
DWORD WaitForSingleObject(HANDLE, DWORD); DWORD WaitForSingleObjectEx(HANDLE, DWORD, BOOL); DWORD WaitForMultipleObjects(DWORD, const HANDLE*, BOOL, DWORD); DWORD WaitForMultipleObjectsEx(DWORD, const HANDLE*, BOOL, DWORD, BOOL);
DWORD MsgWaitForMultipleObjects(DWORD, const HANDLE*, BOOL, DWORD, DWORD);
BOOL CloseHandle(HANDLE); BOOL DuplicateHandle(HANDLE, HANDLE, HANDLE, LPHANDLE, DWORD, BOOL, DWORD);
HANDLE CreateThread(LPSECURITY_ATTRIBUTES, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPDWORD); void ExitThread(DWORD); DWORD ResumeThread(HANDLE); DWORD SuspendThread(HANDLE); BOOL TerminateThread(HANDLE, DWORD);
BOOL GetExitCodeThread(HANDLE, LPDWORD); BOOL SetThreadPriority(HANDLE, int); int GetThreadPriority(HANDLE); BOOL SetThreadPriorityBoost(HANDLE, BOOL); DWORD_PTR SetThreadAffinityMask(HANDLE, DWORD_PTR); DWORD SetThreadIdealProcessor(HANDLE, DWORD);
HANDLE GetCurrentThread(); DWORD GetCurrentThreadId(); HANDLE GetCurrentProcess(); DWORD GetCurrentProcessId(); DWORD GetCurrentProcessorNumber(); BOOL SetPriorityClass(HANDLE, DWORD); BOOL GetProcessAffinityMask(HANDLE, PDWORD_PTR, PDWORD_PTR);
void ExitProcess(UINT); BOOL TerminateProcess(HANDLE, UINT);
void InitializeCriticalSection(LPCRITICAL_SECTION); BOOL InitializeCriticalSectionAndSpinCount(LPCRITICAL_SECTION, DWORD); void DeleteCriticalSection(LPCRITICAL_SECTION); void EnterCriticalSection(LPCRITICAL_SECTION); void LeaveCriticalSection(LPCRITICAL_SECTION); BOOL TryEnterCriticalSection(LPCRITICAL_SECTION);
DWORD TlsAlloc(); BOOL TlsFree(DWORD); LPVOID TlsGetValue(DWORD); BOOL TlsSetValue(DWORD, LPVOID);
LPVOID VirtualAlloc(LPVOID, SIZE_T, DWORD, DWORD); BOOL VirtualFree(LPVOID, SIZE_T, DWORD); HANDLE GetProcessHeap(); LPVOID HeapAlloc(HANDLE, DWORD, SIZE_T); BOOL HeapFree(HANDLE, DWORD, LPVOID); LPVOID HeapReAlloc(HANDLE, DWORD, LPVOID, SIZE_T); SIZE_T HeapSize(HANDLE, DWORD, LPCVOID);
HANDLE CreateFileA(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); HANDLE CreateFileW(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
BOOL ReadFile(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED); BOOL WriteFile(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED); BOOL GetOverlappedResult(HANDLE, LPOVERLAPPED, LPDWORD, BOOL); BOOL CancelIo(HANDLE);
DWORD SetFilePointer(HANDLE, LONG, PLONG, DWORD); BOOL SetFilePointerEx(HANDLE, LARGE_INTEGER, PLARGE_INTEGER, DWORD); DWORD GetFileSize(HANDLE, LPDWORD); BOOL GetFileSizeEx(HANDLE, PLARGE_INTEGER); BOOL FlushFileBuffers(HANDLE); BOOL SetEndOfFile(HANDLE);
DWORD GetFileAttributesA(LPCSTR); DWORD GetFileAttributesW(LPCWSTR); BOOL DeleteFileA(LPCSTR); BOOL DeleteFileW(LPCWSTR); BOOL MoveFileA(LPCSTR, LPCSTR); BOOL MoveFileExA(LPCSTR, LPCSTR, DWORD); BOOL CopyFileA(LPCSTR, LPCSTR, BOOL); BOOL CreateDirectoryA(LPCSTR, LPSECURITY_ATTRIBUTES); BOOL CreateDirectoryW(LPCWSTR, LPSECURITY_ATTRIBUTES);
HANDLE FindFirstFileA(LPCSTR, LPWIN32_FIND_DATAA); BOOL FindNextFileA(HANDLE, LPWIN32_FIND_DATAA); BOOL FindClose(HANDLE); DWORD GetCurrentDirectoryA(DWORD, LPSTR); BOOL SetCurrentDirectoryA(LPCSTR); DWORD GetFullPathNameA(LPCSTR, DWORD, LPSTR, LPSTR*); DWORD GetTempPathA(DWORD, LPSTR);
DWORD GetModuleFileNameA(HMODULE, LPSTR, DWORD); DWORD GetModuleFileNameW(HMODULE, LPWSTR, DWORD); HMODULE GetModuleHandleA(LPCSTR); HMODULE GetModuleHandleW(LPCWSTR); HMODULE LoadLibraryA(LPCSTR); HMODULE LoadLibraryW(LPCWSTR); BOOL FreeLibrary(HMODULE); FARPROC GetProcAddress(HMODULE, LPCSTR);
void GetSystemInfo(LPSYSTEM_INFO); void GlobalMemoryStatus(LPMEMORYSTATUS); BOOL GlobalMemoryStatusEx(LPMEMORYSTATUSEX); void GetSystemTime(LPSYSTEMTIME); void GetLocalTime(LPSYSTEMTIME); void GetSystemTimeAsFileTime(LPFILETIME); BOOL FileTimeToSystemTime(const FILETIME*, LPSYSTEMTIME); BOOL SystemTimeToFileTime(const SYSTEMTIME*, LPFILETIME); BOOL GetFileTime(HANDLE, LPFILETIME, LPFILETIME, LPFILETIME);
void OutputDebugStringA(LPCSTR); void OutputDebugStringW(LPCWSTR); BOOL IsDebuggerPresent(); void DebugBreak(); LPSTR GetCommandLineA(); LPWSTR GetCommandLineW(); DWORD GetEnvironmentVariableA(LPCSTR, LPSTR, DWORD); LANGID GetUserDefaultLangID(); LANGID GetUserDefaultUILanguage(); LANGID GetSystemDefaultLangID();
int MultiByteToWideChar(UINT, DWORD, LPCSTR, int, LPWSTR, int); int WideCharToMultiByte(UINT, DWORD, LPCWSTR, int, LPSTR, int, LPCSTR, LPBOOL);
int MessageBoxA(HWND, LPCSTR, LPCSTR, UINT); int MessageBoxW(HWND, LPCWSTR, LPCWSTR, UINT);
HWND CreateWindowExA(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID); BOOL DestroyWindow(HWND); BOOL ShowWindow(HWND, int); BOOL UpdateWindow(HWND); ATOM RegisterClassA(const WNDCLASSA*); ATOM RegisterClassExA(const WNDCLASSEXA*); BOOL UnregisterClassA(LPCSTR, HINSTANCE); LRESULT DefWindowProcA(HWND, UINT, WPARAM, LPARAM);
BOOL PeekMessageA(LPMSG, HWND, UINT, UINT, UINT); BOOL GetMessageA(LPMSG, HWND, UINT, UINT); BOOL TranslateMessage(const MSG*); LRESULT DispatchMessageA(const MSG*); void PostQuitMessage(int); BOOL PostMessageA(HWND, UINT, WPARAM, LPARAM); LRESULT SendMessageA(HWND, UINT, WPARAM, LPARAM);
BOOL GetClientRect(HWND, LPRECT); BOOL GetWindowRect(HWND, LPRECT); BOOL AdjustWindowRect(LPRECT, DWORD, BOOL); BOOL AdjustWindowRectEx(LPRECT, DWORD, BOOL, DWORD); BOOL SetWindowPos(HWND, HWND, int, int, int, int, UINT); BOOL MoveWindow(HWND, int, int, int, int, BOOL); LONG GetWindowLongA(HWND, int); LONG SetWindowLongA(HWND, int, LONG); BOOL SetWindowTextA(HWND, LPCSTR);
HWND GetForegroundWindow(); BOOL SetForegroundWindow(HWND); HWND SetFocus(HWND); HWND GetFocus(); HWND GetActiveWindow(); HWND GetDesktopWindow(); BOOL IsIconic(HWND); int GetSystemMetrics(int); int ShowCursor(BOOL); HCURSOR SetCursor(HCURSOR); HCURSOR LoadCursorA(HINSTANCE, LPCSTR); HICON LoadIconA(HINSTANCE, LPCSTR); BOOL GetCursorPos(LPPOINT); BOOL SetCursorPos(int, int); BOOL ClipCursor(const RECT*); BOOL ScreenToClient(HWND, LPPOINT); BOOL ClientToScreen(HWND, LPPOINT); SHORT GetAsyncKeyState(int); SHORT GetKeyState(int);
HMONITOR MonitorFromWindow(HWND, DWORD); BOOL GetMonitorInfoA(HMONITOR, LPMONITORINFO); HDC GetDC(HWND); int ReleaseDC(HWND, HDC); BOOL SystemParametersInfoA(UINT, UINT, PVOID, UINT); BOOL SetProcessDPIAware();
HANDLE CreateWaitableTimerA(LPSECURITY_ATTRIBUTES, BOOL, LPCSTR); HANDLE CreateWaitableTimerExW(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD); BOOL SetWaitableTimer(HANDLE, const LARGE_INTEGER*, LONG, void*, LPVOID, BOOL); BOOL CancelWaitableTimer(HANDLE);
HRSRC FindResourceA(HMODULE, LPCSTR, LPCSTR); HGLOBAL LoadResource(HMODULE, HRSRC); LPVOID LockResource(HGLOBAL); DWORD SizeofResource(HMODULE, HRSRC);
HRESULT SHGetFolderPathA(HWND, int, HANDLE, DWORD, LPSTR); HRESULT SHGetFolderPathW(HWND, int, HANDLE, DWORD, LPWSTR); BOOL PathAppendA(LPSTR, LPCSTR); BOOL PathAppendW(LPWSTR, LPCWSTR); BOOL PathFileExistsW(LPCWSTR);
BOOL GetUserNameA(LPSTR, LPDWORD); DWORD GetEnvironmentVariableW(LPCWSTR, LPWSTR, DWORD); BOOL GetVersionExA(struct _OSVERSIONINFOA*); BOOL RegisterTouchWindow(HWND, ULONG);
HICON LoadIconW(HINSTANCE, LPCWSTR); HRESULT CoInitialize(LPVOID); HRESULT CoInitializeEx(LPVOID, DWORD); void CoUninitialize(); HRESULT CoCreateInstance(REFCLSID, struct IUnknown*, DWORD, REFIID, LPVOID*); UINT timeBeginPeriod(UINT); UINT timeEndPeriod(UINT); DWORD timeGetTime();
}
#define MAKEINTRESOURCEW(i) ((LPWSTR)((ULONG_PTR)((WORD)(i))))
typedef struct _OSVERSIONINFOA { DWORD dwOSVersionInfoSize, dwMajorVersion, dwMinorVersion, dwBuildNumber, dwPlatformId; CHAR szCSDVersion[128]; } OSVERSIONINFOA, OSVERSIONINFO;
#define SM_DIGITIZER 94
#define TWF_FINETOUCH 1
#define TWF_WANTPALM 2
#define TOUCHEVENTF_MOVE 1
#define TOUCHEVENTF_DOWN 2
#define TOUCHEVENTF_UP 4
DECLARE_HANDLE(HTOUCHINPUT);
typedef struct tagTOUCHINPUT { LONG x, y; HANDLE hSource; DWORD dwID, dwFlags, dwMask, dwTime; ULONG_PTR dwExtraInfo; DWORD cxContact, cyContact; } TOUCHINPUT, *PTOUCHINPUT;
#define CSIDL_PERSONAL 5
#define CSIDL_MYDOCUMENTS 12
#define CSIDL_APPDATA 0x1A
#define CSIDL_FLAG_CREATE 0x8000
#define SHGFP_TYPE_CURRENT 0
#define RT_RCDATA MAKEINTRESOURCEA(10)
#define COINIT_MULTITHREADED 0
#define COINIT_APARTMENTTHREADED 2
#define CLSCTX_INPROC_SERVER 1
#define TIMER_ALL_ACCESS 0x1F0003
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 2
#include "win_macros.h"
#include "unknwn.h"
#include "win_extra.h"
