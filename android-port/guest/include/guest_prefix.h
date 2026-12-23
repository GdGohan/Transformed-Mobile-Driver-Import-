// Included before every guest file: the Microsoft runtime's extras.
#pragma once
#define SART_ANDROID 1
#define __forceinline inline __attribute__((always_inline))
#define __cdecl
#define __stdcall
#define __fastcall
#define __thiscall
// no structured exceptions: the guarded calls cannot fault here
#define __try
#define __except(x) if (false)
#define _TRUNCATE ((size_t)-1)
#define _countof(a) (sizeof(a)/sizeof((a)[0]))
#ifdef __cplusplus
#include <cmath>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <stddef.h>
#include <malloc.h>
#include <wchar.h>
typedef int errno_t;
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _snprintf snprintf
#define _vsnprintf vsnprintf
#define _finite(x) __builtin_isfinite(x)
#define _isnan(x) __builtin_isnan(x)
#define sscanf_s sscanf
#define strtok_s strtok_r
static inline int vsprintf_s(char* d, size_t n, const char* f, va_list a) { return vsnprintf(d, n, f, a); }
__attribute__((format(printf, 3, 4))) static inline int sprintf_s(char* d, size_t n, const char* f, ...) { va_list a; va_start(a, f); int r = vsnprintf(d, n, f, a); va_end(a); return r; }
template <size_t N> __attribute__((format(printf, 2, 3))) inline int sprintf_s(char (&d)[N], const char* f, ...) { va_list a; va_start(a, f); int r = vsnprintf(d, N, f, a); va_end(a); return r; }
__attribute__((format(printf, 4, 5))) static inline int _snprintf_s(char* d, size_t n, size_t c, const char* f, ...) { va_list a; va_start(a, f); int r = vsnprintf(d, c < n ? c + 1 : n, f, a); va_end(a); return r; }
template <size_t N> __attribute__((format(printf, 3, 4))) inline int _snprintf_s(char (&d)[N], size_t c, const char* f, ...) { va_list a; va_start(a, f); int r = vsnprintf(d, c < N ? c + 1 : N, f, a); va_end(a); return r; }
static inline errno_t strncpy_s(char* d, size_t n, const char* s, size_t c) { size_t l = strnlen(s, c); if (l >= n) l = n - 1; memcpy(d, s, l); d[l] = 0; return 0; }
template <size_t N> inline errno_t strncpy_s(char (&d)[N], const char* s, size_t c) { return strncpy_s(d, N, s, c); }
static inline errno_t strcpy_s(char* d, size_t n, const char* s) { return strncpy_s(d, n, s, _TRUNCATE); }
template <size_t N> inline errno_t strcpy_s(char (&d)[N], const char* s) { return strncpy_s(d, N, s, _TRUNCATE); }
static inline errno_t strncat_s(char* d, size_t n, const char* s, size_t c) { size_t l = strnlen(d, n); return strncpy_s(d + l, n - l, s, c); }
static inline errno_t strcat_s(char* d, size_t n, const char* s) { return strncat_s(d, n, s, _TRUNCATE); }
template <size_t N> inline errno_t strcat_s(char (&d)[N], const char* s) { return strncat_s(d, N, s, _TRUNCATE); }
static inline errno_t fopen_s(FILE** f, const char* n, const char* m) { *f = fopen(n, m); return *f ? 0 : 2; }
extern "C" FILE* _wfopen(const wchar_t*, const wchar_t*); extern "C" int _wcsicmp(const wchar_t*, const wchar_t*); extern "C" int swscanf_s(const wchar_t*, const wchar_t*, ...); extern "C" uintptr_t _beginthreadex(void*, unsigned, unsigned (*)(void*), void*, unsigned, unsigned*); extern "C" void _endthreadex(unsigned);
#define _fsopen(n, m, s) fopen(n, m)
#define _SH_DENYWR 0x20
#define _SH_DENYNO 0x40
static inline void* _aligned_malloc(size_t n, size_t a) { return memalign(a, n); }
static inline void _aligned_free(void* p) { free(p); }
static inline errno_t _itoa_s(int v, char* d, size_t n, int radix) { snprintf(d, n, radix == 16 ? "%x" : "%d", v); return 0; }
template <size_t N> inline errno_t _itoa_s(int v, char (&d)[N], int radix) { return _itoa_s(v, d, N, radix); }
#endif
#ifdef __cplusplus
extern "C" unsigned long long strtoull(const char*, char**, int);
inline unsigned long long _strtoui64(const char* s, char** end, int base) { return strtoull(s, end, base); }
#endif
