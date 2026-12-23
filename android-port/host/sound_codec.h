// The two sound formats of the game's packages: Wwise's IMA ADPCM and its Vorbis (code books kept apart, headers left out).
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <memory>
#include <vector>
namespace sound
{
	struct Bits  // least significant bit first
	{
		const uint8_t* m_data; size_t m_size, m_at = 0; bool m_over = false;
		Bits(const void* data, size_t bytes) : m_data((const uint8_t*)data), m_size(bytes * 8) {}
		uint32_t Peek(unsigned n) const { uint64_t v = 0; const size_t byte = m_at >> 3; for (unsigned i = 0; i < 5; ++i) if (byte + i < m_size >> 3) v |= (uint64_t)m_data[byte + i] << (8 * i); return (uint32_t)(v >> (m_at & 7) & ((1ull << n) - 1)); }
		void Skip(unsigned n) { m_at += n; if (m_at > m_size) { m_over = true; m_at = m_size; } }
		uint32_t Get(unsigned n) { const uint32_t v = n ? Peek(n) : 0; Skip(n); return v; }
		float Float() { const uint32_t x = Get(32); const double m = x & 0x1fffff; return (float)ldexp(x >> 31 ? -m : m, (int)(x >> 21 & 0x3ff) - 788); }
	};
	inline unsigned Log(uint32_t v) { unsigned n = 0; while (v) { ++n; v >>= 1; } return n; }

	struct Book
	{
		unsigned m_dims = 0, m_entries = 0; std::vector<float> m_values; enum { Fast = 10 }; int32_t m_fast[1 << Fast];  // entry << 6 | length
		struct Long { uint32_t code; uint8_t length; uint32_t entry; }; std::vector<Long> m_long;
		bool Read(Bits& b)
		{
			m_dims = b.Get(4); m_entries = b.Get(14); if (!m_dims || !m_entries) return false; std::vector<uint8_t> length(m_entries, 0);
			if (b.Get(1)) { unsigned n = b.Get(5) + 1; for (unsigned i = 0; i < m_entries; ++n) { unsigned count = b.Get(Log(m_entries - i)); if (i + count > m_entries || n > 32) return false; while (count--) length[i++] = (uint8_t)n; } }
			else { const unsigned size = b.Get(3); const bool sparse = b.Get(1); for (auto& l : length) if (!sparse || b.Get(1)) l = (uint8_t)(b.Get(size) + 1); }
			if (b.Get(1))
			{
				const float low = b.Float(), step = b.Float(); const unsigned size = b.Get(4) + 1; const bool sums = b.Get(1); unsigned each = (unsigned)floor(pow((double)m_entries, 1.0 / m_dims));
				auto fits = [&](unsigned v) { double p = 1; for (unsigned i = 0; i < m_dims; ++i) p *= v; return p <= m_entries; }; while (fits(each + 1)) ++each; while (each && !fits(each)) --each;
				std::vector<uint32_t> raw(each); for (auto& v : raw) v = b.Get(size); m_values.resize((size_t)m_entries * m_dims);
				for (unsigned e = 0; e < m_entries; ++e) { float last = 0; unsigned by = 1; for (unsigned d = 0; d < m_dims; ++d) { const float v = raw[e / by % each] * step + low + last; m_values[e * m_dims + d] = v; if (sums) last = v; by *= each; } }
			}
			// the codes: the lowest free one of its length for each entry in turn
			for (auto& f : m_fast) f = -1; uint32_t free[33] = { }; bool first = true;
			for (unsigned e = 0; e < m_entries; ++e)
			{
				const unsigned n = length[e]; if (!n) continue; uint32_t code;
				if (first) { code = 0; first = false; for (unsigned i = 1; i <= n; ++i) free[i] = 1u << (32 - i); }
				else { unsigned z = n; while (z && !free[z]) --z; if (!z) return false; code = free[z]; free[z] = 0; if (z != n) for (unsigned y = n; y > z; --y) free[y] = code + (1u << (32 - y)); }
				uint32_t r = 0; for (unsigned i = 0; i < 32; ++i) r |= (code >> i & 1) << (31 - i);
				if (n <= Fast) for (uint32_t i = r; i < 1u << Fast; i += 1u << n) m_fast[i] = (int32_t)(e << 6 | n); else m_long.push_back({ r, (uint8_t)n, e });
			}
			return true;
		}
		int Decode(Bits& b) const
		{
			const int32_t f = m_fast[b.Peek(Fast)]; if (f >= 0) { b.Skip(f & 63); return b.m_over ? -1 : f >> 6; } const uint32_t v = b.Peek(32);
			for (const Long& l : m_long) if (l.code == (l.length == 32 ? v : v & ((1u << l.length) - 1))) { b.Skip(l.length); return b.m_over ? -1 : (int)l.entry; }
			b.m_over = true; return -1;
		}
	};

