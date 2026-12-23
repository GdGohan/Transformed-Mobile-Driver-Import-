// Decodes every sound of a package and says how it went.  usage: sound_test <books.bin> <file.pck> [id to write as out.wav]
#include "../host/sound_codec.h"
#include <stdio.h>
#include <stdlib.h>
#include <chrono>
#include <map>
using namespace sound;
static std::vector<uint8_t> All(const char* p) { std::vector<uint8_t> v; FILE* f = fopen(p, "rb"); if (!f) return v; fseek(f, 0, SEEK_END); v.resize(ftell(f)); rewind(f); v.resize(fread(v.data(), 1, v.size(), f)); fclose(f); return v; }
int main(int n, char** a)
{
	{ Turn t; t.Make(256); std::vector<float> in(128), out(256); for (auto& v : in) v = rand() / (float)RAND_MAX - 0.5f; t.Inverse(in.data(), out.data()); double worst = 0; for (int i = 0; i < 256; ++i) { double s = 0; for (int k = 0; k < 128; ++k) s += in[k] * cos(M_PI / 512 * (2 * i + 1 + 128) * (2 * k + 1)); worst = std::max(worst, fabs(s - out[i])); } printf("turn: worst difference %g\n", worst); }
	auto raw = All(a[1]); Codebooks books; books.m_at.resize(599); memcpy(books.m_at.data(), raw.data(), 2396); books.m_data = raw.data() + 2396; int bad = 0; for (int i = 0; i < 598; ++i) { Bits b(books.m_data + books.m_at[i], books.m_at[i + 1] - books.m_at[i]); Book k; if (!k.Read(b) || b.m_over || b.m_size - b.m_at > 7) ++bad; } printf("books: %d of 598 wrong\n", bad);
	auto p = All(a[2]); auto u = [&](size_t o) { uint32_t v; memcpy(&v, &p[o], 4); return v; }; const uint32_t lang = u(12), banks = u(16), streams = u(20); size_t at = 24; if (lang + banks + streams + 16 < u(4)) at = 28; at += lang; struct Item { uint32_t id; size_t at, size; }; std::vector<Item> items;
	for (int part = 0; part < 2; ++part) { const uint32_t c = u(at); for (uint32_t i = 0; i < c; ++i) { const size_t e = at + 4 + i * 20; const size_t off = (size_t)u(e + 12) * std::max(1u, u(e + 4)); if (part) items.push_back({ u(e), off, u(e + 8) }); else for (size_t o = off, end = off + u(e + 8), index = 0, count = 0; o + 8 <= end; o += 8 + u(o + 4)) { if (!memcmp(&p[o], "DIDX", 4)) { index = o + 8; count = u(o + 4) / 12; } if (!memcmp(&p[o], "DATA", 4)) for (size_t k = 0; k < count; ++k) items.push_back({ u(index + k * 12), o + 8 + u(index + k * 12 + 4), u(index + k * 12 + 8) }); } } at += part ? streams : banks; }
	int unopened = 0, shorter = 0, loud = 0, jumps = 0; double seconds = 0, spent = 0; std::map<std::pair<unsigned, unsigned>, int> kinds; unsigned long long left = 0, packets = 0;
	for (auto& i : items)
	{
		auto w = std::make_shared<Wave>(); if (!w->Open(&p[i.at], i.size, books)) { if (unopened++ < 5) printf("%u does not open, format %x size %zu\n", i.id, w->m_format, i.size); continue; } kinds[{ w->m_format, w->m_rate }]++;
		auto t0 = std::chrono::steady_clock::now(); Reader r(w); std::vector<float> all((size_t)w->m_samples * w->m_channels); const unsigned got = r.Read(all.data(), w->m_samples); spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); seconds += w->m_samples / (double)w->m_rate; if (got != w->m_samples && shorter++ < 5) printf("%u format %x: %u of %u samples\n", i.id, w->m_format, got, w->m_samples);
		float peak = 0; for (float v : all) peak = std::max(peak, fabsf(v)); if (peak > 1.5f && loud++ < 5) printf("%u format %x: peak %g\n", i.id, w->m_format, peak); left += r.m_left; packets += r.m_count;
		if (w->m_samples > 5000) { const uint32_t s = rand() % (w->m_samples - 3000); r.Seek(s); std::vector<float> some(2000 * w->m_channels); r.Read(some.data(), 2000); double d = 0; for (size_t k = 0; k < some.size(); ++k) d = std::max(d, (double)fabsf(some[k] - all[s * w->m_channels + k])); if (d > 0.001 && jumps++ < 5) printf("%u format %x: after a jump to %u differs %g\n", i.id, w->m_format, s, d); }
		if (n > 3 && i.id == (uint32_t)strtoul(a[3], nullptr, 10)) { FILE* f = fopen("out.wav", "wb"); uint32_t h[11] = { 0x46464952, 36 + (uint32_t)all.size() * 2, 0x45564157, 0x20746d66, 16, 1 | w->m_channels << 16, w->m_rate, w->m_rate * 2 * w->m_channels, 2 * w->m_channels | 16 << 16, 0x61746164, (uint32_t)all.size() * 2 }; fwrite(h, 4, 11, f); for (float v : all) { int16_t s = (int16_t)std::clamp(v * 32767, -32768.0f, 32767.0f); fwrite(&s, 2, 1, f); } fclose(f); }
	}
	for (auto& k : kinds) printf("format %x at %u: %d\n", k.first.first, k.first.second, k.second); printf("%zu sounds, %.0f s decoded in %.1f s; %d unopened, %d too short, %d too loud, %d wrong after a jump; packets with bits left over or too few: %llu of %llu\n", items.size(), seconds, spent, unopened, shorter, loud, jumps, left, packets);
}
