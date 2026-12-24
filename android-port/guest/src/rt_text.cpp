// The C library's text functions: printf, scanf and what is around them, strtok, rand and qsort. They are compiled with
// the game, because the host's functions with "..." expect their arguments in another layout.
//
// The formats are Visual C++'s: %I64d, %S, a long of 32 bits, %p in upper case. Numbers with a fraction go to the host,
// already apart from the rest of the text.
//
// Format and Scan are one long function each, in the steps that the comments name: all of them share the place in the
// format (f), the arguments and what was read so far.
#include <windows.h>

// Without this the compiler sees what a function does and puts a call to that same function in it.
#define NB __attribute__((no_builtin))

extern "C" int h_FormatDouble(char* out, unsigned size, const char* format, double value);
extern "C" double h_ParseDouble(const char* text, unsigned length);

namespace
{
	// what is in front of the letter of a %d or %s
	enum Size
	{
		kPlain,
		kShort, // h
		kByte,  // hh
		kLong,  // l and w: 32 bits like a plain one; for a text or a fraction it does make a difference
		k64Bits // ll, I64, j and q
	};

	// ---- printf

	// Where the text goes. Counts on when it is full, so that the whole length comes out.
	struct Out
	{
		char* d;
		size_t n, at;

		void Put(char c)
		{
			if (at + 1 < n)
			{
				d[at] = c;
			}
			++at;
		}

		void Fill(char c, int count)
		{
			while (count-- > 0)
			{
				Put(c);
			}
		}
	};

	NB void Field(Out& out, const char* text, int length, int width, bool isLeft, char pad)
	{
		if (!isLeft)
		{
			out.Fill(pad, width - length);
		}
		for (int i = 0; i < length; ++i)
		{
			out.Put(text[i]);
		}
		if (isLeft)
		{
			out.Fill(' ', width - length);
		}
	}

	const int kRoom = 80; // for one number: at most 60 digits, a sign and 0x
	const int kMostDigits = 60;
	const int kMostWidth = 300; // for a number with a fraction

