// C library functions of the game that go to Android's own, with sizes and longs of 32 bits.
#include "guest.h"
#include <map>
#include <math.h>
#include <mutex>
#include <stdlib.h>
#include <strings.h>
#include <time.h>
#include <malloc.h>
#include <zlib.h>
namespace
{
	gptr C_memcpy(void* d, const void* s, u32 n) { return G(memcpy(d, s, n)); } gptr C_memmove(void* d, const void* s, u32 n) { return G(memmove(d, s, n)); } gptr C_memset(void* d, i32 c, u32 n) { return G(memset(d, c, n)); } void C_bzero(void* d, u32 n) { memset(d, 0, n); }
	int C_memcmp(const void* a, const void* b, u32 n) { return memcmp(a, b, n); } void C_memset_pattern16(void* d, const void* p, u32 n) { for (u32 i = 0; i < n; i += 16) memcpy((char*)d + i, p, n - i < 16 ? n - i : 16); }
	int C_strncmp(const char* a, const char* b, u32 n) { return strncmp(a, b, n); } int C_strncasecmp(const char* a, const char* b, u32 n) { return strncasecmp(a, b, n); } gptr C_strncpy(char* d, const char* s, u32 n) { return G(strncpy(d, s, n)); } u32 C_strnlen(const char* s, u32 n) { return u32(strnlen(s, n)); }
	gptr C_strcat(char* d, const char* s) { return G(strcat(d, s)); } gptr C_strcpy(char* d, const char* s) { return G(strcpy(d, s)); } gptr C_strchr(const char* s, i32 c) { return G(strchr((char*)s, c)); } gptr C_strstr(const char* a, const char* b) { return G(strstr((char*)a, b)); } u32 C_strlen(const char* s) { return u32(strlen(s)); }
	int C_strcmp(const char* a, const char* b) { return strcmp(a, b); } int C_strcasecmp(const char* a, const char* b) { return strcasecmp(a, b); }
	double C_strtod(const char* s, u32* end) { char* e; const double v = strtod(s, &e); if (end) *end = G(e); return v; } u32 C_strtoul(const char* s, u32* end, i32 base) { char* e; const u64 v = strtoull(s, &e, base); if (end) *end = G(e); return i64(v) < 0 ? u32(v) : v > ~0u ? ~0u : u32(v); }
	int C_atoi(const char* s) { return atoi(s); } double C_atof(const char* s) { return atof(s); }
	gptr C_malloc(u32 n) { return G(low::Alloc(n)); } void C_free(void* p) { low::Free(p); } gptr C_calloc(u32 a, u32 b) { void* p = low::Alloc(size_t(a) * b); if (p) memset(p, 0, size_t(a) * b); return G(p); } gptr C_memalign(u32 a, u32 n) { return G(low::Alloc(n, a)); }
	void C_abort() { Fatal("the game called abort"); } int C_clock() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return int(t.tv_sec * 1000 + t.tv_nsec / 1000000); }  // Visual C++: milliseconds since the start
	gptr C_getenv(const char* n) { const char* v = getenv(n); return v ? G(low::String(v)) : 0; }
	double C_exp10(double x) { return pow(10.0, x); } struct D2 { double s, c; }; struct F2 { float s, c; }; D2 C_sincos(double x) { return { sin(x), cos(x) }; } F2 C_sincosf(float x) { return { sinf(x), cosf(x) }; }
	int h_FormatDouble(char* out, u32 size, const char* spec, double v) { return snprintf(out, size, spec, v); }
	double h_ParseDouble(const char* s, u32 n) { char t[400]; if (n > 399) n = 399; memcpy(t, s, n); t[n] = 0; return strtod(t, 0); }
	// files: the game holds a small block below 4 GB that names the host's FILE
	struct File { FILE* f; }; File* Wrap(FILE* f) { File* w = (File*)low::Alloc(sizeof(File)); w->f = f; return w; }
	gptr C_fopen(const char* n, const char* m) { const bool write = strpbrk(m, "wa+") != 0; FILE* f = fopen(HostPath(n, write).c_str(), m); return f ? G(Wrap(f)) : 0; }
	int C_fclose(File* w) { if (!w) return -1; const int r = fclose(w->f); low::Free(w); return r; } u32 C_fread(void* p, u32 a, u32 n, File* w) { return u32(fread(p, a, n, w->f)); } u32 C_fwrite(const void* p, u32 a, u32 n, File* w) { return u32(fwrite(p, a, n, w->f)); }
	int C_fseek(File* w, i32 o, i32 h) { return fseek(w->f, o, h); } i32 C_ftell(File* w) { return i32(ftell(w->f)); } int C_fflush(File* w) { return fflush(w ? w->f : 0); } int C_fputc(i32 c, File* w) { return fputc(c, w->f); } int C_fputs(const char* s, File* w) { return fputs(s, w->f); } int C_puts(const char* s) { return puts(s); }
	int C_setvbuf(File* w, char*, i32 mode, u32 size) { return setvbuf(w->f, 0, mode, size); } int C_remove(const char* n) { return remove(HostPath(n, true).c_str()); } int C_rename(const char* a, const char* b) { return rename(HostPath(a, true).c_str(), HostPath(b, true).c_str()); }
	// zlib: the game's z_stream has 32-bit pointers and longs; `state` names the host's stream
	struct Stream { u32 nextIn, availIn, totalIn, nextOut, availOut, totalOut, msg, state, alloc, release, opaque; i32 type; u32 adler, reserved; };
	int Zlib(Stream* g, int r) { z_stream* z = H<z_stream>(g->state); g->nextIn = G(z->next_in); g->availIn = z->avail_in; g->totalIn = u32(z->total_in); g->nextOut = G(z->next_out); g->availOut = z->avail_out; g->totalOut = u32(z->total_out); g->adler = u32(z->adler); g->msg = z->msg ? G(low::String(z->msg)) : 0; return r; }
	void Take(Stream* g) { z_stream* z = H<z_stream>(g->state); z->next_in = H<u8>(g->nextIn); z->avail_in = g->availIn; z->total_in = g->totalIn; z->next_out = H<u8>(g->nextOut); z->avail_out = g->availOut; z->total_out = g->totalOut; }
	int C_inflateInit(Stream* g, const char*, i32) { z_stream* z = (z_stream*)low::Alloc(sizeof(z_stream)); memset(z, 0, sizeof *z); g->state = G(z); g->totalIn = g->totalOut = 0; Take(g); return Zlib(g, inflateInit(z)); }
	int C_inflate(Stream* g, i32 flush) { if (!g->state) return Z_STREAM_ERROR; Take(g); return Zlib(g, inflate(H<z_stream>(g->state), flush)); }
	int C_inflateEnd(Stream* g) { if (!g->state) return Z_STREAM_ERROR; z_stream* z = H<z_stream>(g->state); const int r = inflateEnd(z); low::Free(z); g->state = 0; return r; }
	int C_uncompress(u8* d, u32* n, const u8* s, u32 m) { uLongf k = *n; const int r = uncompress(d, &k, s, m); *n = u32(k); return r; } int C_compress2(u8* d, u32* n, const u8* s, u32 m, i32 level) { uLongf k = *n; const int r = compress2(d, &k, s, m, level); *n = u32(k); return r; } int C_compress(u8* d, u32* n, const u8* s, u32 m) { return C_compress2(d, n, s, m, -1); }
	u32 C_compressBound(u32 n) { return u32(compressBound(n)); } u32 C_crc32(u32 c, const u8* p, u32 n) { return u32(crc32(c, p, n)); }
