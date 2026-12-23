#pragma once
#include "xmmintrin.h"
#include "emmintrin.h"
static inline unsigned long long __rdtsc() { unsigned long long t; __asm__ volatile("mrs %0, cntvct_el0" : "=r"(t)); return t; }
#define _ReadWriteBarrier() __asm__ volatile("" ::: "memory")
#define _ReadBarrier _ReadWriteBarrier
#define _WriteBarrier _ReadWriteBarrier
#define __debugbreak() __builtin_trap()
static inline void __movsd(unsigned long* d, const unsigned long* s, size_t n) { for (size_t i = 0; i < n; ++i) d[i] = s[i]; }
static inline void __stosd(unsigned long* d, unsigned long v, size_t n) { for (size_t i = 0; i < n; ++i) d[i] = v; }
