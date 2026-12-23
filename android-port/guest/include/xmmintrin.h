// The SSE intrinsics the game uses, on NEON. __m128 keeps Visual C++'s union members (m128_f32, ...).
#pragma once
#include <arm_neon.h>
union alignas(16) __m128 { float m128_f32[4]; unsigned int m128_u32[4]; int m128_i32[4]; unsigned char m128_u8[16]; unsigned long long m128_u64[2]; float32x4_t v; };
union alignas(16) __m128i { signed char m128i_i8[16]; int m128i_i32[4]; unsigned int m128i_u32[4]; short m128i_i16[8]; unsigned char m128i_u8[16]; long long m128i_i64[2]; int32x4_t v; };
union __m64 { unsigned long long m64_u64; float m64_f32[2]; int m64_i32[2]; short m64_i16[4]; int16x4_t v; };
#define SLI static inline __attribute__((always_inline))
#define _MM_SHUFFLE(z,y,x,w) (((z)<<6)|((y)<<4)|((x)<<2)|(w))
SLI __m128 slv(float32x4_t v) { __m128 r; r.v = v; return r; }
SLI __m128 slu(uint32x4_t v) { return slv(vreinterpretq_f32_u32(v)); }
SLI uint32x4_t slb(__m128 a) { return vreinterpretq_u32_f32(a.v); }
SLI __m128i sli(int32x4_t v) { __m128i r; r.v = v; return r; }
SLI __m128 _mm_setzero_ps() { return slv(vdupq_n_f32(0)); }
SLI __m128 _mm_set1_ps(float f) { return slv(vdupq_n_f32(f)); }
#define _mm_set_ps1 _mm_set1_ps
SLI __m128 _mm_setr_ps(float a, float b, float c, float d) { float32x4_t v = { a, b, c, d }; return slv(v); }
SLI __m128 _mm_set_ps(float d, float c, float b, float a) { return _mm_setr_ps(a, b, c, d); }
SLI __m128 _mm_set_ss(float f) { return slv(vsetq_lane_f32(f, vdupq_n_f32(0), 0)); }
SLI __m128 _mm_load_ps(const float* p) { return slv(vld1q_f32(p)); }
SLI __m128 _mm_loadu_ps(const float* p) { return slv(vld1q_f32(p)); }
SLI __m128 _mm_load_ss(const float* p) { return _mm_set_ss(*p); }
SLI __m128 _mm_load1_ps(const float* p) { return slv(vld1q_dup_f32(p)); }
#define _mm_load_ps1 _mm_load1_ps
SLI void _mm_store_ps(float* p, __m128 a) { vst1q_f32(p, a.v); }
SLI void _mm_storeu_ps(float* p, __m128 a) { vst1q_f32(p, a.v); }
SLI void _mm_store_ss(float* p, __m128 a) { *p = vgetq_lane_f32(a.v, 0); }
SLI float _mm_cvtss_f32(__m128 a) { return vgetq_lane_f32(a.v, 0); }
SLI __m128 _mm_add_ps(__m128 a, __m128 b) { return slv(vaddq_f32(a.v, b.v)); }
SLI __m128 _mm_sub_ps(__m128 a, __m128 b) { return slv(vsubq_f32(a.v, b.v)); }
SLI __m128 _mm_mul_ps(__m128 a, __m128 b) { return slv(vmulq_f32(a.v, b.v)); }
SLI __m128 _mm_div_ps(__m128 a, __m128 b) { return slv(vdivq_f32(a.v, b.v)); }
// x86 min / max: the second operand when either is NaN or both are zero
SLI __m128 _mm_min_ps(__m128 a, __m128 b) { return slv(vbslq_f32(vcltq_f32(a.v, b.v), a.v, b.v)); }
SLI __m128 _mm_max_ps(__m128 a, __m128 b) { return slv(vbslq_f32(vcgtq_f32(a.v, b.v), a.v, b.v)); }
SLI __m128 slss(__m128 a, float f) { return slv(vsetq_lane_f32(f, a.v, 0)); }
#define SLF(x) vgetq_lane_f32((x).v, 0)
SLI __m128 _mm_add_ss(__m128 a, __m128 b) { return slss(a, SLF(a) + SLF(b)); }
SLI __m128 _mm_sub_ss(__m128 a, __m128 b) { return slss(a, SLF(a) - SLF(b)); }
SLI __m128 _mm_mul_ss(__m128 a, __m128 b) { return slss(a, SLF(a) * SLF(b)); }
SLI __m128 _mm_div_ss(__m128 a, __m128 b) { return slss(a, SLF(a) / SLF(b)); }
SLI __m128 _mm_sqrt_ps(__m128 a) { return slv(vsqrtq_f32(a.v)); }
SLI __m128 _mm_sqrt_ss(__m128 a) { return slss(a, __builtin_sqrtf(SLF(a))); }
// x86's estimates have 12 bits; the exact value (which keeps 0 -> infinity) is within that
SLI __m128 _mm_rsqrt_ps(__m128 a) { return slv(vdivq_f32(vdupq_n_f32(1), vsqrtq_f32(a.v))); }
SLI __m128 _mm_rsqrt_ss(__m128 a) { return slss(a, 1.0f / __builtin_sqrtf(SLF(a))); }
SLI __m128 _mm_rcp_ps(__m128 a) { return slv(vdivq_f32(vdupq_n_f32(1), a.v)); }
SLI __m128 _mm_rcp_ss(__m128 a) { return slss(a, 1.0f / SLF(a)); }
SLI __m128 _mm_and_ps(__m128 a, __m128 b) { return slu(vandq_u32(slb(a), slb(b))); }
SLI __m128 _mm_andnot_ps(__m128 a, __m128 b) { return slu(vbicq_u32(slb(b), slb(a))); }
SLI __m128 _mm_or_ps(__m128 a, __m128 b) { return slu(vorrq_u32(slb(a), slb(b))); }
SLI __m128 _mm_xor_ps(__m128 a, __m128 b) { return slu(veorq_u32(slb(a), slb(b))); }
SLI __m128 _mm_cmpeq_ps(__m128 a, __m128 b) { return slu(vceqq_f32(a.v, b.v)); }
SLI __m128 _mm_cmpneq_ps(__m128 a, __m128 b) { return slu(vmvnq_u32(vceqq_f32(a.v, b.v))); }
SLI __m128 _mm_cmplt_ps(__m128 a, __m128 b) { return slu(vcltq_f32(a.v, b.v)); }
SLI __m128 _mm_cmple_ps(__m128 a, __m128 b) { return slu(vcleq_f32(a.v, b.v)); }
SLI __m128 _mm_cmpgt_ps(__m128 a, __m128 b) { return slu(vcgtq_f32(a.v, b.v)); }
SLI __m128 _mm_cmpge_ps(__m128 a, __m128 b) { return slu(vcgeq_f32(a.v, b.v)); }
SLI __m128 _mm_cmplt_ss(__m128 a, __m128 b) { return slu(vsetq_lane_u32(SLF(a) < SLF(b) ? 0xFFFFFFFFu : 0u, slb(a), 0)); }
SLI __m128 _mm_move_ss(__m128 a, __m128 b) { return slss(a, SLF(b)); }
SLI int _mm_movemask_ps(__m128 a) { const int32x4_t s = { 0, 1, 2, 3 }; return (int)vaddvq_u32(vshlq_u32(vshrq_n_u32(slb(a), 31), s)); }
SLI __m128 _mm_unpacklo_ps(__m128 a, __m128 b) { return slv(vzip1q_f32(a.v, b.v)); }
SLI __m128 _mm_unpackhi_ps(__m128 a, __m128 b) { return slv(vzip2q_f32(a.v, b.v)); }
SLI __m128 _mm_movehl_ps(__m128 a, __m128 b) { return slv(vcombine_f32(vget_high_f32(b.v), vget_high_f32(a.v))); }
SLI __m128 _mm_movelh_ps(__m128 a, __m128 b) { return slv(vcombine_f32(vget_low_f32(a.v), vget_low_f32(b.v))); }
#define _mm_shuffle_ps(a,b,m) slv(__builtin_shufflevector((a).v, (b).v, (m)&3, ((m)>>2)&3, (((m)>>4)&3)+4, (((m)>>6)&3)+4))
#define _MM_TRANSPOSE4_PS(r0,r1,r2,r3) do { __m128 t0_ = _mm_unpacklo_ps(r0,r1), t1_ = _mm_unpackhi_ps(r0,r1), t2_ = _mm_unpacklo_ps(r2,r3), t3_ = _mm_unpackhi_ps(r2,r3); \
 (r0) = _mm_movelh_ps(t0_,t2_); (r1) = _mm_movehl_ps(t2_,t0_); (r2) = _mm_movelh_ps(t1_,t3_); (r3) = _mm_movehl_ps(t3_,t1_); } while (0)
SLI void _mm_pause() { __asm__ volatile("yield"); }
SLI void _mm_sfence() { __atomic_thread_fence(__ATOMIC_RELEASE); }
SLI void _mm_empty() {}
#define _MM_HINT_T0 1
#define _MM_HINT_NTA 0
#define _mm_prefetch(p,h) __builtin_prefetch((const void*)(p))
#include "emmintrin.h"