	// Gives the length that the whole text has, also when it doesn't fit in the n bytes at d.
	int Format(char* d, size_t n, const char* f, va_list arguments, bool isWideFormat)
	{
		Out out = {d, n, 0};
		for (; *f; ++f)
		{
			if (*f != '%')
			{
				out.Put(*f);
				continue;
			}
			const char* const start = f++;

			// 1. the signs in front: - + space # 0
			bool left = false, plus = false, space = false, alt = false, zero = false;
			for (;; ++f)
			{
				if (*f == '-')
				{
					left = true;
				}
				else if (*f == '+')
				{
					plus = true;
				}
				else if (*f == ' ')
				{
					space = true;
				}
				else if (*f == '#')
				{
					alt = true;
				}
				else if (*f == '0')
				{
					zero = true;
				}
				else
				{
					break;
				}
			}

			// 2. the width, and the precision after a dot; * for one that is an argument
			int width = 0, precision = -1, size = kPlain;
			if (*f == '*')
			{
				width = va_arg(arguments, int);
				++f;
				if (width < 0)
				{
					left = true;
					width = -width;
				}
			}
			else
			{
				while (*f >= '0' && *f <= '9')
				{
					width = width * 10 + *f++ - '0';
				}
			}
			if (*f == '.')
			{
				++f;
				precision = 0;
				if (*f == '*')
				{
					precision = va_arg(arguments, int);
					++f;
				}
				else
				{
					while (*f >= '0' && *f <= '9')
					{
						precision = precision * 10 + *f++ - '0';
					}
				}
			}

			// 3. the size
			if (f[0] == 'I' && f[1] == '6' && f[2] == '4')
			{
				size = k64Bits;
				f += 3;
			}
			else if (f[0] == 'I' && f[1] == '3' && f[2] == '2')
			{
				f += 3;
			}
			else if (f[0] == 'l' && f[1] == 'l')
			{
				size = k64Bits;
				f += 2;
			}
			else if (*f == 'l' || *f == 'w')
			{
				size = kLong;
				++f;
			}
			else if (*f == 'j' || *f == 'q')
			{
				size = k64Bits;
				++f;
			}
			else if (*f == 'z' || *f == 't' || *f == 'L')
			{
				++f;
			}
			else if (f[0] == 'h' && f[1] == 'h')
			{
				size = kByte;
				f += 2;
			}
			else if (*f == 'h')
			{
				size = kShort;
				++f;
			}

			// 4. the letter that says what it is
			const char c = *f;
			if (!c)
			{
				break;
			}
			char buffer[kRoom];
			switch (c)
			{
			case 'd':
			case 'i':
			case 'u':
			case 'x':
			case 'X':
			case 'o':
			case 'p': // whole numbers
			{
				unsigned long long value;
				bool isNegative = false;
				if (c == 'p')
				{
					value = (unsigned)(uintptr_t)va_arg(arguments, void*);
					precision = 8;
				}
				else if (c == 'd' || c == 'i')
				{
					long long given = size == k64Bits ? va_arg(arguments, long long) : va_arg(arguments, int);
					if (size == kShort)
					{
						given = (short)given;
					}
					if (size == kByte)
					{
						given = (signed char)given;
					}
					isNegative = given < 0;
					value = isNegative ? 0 - (unsigned long long)given : given;
				}
				else
				{
					value = size == k64Bits ? va_arg(arguments, unsigned long long) : va_arg(arguments, unsigned);
					if (size == kShort)
					{
						value = (unsigned short)value;
					}
					if (size == kByte)
					{
						value = (unsigned char)value;
					}
				}

				// written from the back
				const unsigned base = c == 'x' || c == 'X' || c == 'p' ? 16 : c == 'o' ? 8 : 10;
				const char* digits = c == 'x' ? "0123456789abcdef" : "0123456789ABCDEF";
				char* start = buffer + sizeof buffer;
				int length = 0;
				const bool isNonzero = value != 0;
				while (value)
				{
					*--start = digits[value % base];
					value /= base;
					++length;
				}

				int wanted = precision < 0 ? 1 : precision;
				if (wanted > kMostDigits)
				{
					wanted = kMostDigits;
				}
				const bool hasSign = isNegative || ((c == 'd' || c == 'i') && (plus || space));
				const bool hasPrefix = alt && base == 16 && isNonzero && c != 'p';
				if (zero && !left && precision < 0)
				{
					int room = width - hasSign - (hasPrefix ? 2 : 0);
					if (room > kMostDigits)
					{
						room = kMostDigits;
					}
					if (room > wanted)
					{
						wanted = room;
					}
				}
				while (length < wanted)
				{
					*--start = '0';
					++length;
				}
				if (hasPrefix)
				{
					*--start = c;
					*--start = '0';
					length += 2;
				}
				if (hasSign)
				{
					*--start = isNegative ? '-' : plus ? '+' : ' ';
					++length;
				}
				Field(out, start, length, width, left, ' ');
				break;
			}
			case 'f':
			case 'F':
			case 'e':
			case 'E':
			case 'g':
			case 'G':
			case 'a':
			case 'A': // numbers with a fraction: the host gets a format of its own, made again from the parts
			{
				char format[40];
				int k = 0;
				format[k++] = '%';
				if (left)
				{
					format[k++] = '-';
				}
				if (plus)
				{
					format[k++] = '+';
				}
				if (space)
				{
					format[k++] = ' ';
				}
				if (alt)
				{
					format[k++] = '#';
				}
				if (zero)
				{
					format[k++] = '0';
				}
				k += snprintf(format + k, 12, "%u", width > kMostWidth ? kMostWidth : width);
				if (k && width == 0)
				{
					--k;
				}
				if (precision >= 0)
				{
					format[k++] = '.';
					k += snprintf(format + k, 12, "%u", precision > kMostDigits ? kMostDigits : precision);
				}
				format[k++] = c;
				format[k] = 0;
				char text[kMostWidth + 120];
				const int length = h_FormatDouble(text, sizeof text, format, va_arg(arguments, double));
				Field(out, text, length, 0, false, ' ');
				break;
			}
			case 'c':
			case 'C':
				buffer[0] = (char)va_arg(arguments, int);
				Field(out, buffer, 1, width, left, ' ');
				break;
			case 's':
			case 'S': // text. %s is one of the format's own kind and %S one of the other, %ls is always a wide one
				if ((c == 'S') != (size == kLong) != isWideFormat && !(isWideFormat && size == kLong))
				{
					const wchar_t* text = va_arg(arguments, const wchar_t*);
					if (!text)
					{
						text = L"(null)";
					}
					int length = 0;
					while ((precision < 0 || length < precision) && text[length])
					{
						++length;
					}
					if (!left)
					{
						out.Fill(' ', width - length);
					}
					for (int i = 0; i < length; ++i)
					{
						out.Put(text[i] < 256 ? (char)text[i] : '?');
					}
					if (left)
					{
						out.Fill(' ', width - length);
					}
				}
				else if (isWideFormat && size == kLong)
				{
					const wchar_t* text = va_arg(arguments, const wchar_t*);
					int length = 0;
					while (text && text[length])
					{
						++length;
					}
					out.Fill(' ', width - length);
					for (int i = 0; i < length; ++i)
					{
						out.Put((char)text[i]);
					}
				}
				else
				{
					const char* text = va_arg(arguments, const char*);
					if (!text)
					{
						text = "(null)";
					}
					int length = 0;
					while ((precision < 0 || length < precision) && text[length])
					{
						++length;
					}
					Field(out, text, length, width, left, zero ? '0' : ' ');
				}
				break;
			case 'n':
				*va_arg(arguments, int*) = (int)out.at;
				break;
			case '%':
				out.Put('%');
				break;
			default: // not known: as it is written
				for (const char* p = start; p <= f; ++p)
				{
					out.Put(*p);
				}
			}
		}
		if (n)
		{
			d[out.at < n ? out.at : n - 1] = 0;
		}
		return (int)out.at;
	}

