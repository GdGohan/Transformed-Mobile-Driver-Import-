// More of the Windows interface the platform files use (included at the end of windows.h).
#pragma once
#define SM_CXSCREEN_X 0
#define SM_CYCAPTION 4
#define SM_CYMENU 15
#define SM_CXFRAME 32
#define SM_CYFRAME 33
#define FILE_ATTRIBUTE_SYSTEM 4
#define WM_COPYDATA 0x4A
#define WM_ENTERSIZEMOVE 0x231
#define WM_EXITSIZEMOVE 0x232
#define WM_TOUCH 0x240
#define WHITE_BRUSH 0
#define BLACK_BRUSH 4
#define VK_F10 0x79
#define VK_LCONTROL 0xA2
#define VK_RCONTROL 0xA3
#define VK_LMENU 0xA4
#define VK_RMENU 0xA5
#define SW_MINIMIZE 6
#define SWP_NOSENDCHANGING 0x400
#define SC_CLOSE 0xF060
#define QS_ALLINPUT 0x4FF
#define NORMAL_PRIORITY_CLASS 0x20
#define MAPVK_VK_TO_VSC 0
#define MAPVK_VSC_TO_VK 1
#define MAPVK_VK_TO_CHAR 2
#define MAPVK_VSC_TO_VK_EX 3
#define HTCLIENT 1
#define CS_DBLCLKS 8
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005u
#define ERROR_NOT_FOUND 1168L
#define HRESULT_FROM_WIN32(x) ((HRESULT)(x) <= 0 ? (HRESULT)(x) : (HRESULT)(((x) & 0xFFFF) | 0x80070000))
#define _WRITE_ABORT_MSG 1
#define _CALL_REPORTFAULT 2
enum FINDEX_INFO_LEVELS { FindExInfoStandard, FindExInfoBasic }; enum FINDEX_SEARCH_OPS { FindExSearchNameMatch };
DECLARE_HANDLE(HACCEL);
typedef struct tagCURSORINFO { DWORD cbSize, flags; HCURSOR hCursor; POINT ptScreenPos; } CURSORINFO, *PCURSORINFO;
typedef struct tagGUITHREADINFO { DWORD cbSize, flags; HWND hwndActive, hwndFocus, hwndCapture, hwndMenuOwner, hwndMoveSize, hwndCaret; RECT rcCaret; } GUITHREADINFO;
typedef struct tagCOPYDATASTRUCT { ULONG_PTR dwData; DWORD cbData; PVOID lpData; } COPYDATASTRUCT, *PCOPYDATASTRUCT;
typedef struct tagPAINTSTRUCT { HDC hdc; BOOL fErase; RECT rcPaint; BOOL fRestore, fIncUpdate; BYTE rgbReserved[32]; } PAINTSTRUCT, *LPPAINTSTRUCT;
typedef struct _STARTUPINFOA { DWORD cb; LPSTR lpReserved, lpDesktop, lpTitle; DWORD dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags; WORD wShowWindow, cbReserved2; LPBYTE lpReserved2; HANDLE hStdInput, hStdOutput, hStdError; } STARTUPINFOA, STARTUPINFO, *LPSTARTUPINFOA;
typedef struct _PROCESS_INFORMATION { HANDLE hProcess, hThread; DWORD dwProcessId, dwThreadId; } PROCESS_INFORMATION, *LPPROCESS_INFORMATION;
typedef void (*_invalid_parameter_handler)(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t);
extern "C" {
HKL GetKeyboardLayout(DWORD); UINT MapVirtualKeyA(UINT, UINT); UINT MapVirtualKeyExA(UINT, UINT, HKL); int ToAsciiEx(UINT, UINT, const BYTE*, LPWORD, UINT, HKL);
BOOL GetCursorInfo(PCURSORINFO); BOOL GetGUIThreadInfo(DWORD, GUITHREADINFO*); DWORD GetWindowThreadProcessId(HWND, LPDWORD); HWND WindowFromPoint(POINT); BOOL ScreenToClient(HWND, LPPOINT); BOOL ClientToScreen(HWND, LPPOINT);
HANDLE FindFirstFileExA(LPCSTR, FINDEX_INFO_LEVELS, LPVOID, FINDEX_SEARCH_OPS, LPVOID, DWORD); void RaiseException(DWORD, DWORD, DWORD, const ULONG_PTR*); BOOL IsProcessDPIAware();
HWND SetCapture(HWND); BOOL ReleaseCapture(); BOOL InvalidateRect(HWND, const RECT*, BOOL); HDC BeginPaint(HWND, LPPAINTSTRUCT); BOOL EndPaint(HWND, const PAINTSTRUCT*); int FillRect(HDC, const RECT*, HBRUSH); HGDIOBJ GetStockObject(int); COLORREF SetBkColor(HDC, COLORREF); COLORREF SetTextColor(HDC, COLORREF);
int TranslateAcceleratorA(HWND, HACCEL, LPMSG); BOOL CreateProcessA(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION);
BOOL QueryThreadCycleTime(HANDLE, ULONGLONG*); BOOL HeapValidate(HANDLE, DWORD, LPCVOID); DWORD GetProcessHeaps(DWORD, PHANDLE);
_invalid_parameter_handler _set_invalid_parameter_handler(_invalid_parameter_handler); int _vscprintf(const char*, va_list); unsigned int _set_abort_behavior(unsigned int, unsigned int);
}
#define PF_MMX_INSTRUCTIONS_AVAILABLE 3
#define PF_XMMI_INSTRUCTIONS_AVAILABLE 6
#define PF_XMMI64_INSTRUCTIONS_AVAILABLE 10
inline BOOL IsProcessorFeaturePresent(DWORD) { return 1; }  // (only asked for the sets that have a counterpart here)