	// the turn from frequencies to samples, n / 2 in, n out
	struct Turn
	{
		unsigned m_n = 0; std::vector<float> m_cos, m_sin, m_window, m_re, m_im; std::vector<unsigned> m_order; std::vector<float> m_wr, m_wi;
		void Make(unsigned n)
		{
			m_n = n; const unsigned q = n / 4; m_cos.resize(q); m_sin.resize(q); m_re.resize(q); m_im.resize(q); m_order.resize(q); m_wr.resize(q); m_wi.resize(q); m_window.resize(n / 2);
			for (unsigned i = 0; i < q; ++i) { const double a = 2 * M_PI * (i + 0.125) / n; m_cos[i] = (float)cos(a); m_sin[i] = (float)sin(a); m_wr[i] = (float)cos(2 * M_PI * i / q); m_wi[i] = (float)-sin(2 * M_PI * i / q); }
			const unsigned bits = Log(q) - 1; for (unsigned i = 0; i < q; ++i) { unsigned r = 0; for (unsigned k = 0; k < bits; ++k) r |= (i >> k & 1) << (bits - 1 - k); m_order[i] = r; }
			for (unsigned i = 0; i < n / 2; ++i) { const double s = sin((i + 0.5) / (n / 2) * M_PI / 2); m_window[i] = (float)sin(M_PI / 2 * s * s); }
		}
		void Inverse(const float* in, float* out)
		{
			const unsigned n = m_n, h = n / 2, q = n / 4; float *re = m_re.data(), *im = m_im.data();
			for (unsigned i = 0; i < q; ++i) { const float a = in[2 * i], b = in[h - 1 - 2 * i]; const unsigned r = m_order[i]; re[r] = a * m_cos[i] + b * m_sin[i]; im[r] = b * m_cos[i] - a * m_sin[i]; }
			for (unsigned size = 2; size <= q; size *= 2) { const unsigned half = size / 2, step = q / size; for (unsigned s = 0; s < q; s += size) for (unsigned k = 0; k < half; ++k) { const float wr = m_wr[k * step], wi = m_wi[k * step]; float &ar = re[s + k], &ai = im[s + k], &br = re[s + k + half], &bi = im[s + k + half]; const float tr = br * wr - bi * wi, ti = br * wi + bi * wr; br = ar - tr; bi = ai - ti; ar += tr; ai += ti; } }
			for (unsigned i = 0; i < q; ++i) { const float r = re[i], m = im[i]; re[i] = r * m_cos[i] + m * m_sin[i]; im[i] = m * m_cos[i] - r * m_sin[i]; }
			// (re[i]: the even samples of the middle half, im the odd ones from its end; the outer quarters mirror them)
			for (unsigned i = 0; i < q; ++i) { m_mid(out, n, 2 * i, re[i]); m_mid(out, n, h - 1 - 2 * i, -im[i]); }
		}
		static void m_mid(float* out, unsigned n, unsigned i, float v)  // sample i of the n / 2 long core: its two places in the output
		{
			const unsigned q = n / 4; if (i < q) { out[3 * q + i] = -v; out[3 * q - 1 - i] = -v; } else { out[i - q] = v; out[3 * q - 1 - i] = -v; }
		}
	};

	struct Codebooks { const uint8_t* m_data = nullptr; std::vector<uint32_t> m_at; };  // the 598 kept in the game's program

