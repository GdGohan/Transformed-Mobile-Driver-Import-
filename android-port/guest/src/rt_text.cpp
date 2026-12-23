// The C library's text functions with variable arguments: compiled with the game, because the host's have another
// argument layout. Formats as Visual C++ (%I64d, %S, 32-bit long, upper case %p). Numbers with a fraction go to the host.
#include <windows.h>
#define NB __attribute__((no_builtin))
extern "C" int h_FormatDouble(char* out, unsigned size, const char* spec, double value);
extern "C" double h_ParseDouble(const char* text, unsigned length);
namespace
{
	struct Out { char* d; size_t n, at; void Put(char c) { if (at + 1 < n) d[at] = c; ++at; } void Fill(char c, int k) { while (k-- > 0) Put(c); } };
	NB void Field(Out& o, const char* s, int len, int width, bool left, char pad)
	{
		if (!left) o.Fill(pad, width - len);
		for (int i = 0; i < len; ++i) o.Put(s[i]);
		if (left) o.Fill(' ', width - len);
	}
	int Format(char* d, size_t n, const char* f, va_list a, bool wideFormat)
	{
		Out o = { d, n, 0 };
		for (; *f; ++f)
		{
			if (*f != '%') { o.Put(*f); continue; }
			const char* const start = f++;
			bool left = false, plus = false, space = false, alt = false, zero = false;
			for (;; ++f) { if (*f == '-') left = true; else if (*f == '+') plus = true; else if (*f == ' ') space = true; else if (*f == '#') alt = true; else if (*f == '0') zero = true; else break; }
			int width = 0, prec = -1, size = 0;  // size: 1 h, 2 hh, 3 l, 4 64 bits
			if (*f == '*') { width = va_arg(a, int); ++f; if (width < 0) { left = true; width = -width; } } else while (*f >= '0' && *f <= '9') width = width * 10 + *f++ - '0';
			if (*f == '.') { ++f; prec = 0; if (*f == '*') { prec = va_arg(a, int); ++f; } else while (*f >= '0' && *f <= '9') prec = prec * 10 + *f++ - '0'; }
			if (f[0] == 'I' && f[1] == '6' && f[2] == '4') { size = 4; f += 3; } else if (f[0] == 'I' && f[1] == '3' && f[2] == '2') f += 3;
			else if (f[0] == 'l' && f[1] == 'l') { size = 4; f += 2; } else if (*f == 'l' || *f == 'w') { size = 3; ++f; } else if (*f == 'j' || *f == 'q') { size = 4; ++f; } else if (*f == 'z' || *f == 't' || *f == 'L') ++f;
			else if (f[0] == 'h' && f[1] == 'h') { size = 2; f += 2; } else if (*f == 'h') { size = 1; ++f; }
			const char c = *f; if (!c) break;
			char buf[80];
			switch (c)
			{
			case 'd': case 'i': case 'u': case 'x': case 'X': case 'o': case 'p':
			{
				unsigned long long v; bool neg = false;
				if (c == 'p') { v = (unsigned)(uintptr_t)va_arg(a, void*); prec = 8; }
				else if (c == 'd' || c == 'i') { long long s = size == 4 ? va_arg(a, long long) : va_arg(a, int); if (size == 1) s = (short)s; if (size == 2) s = (signed char)s; neg = s < 0; v = neg ? 0 - (unsigned long long)s : s; }
				else { v = size == 4 ? va_arg(a, unsigned long long) : va_arg(a, unsigned); if (size == 1) v = (unsigned short)v; if (size == 2) v = (unsigned char)v; }
				const unsigned base = c == 'x' || c == 'X' || c == 'p' ? 16 : c == 'o' ? 8 : 10; const char* digits = c == 'x' ? "0123456789abcdef" : "0123456789ABCDEF";
				char* p = buf + sizeof buf; int len = 0; const bool nonzero = v != 0;
				while (v) { *--p = digits[v % base]; v /= base; ++len; }
				int want = prec < 0 ? 1 : prec; if (want > 60) want = 60;
				const bool sign = neg || ((c == 'd' || c == 'i') && (plus || space)); const bool hex = alt && base == 16 && nonzero && c != 'p';
				if (zero && !left && prec < 0) { int w = width - sign - (hex ? 2 : 0); if (w > 60) w = 60; if (w > want) want = w; }
				while (len < want) { *--p = '0'; ++len; }
				if (hex) { *--p = c; *--p = '0'; len += 2; }
				if (sign) { *--p = neg ? '-' : plus ? '+' : ' '; ++len; }
				Field(o, p, len, width, left, ' '); break;
			}
			case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A':
			{
				char spec[40]; int k = 0; spec[k++] = '%'; if (left) spec[k++] = '-'; if (plus) spec[k++] = '+'; if (space) spec[k++] = ' '; if (alt) spec[k++] = '#'; if (zero) spec[k++] = '0';
				k += snprintf(spec + k, 12, "%u", width > 300 ? 300 : width); if (k && width == 0) --k;
				if (prec >= 0) { spec[k++] = '.'; k += snprintf(spec + k, 12, "%u", prec > 60 ? 60 : prec); }
				spec[k++] = c; spec[k] = 0;
				char big[420]; const int len = h_FormatDouble(big, sizeof big, spec, va_arg(a, double)); Field(o, big, len, 0, false, ' '); break;
			}
			case 'c': case 'C': buf[0] = (char)va_arg(a, int); Field(o, buf, 1, width, left, ' '); break;
			case 's': case 'S':
				if ((c == 'S') != (size == 3) != wideFormat && !(wideFormat && size == 3))
				{
					const wchar_t* w = va_arg(a, const wchar_t*); if (!w) w = L"(null)"; int len = 0; while ((prec < 0 || len < prec) && w[len]) ++len;
					if (!left) o.Fill(' ', width - len); for (int i = 0; i < len; ++i) o.Put(w[i] < 256 ? (char)w[i] : '?'); if (left) o.Fill(' ', width - len);
				}
				else if (wideFormat && size == 3) { const wchar_t* w = va_arg(a, const wchar_t*); int len = 0; while (w && w[len]) ++len; o.Fill(' ', width - len); for (int i = 0; i < len; ++i) o.Put((char)w[i]); }
				else { const char* s = va_arg(a, const char*); if (!s) s = "(null)"; int len = 0; while ((prec < 0 || len < prec) && s[len]) ++len; Field(o, s, len, width, left, zero ? '0' : ' '); }
				break;
			case 'n': *va_arg(a, int*) = (int)o.at; break;
			case '%': o.Put('%'); break;
			default: for (const char* p = start; p <= f; ++p) o.Put(*p);
			}
		}
		if (n) d[o.at < n ? o.at : n - 1] = 0;
		return (int)o.at;
	}
	NB void Narrow(char* d, size_t n, const wchar_t* w) { size_t i = 0; for (; w[i] && i + 1 < n; ++i) d[i] = w[i] < 256 ? (char)w[i] : '?'; d[i] = 0; }
	bool Space(char c) { return c == ' ' || (c >= 9 && c <= 13); }
	NB int Scan(const char* s, const char* f, va_list a)
	{
		const char* const begin = s; int done = 0;
		for (; *f; ++f)
		{
			if (Space(*f)) { while (Space(*s)) ++s; continue; }
			if (*f != '%') { if (*s != *f) return done ? done : *s ? 0 : -1; ++s; continue; }
			++f; if (*f == '%') { while (Space(*s)) ++s; if (*s != '%') return done; ++s; continue; }
			bool skip = false; if (*f == '*') { skip = true; ++f; }
			int width = 0, size = 0; while (*f >= '0' && *f <= '9') width = width * 10 + *f++ - '0';
			if (f[0] == 'I' && f[1] == '6' && f[2] == '4') { size = 4; f += 3; } else if (f[0] == 'l' && f[1] == 'l') { size = 4; f += 2; } else if (*f == 'l') { size = 3; ++f; } else if (f[0] == 'h' && f[1] == 'h') { size = 2; f += 2; } else if (*f == 'h') { size = 1; ++f; }
			const char c = *f; if (c == 'n') { *va_arg(a, int*) = (int)(s - begin); continue; }
			if (c != 'c' && c != '[') while (Space(*s)) ++s;
			if (!*s) return done ? done : -1;
			if (c == 'd' || c == 'i' || c == 'u' || c == 'x' || c == 'X' || c == 'o')
			{
				const char* const from = s; const char* const end = s + (width ? width : 1000); bool neg = false; if (*s == '-' || *s == '+') neg = *s++ == '-';
				unsigned base = c == 'x' || c == 'X' ? 16 : c == 'o' ? 8 : 10; if ((base == 16 || c == 'i') && s[0] == '0' && (s[1] | 32) == 'x') { s += 2; base = 16; } else if (c == 'i' && *s == '0') base = 8;
				unsigned long long v = 0; int digits = 0;
				for (; s < end; ++s, ++digits) { unsigned k = *s >= '0' && *s <= '9' ? *s - '0' : (*s | 32) >= 'a' && (*s | 32) <= 'f' ? (*s | 32) - 'a' + 10 : 99; if (k >= base) break; v = v * base + k; }
				if (!digits) { s = from; return done; } if (neg) v = 0 - v;
				if (!skip) { if (size == 4) *va_arg(a, unsigned long long*) = v; else if (size == 1) *va_arg(a, unsigned short*) = (unsigned short)v; else if (size == 2) *va_arg(a, unsigned char*) = (unsigned char)v; else *va_arg(a, unsigned*) = (unsigned)v; ++done; }
			}
			else if (c == 'f' || c == 'g' || c == 'e' || c == 'G' || c == 'E')
			{
				const char* const from = s; const char* const end = s + (width ? width : 1000); int digits = 0; if (*s == '-' || *s == '+') ++s;
				while (s < end && *s >= '0' && *s <= '9') ++s, ++digits; if (s < end && *s == '.') { ++s; while (s < end && *s >= '0' && *s <= '9') ++s, ++digits; }
				if (!digits) return done;
				if (s < end && (*s | 32) == 'e') { const char* e = s + 1; if (*e == '-' || *e == '+') ++e; if (*e >= '0' && *e <= '9') { while (e < end && *e >= '0' && *e <= '9') ++e; s = e; } }
				const double v = h_ParseDouble(from, (unsigned)(s - from)); if (!skip) { if (size >= 3) *va_arg(a, double*) = v; else *va_arg(a, float*) = (float)v; ++done; }
			}
			else if (c == 's') { char* d = skip ? 0 : va_arg(a, char*); int k = 0; while (*s && !Space(*s) && (!width || k < width)) { if (d) d[k] = *s; ++k; ++s; } if (d) { d[k] = 0; ++done; } }
			else if (c == 'c') { char* d = skip ? 0 : va_arg(a, char*); if (!width) width = 1; int k = 0; for (; k < width && *s; ++k, ++s) if (d) d[k] = *s; if (k < width) return done; if (d) ++done; }
			else if (c == '[')
			{
				bool set[256] = {}; ++f; const bool no = *f == '^'; if (no) ++f; bool first = true;
				for (; *f && (*f != ']' || first); ++f, first = false) { if (f[1] == '-' && f[2] && f[2] != ']') { for (int k = (unsigned char)f[0]; k <= (unsigned char)f[2]; ++k) set[k] = true; f += 2; } else set[(unsigned char)*f] = true; }
				char* d = skip ? 0 : va_arg(a, char*); int k = 0; while (*s && set[(unsigned char)*s] != no && (!width || k < width)) { if (d) d[k] = *s; ++k; ++s; } if (!k) return done; if (d) { d[k] = 0; ++done; }
			}
			else return done;
		}
		return done;
	}
}
extern "C" {
int vsnprintf(char* d, size_t n, const char* f, va_list a) { return Format(d, n, f, a, false); }
int vsprintf(char* d, const char* f, va_list a) { return Format(d, 0x7fffffff, f, a, false); }
int _vscprintf(const char* f, va_list a) { return Format(0, 0, f, a, false); }
int snprintf(char* d, size_t n, const char* f, ...) { va_list a; va_start(a, f); int r = Format(d, n, f, a, false); va_end(a); return r; }
int sprintf(char* d, const char* f, ...) { va_list a; va_start(a, f); int r = Format(d, 0x7fffffff, f, a, false); va_end(a); return r; }
int vfprintf(FILE* o, const char* f, va_list a) { char t[4096]; int r = Format(t, sizeof t, f, a, false); fwrite(t, 1, strlen(t), o); return r; }
NB int fprintf(FILE* o, const char* f, ...) { va_list a; va_start(a, f); int r = vfprintf(o, f, a); va_end(a); return r; }
NB int printf(const char* f, ...) { va_list a; va_start(a, f); int r = vfprintf(stdout, f, a); va_end(a); return r; }
NB int wprintf(const wchar_t* f, ...) { char n[1024]; Narrow(n, sizeof n, f); char t[2048]; va_list a; va_start(a, f); int r = Format(t, sizeof t, n, a, true); va_end(a); fwrite(t, 1, strlen(t), stdout); return r; }
NB int swprintf(wchar_t* d, size_t n, const wchar_t* f, ...) { char m[1024]; Narrow(m, sizeof m, f); char t[2048]; va_list a; va_start(a, f); int r = Format(t, sizeof t, m, a, true); va_end(a); size_t i = 0; for (; t[i] && i + 1 < n; ++i) d[i] = (unsigned char)t[i]; if (n) d[i] = 0; return r; }
int sscanf(const char* s, const char* f, ...) { va_list a; va_start(a, f); int r = Scan(s, f, a); va_end(a); return r; }
NB char* strtok_r(char* s, const char* sep, char** save)
{
	if (!s) s = *save; if (!s) return 0; while (*s && strchr(sep, *s)) ++s; if (!*s) { *save = 0; return 0; }
	char* const r = s; while (*s && !strchr(sep, *s)) ++s; if (*s) { *s = 0; *save = s + 1; } else *save = 0; return r;
}
char* strtok(char* s, const char* sep) { static thread_local char* save; return strtok_r(s, sep, &save); }
NB size_t wcslen(const wchar_t* s) { size_t n = 0; while (s[n]) ++n; return n; }
NB int _wcsicmp(const wchar_t* a, const wchar_t* b) { for (;; ++a, ++b) { int x = *a, y = *b; if (x >= 'A' && x <= 'Z') x += 32; if (y >= 'A' && y <= 'Z') y += 32; if (x != y) return x - y; if (!x) return 0; } }
FILE* _wfopen(const wchar_t* name, const wchar_t* mode) { char n[520], m[8]; Narrow(n, sizeof n, name); Narrow(m, sizeof m, mode); return fopen(n, m); }
// Visual C++'s generator (the game divides by 32767); its state is one per thread there too
int rand() { static thread_local unsigned state; static thread_local bool seeded; if (!seeded) { seeded = true; state = 1; } state = state * 214013u + 2531011u; return state >> 16 & 0x7FFF; }
NB void qsort(void* base, size_t count, size_t size, int (*cmp)(const void*, const void*))
{
	// heap sort: no worst case, no memory
	char* const b = (char*)base; auto swap = [=](size_t i, size_t j) { char *x = b + i * size, *y = b + j * size; for (size_t k = 0; k < size; ++k) { char t = x[k]; x[k] = y[k]; y[k] = t; } };
	auto down = [=](size_t i, size_t n) { for (;;) { size_t c = 2 * i + 1; if (c >= n) return; if (c + 1 < n && cmp(b + c * size, b + (c + 1) * size) < 0) ++c; if (cmp(b + i * size, b + c * size) >= 0) return; swap(i, c); i = c; } };
	if (count < 2) return; for (size_t i = count / 2; i-- > 0;) down(i, count); for (size_t n = count - 1; n > 0; --n) { swap(0, n); down(0, n); }
}
}
