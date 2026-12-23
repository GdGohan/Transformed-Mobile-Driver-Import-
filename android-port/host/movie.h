// The game's movies (.usm): the container, its MPEG-1 pictures and its ADX sound, read by a thread of its own a few pictures ahead.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <deque>
#include <fcntl.h>
#include <memory>
#include <mutex>
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>
namespace movie
{
	typedef uint8_t u8;
	// ---- the picture codes, as the standard's tables have them
	struct Code { const char* bits; int value; };
	template <int N> struct Codes { struct Entry { int16_t value = -1; uint8_t length = 0; } e[1 << N]; template <size_t M> Codes(const Code (&c)[M]) { for (auto& k : c) { int n = 0, v = 0; for (const char* b = k.bits; *b; ++b, ++n) v = v * 2 + (*b - '0'); for (int i = 0; i < 1 << (N - n); ++i) { Entry& q = e[(v << (N - n)) + i]; q.value = (int16_t)k.value; q.length = (uint8_t)n; } } } };
	struct Tables
	{
		enum { Quant = 1, Forward = 2, Backward = 4, Pattern = 8, Intra = 16, Escape = 99, Stuff = 98, End = 0x7fff, Raw = 0x7ffe };
		Codes<11> step; Codes<6> types[4]; Codes<9> pattern; Codes<10> motion; Codes<9> luma; Codes<10> chroma; Codes<16> run;
		static constexpr int R(int run, int level) { return run * 64 + level; }
		Tables() :
			step({ { "1", 1 }, { "011", 2 }, { "010", 3 }, { "0011", 4 }, { "0010", 5 }, { "00011", 6 }, { "00010", 7 }, { "0000111", 8 }, { "0000110", 9 }, { "00001011", 10 }, { "00001010", 11 }, { "00001001", 12 }, { "00001000", 13 }, { "00000111", 14 }, { "00000110", 15 }, { "0000010111", 16 }, { "0000010110", 17 }, { "0000010101", 18 }, { "0000010100", 19 }, { "0000010011", 20 }, { "0000010010", 21 }, { "00000100011", 22 }, { "00000100010", 23 }, { "00000100001", 24 }, { "00000100000", 25 }, { "00000011111", 26 }, { "00000011110", 27 }, { "00000011101", 28 }, { "00000011100", 29 }, { "00000011011", 30 }, { "00000011010", 31 }, { "00000011001", 32 }, { "00000011000", 33 }, { "00000001111", Stuff }, { "00000001000", Escape } }),
			types{ { { { "1", Intra } } }, { { { "1", Intra }, { "01", Intra | Quant } } },
				{ { { "1", Forward | Pattern }, { "01", Pattern }, { "001", Forward }, { "00011", Intra }, { "00010", Forward | Pattern | Quant }, { "00001", Pattern | Quant }, { "000001", Intra | Quant } } },
				{ { { "10", Forward | Backward }, { "11", Forward | Backward | Pattern }, { "010", Backward }, { "011", Backward | Pattern }, { "0010", Forward }, { "0011", Forward | Pattern }, { "00011", Intra }, { "00010", Forward | Backward | Pattern | Quant }, { "000011", Forward | Pattern | Quant }, { "000010", Backward | Pattern | Quant }, { "000001", Intra | Quant } } } },
			pattern({ { "111", 60 }, { "1101", 4 }, { "1100", 8 }, { "1011", 16 }, { "1010", 32 }, { "10011", 12 }, { "10010", 48 }, { "10001", 20 }, { "10000", 40 }, { "01111", 28 }, { "01110", 44 }, { "01101", 52 }, { "01100", 56 }, { "01011", 1 }, { "01010", 61 }, { "01001", 2 }, { "01000", 62 }, { "001111", 24 }, { "001110", 36 }, { "001101", 3 }, { "001100", 63 }, { "0010111", 5 }, { "0010110", 9 }, { "0010101", 17 }, { "0010100", 33 }, { "0010011", 6 }, { "0010010", 10 }, { "0010001", 18 }, { "0010000", 34 }, { "00011111", 7 }, { "00011110", 11 }, { "00011101", 19 }, { "00011100", 35 }, { "00011011", 13 }, { "00011010", 49 }, { "00011001", 21 }, { "00011000", 41 }, { "00010111", 14 }, { "00010110", 50 }, { "00010101", 22 }, { "00010100", 42 }, { "00010011", 15 }, { "00010010", 51 }, { "00010001", 23 }, { "00010000", 43 }, { "00001111", 25 }, { "00001110", 37 }, { "00001101", 26 }, { "00001100", 38 }, { "00001011", 29 }, { "00001010", 45 }, { "00001001", 53 }, { "00001000", 57 }, { "00000111", 30 }, { "00000110", 46 }, { "00000101", 54 }, { "00000100", 58 }, { "000000111", 31 }, { "000000110", 47 }, { "000000101", 55 }, { "000000100", 59 }, { "000000011", 27 }, { "000000010", 39 } }),
			motion({ { "1", 0 }, { "01", 1 }, { "001", 2 }, { "0001", 3 }, { "000011", 4 }, { "0000101", 5 }, { "0000100", 6 }, { "0000011", 7 }, { "000001011", 8 }, { "000001010", 9 }, { "000001001", 10 }, { "0000010001", 11 }, { "0000010000", 12 }, { "0000001111", 13 }, { "0000001110", 14 }, { "0000001101", 15 }, { "0000001100", 16 } }),
			luma({ { "100", 0 }, { "00", 1 }, { "01", 2 }, { "101", 3 }, { "110", 4 }, { "1110", 5 }, { "11110", 6 }, { "111110", 7 }, { "1111110", 8 }, { "11111110", 9 }, { "111111110", 10 }, { "111111111", 11 } }),
			chroma({ { "00", 0 }, { "01", 1 }, { "10", 2 }, { "110", 3 }, { "1110", 4 }, { "11110", 5 }, { "111110", 6 }, { "1111110", 7 }, { "11111110", 8 }, { "111111110", 9 }, { "1111111110", 10 }, { "1111111111", 11 } }),
			run({ { "10", End }, { "000001", Raw }, { "11", R(0, 1) }, { "011", R(1, 1) }, { "0100", R(0, 2) }, { "0101", R(2, 1) }, { "00101", R(0, 3) }, { "00111", R(3, 1) }, { "00110", R(4, 1) }, { "000110", R(1, 2) }, { "000111", R(5, 1) }, { "000101", R(6, 1) }, { "000100", R(7, 1) }, { "0000110", R(0, 4) }, { "0000100", R(2, 2) }, { "0000111", R(8, 1) }, { "0000101", R(9, 1) },
				{ "00100110", R(0, 5) }, { "00100001", R(0, 6) }, { "00100101", R(1, 3) }, { "00100100", R(3, 2) }, { "00100111", R(10, 1) }, { "00100011", R(11, 1) }, { "00100010", R(12, 1) }, { "00100000", R(13, 1) }, { "0000001010", R(0, 7) }, { "0000001100", R(1, 4) }, { "0000001011", R(2, 3) }, { "0000001111", R(4, 2) }, { "0000001001", R(5, 2) }, { "0000001110", R(14, 1) }, { "0000001101", R(15, 1) }, { "0000001000", R(16, 1) },
				{ "000000011101", R(0, 8) }, { "000000011000", R(0, 9) }, { "000000010011", R(0, 10) }, { "000000010000", R(0, 11) }, { "000000011011", R(1, 5) }, { "000000010100", R(2, 4) }, { "000000011100", R(3, 3) }, { "000000010010", R(4, 3) }, { "000000011110", R(6, 2) }, { "000000010101", R(7, 2) }, { "000000010001", R(8, 2) }, { "000000011111", R(17, 1) }, { "000000011010", R(18, 1) }, { "000000011001", R(19, 1) }, { "000000010111", R(20, 1) }, { "000000010110", R(21, 1) },
				{ "0000000011010", R(0, 12) }, { "0000000011001", R(0, 13) }, { "0000000011000", R(0, 14) }, { "0000000010111", R(0, 15) }, { "0000000010110", R(1, 6) }, { "0000000010101", R(1, 7) }, { "0000000010100", R(2, 5) }, { "0000000010011", R(3, 4) }, { "0000000010010", R(5, 3) }, { "0000000010001", R(9, 2) }, { "0000000010000", R(10, 2) }, { "0000000011111", R(22, 1) }, { "0000000011110", R(23, 1) }, { "0000000011101", R(24, 1) }, { "0000000011100", R(25, 1) }, { "0000000011011", R(26, 1) },
				{ "00000000011111", R(0, 16) }, { "00000000011110", R(0, 17) }, { "00000000011101", R(0, 18) }, { "00000000011100", R(0, 19) }, { "00000000011011", R(0, 20) }, { "00000000011010", R(0, 21) }, { "00000000011001", R(0, 22) }, { "00000000011000", R(0, 23) }, { "00000000010111", R(0, 24) }, { "00000000010110", R(0, 25) }, { "00000000010101", R(0, 26) }, { "00000000010100", R(0, 27) }, { "00000000010011", R(0, 28) }, { "00000000010010", R(0, 29) }, { "00000000010001", R(0, 30) }, { "00000000010000", R(0, 31) },
				{ "000000000011000", R(0, 32) }, { "000000000010111", R(0, 33) }, { "000000000010110", R(0, 34) }, { "000000000010101", R(0, 35) }, { "000000000010100", R(0, 36) }, { "000000000010011", R(0, 37) }, { "000000000010010", R(0, 38) }, { "000000000010001", R(0, 39) }, { "000000000010000", R(0, 40) }, { "000000000011111", R(1, 8) }, { "000000000011110", R(1, 9) }, { "000000000011101", R(1, 10) }, { "000000000011100", R(1, 11) }, { "000000000011011", R(1, 12) }, { "000000000011010", R(1, 13) }, { "000000000011001", R(1, 14) },
				{ "0000000000010011", R(1, 15) }, { "0000000000010010", R(1, 16) }, { "0000000000010001", R(1, 17) }, { "0000000000010000", R(1, 18) }, { "0000000000010100", R(6, 3) }, { "0000000000011010", R(11, 2) }, { "0000000000011001", R(12, 2) }, { "0000000000011000", R(13, 2) }, { "0000000000010111", R(14, 2) }, { "0000000000010110", R(15, 2) }, { "0000000000010101", R(16, 2) }, { "0000000000011111", R(27, 1) }, { "0000000000011110", R(28, 1) }, { "0000000000011101", R(29, 1) }, { "0000000000011100", R(30, 1) }, { "0000000000011011", R(31, 1) } }) {}
	};
	struct Bits
	{
		const u8* p; size_t size, at = 0;  // (at in bits)
		uint32_t Peek(int n) const { uint64_t v = 0; const size_t b = at >> 3; if (b + 8 <= size) { memcpy(&v, p + b, 8); v = __builtin_bswap64(v); } else for (int i = 0; i < 8; ++i) v = v << 8 | (b + i < size ? p[b + i] : 0); return (uint32_t)(v << (at & 7) >> (64 - n)); }
		uint32_t Get(int n) { const uint32_t v = Peek(n); at += n; return v; }
		template <int N> int Code(const Codes<N>& c) { const auto e = c.e[Peek(N)]; if (!e.length) { bad = true; return -1; } at += e.length; return e.value; }
		bool Next(int& code) { for (size_t b = (at + 7) >> 3; b + 4 <= size; ++b) if (!p[b] && !p[b + 1] && p[b + 2] == 1) { code = p[b + 3]; at = (b + 4) * 8; return true; } return false; }
		bool bad = false;
	};
	struct Picture { int width = 0, height = 0, stride = 0; std::vector<u8> y, u, v; void Make(int w, int h) { width = w; height = h; stride = (w + 15) & ~15; const int rows = (h + 15) & ~15; y.resize(stride * rows); u.resize(stride * rows / 4); v.resize(stride * rows / 4); } };
	// MPEG-1 video, one coded picture at a time; CRI's kind of it, whose blocks' mean values have 11 bits (as MPEG-2 may) instead of 8
	class Video
	{
	public:
		int m_width = 0, m_height = 0;
		// true when a picture is ready to be shown (in out)
		bool Decode(const u8* data, size_t size, Picture*& out)
		{
			Bits b{ data, size }; int code; bool shown = false; out = nullptr;
			while (b.Next(code))
			{
				if (code == 0xb3) Sequence(b);
				else if (code == 0) { if (!m_width) return false; b.Get(10); m_type = b.Get(3); b.Get(16); if (m_type < 1 || m_type > 3) return false; if (m_type >= 2) { m_full[0] = b.Get(1); m_size[0] = std::max(0, (int)b.Get(3) - 1); } if (m_type == 3) { m_full[1] = b.Get(1); m_size[1] = std::max(0, (int)b.Get(3) - 1); }
					if (m_type == 3) { m_now = &m_store[2]; out = m_now; shown = true; } else { std::swap(m_past, m_next); m_now = m_next; if (m_have) { out = m_past; shown = true; } if (m_have < 2) ++m_have; if (m_have == 1) *m_past = *m_next; } }
				else if (code >= 1 && code <= 0xaf && m_now) Slice(b, code - 1);
			}
			return shown;
		}
		Picture* Last() { return m_have ? m_next : nullptr; }
	private:
		static const Tables& T() { static const Tables t; return t; }
		Picture m_store[3]; Picture *m_past = &m_store[0], *m_next = &m_store[1], *m_now = nullptr; int m_have = 0, m_type = 0, m_full[2] = {}, m_size[2] = {}, m_mv[2][2] = {}, m_dc[3] = {}, m_quant = 1; u8 m_intra[64], m_inter[64];
		static const u8* Zigzag() { static const u8 z[64] = { 0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63 }; return z; }
		void Sequence(Bits& b)
		{
			static const u8 plain[64] = { 8, 16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37, 19, 22, 26, 27, 29, 34, 34, 38, 22, 22, 26, 27, 29, 34, 37, 40, 22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32, 35, 40, 48, 58, 26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83 };
			const int w = b.Get(12), h = b.Get(12); b.Get(8); b.Get(30); if (b.Get(1)) for (int i = 0; i < 64; ++i) m_intra[Zigzag()[i]] = (u8)b.Get(8); else memcpy(m_intra, plain, 64); if (b.Get(1)) for (int i = 0; i < 64; ++i) m_inter[Zigzag()[i]] = (u8)b.Get(8); else memset(m_inter, 16, 64);
			if (w != m_width || h != m_height) { m_width = w; m_height = h; for (auto& p : m_store) p.Make(w, h); m_have = 0; m_now = nullptr; }
		}
		void Motion(Bits& b, int way) { for (int i = 0; i < 2; ++i) { const int r = m_size[way], code = b.Code(T().motion); if (code <= 0) continue; const bool minus = b.Get(1); int d = ((code - 1) << r) + (r ? (int)b.Get(r) : 0) + 1; int v = m_mv[way][i] + (minus ? -d : d); const int range = 16 << r; if (v < -range) v += 2 * range; else if (v >= range) v -= 2 * range; m_mv[way][i] = v; } }
		// a square of the picture before or after, half steps between its points, mixed with what is there when both are used
		static void Move(u8* to, const u8* from, int stride, int rows, int size, int x, int y, int mx, int my, bool mix)
		{
			const int hx = mx & 1, hy = my & 1, px = std::clamp(x + (mx >> 1), 0, stride - size - hx), py = std::clamp(y + (my >> 1), 0, rows - size - hy); const u8* s = from + py * stride + px;
			for (int j = 0; j < size; ++j, s += stride, to += stride) { u8 line[16]; const u8* n = s + stride; if (!hx && !hy) memcpy(line, s, size); else if (hx && !hy) for (int i = 0; i < size; ++i) line[i] = (u8)((s[i] + s[i + 1] + 1) >> 1); else if (!hx) for (int i = 0; i < size; ++i) line[i] = (u8)((s[i] + n[i] + 1) >> 1); else for (int i = 0; i < size; ++i) line[i] = (u8)((s[i] + s[i + 1] + n[i] + n[i + 1] + 2) >> 2); if (mix) for (int i = 0; i < size; ++i) to[i] = (u8)((to[i] + line[i] + 1) >> 1); else memcpy(to, line, size); }
		}
		void Predict(int x, int y, int ways)
		{
			const int stride = m_now->stride, rows = (m_height + 15) & ~15; bool mix = false;
			for (int way = 0; way < 2; ++way) { if (!(ways >> way & 1)) continue; const Picture* from = way == 0 && m_type == 2 ? m_past : way == 0 ? m_past : m_next; int mx = m_mv[way][0], my = m_mv[way][1]; if (m_full[way]) { mx *= 2; my *= 2; } Move(&m_now->y[(y * stride + x) * 16], from->y.data(), stride, rows, 16, x * 16, y * 16, mx, my, mix); mx /= 2; my /= 2; Move(&m_now->u[(y * (stride / 2) + x) * 8], from->u.data(), stride / 2, rows / 2, 8, x * 8, y * 8, mx, my, mix); Move(&m_now->v[(y * (stride / 2) + x) * 8], from->v.data(), stride / 2, rows / 2, 8, x * 8, y * 8, mx, my, mix); mix = true; }
		}
		static void Turn(int* d)
		{
			const int W1 = 2841, W2 = 2676, W3 = 2408, W5 = 1609, W6 = 1108, W7 = 565;
			for (int i = 0; i < 8; ++i) { int* b = d + i * 8; int x0 = (b[0] << 11) + 128, x1 = b[4] << 11, x2 = b[6], x3 = b[2], x4 = b[1], x5 = b[7], x6 = b[5], x7 = b[3], x8; if (!(x1 | x2 | x3 | x4 | x5 | x6 | x7)) { const int v = b[0] << 3; for (int k = 0; k < 8; ++k) b[k] = v; continue; }
				x8 = W7 * (x4 + x5); x4 = x8 + (W1 - W7) * x4; x5 = x8 - (W1 + W7) * x5; x8 = W3 * (x6 + x7); x6 = x8 - (W3 - W5) * x6; x7 = x8 - (W3 + W5) * x7; x8 = x0 + x1; x0 -= x1; x1 = W6 * (x3 + x2); x2 = x1 - (W2 + W6) * x2; x3 = x1 + (W2 - W6) * x3; x1 = x4 + x6; x4 -= x6; x6 = x5 + x7; x5 -= x7; x7 = x8 + x3; x8 -= x3; x3 = x0 + x2; x0 -= x2; x2 = (181 * (x4 + x5) + 128) >> 8; x4 = (181 * (x4 - x5) + 128) >> 8;
				b[0] = (x7 + x1) >> 8; b[1] = (x3 + x2) >> 8; b[2] = (x0 + x4) >> 8; b[3] = (x8 + x6) >> 8; b[4] = (x8 - x6) >> 8; b[5] = (x0 - x4) >> 8; b[6] = (x3 - x2) >> 8; b[7] = (x7 - x1) >> 8; }
			for (int i = 0; i < 8; ++i) { int* b = d + i; int x0 = (b[0] << 8) + 8192, x1 = b[32] << 8, x2 = b[48], x3 = b[16], x4 = b[8], x5 = b[56], x6 = b[40], x7 = b[24], x8;
				x8 = W7 * (x4 + x5) + 4; x4 = (x8 + (W1 - W7) * x4) >> 3; x5 = (x8 - (W1 + W7) * x5) >> 3; x8 = W3 * (x6 + x7) + 4; x6 = (x8 - (W3 - W5) * x6) >> 3; x7 = (x8 - (W3 + W5) * x7) >> 3; x8 = x0 + x1; x0 -= x1; x1 = W6 * (x3 + x2) + 4; x2 = (x1 - (W2 + W6) * x2) >> 3; x3 = (x1 + (W2 - W6) * x3) >> 3; x1 = x4 + x6; x4 -= x6; x6 = x5 + x7; x5 -= x7; x7 = x8 + x3; x8 -= x3; x3 = x0 + x2; x0 -= x2; x2 = (181 * (x4 + x5) + 128) >> 8; x4 = (181 * (x4 - x5) + 128) >> 8;
				b[0] = (x7 + x1) >> 14; b[8] = (x3 + x2) >> 14; b[16] = (x0 + x4) >> 14; b[24] = (x8 + x6) >> 14; b[32] = (x8 - x6) >> 14; b[40] = (x0 - x4) >> 14; b[48] = (x3 - x2) >> 14; b[56] = (x7 - x1) >> 14; }
		}
		void Block(Bits& b, int i, bool intra, u8* to, int stride)
		{
			int d[64] = {}, n = 0; const u8* z = Zigzag(); const u8* const w = intra ? m_intra : m_inter;
			if (intra) { const int part = i < 4 ? 0 : i - 3, size = i < 4 ? b.Code(T().luma) : b.Code(T().chroma); if (size > 0) { int v = b.Get(size); if (!(v >> (size - 1))) v -= (1 << size) - 1; m_dc[part] += v; } d[0] = m_dc[part]; n = 1; }
			else if (b.Peek(1)) { b.Get(1); const bool minus = b.Get(1); int v = 3 * m_quant * w[0] / 16; if (!(v & 1) && v) --v; d[0] = minus ? -v : v; n = 1; }
			for (;;)
			{
				const int code = b.Code(T().run); if (code == Tables::End || code < 0) break; int run, level; if (code == Tables::Raw) { run = b.Get(6); level = (int8_t)b.Get(8); if (level == 0) level = b.Get(8); else if (level == -128) level = (int)b.Get(8) - 256; } else { run = code >> 6; level = code & 63; if (b.Get(1)) level = -level; }
				n += run; if (n > 63) { b.bad = true; break; } const int at = z[n++]; int v = intra ? 2 * level * m_quant * w[at] / 16 : (2 * level + (level > 0 ? 1 : -1)) * m_quant * w[at] / 16; if (!(v & 1)) v -= v > 0 ? 1 : v < 0 ? -1 : 0; d[at] = std::clamp(v, -2048, 2047);
			}
			Turn(d); for (int y = 0; y < 8; ++y, to += stride) for (int x = 0; x < 8; ++x) to[x] = (u8)std::clamp(d[y * 8 + x] + (intra ? 0 : to[x]), 0, 255);
		}
		void Slice(Bits& b, int row)
		{
			const int across = (m_width + 15) >> 4, down = (m_height + 15) >> 4; if (row >= down) return; m_quant = b.Get(5); while (b.Get(1)) { b.Get(8); if (b.at >= b.size * 8) return; } memset(m_mv, 0, sizeof(m_mv)); m_dc[0] = m_dc[1] = m_dc[2] = 1024; int at = row * across - 1, ways = 0; bool first = true;
			do
			{
				int step = 0; for (;;) { const int c = b.Code(T().step); if (c < 0) return; if (c == Tables::Stuff) continue; if (c == Tables::Escape) { step += 33; continue; } step += c; break; }
				if (!first && step > 1) { m_dc[0] = m_dc[1] = m_dc[2] = 1024; if (m_type == 2) { memset(m_mv, 0, sizeof(m_mv)); ways = 1; } for (int i = 1; i < step; ++i) { if (++at >= across * down) return; if (m_type != 1) Predict(at % across, at / across, ways); } ++at; } else at += step;
				first = false; if (at >= across * down) return; const int x = at % across, y = at / across, type = b.Code(T().types[m_type]); if (type < 0) return; if (type & Tables::Quant) m_quant = b.Get(5); const bool intra = type & Tables::Intra;
				if (intra) memset(m_mv, 0, sizeof(m_mv)); else { m_dc[0] = m_dc[1] = m_dc[2] = 1024; if (type & Tables::Forward) Motion(b, 0); else if (m_type == 2) m_mv[0][0] = m_mv[0][1] = 0; if (type & Tables::Backward) Motion(b, 1); ways = m_type == 2 ? 1 : (type & Tables::Forward ? 1 : 0) | (type & Tables::Backward ? 2 : 0); Predict(x, y, ways); }
				const int stride = m_now->stride, coded = intra ? 63 : type & Tables::Pattern ? b.Code(T().pattern) : 0; if (coded < 0) return;
				for (int i = 0; i < 6; ++i) if (coded >> (5 - i) & 1) { u8* to = i < 4 ? &m_now->y[(y * 16 + (i >> 1) * 8) * stride + x * 16 + (i & 1) * 8] : &(i == 4 ? m_now->u : m_now->v)[(y * (stride / 2) + x) * 8]; Block(b, i, intra, to, i < 4 ? stride : stride / 2); }
				if (b.bad) return;
			} while (b.Peek(23) != 0 && b.at < b.size * 8);
		}
	};
	// CRI ADX: 18 bytes for 32 samples of each channel
	class Adx
	{
	public:
		int m_channels = 0, m_rate = 0; uint32_t m_count = 0;
		void Add(const u8* p, size_t n, std::deque<float>& out)
		{
			m_in.insert(m_in.end(), p, p + n); size_t at = 0;
			if (!m_channels) { if (m_in.size() < 16 || m_in.size() < 4u + (m_in[2] << 8 | m_in[3])) return; const u8* h = m_in.data(); if (h[0] != 0x80 || h[4] != 3 || h[5] != 18) { m_in.clear(); return; } m_channels = h[7]; m_rate = h[8] << 24 | h[9] << 16 | h[10] << 8 | h[11]; m_count = uint32_t(h[12]) << 24 | h[13] << 16 | h[14] << 8 | h[15]; const double a = sqrt(2.0) - cos(2 * M_PI * (h[16] << 8 | h[17]) / m_rate), b = sqrt(2.0) - 1, c = (a - sqrt((a + b) * (a - b))) / b; m_one = (int)floor(c * 8192); m_two = (int)floor(-c * c * 4096); at = 4 + (h[2] << 8 | h[3]); }
			const size_t each = 18 * m_channels; for (; at + each <= m_in.size(); at += each) { if (m_in[at] & 0x80) { at = m_in.size(); break; } float v[2][32] = {}; for (int c = 0; c < m_channels; ++c) { const u8* s = &m_in[at + c * 18]; const int scale = ((s[0] << 8 | s[1]) & 0x1fff) + 1; for (int i = 0; i < 32; ++i) { int d = s[2 + i / 2]; d = i & 1 ? d & 15 : d >> 4; if (d & 8) d -= 16; const int x = std::clamp(d * scale + ((m_one * m_h[c & 1][0] + m_two * m_h[c & 1][1]) >> 12), -32768, 32767); m_h[c & 1][1] = m_h[c & 1][0]; m_h[c & 1][0] = x; v[c & 1][i] = x / 32768.0f; } } for (int i = 0; i < 32; ++i) { out.push_back(v[0][i]); out.push_back(v[m_channels > 1][i]); } }
			m_in.erase(m_in.begin(), m_in.begin() + std::min(at, m_in.size()));
		}
	private:
		std::vector<u8> m_in; int m_one = 0, m_two = 0, m_h[2][2] = {};
	};
	class Movie
	{
	public:
		int m_width = 0, m_height = 0; double m_rate = 30; std::atomic<bool> m_ready{ false }, m_stop{ false }; bool m_loop = false;
		~Movie() { m_stop = true; m_room.notify_all(); if (m_thread.joinable()) m_thread.join(); if (m_data) munmap((void*)m_data, m_size); }
		bool Open(const char* path, bool loop)
		{
			const int f = open(path, O_RDONLY); if (f < 0) return false; struct stat s; fstat(f, &s); m_size = s.st_size; void* p = mmap(nullptr, m_size, PROT_READ, MAP_SHARED, f, 0); close(f); if (p == MAP_FAILED) return false; m_data = (const u8*)p; madvise(p, m_size, MADV_SEQUENTIAL); if (m_size < 64 || memcmp(m_data, "CRID", 4)) return false; m_loop = loop; m_thread = std::thread([this] { Run(); }); return true;
		}
		// the newest picture that is due at this moment of the movie, as BGRA; false when there is none new
		bool Take(double when, u8* to, int pitch)
		{
			std::unique_ptr<Shown> s; { std::lock_guard<std::mutex> hold(m_lock); while (!m_queue.empty() && m_queue.front()->number / m_rate <= when) { s = std::move(m_queue.front()); m_queue.pop_front(); } } if (!s) return false; m_room.notify_all(); m_lastNumber = s->number; if (to) Colour(s->picture, to, pitch); return true;
		}
		bool Due(double when) { std::lock_guard<std::mutex> hold(m_lock); return !m_queue.empty() && m_queue.front()->number / m_rate <= when; }
		// everything shown and heard
		bool Over(double when) { std::lock_guard<std::mutex> hold(m_lock); return m_done && m_queue.empty() && when >= (m_lastNumber + 1) / m_rate; }
		// sound for the next frames, added
		void Sound(float* out, int frames) { std::lock_guard<std::mutex> hold(m_sound); const int n = (int)std::min<size_t>(frames * 2, m_heard.size()); for (int i = 0; i < n; ++i) out[i] = std::clamp(out[i] + m_heard[i], -1.0f, 1.0f); m_heard.erase(m_heard.begin(), m_heard.begin() + n); if (m_heard.size() < 48000) m_room.notify_all(); }
		static void Colour(const Picture& p, u8* to, int pitch)
		{
			for (int y = 0; y < p.height; ++y) { const u8 *l = &p.y[y * p.stride], *u = &p.u[(y / 2) * (p.stride / 2)], *v = &p.v[(y / 2) * (p.stride / 2)]; u8* o = to + y * pitch; for (int x = 0; x < p.width; ++x, o += 4) { const int c = (l[x] - 16) * 76309 + 32768, d = u[x >> 1] - 128, e = v[x >> 1] - 128; o[0] = (u8)std::clamp((c + 132201 * d) >> 16, 0, 255); o[1] = (u8)std::clamp((c - 25675 * d - 53279 * e) >> 16, 0, 255); o[2] = (u8)std::clamp((c + 104597 * e) >> 16, 0, 255); o[3] = 255; } }
		}
	private:
		struct Shown { int number; Picture picture; };
		const u8* m_data = nullptr; size_t m_size = 0; std::thread m_thread; std::mutex m_lock, m_sound; std::condition_variable m_room; std::deque<std::unique_ptr<Shown>> m_queue; bool m_done = false; int m_lastNumber = -1, m_number = 0; std::deque<float> m_heard;
		static uint32_t U(const u8* p) { return uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
		// the next piece of a kind's stream
		bool Piece(size_t& at, char kind, const u8*& p, size_t& n, uint32_t* rate = nullptr) { while (at + 32 <= m_size) { const u8* h = m_data + at; const size_t size = U(h + 4); at += 8 + size; if (size < 24 || at > m_size) return false; if (h[0] != '@' || h[1] != 'S' || h[2] != 'F' || h[3] != kind || (h[15] & 3) || h[12]) continue; const size_t off = h[9], pad = h[10] << 8 | h[11]; if (off + pad > size) return false; p = h + 8 + off; n = size - off - pad; if (rate) *rate = U(h + 20); return true; } return false; }
		void Give(const Picture* p) { std::unique_ptr<Shown> s(new Shown{ m_number++, *p }); std::unique_lock<std::mutex> hold(m_lock); m_queue.push_back(std::move(s)); if (m_queue.size() >= 3) m_ready = true; }
		void Run()
		{
			pthread_setname_np(pthread_self(), "movie");
			do
			{
				Video video; Adx adx; size_t seen = 0, heard = 0; const u8* p; size_t n; uint32_t rate; bool more = true;
				while (!m_stop && more)
				{
					// a second of sound and six pictures ahead
					for (;;) { { std::lock_guard<std::mutex> hold(m_sound); if (m_heard.size() > 96000) break; } if (!Piece(heard, 'A', p, n)) break; std::deque<float> got; adx.Add(p, n, got); std::lock_guard<std::mutex> hold(m_sound); m_heard.insert(m_heard.end(), got.begin(), got.end()); }
					{ std::unique_lock<std::mutex> hold(m_lock); if (m_queue.size() >= 6) { m_room.wait_for(hold, std::chrono::milliseconds(20)); continue; } }
					if ((more = Piece(seen, 'V', p, n, &rate))) { if (rate) m_rate = rate / 100.0; Picture* out; const bool shown = video.Decode(p, n, out); if (video.m_width && !m_width) { m_height = video.m_height; m_width = video.m_width; } if (shown) Give(out); } else if (Picture* last = video.Last()) Give(last);
				}
				while (!m_stop && heard < m_size) { { std::lock_guard<std::mutex> hold(m_sound); if (m_heard.size() > 96000) { } else if (Piece(heard, 'A', p, n)) { std::deque<float> got; adx.Add(p, n, got); m_heard.insert(m_heard.end(), got.begin(), got.end()); continue; } else break; } usleep(10000); }
			} while (m_loop && !m_stop);
			m_ready = true; std::lock_guard<std::mutex> hold(m_lock); m_done = true;
		}
	};
}