	struct VorbisSetup
	{
		struct Floor { std::vector<uint8_t> parts; struct Class { uint8_t dims, sub, master; int16_t books[8]; } classes[16]; unsigned mul; std::vector<uint16_t> x; std::vector<uint8_t> order, low, high; };
		struct Residue { unsigned type, begin, end, size, classes, book; std::vector<int16_t> books; };
		struct Mapping { std::vector<uint8_t> mag, ang, mux, floor, residue; }; struct Mode { bool large; uint8_t mapping; };
		unsigned m_channels = 0; std::vector<Book> m_books; std::vector<Floor> m_floors; std::vector<Residue> m_residues; std::vector<Mapping> m_mappings; std::vector<Mode> m_modes; Turn m_turn[2]; unsigned m_size[2];
		bool Read(const uint8_t* data, size_t bytes, unsigned channels, unsigned small, unsigned large, const Codebooks& outside)
		{
			Bits b(data, bytes); m_channels = channels; m_size[0] = 1u << small; m_size[1] = 1u << large; m_turn[0].Make(m_size[0]); m_turn[1].Make(m_size[1]);
			m_books.resize(b.Get(8) + 1); for (auto& book : m_books) { const unsigned id = b.Get(10); if (id + 1 >= outside.m_at.size()) return false; Bits o(outside.m_data + outside.m_at[id], outside.m_at[id + 1] - outside.m_at[id]); if (!book.Read(o) || o.m_over) return false; }
			m_floors.resize(b.Get(6) + 1);
			for (auto& f : m_floors)
			{
				f.parts.resize(b.Get(5)); int most = -1; for (auto& p : f.parts) { p = (uint8_t)b.Get(4); most = std::max(most, (int)p); }
				for (int c = 0; c <= most; ++c) { auto& k = f.classes[c]; k.dims = (uint8_t)(b.Get(3) + 1); k.sub = (uint8_t)b.Get(2); k.master = k.sub ? (uint8_t)b.Get(8) : 0; for (int i = 0; i < 1 << k.sub; ++i) k.books[i] = (int16_t)((int)b.Get(8) - 1); }
				f.mul = b.Get(2) + 1; const unsigned range = b.Get(4); f.x = { 0, (uint16_t)(1u << range) }; for (auto p : f.parts) for (int i = 0; i < f.classes[p].dims; ++i) f.x.push_back((uint16_t)b.Get(range)); const size_t n = f.x.size(); f.order.resize(n); f.low.resize(n); f.high.resize(n);
				for (size_t i = 0; i < n; ++i) f.order[i] = (uint8_t)i; std::sort(f.order.begin(), f.order.end(), [&](uint8_t p, uint8_t q) { return f.x[p] < f.x[q]; });
				for (size_t i = 2; i < n; ++i) { f.low[i] = 0; f.high[i] = 1; for (size_t k = 0; k < i; ++k) { if (f.x[k] < f.x[i] && f.x[k] > f.x[f.low[i]]) f.low[i] = (uint8_t)k; if (f.x[k] > f.x[i] && f.x[k] < f.x[f.high[i]]) f.high[i] = (uint8_t)k; } }
			}
			m_residues.resize(b.Get(6) + 1);
			for (auto& r : m_residues) { r.type = b.Get(2); r.begin = b.Get(24); r.end = b.Get(24); r.size = b.Get(24) + 1; r.classes = b.Get(6) + 1; r.book = b.Get(8); std::vector<unsigned> kept(r.classes); for (auto& c : kept) { c = b.Get(3); if (b.Get(1)) c |= b.Get(5) << 3; } r.books.assign(r.classes * 8, -1); for (unsigned c = 0; c < r.classes; ++c) for (unsigned i = 0; i < 8; ++i) if (kept[c] >> i & 1) r.books[c * 8 + i] = (int16_t)b.Get(8); if (r.book >= m_books.size()) return false; }
			m_mappings.resize(b.Get(6) + 1);
			for (auto& m : m_mappings) { const unsigned subs = b.Get(1) ? b.Get(4) + 1 : 1; if (b.Get(1)) { const unsigned n = b.Get(8) + 1, w = Log(channels - 1); for (unsigned i = 0; i < n; ++i) { m.mag.push_back((uint8_t)b.Get(w)); m.ang.push_back((uint8_t)b.Get(w)); } } b.Get(2); m.mux.assign(channels, 0); if (subs > 1) for (auto& x : m.mux) x = (uint8_t)b.Get(4); for (unsigned i = 0; i < subs; ++i) { b.Get(8); m.floor.push_back((uint8_t)b.Get(8)); m.residue.push_back((uint8_t)b.Get(8)); if (m.floor[i] >= m_floors.size() || m.residue[i] >= m_residues.size()) return false; } }
			m_modes.resize(b.Get(6) + 1); for (auto& m : m_modes) { m.large = b.Get(1); m.mapping = (uint8_t)b.Get(8); if (m.mapping >= m_mappings.size()) return false; }
			return !b.m_over;
		}
		unsigned ModeBits() const { return Log((uint32_t)m_modes.size() - 1); }
	};

