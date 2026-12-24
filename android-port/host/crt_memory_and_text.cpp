// The C library's functions for memory and text.
#include "crt.h"
#include <algorithm>
#include <stdlib.h>
#include <strings.h>
#include <time.h>

namespace
{
	// ---- memory

	gptr C_malloc(u32 size)
	{
		return G(low::Alloc(size));
	}

	gptr C_calloc(u32 count, u32 size)
	{
		const size_t total = size_t(count) * size;
		void* const memory = low::Alloc(total);
		if (memory)
		{
			memset(memory, 0, total);
		}
		return G(memory);
	}

	gptr C_memalign(u32 alignment, u32 size)
	{
		return G(low::Alloc(size, alignment));
	}

	void C_free(void* memory)
	{
		low::Free(memory);
	}

	gptr C_memcpy(void* to, const void* from, u32 size)
	{
		return G(memcpy(to, from, size));
	}

	gptr C_memmove(void* to, const void* from, u32 size)
	{
		return G(memmove(to, from, size));
	}

	gptr C_memset(void* to, i32 value, u32 size)
	{
		return G(memset(to, value, size));
	}

	// The compiler itself makes calls of these two, as it does for Apple's systems.
	void C_bzero(void* to, u32 size)
	{
		memset(to, 0, size);
	}

	void C_memset_pattern16(void* to, const void* pattern, u32 size)
	{
		const u32 kPatternSize = 16;
		for (u32 at = 0; at < size; at += kPatternSize)
		{
			memcpy(static_cast<char*>(to) + at, pattern, std::min(size - at, kPatternSize));
		}
	}

	int C_memcmp(const void* a, const void* b, u32 size)
	{
		return memcmp(a, b, size);
	}

	// ---- text

	u32 C_strlen(const char* text)
	{
		return u32(strlen(text));
	}

	u32 C_strnlen(const char* text, u32 most)
	{
		return u32(strnlen(text, most));
	}

	gptr C_strcpy(char* to, const char* from)
	{
		return G(strcpy(to, from));
	}

	gptr C_strncpy(char* to, const char* from, u32 size)
	{
		return G(strncpy(to, from, size));
	}

	gptr C_strcat(char* to, const char* more)
	{
		return G(strcat(to, more));
	}

	int C_strcmp(const char* a, const char* b)
	{
		return strcmp(a, b);
	}

	int C_strncmp(const char* a, const char* b, u32 most)
	{
		return strncmp(a, b, most);
	}

	int C_strcasecmp(const char* a, const char* b)
	{
		return strcasecmp(a, b);
	}

	int C_strncasecmp(const char* a, const char* b, u32 most)
	{
		return strncasecmp(a, b, most);
	}

	gptr C_strchr(const char* text, i32 letter)
	{
		return G(strchr(text, letter));
	}

	gptr C_strstr(const char* text, const char* wanted)
	{
		return G(strstr(text, wanted));
	}

	u32 C_strcspn(const char* text, const char* letters)
	{
		return u32(strcspn(text, letters));
	}

	// ---- numbers in text

	int C_atoi(const char* text)
	{
		return atoi(text);
	}

	double C_atof(const char* text)
	{
		return atof(text);
	}

	// end: where the game wants a 32-bit pointer to what follows the number, or 0.
	double C_strtod(const char* text, u32* end)
	{
		char* after;
		const double value = strtod(text, &after);
		if (end)
		{
			*end = G(after);
		}
		return value;
	}

	// The game's long has 32 bits: a higher number gives the highest, and one below 0 counts back from there.
	u32 C_strtoul(const char* text, u32* end, i32 base)
	{
		const u32 kHighest = 0xFFFFFFFF;
		char* after;
		const u64 value = strtoull(text, &after, base);
		if (end)
		{
			*end = G(after);
		}
		const bool isNegative = i64(value) < 0;
		return !isNegative && value > kHighest ? kHighest : u32(value);
	}

	// For the printf and scanf that are compiled with the game: numbers with a fraction come here.
	int h_FormatDouble(char* out, u32 size, const char* format, double value)
	{
		return snprintf(out, size, format, value);
	}

	double h_ParseDouble(const char* text, u32 length)
	{
		char copy[400];
		length = std::min(length, u32(sizeof copy - 1));
		memcpy(copy, text, length);
		copy[length] = 0;
		return strtod(copy, nullptr);
	}

	// ---- the rest

	gptr C_getenv(const char* name)
	{
		const char* const value = getenv(name);
		return value ? G(low::String(value)) : 0;
	}

	// Visual C++: milliseconds since the start.
	int C_clock()
	{
		timespec now;
		clock_gettime(CLOCK_MONOTONIC, &now);
		return int(now.tv_sec * 1000 + now.tv_nsec / 1000000);
	}

	void C_abort()
	{
		Fatal("the game called abort");
	}

	const Export crtMemoryAndText[] = {
		CRT_EXPORT(malloc),
		CRT_EXPORT(calloc),
		CRT_EXPORT(memalign),
		CRT_EXPORT(free),
		CRT_EXPORT(memcpy),
		CRT_EXPORT(memmove),
		CRT_EXPORT(memset),
		CRT_EXPORT(bzero),
		CRT_EXPORT(memset_pattern16),
		CRT_EXPORT(memcmp),
		CRT_EXPORT(strlen),
		CRT_EXPORT(strnlen),
		CRT_EXPORT(strcpy),
		CRT_EXPORT(strncpy),
		CRT_EXPORT(strcat),
		CRT_EXPORT(strcmp),
		CRT_EXPORT(strncmp),
		CRT_EXPORT(strcasecmp),
		CRT_EXPORT(strncasecmp),
		CRT_EXPORT(strchr),
		CRT_EXPORT(strstr),
		CRT_EXPORT(strcspn),
		CRT_EXPORT(atoi),
		CRT_EXPORT(atof),
		CRT_EXPORT(strtod),
		CRT_EXPORT(strtoul),
		{"_h_FormatDouble", (void*)&h_FormatDouble},
		{"_h_ParseDouble", (void*)&h_ParseDouble},
		CRT_EXPORT(getenv),
		CRT_EXPORT(clock),
		CRT_EXPORT(abort),
	};
	EXPORTS(crtMemoryAndText);
} // namespace
