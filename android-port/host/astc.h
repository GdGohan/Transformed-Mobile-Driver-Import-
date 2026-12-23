// DXT blocks as ASTC 4x4 blocks, for phone video chips, which know ASTC and not DXT. Both have two end colours and a weight for each
// of 16 pixels, so a block goes over as it is: DXT1 and an even alpha without loss that counts; an alpha that changes within a block
// (DXT2-5) gets 4 steps between its own least and most in place of 8, and end colours in 48 steps.
#pragma once
#include <algorithm>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
namespace astc {
	typedef uint8_t u8; typedef uint32_t u32; typedef uint64_t u64;
	struct Bits
	{
		u8 b[16] = {}; int at = 17;
		void Set(int i, int v) { if (v) b[i >> 3] |= u8(1 << (i & 7)); }
		void Put(u32 v, int n) { for (int i = 0; i < n; ++i) Set(at++, v >> i & 1); }              // the end colours, from bit 17 up
	};
	inline void UnpackTrits(int T, int* t)
	{
		int C; if ((T >> 2 & 7) == 7) { C = (T >> 5 & 7) << 2 | (T & 3); t[4] = t[3] = 2; } else { C = T & 31; if ((T >> 5 & 3) == 3) { t[4] = 2; t[3] = T >> 7 & 1; } else { t[4] = T >> 7 & 1; t[3] = T >> 5 & 3; } }
		if ((C & 3) == 3) { t[2] = 2; t[1] = C >> 4 & 1; t[0] = (C >> 3 & 1) << 1 | ((C >> 2 & 1) & ~(C >> 3 & 1)); } else if ((C >> 2 & 3) == 3) { t[2] = 2; t[1] = 2; t[0] = C & 3; } else { t[2] = C >> 4 & 1; t[1] = C >> 2 & 3; t[0] = (C >> 1 & 1) << 1 | ((C & 1) & ~(C >> 1 & 1)); }
	}
	struct Tables
	{
		u8 trits[243]; u8 near48[256], value48[48];
		Tables()
		{
			memset(trits, 255, sizeof(trits)); for (int T = 255; T >= 0; --T) { int t[5]; UnpackTrits(T, t); if (t[0] < 3 && t[1] < 3 && t[2] < 3 && t[3] < 3) trits[t[0] + 3 * t[1] + 9 * t[2] + 27 * t[3] + 81 * t[4]] = u8(T); }
			for (int v = 0; v < 48; ++v) { const int m = v & 15, D = v >> 4, a = m & 1, dcb = m >> 1; int x = D * 22 + (dcb << 6 | dcb); x ^= a ? 511 : 0; value48[v] = u8((a ? 128 : 0) | x >> 2); }
			for (int x = 0; x < 256; ++x) { int best = 999; for (int v = 0; v < 48; ++v) if (abs(value48[v] - x) < best) { best = abs(value48[v] - x); near48[x] = u8(v); } }
		}
	};
	inline const Tables& T() { static const Tables t; return t; }
	// values of 'bits' bits and a trit each
	template <class Put> void PutTrits(const u8* v, int n, int bits, Put put)
	{
		static const int from[5] = { 0, 2, 4, 5, 7 }, many[5] = { 2, 2, 1, 2, 1 };
		for (int i = 0; i < n; i += 5) { int t = 0, p = 1; const int k = std::min(5, n - i); for (int j = 0; j < k; ++j, p *= 3) t += (v[i + j] >> bits) * p; const int w = T().trits[t]; for (int j = 0; j < k; ++j) { put(v[i + j] & ((1 << bits) - 1), bits); put(w >> from[j], many[j]); } }
	}
	inline int Sum(const u8* c) { return c[0] + c[1] + c[2]; }
	// c: the two end colours (red, green, blue, alpha); cw: 16 weights; aw: 16 of the alpha, or none
	inline void Block(u8* out, u8 c[2][4], u8* cw, u8* aw, int steps)   // steps: 4, or 3 for the DXT1 block with a middle colour
	{
		Bits o; const int mode = (steps == 4 ? 0x42 : 0x51) | (aw ? 0x400 : 0); for (int i = 0; i < 11; ++i) o.Set(i, mode >> i & 1); for (int i = 0; i < 4; ++i) o.Set(13 + i, 12 >> i & 1);  // 12: two RGBA colours
		// the second colour must not be the darker one (else ASTC takes them as something else)
		u8 q[2][4]; const int kind = !aw ? 0 : steps == 4 ? 1 : 2;  // 256, 48 or 128 steps for the colours
		auto step = [&](u8 x) { return kind == 0 ? x : kind == 1 ? T().near48[x] : u8(x >> 1); }; auto real = [&](u8 x) { return kind == 0 ? x : kind == 1 ? T().value48[x] : u8(x << 1 | x >> 6); };
		for (int e = 0; e < 2; ++e) for (int k = 0; k < 4; ++k) q[e][k] = step(c[e][k]);
		const u8 r0[3] = { real(q[0][0]), real(q[0][1]), real(q[0][2]) }, r1[3] = { real(q[1][0]), real(q[1][1]), real(q[1][2]) };
		if (Sum(r1) < Sum(r0)) { for (int k = 0; k < (aw ? 3 : 4); ++k) std::swap(q[0][k], q[1][k]); for (int i = 0; i < 16; ++i) cw[i] = u8(steps - 1 - cw[i]); }
		u8 v[8]; for (int k = 0; k < 4; ++k) { v[2 * k] = q[0][k]; v[2 * k + 1] = q[1][k]; }
		if (kind == 1) PutTrits(v, 8, 4, [&](u32 x, int n) { o.Put(x, n); }); else for (int i = 0; i < 8; ++i) o.Put(v[i], kind ? 7 : 8);
		u8 w[32]; int n = 0; for (int i = 0; i < 16; ++i) { w[n++] = cw[i]; if (aw) w[n++] = aw[i]; }
		int down = 127; auto weight = [&](u32 x, int bits) { for (int i = 0; i < bits; ++i) o.Set(down--, x >> i & 1); };
		if (steps == 4) for (int i = 0; i < n; ++i) weight(w[i], 2); else PutTrits(w, n, 0, weight);
		if (aw) { o.Set(down, 1); o.Set(down - 1, 1); }  // the second weights are the alpha's
		memcpy(out, o.b, 16);
	}
	inline void Colour(u32 v, u8* c) { const u32 r = v >> 11, g = v >> 5 & 63, b = v & 31; c[0] = u8(r << 3 | r >> 2); c[1] = u8(g << 2 | g >> 4); c[2] = u8(b << 3 | b >> 2); c[3] = 255; }
	// kind: 1 DXT1, 3 DXT2/3, 5 DXT4/5; out and in may be the same 16 bytes
	inline void FromDxt(int kind, const u8* s, u8* out)
	{
		const u8* const col = kind == 1 ? s : s + 8; const u32 a = col[0] | col[1] << 8, b = col[2] | col[3] << 8; u32 bits; memcpy(&bits, col + 4, 4); u8 c[2][4]; Colour(a, c[0]); Colour(b, c[1]); u8 cw[16], aw[16];
		if (kind == 1 && a <= b)
		{
			static const u8 to[4] = { 0, 2, 1, 0 }; bool clear = false; const u8 dark = Sum(c[0]) <= Sum(c[1]) ? 0 : 2;
			for (int i = 0; i < 16; ++i) { const int k = bits >> (2 * i) & 3; cw[i] = k == 3 ? dark : to[k]; aw[i] = k == 3 ? 0 : 2; clear |= k == 3; }
			if (clear) c[0][3] = 0; Block(out, c, cw, clear ? aw : 0, 3); return;
		}
		static const u8 to[4] = { 0, 3, 1, 2 }; for (int i = 0; i < 16; ++i) cw[i] = to[bits >> (2 * i) & 3];
		if (kind == 1) { Block(out, c, cw, 0, 4); return; }
		int v[16], low = 255, high = 0;
		if (kind == 3) { u64 x; memcpy(&x, s, 8); for (int i = 0; i < 16; ++i) v[i] = int(x >> (4 * i) & 15) * 17; }
		else
		{
			int t[8] = { s[0], s[1] }; const bool seven = t[0] > t[1]; for (int i = 1; i < 7; ++i) t[i + 1] = seven ? ((7 - i) * t[0] + i * t[1] + 3) / 7 : i < 5 ? ((5 - i) * t[0] + i * t[1] + 2) / 5 : i == 5 ? 0 : 255;
			u64 x = 0; memcpy(&x, s + 2, 6); for (int i = 0; i < 16; ++i) v[i] = t[x >> (3 * i) & 7];
		}
		for (int i = 0; i < 16; ++i) { low = std::min(low, v[i]); high = std::max(high, v[i]); }
		if (high - low < 3) { c[0][3] = c[1][3] = u8((low + high + 1) / 2); Block(out, c, cw, 0, 4); return; }
		c[0][3] = u8(low); c[1][3] = u8(high); for (int i = 0; i < 16; ++i) aw[i] = u8(((v[i] - low) * 6 + (high - low)) / (2 * (high - low))); Block(out, c, cw, aw, 4);
	}
}
