// Decodes a movie by itself: its pictures (YUV 4:2:0) and sound (16 bits) to files.  usage: movie_test <usm> <out.yuv> <out.raw> <most pictures>
#define MOVIE_TEST
#include "../host/movie.h"
#include <chrono>
#include <cstdio>
int main(int c, char** v)
{
	const int f = open(v[1], O_RDONLY); struct stat s; fstat(f, &s); const uint8_t* d = (const uint8_t*)mmap(nullptr, s.st_size, PROT_READ, MAP_SHARED, f, 0); movie::Video video; movie::Adx adx; std::deque<float> heard; FILE *y = fopen(v[2], "wb"), *a = fopen(v[3], "wb"); const int most = atoi(v[4]); int n = 0; double spent = 0; auto put = [&](movie::Picture* p) { if (n++ >= most) return; for (int i = 0; i < p->height; ++i) fwrite(&p->y[i * p->stride], p->width, 1, y); for (auto* q : { &p->u, &p->v }) for (int i = 0; i < p->height / 2; ++i) fwrite(&(*q)[i * p->stride / 2], p->width / 2, 1, y); };
	auto u = [](const uint8_t* p) { return uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; };
	for (size_t at = 0; at + 32 <= (size_t)s.st_size && n < most;) { const uint8_t* h = d + at; const size_t size = u(h + 4); at += 8 + size; if ((h[15] & 3) || memcmp(h, "@SF", 3)) continue; const uint8_t* p = h + 8 + h[9]; const size_t len = size - h[9] - (h[10] << 8 | h[11]); if (h[3] == 'A') { adx.Add(p, len, heard); continue; } movie::Picture* out; const auto t = std::chrono::steady_clock::now(); const bool shown = video.Decode(p, len, out); spent += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); if (shown) put(out); }
	if (n < most && video.Last()) put(video.Last()); for (float x : heard) { int16_t q = (int16_t)lrintf(x * 32768); fwrite(&q, 2, 1, a); } printf("%d pictures of %dx%d, %.2f ms each; sound %d channels %d Hz, %zu of %u\n", n, video.m_width, video.m_height, spent / std::max(1, n), adx.m_channels, adx.m_rate, heard.size() / 2, adx.m_count); return 0;
}