#define C(n) { "_" #n, (void*)&C_##n }
#define F1(n) { "_" #n, (void*)(float (*)(float))&n }
#define D1(n) { "_" #n, (void*)(double (*)(double))&n }
	const Export crt[] = { C(memcpy), C(memmove), C(memset), C(bzero), C(memcmp), C(memset_pattern16), C(strncmp), C(strncasecmp), C(strncpy), C(strnlen), C(strcat), C(strcpy), C(strchr), C(strstr), C(strlen), C(strcmp), C(strcasecmp), C(strtod), C(strtoul), C(atoi), C(atof), C(malloc), C(free), C(calloc), C(memalign), C(abort), C(clock), C(getenv),
		{ "___exp10", (void*)&C_exp10 }, { "___sincos_stret", (void*)&C_sincos }, { "___sincosf_stret", (void*)&C_sincosf }, { "_h_FormatDouble", (void*)&h_FormatDouble }, { "_h_ParseDouble", (void*)&h_ParseDouble }, C(fopen), C(fclose), C(fread), C(fwrite), C(fseek), C(ftell), C(fflush), C(fputc), C(fputs), C(puts), C(setvbuf), C(remove), C(rename),
		{ "_inflateInit_", (void*)&C_inflateInit }, C(inflate), C(inflateEnd), C(uncompress), C(compress), C(compress2), C(compressBound), C(crc32), F1(acosf), F1(asinf), F1(atanf), F1(cosf), F1(sinf), F1(tanf), F1(expf), F1(exp2f), D1(atan), D1(cos), D1(tan), D1(exp2), D1(log10),
		{ "_atan2", (void*)(double (*)(double, double))&atan2 }, { "_atan2f", (void*)(float (*)(float, float))&atan2f }, { "_fmod", (void*)(double (*)(double, double))&fmod }, { "_fmodf", (void*)(float (*)(float, float))&fmodf }, { "_pow", (void*)(double (*)(double, double))&pow }, { "_powf", (void*)(float (*)(float, float))&powf }, { "_ldexpf", (void*)(float (*)(float, int))&ldexpf }, { "_modff", (void*)(float (*)(float, float*))&modff } };
	EXPORTS(crt);
}
// the game's stdout and stderr are variables: each a pointer to such a block
void RegisterStreams() { static bool done; if (done) return; done = true; u32* v = (u32*)low::Alloc(8); v[0] = G(Wrap(stdout)); v[1] = G(Wrap(stderr)); static Export streams[2]; streams[0] = { "_stdout", v }; streams[1] = { "_stderr", v + 1 }; ExportList(streams, 2); }