	NB void Narrow(char* to, size_t size, const wchar_t* from)
	{
		size_t i = 0;
		for (; from[i] && i + 1 < size; ++i)
		{
			to[i] = from[i] < 256 ? (char)from[i] : '?';
		}
		to[i] = 0;
	}

	// ---- scanf

	bool Space(char c)
	{
		return c == ' ' || (c >= 9 && c <= 13);
	}

	bool IsDigit(char c)
	{
		return c >= '0' && c <= '9';
	}

	const int kNoLimit = 1000;
	const int kSmall = 32; // the bit that makes a small letter of a capital

	// s is the place in the text. Gives how many values were filled in; -1 when the text ended before the first.
	NB int Scan(const char* s, const char* f, va_list arguments)
	{
		const char* const begin = s;
		int done = 0;
		for (; *f; ++f)
		{
			if (Space(*f))
			{
				while (Space(*s))
				{
					++s;
				}
				continue;
			}
			if (*f != '%')
			{
				if (*s != *f)
				{
					return done ? done : *s ? 0 : -1;
				}
				++s;
				continue;
			}
			++f;
			if (*f == '%')
			{
				while (Space(*s))
				{
					++s;
				}
				if (*s != '%')
				{
					return done;
				}
				++s;
				continue;
			}

			// 1. * for a value that isn't wanted, the width, the size
			bool isSkipped = false;
			if (*f == '*')
			{
				isSkipped = true;
				++f;
			}
			int width = 0, size = kPlain;
			while (IsDigit(*f))
			{
				width = width * 10 + *f++ - '0';
			}
			if (f[0] == 'I' && f[1] == '6' && f[2] == '4')
			{
				size = k64Bits;
				f += 3;
			}
			else if (f[0] == 'l' && f[1] == 'l')
			{
				size = k64Bits;
				f += 2;
			}
			else if (*f == 'l')
			{
				size = kLong;
				++f;
			}
			else if (f[0] == 'h' && f[1] == 'h')
			{
				size = kByte;
				f += 2;
			}
			else if (*f == 'h')
			{
				size = kShort;
				++f;
			}

			// 2. the letter that says what it is
			const char c = *f;
			if (c == 'n')
			{
				*va_arg(arguments, int*) = (int)(s - begin);
				continue;
			}
			if (c != 'c' && c != '[')
			{
				while (Space(*s))
				{
					++s;
				}
			}
			if (!*s)
			{
				return done ? done : -1;
			}
			if (c == 'd' || c == 'i' || c == 'u' || c == 'x' || c == 'X' || c == 'o') // whole numbers
			{
				const char* const from = s;
				const char* const end = s + (width ? width : kNoLimit);
				bool isNegative = false;
				if (*s == '-' || *s == '+')
				{
					isNegative = *s++ == '-';
				}
				unsigned base = c == 'x' || c == 'X' ? 16 : c == 'o' ? 8 : 10;
				if ((base == 16 || c == 'i') && s[0] == '0' && (s[1] | kSmall) == 'x')
				{
					s += 2;
					base = 16;
				}
				else if (c == 'i' && *s == '0')
				{
					base = 8;
				}

				unsigned long long value = 0;
				int digits = 0;
				for (; s < end; ++s, ++digits)
				{
					unsigned digit = *s >= '0' && *s <= '9'                         ? *s - '0'
									 : (*s | kSmall) >= 'a' && (*s | kSmall) <= 'f' ? (*s | kSmall) - 'a' + 10
																					: 99;
					if (digit >= base)
					{
						break;
					}
					value = value * base + digit;
				}
				if (!digits)
				{
					s = from;
					return done;
				}
				if (isNegative)
				{
					value = 0 - value;
				}
				if (!isSkipped)
				{
					if (size == k64Bits)
					{
						*va_arg(arguments, unsigned long long*) = value;
					}
					else if (size == kShort)
					{
						*va_arg(arguments, unsigned short*) = (unsigned short)value;
					}
					else if (size == kByte)
					{
						*va_arg(arguments, unsigned char*) = (unsigned char)value;
					}
					else
					{
						*va_arg(arguments, unsigned*) = (unsigned)value;
					}
					++done;
				}
			}
			else if (c == 'f' || c == 'g' || c == 'e' || c == 'G' || c == 'E') // numbers with a fraction
			{
				const char* const from = s;
				const char* const end = s + (width ? width : kNoLimit);
				int digits = 0;
				if (*s == '-' || *s == '+')
				{
					++s;
				}
				while (s < end && IsDigit(*s))
				{
					++s, ++digits;
				}
				if (s < end && *s == '.')
				{
					++s;
					while (s < end && IsDigit(*s))
					{
						++s, ++digits;
					}
				}
				if (!digits)
				{
					return done;
				}
				if (s < end && (*s | kSmall) == 'e')
				{
					const char* exponent = s + 1;
					if (*exponent == '-' || *exponent == '+')
					{
						++exponent;
					}
					if (IsDigit(*exponent))
					{
						while (exponent < end && IsDigit(*exponent))
						{
							++exponent;
						}
						s = exponent;
					}
				}
				const double value = h_ParseDouble(from, (unsigned)(s - from));
				if (!isSkipped)
				{
					if (size >= kLong)
					{
						*va_arg(arguments, double*) = value;
					}
					else
					{
						*va_arg(arguments, float*) = (float)value;
					}
					++done;
				}
			}
			else if (c == 's') // letters up to a space
			{
				char* to = isSkipped ? 0 : va_arg(arguments, char*);
				int length = 0;
				while (*s && !Space(*s) && (!width || length < width))
				{
					if (to)
					{
						to[length] = *s;
					}
					++length;
					++s;
				}
				if (to)
				{
					to[length] = 0;
					++done;
				}
			}
			else if (c == 'c') // as many letters as asked, spaces too, and without a zero behind them
			{
				char* to = isSkipped ? 0 : va_arg(arguments, char*);
				if (!width)
				{
					width = 1;
				}
				int length = 0;
				for (; length < width && *s; ++length, ++s)
				{
					if (to)
					{
						to[length] = *s;
					}
				}
				if (length < width)
				{
					return done;
				}
				if (to)
				{
					++done;
				}
			}
			else if (c == '[') // letters that are in a set, such as %[a-z], or that aren't: %[^,]
			{
				bool set[256] = {};
				++f;
				const bool isInverted = *f == '^';
				if (isInverted)
				{
					++f;
				}
				bool isFirst = true; // (a ] in front belongs to the set)
				for (; *f && (*f != ']' || isFirst); ++f, isFirst = false)
				{
					if (f[1] == '-' && f[2] && f[2] != ']')
					{
						for (int k = (unsigned char)f[0]; k <= (unsigned char)f[2]; ++k)
						{
							set[k] = true;
						}
						f += 2;
					}
					else
					{
						set[(unsigned char)*f] = true;
					}
				}
				char* to = isSkipped ? 0 : va_arg(arguments, char*);
				int length = 0;
				while (*s && set[(unsigned char)*s] != isInverted && (!width || length < width))
				{
					if (to)
					{
						to[length] = *s;
					}
					++length;
					++s;
				}
				if (!length)
				{
					return done;
				}
				if (to)
				{
					to[length] = 0;
					++done;
				}
			}
			else
			{
				return done;
			}
		}
		return done;
	}