	// a file of a package, ready to read
	struct Wave
	{
		const uint8_t* m_data = nullptr; size_t m_size = 0; unsigned m_format = 0, m_channels = 0, m_rate = 0, m_align = 0; uint32_t m_samples = 0; uint32_t m_loopFrom = 0, m_loopTo = 0; bool m_loop = false;
		bool m_plainPackets = false; const uint8_t* m_end = nullptr; std::shared_ptr<VorbisSetup> m_setup; const uint8_t* m_packets = nullptr; std::vector<uint32_t> m_seek; bool m_seekMade = false;
		bool Open(const uint8_t* p, size_t bytes, const Codebooks& books)
		{
			if (bytes < 12 || memcmp(p, "RIFF", 4) || memcmp(p + 8, "WAVE", 4)) return false; const uint8_t* fmt = nullptr; size_t fmtSize = 0; auto u32 = [](const uint8_t* q) { uint32_t v; memcpy(&v, q, 4); return v; }; auto u16 = [](const uint8_t* q) { uint16_t v; memcpy(&v, q, 2); return v; };
			for (size_t o = 12; o + 8 <= bytes;) { const uint32_t n = u32(p + o + 4); const uint8_t* c = p + o + 8; if (!memcmp(p + o, "fmt ", 4)) { fmt = c; fmtSize = n; } else if (!memcmp(p + o, "data", 4)) { m_data = c; m_size = std::min<size_t>(n, bytes - o - 8); } else if (!memcmp(p + o, "smpl", 4) && n >= 60 && u32(c + 28)) { m_loop = true; m_loopFrom = u32(c + 44); m_loopTo = u32(c + 48) + 1; } o += 8 + (size_t)n + 0; }
			if (!fmt || !m_data || fmtSize < 16) return false; m_format = u16(fmt); m_channels = u16(fmt + 2); m_rate = u32(fmt + 4); m_align = u16(fmt + 12); m_end = m_data + m_size; if (!m_channels || m_channels > 2 || !m_rate) return false;
			if (m_format == 2) { const unsigned block = 36 * m_channels; m_samples = (uint32_t)(m_size / block * 64); return m_align == block; }
			if (m_format != 0xffff || fmtSize < 0x42) return false; const uint8_t* v = fmt + 0x18; m_samples = u32(v); const uint32_t kind = u32(v + 4); m_plainPackets = kind == 0x4a || kind == 0x4b || kind == 0x69 || kind == 0x70; const uint32_t setup = u32(v + 0x10), audio = u32(v + 0x14); if (setup + 2 > m_size || audio > m_size) return false;
			m_packets = m_data + audio; m_setup = std::make_shared<VorbisSetup>(); return m_setup->Read(m_data + setup + 2, u16(m_data + setup), m_channels, v[0x28], v[0x29], books);
		}
	};

