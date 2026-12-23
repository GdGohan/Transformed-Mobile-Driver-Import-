#pragma once
#include "xmmintrin.h"
SLI __m128i _mm_setzero_si128() { return sli(vdupq_n_s32(0)); }
SLI __m128i _mm_set1_epi32(int a) { return sli(vdupq_n_s32(a)); }
SLI __m128i _mm_setr_epi32(int a, int b, int c, int d) { int32x4_t v = { a, b, c, d }; return sli(v); }
SLI __m128i _mm_set_epi32(int d, int c, int b, int a) { return _mm_setr_epi32(a, b, c, d); }
SLI __m128 _mm_castsi128_ps(__m128i a) { return slv(vreinterpretq_f32_s32(a.v)); }
SLI __m128i _mm_castps_si128(__m128 a) { return sli(vreinterpretq_s32_f32(a.v)); }
SLI __m128i _mm_and_si128(__m128i a, __m128i b) { return sli(vandq_s32(a.v, b.v)); }
SLI __m128i _mm_or_si128(__m128i a, __m128i b) { return sli(vorrq_s32(a.v, b.v)); }
SLI __m128i _mm_cmpeq_epi32(__m128i a, __m128i b) { return sli(vreinterpretq_s32_u32(vceqq_s32(a.v, b.v))); }
SLI __m128i _mm_add_epi32(__m128i a, __m128i b) { return sli(vaddq_s32(a.v, b.v)); }
SLI __m128 _mm_cvtepi32_ps(__m128i a) { return slv(vcvtq_f32_s32(a.v)); }
// out of range and NaN give 0x80000000 on x86, not NEON's saturation
SLI __m128i _mm_cvttps_epi32(__m128 a) { uint32x4_t ok = vandq_u32(vcgeq_f32(a.v, vdupq_n_f32(-2147483648.0f)), vcltq_f32(a.v, vdupq_n_f32(2147483648.0f))); return sli(vbslq_s32(ok, vcvtq_s32_f32(a.v), vdupq_n_s32((int)0x80000000))); }
SLI __m128i _mm_load_si128(const __m128i* p) { return *p; }
SLI void _mm_store_si128(__m128i* p, __m128i a) { *p = a; }
SLI __m128i _mm_loadl_epi64(const __m128i* p) { return sli(vreinterpretq_s32_s64(vcombine_s64(vld1_s64((const int64_t*)p), vdup_n_s64(0)))); }
SLI __m128i _mm_packus_epi16(__m128i a, __m128i b) { return sli(vreinterpretq_s32_u8(vcombine_u8(vqmovun_s16(vreinterpretq_s16_s32(a.v)), vqmovun_s16(vreinterpretq_s16_s32(b.v))))); }
SLI __m128i _mm_add_epi16(__m128i a, __m128i b) { return sli(vreinterpretq_s32_s16(vaddq_s16(vreinterpretq_s16_s32(a.v), vreinterpretq_s16_s32(b.v)))); }
SLI __m128i _mm_srai_epi16(__m128i a, int n) { return sli(vreinterpretq_s32_s16(vshlq_s16(vreinterpretq_s16_s32(a.v), vdupq_n_s16((short)-n)))); }
SLI int _mm_cvtsi128_si32(__m128i a) { return vgetq_lane_s32(a.v, 0); }