	const size_t kNoSize = 0x7fffffff; // for the functions that don't know how much room there is
} // namespace

extern "C"
{
	// ---- printf and its kin

	int vsnprintf(char* to, size_t size, const char* format, va_list arguments)
	{
		return Format(to, size, format, arguments, false);
	}

	int vsprintf(char* to, const char* format, va_list arguments)
	{
		return Format(to, kNoSize, format, arguments, false);
	}

	int _vscprintf(const char* format, va_list arguments)
	{
		return Format(0, 0, format, arguments, false);
	}

	int snprintf(char* to, size_t size, const char* format, ...)
	{
		va_list arguments;
		va_start(arguments, format);
		int length = Format(to, size, format, arguments, false);
		va_end(arguments);
		return length;
	}

	int sprintf(char* to, const char* format, ...)
	{
		va_list arguments;
		va_start(arguments, format);
		int length = Format(to, kNoSize, format, arguments, false);
		va_end(arguments);
		return length;
	}

	int vfprintf(FILE* file, const char* format, va_list arguments)
	{
		char text[4096];
		int length = Format(text, sizeof text, format, arguments, false);
		fwrite(text, 1, strlen(text), file);
		return length;
	}

	NB int fprintf(FILE* file, const char* format, ...)
	{
		va_list arguments;
		va_start(arguments, format);
		int length = vfprintf(file, format, arguments);
		va_end(arguments);
		return length;
	}

	NB int printf(const char* format, ...)
	{
		va_list arguments;
		va_start(arguments, format);
		int length = vfprintf(stdout, format, arguments);
		va_end(arguments);
		return length;
	}

	NB int wprintf(const wchar_t* format, ...)
	{
		char narrow[1024];
		Narrow(narrow, sizeof narrow, format);
		char text[2048];
		va_list arguments;
		va_start(arguments, format);
		int length = Format(text, sizeof text, narrow, arguments, true);
		va_end(arguments);
		fwrite(text, 1, strlen(text), stdout);
		return length;
	}

	NB int swprintf(wchar_t* to, size_t size, const wchar_t* format, ...)
	{
		char narrow[1024];
		Narrow(narrow, sizeof narrow, format);
		char text[2048];
		va_list arguments;
		va_start(arguments, format);
		int length = Format(text, sizeof text, narrow, arguments, true);
		va_end(arguments);
		size_t i = 0;
		for (; text[i] && i + 1 < size; ++i)
		{
			to[i] = (unsigned char)text[i];
		}
		if (size)
		{
			to[i] = 0;
		}
		return length;
	}

	// ---- reading text

	int sscanf(const char* text, const char* format, ...)
	{
		va_list arguments;
		va_start(arguments, format);
		int count = Scan(text, format, arguments);
		va_end(arguments);
		return count;
	}

	NB char* strtok_r(char* s, const char* separators, char** next)
	{
		if (!s)
		{
			s = *next;
		}
		if (!s)
		{
			return 0;
		}
		while (*s && strchr(separators, *s))
		{
			++s;
		}
		if (!*s)
		{
			*next = 0;
			return 0;
		}
		char* const word = s;
		while (*s && !strchr(separators, *s))
		{
			++s;
		}
		if (*s)
		{
			*s = 0;
			*next = s + 1;
		}
		else
		{
			*next = 0;
		}
		return word;
	}

	char* strtok(char* s, const char* separators)
	{
		static thread_local char* save;
		return strtok_r(s, separators, &save);
	}

	// ---- wide text: a letter has 16 bits here, and 32 in Android's own functions

	NB size_t wcslen(const wchar_t* s)
	{
		size_t length = 0;
		while (s[length])
		{
			++length;
		}
		return length;
	}

	NB int _wcsicmp(const wchar_t* a, const wchar_t* b)
	{
		for (;; ++a, ++b)
		{
			int x = *a, y = *b;
			if (x >= 'A' && x <= 'Z')
			{
				x += 32;
			}
			if (y >= 'A' && y <= 'Z')
			{
				y += 32;
			}
			if (x != y)
			{
				return x - y;
			}
			if (!x)
			{
				return 0;
			}
		}
	}

	FILE* _wfopen(const wchar_t* name, const wchar_t* mode)
	{
		char narrowName[520], narrowMode[8];
		Narrow(narrowName, sizeof narrowName, name);
		Narrow(narrowMode, sizeof narrowMode, mode);
		return fopen(narrowName, narrowMode);
	}

	// ---- chance and order

	// Visual C++'s generator (the game divides by 32767). There too every thread has its own, which starts at 1.
	int rand()
	{
		static thread_local unsigned state;
		static thread_local bool seeded;
		if (!seeded)
		{
			seeded = true;
			state = 1;
		}
		state = state * 214013u + 2531011u;
		return state >> 16 & 0x7FFF;
	}

	// Heap sort: it has no worst case and needs no memory.
	NB void qsort(void* base, size_t count, size_t size, int (*compare)(const void*, const void*))
	{
		char* const items = (char*)base;
		auto swap = [=](size_t i, size_t j)
		{
			char *a = items + i * size, *b = items + j * size;
			for (size_t k = 0; k < size; ++k)
			{
				char kept = a[k];
				a[k] = b[k];
				b[k] = kept;
			}
		};
		// lets item i sink to its place in the heap of the first n: under a larger one, above two smaller ones
		auto sink = [=](size_t i, size_t n)
		{
			for (;;)
			{
				size_t child = 2 * i + 1;
				if (child >= n)
				{
					return;
				}
				if (child + 1 < n && compare(items + child * size, items + (child + 1) * size) < 0)
				{
					++child;
				}
				if (compare(items + i * size, items + child * size) >= 0)
				{
					return;
				}
				swap(i, child);
				i = child;
			}
		};
		if (count < 2)
		{
			return;
		}
		for (size_t i = count / 2; i-- > 0;)
		{
			sink(i, count);
		}
		// the largest to the back, each time
		for (size_t n = count - 1; n > 0; --n)
		{
			swap(0, n);
			sink(0, n);
		}
	}
}