	// one reading of a wave, from the start on or from a given sample; always gives as many channels as the wave has
	class Reader
	{
	public:
		explicit Reader(std::shared_ptr<Wave> wave) : m_wave(std::move(wave)) { Seek(0); }
		const Wave& Of() const { return *m_wave; } uint32_t At() const { return m_at; } unsigned m_count = 0, m_left = 0;
		void Seek(uint32_t sample)
		{
			m_out.clear(); m_outAt = 0; m_at = std::min(sample, m_wave->m_samples); m_bad = false;
			if (m_wave->m_format == 2) { m_block = m_at / 64; m_drop = m_at % 64; return; }
			// Vorbis: packets are walked over by their sizes alone, up to the one before
			const VorbisSetup& s = *m_wave->m_setup; const uint8_t* p = m_wave->m_packets; m_packet = p; m_previous = 0; m_had = false; m_drop = 0; uint64_t sum = 0; unsigned last = 0; const uint8_t* before = p; uint64_t beforeSum = 0; const unsigned skip = m_wave->m_plainPackets ? 1 : 0;
			if (m_at) for (; p + 2 < m_wave->m_end;) { const unsigned n = p[0] | p[1] << 8; const unsigned mode = n ? Bits(p + 2, n).Peek(skip + s.ModeBits()) >> skip : 0; const unsigned size = s.m_size[mode < s.m_modes.size() && s.m_modes[mode].large]; const uint64_t next = last ? sum + last / 4 + size / 4 : 0; if (last && next > m_at) break; before = p; beforeSum = last ? next : 0; sum = next; last = size; p += 2 + n; }
			if (m_at) { m_packet = before; m_drop = (uint32_t)(m_at - beforeSum); }
		}
		// up to `frames` more, interleaved; fewer at the end
		unsigned Read(float* to, unsigned frames)
		{
			const unsigned c = m_wave->m_channels; unsigned done = 0;
			while (done < frames && m_at < m_wave->m_samples) { unsigned have = (unsigned)(m_out.size() / c) - m_outAt; if (!have) { m_out.clear(); m_outAt = 0; if (m_bad || !(m_wave->m_format == 2 ? Adpcm() : Vorbis())) break; const unsigned got = (unsigned)(m_out.size() / c), drop = std::min(got, m_drop); m_outAt = drop; m_drop -= drop; continue; } const unsigned n = std::min({ have, frames - done, m_wave->m_samples - m_at }); memcpy(to + done * c, &m_out[m_outAt * c], n * c * sizeof(float)); m_outAt += n; m_at += n; done += n; }
			return done;
		}
	private:
		bool Adpcm()
		{
			static const int16_t kSteps[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
			static const int8_t kIndex[8] = { -1, -1, -1, -1, 2, 4, 6, 8 }; const unsigned c = m_wave->m_channels; if ((size_t)(m_block + 1) * 36 * c > m_wave->m_size) return false; m_out.resize(64 * c);
			for (unsigned k = 0; k < c; ++k) { const uint8_t* b = m_wave->m_data + (size_t)m_block * 36 * c + k * 36; int v = (int16_t)(b[0] | b[1] << 8), at = std::min<int>(b[2], 88); m_out[k] = v / 32768.0f; for (unsigned i = 1; i < 64; ++i) { const int n = b[4 + (i - 1) / 2] >> ((i - 1) & 1 ? 4 : 0) & 15; const int s = kSteps[at]; int d = s >> 3; if (n & 1) d += s >> 2; if (n & 2) d += s >> 1; if (n & 4) d += s; v = std::clamp(n & 8 ? v - d : v + d, -32768, 32767); at = std::clamp(at + kIndex[n & 7], 0, 88); m_out[i * c + k] = v / 32768.0f; } }
			++m_block; return true;
		}
		bool Vorbis()
		{
			const VorbisSetup& s = *m_wave->m_setup; if (m_packet + 2 >= m_wave->m_end) return false; const unsigned bytes = m_packet[0] | m_packet[1] << 8; const uint8_t* const data = m_packet + 2; if (data + bytes > m_wave->m_end) return false; m_packet = data + bytes; if (!bytes) return true;
			Bits b(data, bytes); if (m_wave->m_plainPackets) b.Get(1); const unsigned number = b.Get(s.ModeBits()); if (number >= s.m_modes.size()) { m_bad = true; return false; } const VorbisSetup::Mode mode = s.m_modes[number]; const unsigned n = s.m_size[mode.large], half = n / 2, c = s.m_channels; bool before = true, after = true;
			if (mode.large)
			{
				if (m_wave->m_plainPackets) { before = b.Get(1); after = b.Get(1); }
				else { before = !m_had || m_previous == s.m_size[1]; if (m_packet + 2 < m_wave->m_end && (m_packet[0] | m_packet[1] << 8)) { const unsigned next = Bits(m_packet + 2, 4).Peek(s.ModeBits()); after = next < s.m_modes.size() && s.m_modes[next].large; } else after = false; }
			}
			const VorbisSetup::Mapping& map = s.m_mappings[mode.mapping]; std::vector<float> spectrum[2]; bool silent[2] = { }, skip[2]; int y[2][256]; bool used[2][256];
			for (unsigned k = 0; k < c; ++k) { const VorbisSetup::Floor& f = s.m_floors[map.floor[map.mux[k]]]; silent[k] = !Points(s, f, b, y[k], used[k]); spectrum[k].assign(half, 0.0f); skip[k] = silent[k]; }
			for (size_t i = 0; i < map.mag.size(); ++i) if (!silent[map.mag[i]] || !silent[map.ang[i]]) skip[map.mag[i]] = skip[map.ang[i]] = false;
			for (size_t sub = 0; sub < map.residue.size(); ++sub) { float* to[2]; bool no[2]; unsigned count = 0; for (unsigned k = 0; k < c; ++k) if (map.mux[k] == sub) { to[count] = spectrum[k].data(); no[count++] = skip[k]; } if (count) Rest(s, s.m_residues[map.residue[sub]], b, to, no, count, half); }
			for (size_t i = map.mag.size(); i--;) { float *m = spectrum[map.mag[i]].data(), *a = spectrum[map.ang[i]].data(); for (unsigned k = 0; k < half; ++k) { const float p = m[k], q = a[k]; if (p > 0) { if (q > 0) a[k] = p - q; else { a[k] = p; m[k] = p + q; } } else { if (q > 0) a[k] = p + q; else { a[k] = p; m[k] = p - q; } } } }
			const unsigned previous = m_previous, out = m_had ? previous / 4 + n / 4 : 0; m_out.assign((size_t)out * c, 0.0f); m_wide.resize(n); Turn& turn = const_cast<Turn&>(s.m_turn[mode.large]);
			for (unsigned k = 0; k < c; ++k)
			{
				if (!silent[k]) Curve(s.m_floors[map.floor[map.mux[k]]], y[k], used[k], spectrum[k].data(), half); else std::fill(spectrum[k].begin(), spectrum[k].end(), 0.0f); turn.Inverse(spectrum[k].data(), m_wide.data());
				const unsigned lw = (mode.large && !before) || !mode.large ? s.m_size[0] / 2 : half, rw = (mode.large && !after) || !mode.large ? s.m_size[0] / 2 : half, ls = n / 4 - lw / 2, rs = n * 3 / 4 - rw / 2; const float *lwin = s.m_turn[lw == s.m_size[1] / 2 && mode.large ? 1 : 0].m_window.data(), *rwin = s.m_turn[rw == s.m_size[1] / 2 && mode.large ? 1 : 0].m_window.data();
				for (unsigned i = 0; i < ls; ++i) m_wide[i] = 0; for (unsigned i = 0; i < lw; ++i) m_wide[ls + i] *= lwin[i]; for (unsigned i = 0; i < rw; ++i) m_wide[rs + i] *= rwin[rw - 1 - i]; for (unsigned i = rs + rw; i < n; ++i) m_wide[i] = 0;
				if (m_had) { const unsigned ph = previous / 2; for (unsigned i = 0; i < out; ++i) { float v = 0; if (i < ph) v += m_tail[k][i]; const int j = (int)i - (int)(previous / 4) + (int)(n / 4); if (j >= 0 && j < (int)half) v += m_wide[j]; m_out[i * c + k] = v; } }
				m_tail[k].assign(m_wide.begin() + half, m_wide.end());
			}
			m_previous = n; m_had = true; ++m_count; m_left += b.m_over || b.m_size - b.m_at > 7; return true;
		}
		static bool Points(const VorbisSetup& s, const VorbisSetup::Floor& f, Bits& b, int* y, bool* used)
		{
			static const int kRange[4] = { 256, 128, 86, 64 }; if (!b.Get(1)) return false; const int range = kRange[f.mul - 1]; const unsigned w = Log(range - 1); y[0] = b.Get(w); y[1] = b.Get(w); unsigned n = 2;
			for (auto p : f.parts) { const auto& k = f.classes[p]; unsigned v = 0; if (k.sub) { const int e = s.m_books[k.master].Decode(b); v = e < 0 ? 0 : e; } for (unsigned i = 0; i < k.dims; ++i) { const int book = k.books[v & ((1u << k.sub) - 1)]; v >>= k.sub; const int e = book >= 0 ? s.m_books[book].Decode(b) : 0; y[n++] = e < 0 ? 0 : e; } }
			used[0] = used[1] = true;
			for (unsigned i = 2; i < n; ++i)
			{
				const unsigned l = f.low[i], h = f.high[i]; const int dy = y[h] - y[l], dx = f.x[h] - f.x[l], away = abs(dy) * (f.x[i] - f.x[l]) / dx, guess = dy < 0 ? y[l] - away : y[l] + away, v = y[i], up = range - guess, room = (up < guess ? up : guess) * 2;
				if (v) { used[l] = used[h] = used[i] = true; if (v >= room) y[i] = up > guess ? v - guess + guess : guess - v + up - 1; else y[i] = v & 1 ? guess - (v + 1) / 2 : guess + v / 2; } else { used[i] = false; y[i] = guess; }
			}
			return !b.m_over;
		}
		static void Curve(const VorbisSetup::Floor& f, const int* y, const bool* used, float* v, unsigned half)
		{
			int lx = 0, ly = y[f.order[0]] * f.mul; unsigned hx = 0; int hy = ly;
			auto line = [&](int x0, int y0, int x1, int y1) { const int dy = y1 - y0, dx = x1 - x0, base = dy / dx, add = abs(dy) - abs(base) * dx, sy = dy < 0 ? base - 1 : base + 1; int e = 0, w = y0; for (int x = x0; x < x1 && x < (int)half; ++x) { v[x] *= Db(w); e += add; if (e >= dx) { e -= dx; w += sy; } else w += base; } };
			for (size_t i = 1; i < f.order.size(); ++i) { const unsigned k = f.order[i]; if (used[k]) { hy = y[k] * f.mul; hx = f.x[k]; line(lx, ly, hx, hy); lx = hx; ly = hy; } } if (hx < half) line(hx, hy, half + (hx == half), hy);
		}
		static float Db(int i) { static const std::vector<float> s_table = [] { std::vector<float> t(256); for (int k = 0; k < 256; ++k) t[k] = (float)pow(10.0, (k * 140.0 / 256 - 139.4531) / 20 ); t[255] = 1; return t; }(); return s_table[std::clamp(i, 0, 255)]; }
		static void Rest(const VorbisSetup& s, const VorbisSetup::Residue& r, Bits& b, float** to, const bool* no, unsigned count, unsigned half)
		{
			const bool mixed = r.type == 2; const unsigned length = mixed ? half * count : half, begin = std::min(r.begin, length), end = std::min(r.end, length); const Book& cb = s.m_books[r.book]; const unsigned per = cb.m_dims; if (end <= begin) return; const unsigned parts = (end - begin) / r.size; if (mixed) { bool any = false; for (unsigned i = 0; i < count; ++i) any |= !no[i]; if (!any) return; } const unsigned lines = mixed ? 1 : count; std::vector<uint8_t> kind[2]; for (auto& k : kind) k.assign(parts + per, 0);
			for (unsigned pass = 0; pass < 8; ++pass) for (unsigned p = 0; p < parts;)
			{
				if (!pass) for (unsigned k = 0; k < lines; ++k) if (mixed || !no[k]) { int e = cb.Decode(b); if (e < 0) return; for (unsigned i = per; i--;) { kind[k][p + i] = (uint8_t)(e % r.classes); e /= r.classes; } }
				for (unsigned i = 0; i < per && p < parts; ++i, ++p) for (unsigned k = 0; k < lines; ++k) if (mixed || !no[k])
				{
					const int number = r.books[kind[k][p] * 8 + pass]; if (number < 0 || number >= (int)s.m_books.size()) continue; const Book& book = s.m_books[number]; const unsigned at = begin + p * r.size, d = book.m_dims; if (book.m_values.empty()) continue;
					if (r.type == 0) { const unsigned step = r.size / d; for (unsigned j = 0; j < step; ++j) { const int e = book.Decode(b); if (e < 0) return; for (unsigned l = 0; l < d; ++l) to[k][at + j + l * step] += book.m_values[e * d + l]; } }
					else for (unsigned j = 0; j < r.size;) { const int e = book.Decode(b); if (e < 0) return; for (unsigned l = 0; l < d && j < r.size; ++l, ++j) { const float v = book.m_values[e * d + l]; if (mixed) to[(at + j) % count][(at + j) / count] += v; else to[k][at + j] += v; } }
				}
			}
		}
		std::shared_ptr<Wave> m_wave; std::vector<float> m_out, m_wide, m_tail[2]; unsigned m_outAt = 0; uint32_t m_at = 0, m_block = 0, m_drop = 0; const uint8_t* m_packet = nullptr; unsigned m_previous = 0; bool m_had = false, m_bad = false;
	};
}
