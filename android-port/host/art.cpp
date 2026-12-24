// Makes the app's look out of the player's own two copies of the game, on the phone itself: the start screen's pictures and letters from the PC version
// (menu_art.py does the same on a computer), and the touch buttons and race screen from the iOS version (touch_ios.py and hud_ios.py; what every step is for is told there).
// The app brings nothing of either; the files that come out stay on the phone.
#include <algorithm>
#include <array>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <unistd.h>
#include <zlib.h>
extern "C" {
#include "windowsmediaphoto.h"
}
#undef min
#undef max
#undef far
#undef near
#include "art_names.h"  // (made by art_names.py out of Re-Transformed: kPackKey and kHudNames)

namespace art
{
	typedef std::vector<uint8_t> Bytes; typedef uint32_t Id; using std::string; using std::vector;
	[[noreturn]] void Fail(const string& why) { throw std::runtime_error(why); }
	const double AR = 4 / 3.0, W = 16 / 9.0;

	// ---- reading, never past the end
	const uint8_t* At(const Bytes& b, size_t o, size_t n) { if (o > b.size() || n > b.size() - o) Fail("a file of the game is cut off"); return b.data() + o; }
	template <class T> T Get(const Bytes& b, size_t o) { T v; memcpy(&v, At(b, o, sizeof(T)), sizeof(T)); return v; }
	uint32_t U(const Bytes& b, size_t o) { return Get<uint32_t>(b, o); }
	double F(const Bytes& b, size_t o) { return Get<float>(b, o); }
	void PutU(Bytes& b, size_t o, uint32_t v) { At(b, o, 4); memcpy(&b[o], &v, 4); }
	void PutF(Bytes& b, size_t o, double v) { const float f = float(v); At(b, o, 4); memcpy(&b[o], &f, 4); }
	void AddU(Bytes& b, uint32_t v) { const uint8_t* p = (const uint8_t*)&v; b.insert(b.end(), p, p + 4); }
	void AddF(Bytes& b, double v) { const float f = float(v); const uint8_t* p = (const uint8_t*)&f; b.insert(b.end(), p, p + 4); }
	void AddH(Bytes& b, int v) { const int16_t s = int16_t(v); const uint8_t* p = (const uint8_t*)&s; b.insert(b.end(), p, p + 2); }
	string Text(const Bytes& b, size_t o) { At(b, o, 1); size_t e = o; while (e < b.size() && b[e]) ++e; return string((const char*)&b[o], e - o); }
	Bytes File(const string& p, int64_t at = 0, int64_t n = -1)
	{
		FILE* f = fopen(p.c_str(), "rb"); if (!f) Fail("cannot open " + p.substr(p.rfind('/') + 1));
		if (n < 0) { fseeko(f, 0, SEEK_END); n = ftello(f) - at; } if (n < 0 || n > (1 << 28)) { fclose(f); Fail("not a good size: " + p.substr(p.rfind('/') + 1)); }
		Bytes b(n); fseeko(f, at, SEEK_SET); const size_t got = fread(b.data(), 1, n, f); fclose(f); if (int64_t(got) != n) Fail("cut off: " + p.substr(p.rfind('/') + 1)); return b;
	}
	void Save(const string& p, const void* d, size_t n, const void* d2 = nullptr, size_t n2 = 0)
	{
		const string part = p + ".part"; FILE* f = fopen(part.c_str(), "wb"); if (!f) Fail("cannot write " + p.substr(p.rfind('/') + 1));
		bool good = fwrite(d, 1, n, f) == n && (!n2 || fwrite(d2, 1, n2, f) == n2); good &= !fclose(f); if (!good || rename(part.c_str(), p.c_str())) { remove(part.c_str()); Fail("cannot write " + p.substr(p.rfind('/') + 1)); }
	}
	Bytes Inflate(const uint8_t* d, size_t n)
	{
		z_stream z = {}; if (inflateInit(&z) != Z_OK) Fail("no memory"); Bytes out; z.next_in = (Bytef*)d; z.avail_in = uInt(n); int r = Z_OK;
		while (r == Z_OK) { const size_t at = out.size(); if (at > (1 << 28)) break; out.resize(at + (1 << 20)); z.next_out = &out[at]; z.avail_out = 1 << 20; r = inflate(&z, Z_NO_FLUSH); out.resize(out.size() - z.avail_out); if (r == Z_OK && !z.avail_in && z.avail_out) break; }
		inflateEnd(&z); if (r != Z_STREAM_END) Fail("a packed file of the game is damaged"); return out;
	}
	Id Hash(const string& s)  // the games' name hash
	{
		const uint8_t* k = (const uint8_t*)s.data(); const size_t n = s.size(); uint32_t a = 0x9E3779B9, b = a, c = 0x04C11DB7; size_t i = 0;
		auto mix = [&] { for (auto& p : { std::array<int, 3>{ 13, 8, 13 }, { 12, 16, 5 }, { 3, 10, 15 } }) { a = (a - b - c) ^ (c >> p[0]); b = (b - c - a) ^ (a << p[1]); c = (c - a - b) ^ (b >> p[2]); } };
		auto g = [&](size_t o, size_t most) { uint32_t v = 0; for (size_t j = 0; j < most && o + j < n; ++j) v |= uint32_t(k[o + j]) << (8 * j); return v; };
		for (; n - i >= 12; i += 12) { a += g(i, 4); b += g(i + 4, 4); c += g(i + 8, 4); mix(); }
		a += g(i, 4); b += g(i + 4, 4); c += uint32_t(n) + (g(i + 8, 3) << 8); mix(); return c;
	}

	// ---- the game's packs (packs.py)
	struct Place { uint32_t pack, at, size; };
	Bytes Toc(Bytes t) { for (size_t i = 0; i < t.size(); ++i) t[i] ^= uint8_t(kPackKey[i & 1023] << 4 | kPackKey[i & 1023] >> 4); return t; }
	bool Find(const Bytes& t, const string& want, Place& r)
	{
		const uint32_t ent = U(t, 20), nam = U(t, 24);
		std::function<bool(uint32_t, const string&, int)> walk = [&](uint32_t i, const string& path, int deep)
		{
			const size_t e = ent + 24ull * i; string p; if (i) { char h[12]; snprintf(h, 12, "%08x", U(t, e)); const string n = nam ? Text(t, nam + size_t(U(t, e + 20))) : h; p = path.empty() ? n : path + '/' + n; }
			if (U(t, e + 4) & 1) { if (deep > 20 || (!p.empty() && want.compare(0, p.size(), p))) return false; for (uint32_t c = 0, at = U(t, e + 12), n = U(t, e + 16); c < n; ++c) if (at + c && walk(at + c, p, deep + 1)) return true; return false; }
			if (p != want) return false; r = { U(t, e + 8), U(t, e + 12), U(t, e + 16) }; return true;
		};
		return walk(0, "", 0);
	}

	vector<int64_t> Sizes(const Bytes& t)  // how large each part of a pack has to be
	{
		vector<int64_t> r; const uint32_t ent = U(t, 20); std::function<void(uint32_t, int)> walk = [&](uint32_t i, int deep)
		{
			const size_t e = ent + 24ull * i; const uint32_t at = U(t, e + 12), n = U(t, e + 16); if (U(t, e + 4) & 1) { if (deep > 20 || n > t.size()) Fail("not a pack"); for (uint32_t c = 0; c < n; ++c) if (at + c) walk(at + c, deep + 1); return; }
			const uint32_t p = U(t, e + 8); if (p > 99) Fail("not a pack"); if (r.size() <= p) r.resize(p + 1); r[p] = std::max(r[p], int64_t(at) + n);
		};
		walk(0, 0); return r;
	}

	// ---- pictures
	struct Sheet { int w = 0, h = 0; Bytes px; };  // red green blue alpha
	struct Pic { int w = 0, h = 0; vector<double> v; Pic() {} Pic(int a, int b) : w(a), h(b), v(size_t(a) * b * 4) {} double* at(int x, int y) { return &v[(size_t(y) * w + x) * 4]; } const double* at(int x, int y) const { return &v[(size_t(y) * w + x) * 4]; } };
	Sheet Jxr(const Bytes& d, int w, int h)  // JPEG XR
	{
		uint32_t at = 0, n = 0, pw = 0, ph = 0; bool blue = true; size_t e = U(d, 4); const int tags = Get<uint16_t>(d, e); e += 2; static const uint8_t bgra[16] = { 0x24, 0xc3, 0xdd, 0x6f, 0x03, 0x4e, 0xfe, 0x4b, 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0f };
		for (int i = 0; i < tags; ++i, e += 12) { const int tag = Get<uint16_t>(d, e); const uint32_t v = U(d, e + 8); if (tag == 0xbc01) blue = !memcmp(At(d, v, 16), bgra, 16); else if (tag == 0xbc80) pw = v; else if (tag == 0xbc81) ph = v; else if (tag == 0xbcc0) at = v; else if (tag == 0xbcc1) n = v; }
		if (!blue || int(pw) != w || int(ph) != h || !at) Fail("a picture of the iOS version is of another kind"); n = std::min<uint32_t>(n, uint32_t(d.size()) - std::min<uint32_t>(at, uint32_t(d.size()))); At(d, at, n);
		WMPStream* s = nullptr; if (CreateWS_Memory(&s, (void*)(d.data() + at), n) != WMP_errSuccess) Fail("no memory");
		CWMImageInfo info = {}; CWMIStrCodecParam par = {}; par.pWStream = s; Sheet r; r.w = w; r.h = h; r.px.assign(size_t(w) * h * 4 + 256, 0); CTXSTRCODEC c = nullptr; bool good = ImageStrDecGetInfo(&info, &par) == ICERR_OK && int(info.cWidth) == w && int(info.cHeight) == h;
		if (good)
		{
			info.oOrientation = O_NONE; info.cfColorFormat = CF_RGB; info.bdBitDepth = BD_8; info.cBitsPerUnit = 32; info.bRGB = 1; info.cROILeftX = info.cROITopY = 0; info.cROIWidth = w; info.cROIHeight = h; info.cThumbnailWidth = w; info.cThumbnailHeight = h; info.bSkipFlexbits = 0; info.cLeadingPadding = 0; info.fPaddedUserBuffer = 0;
			par.uAlphaMode = 2; par.sbSubband = SB_ALL; par.fMeasurePerf = 0; CWMImageBufferInfo b = {}; b.pv = r.px.data(); b.cLine = h; b.cbStride = size_t(w) * 4;
			good = ImageStrDecInit(&info, &par, &c) == ICERR_OK;
#ifdef REENTRANT_MODE
			for (unsigned i = 0; good && i <= unsigned(h + 15) / 16; ++i) { size_t lines = 0; b.uiFirstMBRow = b.uiLastMBRow = i; good = ImageStrDecDecode(c, &b, &lines) == ICERR_OK; }
#else
			good = good && ImageStrDecDecode(c, &b) == ICERR_OK;
#endif
			if (c) ImageStrDecTerm(c);
		}
		CloseWS_Memory(&s); if (!good) Fail("a picture of the iOS version cannot be read"); r.px.resize(size_t(w) * h * 4); return r;
	}
	Sheet Pvrtc4(const Bytes& d, int w, int h)
	{
		const int bw = w / 4, bh = h / 4; At(d, 0, size_t(bw) * bh * 8); vector<uint32_t> m(bw * bh), c(bw * bh);
		for (int y = 0; y < bh; ++y) for (int x = 0; x < bw; ++x) { size_t z = 0; for (int i = 0; i < 12; ++i) z |= size_t(y >> i & 1) << (2 * i) | size_t(x >> i & 1) << (2 * i + 1); m[y * bw + x] = U(d, z * 8); c[y * bw + x] = U(d, z * 8 + 4); }
		auto col = [](uint32_t v, bool B, int* o)
		{
			if (v >> 15 & 1) { o[0] = v >> 10 & 31; o[1] = v >> 5 & 31; if (B) o[2] = v & 31; else { const int b = v >> 1 & 15; o[2] = b << 1 | b >> 3; } o[3] = 15; return; }
			const int r = v >> 8 & 15, g = v >> 4 & 15; o[0] = r << 1 | r >> 3; o[1] = g << 1 | g >> 3; if (B) { const int b = v & 15; o[2] = b << 1 | b >> 3; } else { const int b = v >> 1 & 7; o[2] = b << 2 | b >> 1; } o[3] = (v >> 12 & 7) << 1;
		};
		vector<std::array<int, 4>> A(bw * bh), B(bw * bh); for (int i = 0; i < bw * bh; ++i) { col(c[i] & 0xffff, false, A[i].data()); col(c[i] >> 16, true, B[i].data()); }
		Sheet r; r.w = w; r.h = h; r.px.resize(size_t(w) * h * 4); static const int k0[4] = { 0, 3, 5, 8 }, k1[4] = { 0, 4, 4, 8 };
		for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
		{
			const int ax = x - 2, ay = y - 2, fx = ax & 3, fy = ay & 3, x0 = ((ax >> 2) + bw) % bw, y0 = ((ay >> 2) + bh) % bh, x1 = (x0 + 1) % bw, y1 = (y0 + 1) % bh, b = (y >> 2) * bw + (x >> 2), bits = m[b] >> (((y & 3) * 4 + (x & 3)) * 2) & 3, md = c[b] & 1, k = md ? k1[bits] : k0[bits];
			for (int i = 0; i < 4; ++i)
			{
				auto up = [&](const vector<std::array<int, 4>>& P) { const int s = (P[y0 * bw + x0][i] * (4 - fx) + P[y0 * bw + x1][i] * fx) * (4 - fy) + (P[y1 * bw + x0][i] * (4 - fx) + P[y1 * bw + x1][i] * fx) * fy; return i < 3 ? (s >> 1) + (s >> 6) : s + (s >> 4); };
				r.px[(size_t(y) * w + x) * 4 + i] = i == 3 && md && bits == 2 ? 0 : uint8_t((up(A) * (8 - k) + up(B) * k) >> 3);
			}
		}
		return r;
	}
	Sheet Dds(const Bytes& d)
	{
		Sheet r; r.h = int(U(d, 12)); r.w = int(U(d, 16)); if (r.w < 1 || r.h < 1 || r.w > 8192 || r.h > 8192) Fail("a picture of the PC version has an odd size"); r.px.resize(size_t(r.w) * r.h * 4);
		if (memcmp(At(d, 84, 3), "DXT", 3)) { At(d, 128, r.px.size()); for (size_t i = 0; i < r.px.size(); i += 4) { r.px[i] = d[128 + i + 2]; r.px[i + 1] = d[128 + i + 1]; r.px[i + 2] = d[128 + i]; r.px[i + 3] = d[128 + i + 3]; } return r; }
		const char kind = char(d[87]); const size_t each = kind == '1' ? 8 : 16, bw = r.w / 4, bh = r.h / 4; At(d, 128, bw * bh * each);
		for (size_t n = 0; n < bw * bh; ++n)
		{
			const uint8_t* b = &d[128 + n * each]; int al[16]; for (int& a : al) a = 255;
			if (kind == '3') for (int i = 0; i < 16; ++i) al[i] = (b[i / 2] >> (4 * (i & 1)) & 15) * 17;
			else if (kind == '5') { const int a0 = b[0], a1 = b[1]; int t[8] = { a0, a1 }; for (int i = 0; i < 6; ++i) t[i + 2] = a0 > a1 ? ((6 - i) * a0 + (i + 1) * a1) / 7 : i < 4 ? ((4 - i) * a0 + (i + 1) * a1) / 5 : i == 4 ? 0 : 255; uint64_t q = 0; for (int i = 0; i < 6; ++i) q |= uint64_t(b[2 + i]) << (8 * i); for (int i = 0; i < 16; ++i) al[i] = t[q >> (3 * i) & 7]; }
			const uint8_t* c = b + each - 8; const int c0 = c[0] | c[1] << 8, c1 = c[2] | c[3] << 8; int P[4][3] = { { (c0 >> 11) * 255 / 31, (c0 >> 5 & 63) * 255 / 63, (c0 & 31) * 255 / 31 }, { (c1 >> 11) * 255 / 31, (c1 >> 5 & 63) * 255 / 63, (c1 & 31) * 255 / 31 } }; for (int i = 0; i < 3; ++i) { P[2][i] = (2 * P[0][i] + P[1][i]) / 3; P[3][i] = (P[0][i] + 2 * P[1][i]) / 3; }
			for (int i = 0; i < 16; ++i) { uint8_t* o = &r.px[((n / bw * 4 + i / 4) * r.w + n % bw * 4 + i % 4) * 4]; const int* p = P[c[4 + i / 4] >> (2 * (i % 4)) & 3]; o[0] = uint8_t(p[0]); o[1] = uint8_t(p[1]); o[2] = uint8_t(p[2]); o[3] = uint8_t(al[i]); }
		}
		return r;
	}
	struct Cut { int x0, y0, x1, y1; int w() const { return x1 - x0; } int h() const { return y1 - y0; } };
	Cut CutOf(const Sheet& s, const std::array<double, 8>& uv)
	{
		double u0 = uv[0], u1 = u0, v0 = uv[1], v1 = v0; for (int i = 0; i < 8; i += 2) { u0 = std::min(u0, uv[i]); u1 = std::max(u1, uv[i]); v0 = std::min(v0, uv[i + 1]); v1 = std::max(v1, uv[i + 1]); }
		auto n = [](double v, int most) { return std::max(0, std::min(most, int(nearbyint(v * most)))); }; return { n(u0, s.w), n(v0, s.h), n(u1, s.w), n(v1, s.h) };
	}
	void Png(const string& to, int w, int h, int ch, const Bytes& px)
	{
		Bytes raw; raw.reserve((size_t(w) * ch + 1) * h); for (int y = 0; y < h; ++y) { raw.push_back(0); raw.insert(raw.end(), px.begin() + size_t(y) * w * ch, px.begin() + size_t(y + 1) * w * ch); }
		uLongf n = compressBound(raw.size()); Bytes z(n); if (compress2(z.data(), &n, raw.data(), raw.size(), 6) != Z_OK) Fail("no memory"); z.resize(n);
		Bytes out = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' }; auto big = [&](uint32_t v) { for (int i = 24; i >= 0; i -= 8) out.push_back(uint8_t(v >> i)); };
		auto part = [&](const char* t, const Bytes& d) { big(uint32_t(d.size())); const size_t at = out.size(); out.insert(out.end(), t, t + 4); out.insert(out.end(), d.begin(), d.end()); big(uint32_t(crc32(0, &out[at], uInt(out.size() - at)))); };
		Bytes head; for (uint32_t v : { uint32_t(w), uint32_t(h) }) for (int i = 24; i >= 0; i -= 8) head.push_back(uint8_t(v >> i)); for (int v : { 8, ch == 4 ? 6 : 2, 0, 0, 0 }) head.push_back(uint8_t(v));
		part("IHDR", head); part("IDAT", z); part("IEND", {}); Save(to, out.data(), out.size());
	}

	// ---- the scenes
	struct Glyph { uint32_t pic; int x, y, w, h, a, b; uint16_t ch; int left, step, up; uint16_t shown; };
	struct Font { vector<Glyph> glyphs; vector<uint32_t> disp, kdisp, pairs; uint32_t unknown; int32_t line; };
	typedef vector<std::pair<Id, Font>> Fonts;
	const Font& FontOf(const Fonts& f, Id n) { for (auto& q : f) if (q.first == n) return q.second; Fail("letters are missing in the game's files"); }
	Fonts ReadFonts(const Bytes& b)
	{
		Fonts r; const uint32_t n = U(b, 8), pp = U(b, 16); auto list = [&](uint32_t at, uint32_t count) { vector<uint32_t> v; for (uint32_t i = 0; i < count; ++i) v.push_back(U(b, at + 4ull * i)); return v; };
		for (uint32_t q : list(pp, n))
		{
			const int c = Get<uint16_t>(b, q + 4), k = Get<uint16_t>(b, q + 6); const uint32_t d = U(b, q + 8), kd = U(b, q + 12), g = U(b, q + 16), kp = U(b, q + 20); Font f;
			for (int i = 0; i < c; ++i) { const size_t o = g + 0x24 * size_t(i); auto s = [&](int at) { return int(Get<int16_t>(b, o + at)); }; f.glyphs.push_back({ U(b, o), int(U(b, o + 4)), int(U(b, o + 8)), int(U(b, o + 12)), int(U(b, o + 16)), s(20), s(22), Get<uint16_t>(b, o + 24), s(26), s(28), s(30), Get<uint16_t>(b, o + 32) }); }
			f.disp = list(d, c); if (k) { f.kdisp = list(kd, k); f.pairs = list(kp, 2 * k); } f.unknown = U(b, q + 0x18); f.line = int32_t(U(b, q + 0x1c)); const Id name = U(b, q); bool had = false; for (auto& x : r) if (x.first == name) { x.second = f; had = true; } if (!had) r.push_back({ name, std::move(f) });
		}
		return r;
	}
	struct Lists { uint32_t at; int count; double w, h; };  // an object's key frames
	struct Object { string type; uint32_t at; };
	struct Scene
	{
		std::map<string, Bytes> c; Bytes k, o; Fonts fonts; std::unordered_map<Id, string> text; std::unordered_map<Id, Lists> kf; std::unordered_map<Id, Object> obj; std::unordered_map<Id, std::pair<std::array<double, 8>, uint32_t>> rec; std::map<uint32_t, Sheet> sheets;
		virtual ~Scene() {}
		void Chunks(const Bytes& b)
		{
			size_t p = 0; while (p + 16 <= b.size() && !memcmp(&b[p + 12], "\x11\x22\x33\x44", 4)) { const uint32_t sz = U(b, p + 4), d = U(b, p + 8); const uint8_t* q = At(b, p + 16, d); c.emplace(string((const char*)&b[p], 4), Bytes(q, q + d)); if (!sz) break; p += sz; }
			k = c.count("KFRM") ? c["KFRM"] : Bytes(8); o = c.count("OBJS") ? c["OBJS"] : Bytes(20); if (c.count("FONT")) fonts = ReadFonts(c["FONT"]);
			const Bytes& q = c["TEXT"]; for (uint32_t i = 0, n = U(q, 8), e = U(q, 16); i < n; ++i) text[U(q, e + 12ull * i)] = U(q, e + 12ull * i + 4) < q.size() ? Text(q, U(q, e + 12ull * i + 4)) : string();
			for (uint32_t i = 0, n = U(k, 0); i < n; ++i) { const size_t e = 4 + 20ull * i; kf[U(k, e)] = { U(k, e + 4), Get<uint16_t>(k, e + 8), F(k, e + 12), F(k, e + 16) }; }
			for (uint32_t i = 0, n = U(o, 8), e = U(o, 16); i < n; ++i) { const size_t a = e + 16ull * i; const uint8_t* t = At(o, a + 4, 4); obj[U(o, a)] = { string((const char*)t, 4), U(o, a + 8) }; }
		}
		virtual Sheet Read(uint32_t p) = 0;
		const Sheet& SheetOf(uint32_t p) { auto i = sheets.find(p); if (i == sheets.end()) i = sheets.emplace(p, Read(p)).first; return i->second; }
		const Sheet& Picture(Id name, Cut& cut) { auto i = rec.find(name); if (i == rec.end()) Fail("a picture is missing in the game's files"); const Sheet& s = SheetOf(i->second.second); cut = CutOf(s, i->second.first); return s; }
		const Object& Of(Id i) const { auto q = obj.find(i); if (q == obj.end()) Fail("a part of the screen is missing in the game's files"); return q->second; }
		const Lists& Frames(Id i) const { auto q = kf.find(i); if (q == kf.end()) Fail("a movement is missing in the game's files"); return q->second; }
		vector<Id> Kids(const Object& q) const { vector<Id> r; if (q.type != "GROP") return r; const uint32_t n = U(o, q.at + 0x1c), p = U(o, q.at + 0x20); for (uint32_t i = 0; i < n; ++i) r.push_back(U(o, p + 4ull * i)); return r; }
	};
	struct Pc : Scene  // the Windows version's
	{
		vector<std::pair<uint32_t, uint32_t>> pk;
		Pc(const string& data, const Bytes& toc, const string& name)
		{
			Place q; if (!Find(toc, "ui/frontend/" + name + ".stz", q)) Fail(name + " is not in this PC version"); char ext[8]; snprintf(ext, 8, ".M%02u", q.pack); const Bytes p = File(data + "/Frontend" + ext, q.at, q.size); At(p, 0, 73); Chunks(Inflate(&p[72], p.size() - 72));
			const Bytes& t = c["PTEX"]; const uint32_t cnt = U(t, 0), n = U(t, 4), at = U(t, 8); for (uint32_t i = 0; i < n; ++i) pk.push_back({ U(t, at + 8ull * i), U(t, at + 8ull * i + 4) });
			for (uint32_t i = 0; i < cnt; ++i) { std::array<double, 8> uv; for (int j = 0; j < 8; ++j) uv[j] = F(t, 16 + 40ull * i + 4 * j); rec[U(t, 12 + 40ull * i)] = { uv, U(t, 48 + 40ull * i) }; }
		}
		Sheet Read(uint32_t p) override { if (p >= pk.size()) Fail("a sheet is missing in the PC version"); const Bytes& t = c["PTEX"]; const uint8_t* d = At(t, pk[p].first, pk[p].second); return Dds(Bytes(d, d + pk[p].second)); }
	};
	const char* const kLanguages[] = { "en", "fr", "ge", "it", "sp" };
	const char* const kIos[] = { "ioshud_elements/ioshud_elements_en", "iostrack_intro/iostrack_intro_en", "iostrack_intro/iostrack_intro_fr", "iostrack_intro/iostrack_intro_ge", "iostrack_intro/iostrack_intro_it", "iostrack_intro/iostrack_intro_sp" };
	string IosName(const string& n) { return n.substr(n.find('/') + 1) + ".sip"; }  // (how the app keeps it)
	struct Draw { uint32_t layer; Id name, tex; double w, h, N[6], al, col[3]; };
	typedef std::unordered_map<Id, double> Times;
	struct Ios : Scene
	{
		struct Pack { uint32_t w, h, bpp, kind, at, size; }; vector<Pack> pack; Bytes gpu; std::map<string, Bytes> relocations;  // (per chunk the places of its addresses)
		Ios(const string& folder, const string& name)
		{
			const Bytes b = File(folder + "/" + IosName(name)); vector<uint32_t> cs; for (size_t i = 48; U(b, i); i += 4) cs.push_back(U(b, i));
			vector<Bytes> out(cs.size()); int slot[3] = { 0, 1, 2 }; int nxt = 3; size_t p = U(b, 8); const int count = int(cs.size());
			for (bool any = true; any; ) { any = false; for (int& s : slot) { if (s < 0) continue; if (s >= count) { s = -1; continue; } const size_t n = std::min<size_t>(32768, cs[s] - out[s].size()); const uint8_t* d = At(b, p, n); out[s].insert(out[s].end(), d, d + n); p += n; if (out[s].size() == cs[s]) { s = nxt < count ? nxt : -1; ++nxt; } any = true; } }
			const int n = At(b, 28, 1)[0], m = At(b, 36, 1)[0]; if (n + m > count) Fail("a file of the iOS version is damaged"); Bytes scene; for (int i = 0; i < n + m; ++i) { const Bytes q = Inflate(out[i].data(), out[i].size()); Bytes& to = i < n ? scene : gpu; to.insert(to.end(), q.begin(), q.end()); }
			Bytes relo; for (int i = n + m; i < count; ++i) { const Bytes q = Inflate(out[i].data(), out[i].size()); relo.insert(relo.end(), q.begin(), q.end()); }
			for (size_t at = 0; at + 20 <= relo.size(); ) { const uint32_t size = U(relo, at + 4), used = U(relo, at + 8); if (size < 16 || used < 4) break; const uint8_t* q = At(relo, at + 16, used); relocations[string((const char*)q, 4)].assign(q + 4, q + used); at += size; }
			Chunks(scene); const Bytes& t = c["PTEX"]; const uint32_t packs = U(t, 0), cnt = U(t, 4); for (uint32_t i = 0; i < packs; ++i) { Pack q; memcpy(&q, At(t, 12 + 32ull * i, 24), 24); pack.push_back(q); }
			const size_t e = 8 + 32ull * packs; for (uint32_t i = 0; i < cnt; ++i) { std::array<double, 8> uv; for (int j = 0; j < 8; ++j) uv[j] = F(t, e + 4 + 56ull * i + 4 * j); rec[U(t, e + 56ull * i)] = { uv, U(t, e + 36 + 56ull * i) }; }
		}
		Sheet Read(uint32_t p) override
		{
			if (p >= pack.size()) Fail("a sheet is missing in the iOS version"); const Pack& q = pack[p]; if (q.w < 16 || q.h < 16 || q.w > 4096 || q.h > 4096) Fail("a sheet of the iOS version has an odd size"); const uint8_t* g = At(gpu, q.at, q.size); const Bytes d(g, g + q.size);
			return q.kind == 7 ? Jxr(d, q.w, q.h) : Pvrtc4(d, q.w, q.h);
		}
		struct State { double w, h, org[2], p[5], al, col[3]; };
		State StateOf(Id i, double t) const  // an object at a frame
		{
			const Object& q = Of(i); const bool tx = q.type == "TXTR"; const Lists& l = Frames(U(o, q.at + (tx ? 8 : 0))); struct Key { double t, v[5]; uint8_t c[4]; }; vector<Key> f;
			for (int j = 0; j < l.count; ++j) { const size_t a = l.at + 0x28ull * j; Key x; x.t = U(k, a + 4); for (int m = 0; m < 4; ++m) x.v[m] = F(k, a + 12 + 4 * m); x.v[4] = F(k, a + 32); memcpy(x.c, At(k, a + 8, 4), 4); f.push_back(x); }
			const Key *a = nullptr, *b = nullptr; for (auto& x : f) { if (x.t <= t) a = &x; else if (!b) b = &x; } if (!a) Fail("a movement of the iOS version is damaged"); if (!b) b = a; const double s = b != a ? (t - a->t) / (b->t - a->t) : 0;
			State r; r.w = l.w; r.h = l.h; for (int m = 0; m < 2; ++m) r.org[m] = F(o, q.at + (tx ? 0x34 : 0x14) + 4 * m); for (int m = 0; m < 5; ++m) r.p[m] = a->v[m] + (b->v[m] - a->v[m]) * s; r.al = a->c[3] + (double(b->c[3]) - a->c[3]) * s; for (int m = 0; m < 3; ++m) r.col[m] = a->c[m]; return r;
		}
		void Draws(Id i, const Times& times, vector<Draw>& out, const std::array<double, 6>& M = { 1, 0, 0, 1, 0, 0 }, int deep = 0) const
		{
			auto q = obj.find(i); if (q == obj.end() || deep > 30 || (q->second.type != "TXTR" && q->second.type != "GROP")) return; auto w = times.find(i); const State s = StateOf(i, w == times.end() ? 0 : w->second);
			const double ox = s.org[0] * AR, oy = s.org[1], x = s.p[0], y = s.p[1], sx = s.p[2], sy = s.p[3], c = cos(s.p[4]), sn = sin(s.p[4]), L[4] = { c * sx, -sn * sy, sn * sx, c * sy }, T[2] = { x * AR + ox - (L[0] * ox + L[1] * oy), y + oy - (L[2] * ox + L[3] * oy) };
			const std::array<double, 6> N = { M[0] * L[0] + M[1] * L[2], M[0] * L[1] + M[1] * L[3], M[2] * L[0] + M[3] * L[2], M[2] * L[1] + M[3] * L[3], M[0] * T[0] + M[1] * T[1] + M[4], M[2] * T[0] + M[3] * T[1] + M[5] };
			if (q->second.type == "TXTR") { Draw d; d.layer = U(o, q->second.at + 0x30); d.name = i; d.tex = U(o, q->second.at); d.w = s.w * AR; d.h = s.h; for (int j = 0; j < 6; ++j) d.N[j] = N[j]; d.al = s.al; for (int j = 0; j < 3; ++j) d.col[j] = s.col[j]; out.push_back(d); }
			else if (s.al != 0) for (Id n : Kids(q->second)) Draws(n, times, out, N, deep + 1);
		}
		std::map<Id, Pic> ready;
		const Pic& Soft(Id name)  // premultiplied
		{
			auto i = ready.find(name); if (i != ready.end()) return i->second; Cut c; const Sheet& s = Picture(name, c); Pic p(c.w(), c.h());
			for (int y = 0; y < p.h; ++y) for (int x = 0; x < p.w; ++x) { const uint8_t* q = &s.px[(size_t(y + c.y0) * s.w + x + c.x0) * 4]; double* v = p.at(x, y); for (int m = 0; m < 3; ++m) v[m] = q[m] * (q[3] / 255.0); v[3] = q[3]; } return ready.emplace(name, std::move(p)).first->second;
		}
	};

	// ---- the race screen (hud_ios.py)
	const Id FIRST = 0x70560000, FONTS = 0x70570000, PICS = 0x70550800, GLYPHS = 0x70550a00, INTRO_KF = 0x70568000, BAND = 0x43a98fb7, BOLD_PC = 0x9c35edd5, DIN_PC = 0xae7e8f6d; const double SCALE = 768 / 640.0, LEFT = W / 2 - SCALE * AR / 2, TOP = .5 - SCALE / 2;
	typedef vector<std::pair<Id, Pic>> Pics;
	Pic Twice(const Pic& a)
	{
		auto up = [](const Pic& a)  // twice as high, and its rows and columns the other way round
		{
			const int n = a.h; Pic r(2 * n, a.w); for (int j = 0; j < 2 * n; ++j) { const double x = (j + .5) / 2 - .5; const int i = int(floor(x)); const double t = x - i; auto g = [&](int k) { return std::max(0, std::min(n - 1, i + k)); }; const double w0 = -.5 * t + t * t - .5 * (t * t * t), w1 = 1 - 2.5 * t * t + 1.5 * (t * t * t), w2 = .5 * t + 2 * t * t - 1.5 * (t * t * t), w3 = -.5 * t * t + .5 * (t * t * t);
				for (int q = 0; q < a.w; ++q) for (int m = 0; m < 4; ++m) r.at(j, q)[m] = a.at(q, g(-1))[m] * w0 + a.at(q, g(0))[m] * w1 + a.at(q, g(1))[m] * w2 + a.at(q, g(2))[m] * w3; } return r;
		};
		Pic r = up(up(a)); for (size_t i = 0; i < r.v.size(); i += 4) { for (int m = 0; m < 4; ++m) r.v[i + m] = std::max(0.0, std::min(255.0, r.v[i + m])); for (int m = 0; m < 3; ++m) r.v[i + m] = std::min(r.v[i + m], r.v[i + 3]); } return r;
	}
	void TwoLevel(const vector<Id>& names, vector<uint32_t>& disp, vector<Id>& slot)
	{
		const uint32_t n = uint32_t(names.size()); vector<vector<Id>> B(n); for (Id k : names) B[k % n].push_back(k); disp.assign(n, 0); slot.assign(n, 0); vector<bool> full(n); vector<uint32_t> order(n); for (uint32_t i = 0; i < n; ++i) order[i] = i;
		std::stable_sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return B[a].size() > B[b].size(); });
		for (uint32_t b : order) { if (B[b].empty()) continue; for (uint32_t d = 0;; ++d) { std::set<uint32_t> S; bool good = true; for (Id k : B[b]) { const uint32_t x = (d ^ k) % n; good = good && S.insert(x).second && !full[x]; } if (!good) { if (d > 100000000) Fail("no order found for the names"); continue; } disp[b] = d; for (Id k : B[b]) { slot[(d ^ k) % n] = k; full[(d ^ k) % n] = true; } break; } }
	}
	struct Blob { Bytes b = Bytes(64); vector<uint32_t> fix; uint32_t Add(const Bytes& d, uint32_t align = 4) { while (b.size() % align) b.push_back(0); const uint32_t o = uint32_t(b.size()); b.insert(b.end(), d.begin(), d.end()); return o; } void Link(uint32_t at, uint32_t to) { PutU(b, at, to); fix.push_back(at); } };
	Bytes Words(const vector<uint32_t>& v) { Bytes b; for (uint32_t x : v) AddU(b, x); return b; }
	struct PcFont { const vector<Glyph>* glyphs = nullptr; const Pic* page = nullptr; const std::map<int, std::pair<int, int>>* at = nullptr; };
	void Fit(Ios& S, const vector<Glyph>& G, const PcFont& Q, double& sx, double& sy)
	{
		auto first = [](const vector<Glyph>& G, uint16_t ch) -> size_t { for (size_t i = 0; i < G.size(); ++i) if (G[i].ch == ch) return i; Fail("a letter is missing in the game's files"); };
		auto high = [](int h, const std::function<double(int)>& row) { int a = -1, b = -1; for (int y = 0; y < h; ++y) if (row(y) > 127) { if (a < 0) a = y; b = y; } if (a < 0) Fail("a letter of the game is empty"); return b - a + 1; };
		auto ios = [&](uint16_t ch) { const Glyph& g = G[first(G, ch)]; const Pic& p = S.Soft(g.pic); return high(g.h, [&](int y) { double m = 0; for (int x = 0; x < g.w; ++x) if (g.x + x < p.w && g.y + y < p.h) { const double* v = p.at(g.x + x, g.y + y); m = std::max({ m, v[0], v[1], v[2] }); } return m; }); };
		auto pc = [&](uint16_t ch) { const size_t i = first(*Q.glyphs, ch); const Glyph& g = (*Q.glyphs)[i]; const auto at = Q.at->at(int(i)); return high(g.h, [&](int y) { double m = 0; for (int x = 0; x < g.w; ++x) m = std::max(m, Q.page->at(at.first + x, at.second + y)[3]); return m; }); };
		auto width = [&](const vector<Glyph>& G, const char* t) { int n = 0; for (; *t; ++t) n += G[first(G, uint8_t(*t))].step; return n; };
		bool l = false; for (auto& g : G) l |= g.ch == 'L'; const char* t = l ? "LAP 2ND" : "TAP TO"; sy = double(ios(*t)) / pc(*t) / 768; sx = double(width(G, t)) / width(*Q.glyphs, t) / 768; sx = std::min(std::max(sx, sy * .94), sy * 1.06);
	}
	struct Keep { std::unique_ptr<Pc> pc; Fonts pcf; std::map<Id, Pic> white; std::map<Id, std::map<int, std::pair<int, int>>> at; PcFont font; Id name = 0; double sx = 0, sy = 0; bool there = false; };  // the race screen's letters, which the introduction uses too
	struct Key { Id name; uint32_t t; uint8_t col[4]; double x, y, sx, sy; uint8_t raw[4]; double r, s; Bytes more; };
	void Hud(Ios& S, const string& data, const Bytes& toc, Pics& pics, Keep& L, bool intro, const vector<std::pair<string, string>>& strings, const string& out)
	{
		const string SCENE = intro ? "INLINE3_TRACK_INTRO\\" : "HUD_1PLAYER_P1\\"; const Id KF = intro ? INTRO_KF : FIRST; auto I = [&](const string& n) { return isdigit(uint8_t(n[0])) ? Id(strtoul(n.c_str(), nullptr, 16)) : Hash(SCENE + n); };
		std::unique_ptr<Pc> own(new Pc(data, toc, intro ? "track_intro/track_intro_en" : "hud_elements/hud_elements_en")); Pc& P = *own; Blob B; struct List { double w, h; vector<Key> f; }; vector<List> kfs; struct Made { string type; Bytes D; vector<Id> kids; }; vector<Id> order; std::unordered_map<Id, Made> objs; vector<std::pair<Id, int>> roots; vector<std::pair<Id, Id>> used;
		auto frames = [](const Scene& s, Id o, bool g, double& w, double& h) { const Lists& l = s.Frames(o); w = l.w; h = l.h; vector<Key> r; const size_t z = g ? 0x38 : 0x28; for (int i = 0; i < l.count; ++i) { const size_t a = l.at + z * i; Key q; q.name = U(s.k, a); q.t = U(s.k, a + 4); memcpy(q.col, At(s.k, a + 8, 4), 4); q.x = F(s.k, a + 12); q.y = F(s.k, a + 16); q.sx = F(s.k, a + 20); q.sy = F(s.k, a + 24); memcpy(q.raw, At(s.k, a + 28, 4), 4); q.r = F(s.k, a + 32); q.s = F(s.k, a + 36); if (g) { const uint8_t* m = At(s.k, a + 40, 16); q.more.assign(m, m + 16); } r.push_back(q); } if (r.empty()) Fail("a movement without frames"); return r; };
		auto place = [](const string& t) { return t == "TXTR" ? std::array<int, 3>{ 8, 0x34, 0x3c } : t == "TEXT" ? std::array<int, 3>{ 8, 0x3c, 0x44 } : t == "GROP" ? std::array<int, 3>{ 0, 0x14, 0x24 } : std::array<int, 3>{ 0, 0x20, 0x28 }; }; auto known = [](const string& t) { return t == "TXTR" || t == "TEXT" || t == "GROP" || t == "GORD"; };
		auto leftOut = [&](Id q) { const Object& o = S.Of(q); if (o.type == "TXTR" && U(S.o, o.at) == 0x18f68c40) return false; const vector<Id> kids = S.Kids(o); if (kids.empty()) return true; for (Id k : kids) { auto i = S.obj.find(k); if (i == S.obj.end() || i->second.type != "TXTR" || U(S.o, i->second.at) != 0x472ae564) return true; } return false; };
		std::unordered_map<Id, Id> other; std::unordered_map<Id, string> names; vector<string> tags;
		for (const char* n : kHudNames) { const string m = n; names[Hash(SCENE + m)] = m; if (m.size() > 2 && !m.compare(m.size() - 2, 2, "_8") && (m.find("OPP0") != string::npos || m == "FLARE_ALL_START_DROPLET_8")) tags.push_back(m.substr(0, m.size() - 2)); }
		if (!intro)
		{
			other[I("TIME_CENTRAL_LAP_WT")] = I("TIME_CENTRAL_TOTAL_WT"); other[I("TIME_CENTRAL_TOTAL_WT")] = I("TIME_CENTRAL_LAP_WT");
			for (auto& m : tags) for (int k = 0; k < 9; ++k) other[Hash(SCENE + m + "_" + std::to_string(k + 1))] = Hash(SCENE + m + "_" + std::to_string(k)); other[0x906cd363] = Hash(SCENE + "FLARE_ALL_START_DROPLET_4");
		}
		auto turned = [&](Id i) { auto q = other.find(i); return q == other.end() ? i : q->second; }; auto fontAt = [&](Id n) { for (size_t i = 0; i < S.fonts.size(); ++i) if (S.fonts[i].first == n) return Id(FONTS + i); Fail("letters are missing in the iOS version"); };
		string anchor; const Id scoring = I("SCORING_GROUP_MAIN");
		std::function<void(Id, const double*, int)> convert = [&](Id i, const double* root, int deep)
		{
			const Object ob = S.Of(i); const string ty = ob.type; if (deep > 30 || !known(ty)) Fail("a part of the iOS version's screen is of another kind"); i = turned(i); const bool g = ty == "GORD"; const auto pl = place(ty); double w, hh; vector<Key> f = frames(S, U(S.o, ob.at + pl[0]), g, w, hh); double ox = F(S.o, ob.at + pl[1]), oy = F(S.o, ob.at + pl[1] + 4); const uint8_t* dd = At(S.o, ob.at, pl[2]); Bytes D(dd, dd + pl[2]);
			auto there = P.obj.find(i); if (there != P.obj.end() && known(there->second.type))
			{
				const string pt = there->second.type; std::set<Id> have; for (auto& q : f) have.insert(q.name); double a0, a1;
				for (auto& q : frames(P, U(P.o, there->second.at + place(pt)[0]), pt == "GORD", a0, a1))
				{
					if (have.count(q.name)) continue; const Key* a = nullptr; for (auto& x : f) if (x.t <= q.t) a = &x; if (!a) a = &f[0]; const Key* b = nullptr; for (auto& x : f) if (x.t > q.t) { b = &x; break; } if (!b) b = a;
					const double t = b != a && q.t > a->t ? (double(q.t) - a->t) / (double(b->t) - a->t) : 0; Key n = *a; n.name = q.name; n.t = q.t; for (int m = 0; m < 4; ++m) n.col[m] = uint8_t(nearbyint(a->col[m] + (double(b->col[m]) - a->col[m]) * t));
					n.x = a->x + (b->x - a->x) * t; n.y = a->y + (b->y - a->y) * t; n.sx = a->sx + (b->sx - a->sx) * t; n.sy = a->sy + (b->sy - a->sy) * t; n.r = a->r + (b->r - a->r) * t; n.s = a->s + (b->s - a->s) * t; size_t at = 0; for (auto& x : f) at += x.t <= q.t; f.insert(f.begin() + at, n);
				}
			}
			if (i == 0x2e4b3786) for (auto& q : f) { q.x -= .5; q.sx *= 1.8; }
			if (i == scoring) for (auto& q : f) q.x = f[0].x;
			bool same = true; for (auto& q : f) same &= q.sx == f[0].sx && q.sy == f[0].sy; auto nm = names.find(i);
			if (ty == "TXTR" && same && !root && nm != names.end() && nm->second.find("ARROW_LARGE") != string::npos) { const double sx = f[0].sx, sy = f[0].sy, nx = ox * sx, ny = oy * sy; w *= sx; hh *= sy; for (auto& q : f) { q.x += ox - nx; q.y += oy - ny; q.sx = q.sy = 1; } ox = nx; oy = ny; }
			for (auto& q : f) if (root) { q.x = (LEFT + SCALE * (root[0] + q.x) * AR + (SCALE - 1) * ox * AR) / W; q.y = TOP + SCALE * (root[1] + q.y) + (SCALE - 1) * oy; q.sx *= SCALE; q.sy *= SCALE; } else q.x *= AR / W;
			if (intro && root && anchor == "slide") { const Key q = f.back(); const double far = 1.465 * SCALE * AR / W; f.clear(); const struct { const char* n; uint32_t t; double dx; } T[] = { { ty == "GROP" ? "ANIM_ON_START" : "AMIN_ON_START", 0, -far }, { "ANIM_ON_END", 22, 0 }, { "ANIM_OFF_START", 23, 0 }, { "ANIM_OFF_END", 33, far } }; for (auto& t : T) { Key r = q; r.name = Hash(t.n); r.t = t.t; r.x += t.dx; f.push_back(r); } }
			if (intro && ty == "TEXT") { double sx, sy; Fit(S, FontOf(S.fonts, U(D, 0)).glyphs, L.font, sx, sy); PutF(D, 0x2c, F(D, 0x2c) * AR / W); for (auto& q : f) { q.sx *= sx / L.sx; q.sy *= sy / L.sy; } PutU(D, 0, L.name); }
			const Id k = KF + Id(kfs.size()); PutU(D, pl[0], k); PutF(D, pl[1], ox * AR / W); PutF(D, pl[1] + 4, oy); kfs.push_back({ w * AR / W, hh, f });
			if (ty == "TXTR") for (int o : { 0, 4 }) { const Id t = U(D, o); if (!t) continue; const bool pc = P.rec.count(t); if (!pc && !S.rec.count(t)) { PutU(D, o, 0); continue; } if (!pc || t == 0x7365e28b || t == 0xab11ca5c) { Id to = 0; for (auto& q : used) if (q.first == t) to = q.second; if (!to) { to = PICS + Id(used.size()); used.push_back({ t, to }); } PutU(D, o, to); } }
			if (ty == "TEXT" && !intro) { PutU(D, 0, fontAt(U(D, 0))); PutF(D, 0x2c, F(D, 0x2c) * AR / W); }
			vector<Id> kids; if (ty == "GROP") for (Id q : S.Kids(ob)) { auto j = S.obj.find(q); if (j != S.obj.end() && known(j->second.type) && leftOut(q)) kids.push_back(q); }
			for (int o : ty == "TXTR" || ty == "TEXT" ? vector<int>{ 0x14, 0x18, 0x1c, 0x20, 0x24 } : ty == "GROP" ? vector<int>{ 8, 12 } : vector<int>{ 12, 16, 20 }) PutU(D, o, 0);
			vector<Id> to; for (Id q : kids) to.push_back(turned(q)); if (!objs.count(i)) order.push_back(i); objs[i] = { ty, D, to }; for (Id q : kids) convert(q, nullptr, deep + 1);
		};
		struct Part { const char* anchor; int at, side; vector<string> names; };
		const vector<Part> parts = intro ? vector<Part>{ { "slide", 0, 4, { "BUTTONS", "TRACK_LOGO" } }, { "all", 0, 2, { "MIRROR_INTRO_GROUP" } } } : vector<Part>{ { "ANCHOR_TOPLEFT", 150, -1, { "POS_GROUP", "POS_GROUP_RING", "LAP_GROUP", "VERSUS_GAUGE", "BATTLE_RACE", "PLAYER_LIFE_BAR", "TIME_ATTACK_WT" } }, { "ANCHOR_TOP", 150, 0, { "LAPS", "LAP_FINAL", "TIMER_CENTRAL", "DRIFT_TIMER", "ENEMY_HEALTH", "STAR_MAIN_TEXT_GROUP" } },
			{ "ANCHOR_RIGHT", 150, 1, { "SCORING_GROUP_MAIN", "2b7f60e8" } }, { "", 0, 0, { "WRONG_WAY", "CENTRAL_TEXT_STRING_GROUP" } }, { "band", 0, 2, { "RESULT_OVERLAY" } }, { "tags", 0, 0, { "OPPONENT_MARKERS" } } };
		for (auto& p : parts) { anchor = p.anchor; double a[2] = { 0, 0 }; if (!anchor.compare(0, 6, "ANCHOR")) { const Ios::State s = S.StateOf(Hash("HUD_1PLAYER_P1\\" + anchor), p.at); a[0] = s.p[0]; a[1] = s.p[1]; } for (auto& n : p.names) { convert(I(n), anchor == "tags" ? nullptr : a, 0); if (p.side) roots.push_back({ I(n), n == "TRACK_LOGO" ? 5 : p.side }); } }
		if (intro) { if (!used.empty()) Fail("the iOS version's introduction is another one"); roots.push_back({ BAND, 3 }); roots.push_back({ I("TEXT_BUTTON_1"), 1 }); }
		for (auto& q : used) pics.push_back({ q.second, Twice(S.Soft(q.first)) });
		// letters: the same two typefaces as in the Windows version, whose letters are larger; white as on iOS
		struct FontMade { const Font* q; Id name; const std::map<int, std::pair<int, int>>* at; double sx, sy; }; vector<FontMade> made; double notice = 0;
		if (!intro)
		{
			L.pcf = P.fonts; int j = 0;
			for (Id base : { BOLD_PC, DIN_PC })
			{
				const vector<Glyph>& G = FontOf(L.pcf, base).glyphs; vector<int> by(G.size()); for (size_t i = 0; i < G.size(); ++i) by[i] = int(i); std::stable_sort(by.begin(), by.end(), [&](int a, int b) { return G[a].h > G[b].h; }); const int PW = 1000; int x = 0, y = 0, row = 0; auto& at = L.at[base];
				for (int i : by) { const Glyph& g = G[i]; if (!g.shown || g.w <= 0) continue; if (x + g.w + 2 > PW) { x = 0; y += row + 2; row = 0; } at[i] = { x, y }; x += g.w + 2; row = std::max(row, g.h); }
				Pic page(PW, y + row); for (auto& q : at) { const Glyph& g = G[q.first]; Cut c; const Sheet& s = P.Picture(g.pic, c); for (int v = 0; v < std::min(g.h, c.h() - g.y); ++v) for (int u = 0; u < std::min(g.w, c.w() - g.x); ++u) { const uint8_t* a = &s.px[(size_t(c.y0 + g.y + v) * s.w + c.x0 + g.x + u) * 4]; const double z = a[3] * std::max(0.0, std::min(1.0, (double(std::max({ a[0], a[1], a[2] })) - 90) / 110)); double* to = page.at(q.second.first + u, q.second.second + v); for (int m = 0; m < 4; ++m) to[m] = z; } }
				pics.push_back({ GLYPHS + Id(j++), page }); L.white[base] = std::move(page);
			}
			for (auto& q : S.fonts)
			{
				const Id base = q.first == 0x6eee69ce || q.first == 0x6dd67d9c ? DIN_PC : BOLD_PC; PcFont pf = { &FontOf(L.pcf, base).glyphs, &L.white[base], &L.at[base] }; double sx, sy; Fit(S, q.second.glyphs, pf, sx, sy); made.push_back({ &FontOf(L.pcf, base), base == BOLD_PC ? GLYPHS : GLYPHS + 1, &L.at[base], sx / W, sy });
				if (base == BOLD_PC && !L.there) { L.there = true; L.font = pf; L.name = FONTS + Id(made.size()) - 1; L.sx = sx; L.sy = sy; }
			}
			const Id m = I("SCORING_MOVE_TEXT"); if (!objs.count(m)) Fail("the iOS version's notices are missing"); notice = made.at(U(objs[m].D, 0) - FONTS).sx * W * 768;
		}
		vector<uint32_t> fr; for (auto& k : kfs) { Bytes b; for (auto& q : k.f) { AddU(b, q.name); AddU(b, q.t); b.insert(b.end(), q.col, q.col + 4); for (double v : { q.x, q.y, q.sx, q.sy }) AddF(b, v); b.insert(b.end(), q.raw, q.raw + 4); AddF(b, q.r); AddF(b, q.s); b.insert(b.end(), q.more.begin(), q.more.end()); } fr.push_back(B.Add(b)); }
		Bytes b; for (size_t i = 0; i < kfs.size(); ++i) { AddU(b, KF + Id(i)); AddU(b, 0); AddH(b, int(kfs[i].f.size())); AddH(b, 0); AddF(b, kfs[i].w); AddF(b, kfs[i].h); } const uint32_t ktab = B.Add(b); for (size_t i = 0; i < fr.size(); ++i) B.Link(uint32_t(ktab + 20 * i + 4), fr[i]);
		vector<uint32_t> disp; vector<Id> slots; TwoLevel(order, disp, slots); std::unordered_map<Id, uint32_t> at;
		for (Id i : order) { const Made& m = objs[i]; const uint32_t o = at[i] = B.Add(m.D); if (m.type == "GROP") { PutU(B.b, o + 0x1c, uint32_t(m.kids.size())); PutU(B.b, o + 0x20, 0); if (!m.kids.empty()) { const uint32_t k = B.Add(Words(m.kids)); B.Link(o + 0x20, k); } } }
		b.clear(); for (Id i : slots) { AddU(b, i); const string& t = objs[i].type; b.insert(b.end(), t.begin(), t.end()); AddU(b, 0); AddU(b, 0); } const uint32_t tab = B.Add(b); for (size_t j = 0; j < slots.size(); ++j) B.Link(uint32_t(tab + 16 * j + 8), at[slots[j]]);
		const uint32_t lib = B.Add(Words({ 0, 0, uint32_t(slots.size()), 0, 0 })); uint32_t q = B.Add(Words(disp)); B.Link(lib + 12, q); B.Link(lib + 16, tab); vector<uint32_t> fo;
		for (size_t i = 0; i < made.size(); ++i)
		{
			const FontMade& m = made[i]; const uint32_t d = B.Add(Words(m.q->disp)); b.clear(); for (size_t j = 0; j < m.q->glyphs.size(); ++j) { const Glyph& g = m.q->glyphs[j]; auto a = m.at->find(int(j)); const bool on = a != m.at->end(); AddU(b, on ? m.name : 0); AddU(b, on ? a->second.first : 0); AddU(b, on ? a->second.second : 0); AddU(b, uint32_t(g.w)); AddU(b, uint32_t(g.h)); AddH(b, g.a); AddH(b, g.b); AddH(b, g.ch); AddH(b, g.left); AddH(b, g.step); AddH(b, g.up); AddH(b, on ? 1 : 0); AddH(b, 0); }
			const uint32_t gl = B.Add(b), k = uint32_t(m.q->kdisp.size()); b.clear(); AddU(b, FONTS + Id(i)); AddH(b, int(m.q->glyphs.size())); AddH(b, int(k)); for (int z = 0; z < 4; ++z) AddU(b, 0); AddU(b, m.q->unknown); AddU(b, uint32_t(m.q->line)); AddF(b, m.sx); AddF(b, m.sy); const uint32_t o = B.Add(b); B.Link(o + 8, d); B.Link(o + 16, gl);
			if (k) { const uint32_t e = B.Add(Words(m.q->kdisp)); B.Link(o + 12, e); const uint32_t p = B.Add(Words(m.q->pairs)); B.Link(o + 20, p); } fo.push_back(o);
		}
		vector<Id> fn; for (size_t i = 0; i < fo.size(); ++i) fn.push_back(FONTS + Id(i)); disp = { 0 }; slots.clear(); if (!fn.empty()) TwoLevel(fn, disp, slots); const uint32_t l = B.Add(Bytes(4 * fo.size())); for (size_t j = 0; j < slots.size(); ++j) B.Link(uint32_t(l + 4 * j), fo[slots[j] - FONTS]);
		const uint32_t fh = B.Add(Words({ 0, 0, uint32_t(fo.size()), 0, 0 })); q = B.Add(Words(disp)); B.Link(fh + 12, q); B.Link(fh + 16, l);
		const uint32_t st = B.Add(Bytes(8 * strings.size())); for (size_t i = 0; i < strings.size(); ++i) for (int k : { 0, 1 }) { const string& t = k ? strings[i].second : strings[i].first; const uint32_t e = B.Add(Bytes(t.c_str(), t.c_str() + t.size() + 1)); B.Link(uint32_t(st + 8 * i + 4 * k), e); }
		b.clear(); for (auto& r : roots) { if (!objs.count(r.first)) Fail("a part of the iOS version's screen is missing"); const Made& m = objs[r.first]; AddU(b, r.first); AddU(b, uint32_t(r.second)); AddU(b, U(m.D, place(m.type)[0]) - KF); } const uint32_t ro = B.Add(b), fx = B.Add(Words(B.fix));
		PutF(B.b, 44, notice); PutU(B.b, 48, KF); PutU(B.b, 52, st); PutU(B.b, 56, uint32_t(strings.size())); memcpy(&B.b[0], "HIOS", 4); const uint32_t head[] = { uint32_t(B.b.size()), fx, uint32_t(B.fix.size()), lib, ktab, uint32_t(kfs.size()), fh, ro, uint32_t(roots.size()), I(intro ? "TRACK_LOGO" : "POS_GROUP") }; for (int i = 0; i < 10; ++i) PutU(B.b, 4 + 4 * i, head[i]);
		Save(out, B.b.data(), B.b.size()); if (!intro) L.pc = std::move(own);
	}

	// ---- the pause menu (pause_ios.py)
#include "art_badges.h"
#include "art_pause.h"

	// ---- the touch buttons (touch_ios.py)
	const Id kFirst = 0x70550000; enum { DRIFT, STEER, KNOB, ITEM, PAUSE, UP, DOWN, NONE };
	struct Job { Id name; bool bars; vector<Draw> L; double cx, cy, w, h, px; };
	void Middle(const Draw& q, double& x, double& y) { x = q.N[0] * q.w / 2 + q.N[1] * q.h / 2 + q.N[4]; y = q.N[2] * q.w / 2 + q.N[3] * q.h / 2 + q.N[5]; }
	// (all pictures are made ready before this: it runs on several threads at once)
	Pic Bake(const std::map<Id, Pic>& ready, const Job& J)
	{
		const int H = int(nearbyint(J.h * J.px)), Wd = int(nearbyint(J.w * J.px)), SS = 3; Pic img(Wd, H); const double x0 = J.cx - J.w / 2, y0 = J.cy - J.h / 2; vector<Draw> L; for (auto& q : J.L) if (q.al > 0 && q.N[0] * q.N[3] != q.N[1] * q.N[2]) L.push_back(q);
		std::stable_sort(L.begin(), L.end(), [](const Draw& a, const Draw& b) { return a.layer > b.layer; });
		auto edge = [&](const Draw& q, const Draw& over, vector<double>& less)  // a button is blue over red: along the blue one's soft edge the red one is left out
		{
			const Pic &a = ready.at(q.tex), &b = ready.at(over.tex); if (over.w != q.w || over.h != q.h || a.w != b.w || a.h != b.h) return false; for (int i = 0; i < 6; ++i) if (!(fabs(over.N[i] - q.N[i]) <= 1e-4 + 1e-5 * fabs(q.N[i]))) return false;
			const int n = a.w * a.h; double off = 0, on = 0; for (int i = 0; i < n; ++i) { off += fabs(a.v[4 * i + 3] - b.v[4 * i + 3]); on += b.v[4 * i + 3] > 200; } if (off / n > 4 || on / n < .1) return false;
			const int w = a.w + 6, h = a.h + 6; vector<double> m(w * h); for (int y = 0; y < a.h; ++y) for (int x = 0; x < a.w; ++x) m[(y + 3) * w + x + 3] = b.at(x, y)[3] > 200;
			for (int how = 0; how < 2; ++how) { vector<double> r(w * h); for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { double least = 1, sum = 0; int count = 0; for (int dy = -2; dy < 3; ++dy) for (int dx = -2; dx < 3; ++dx) if (dy * dy + dx * dx < 6) { const double v = m[(y - dy + h) % h * w + (x - dx + w) % w]; least = std::min(least, v); sum += v; ++count; } r[y * w + x] = how ? sum / count : least; } m = std::move(r); }
			less.resize(n); for (int y = 0; y < a.h; ++y) for (int x = 0; x < a.w; ++x) less[y * a.w + x] = 1 - over.al / 255 * (1 - m[(y + 3) * w + x + 3]); return true;
		};
		for (size_t n = 0; n < L.size(); ++n)
		{
			const Draw& q = L[n]; const Pic* a = &ready.at(q.tex); Pic mine; vector<double> less; for (size_t i = n + 1; i < L.size(); ++i) if (edge(q, L[i], less)) { mine = *a; for (size_t k = 0; k < less.size(); ++k) for (int m = 0; m < 4; ++m) mine.v[4 * k + m] *= less[k]; a = &mine; break; }
			const double* N = q.N; const int w2 = a->w, h2 = a->h; const double det = N[0] * N[3] - N[1] * N[2];
			for (int y = 0; y < H; ++y) for (int x = 0; x < Wd; ++x)
			{
				double r[4] = {}; bool any = false;
				for (int sy = 0; sy < SS; ++sy) for (int sx = 0; sx < SS; ++sx)
				{
					const double X = (x * SS + sx + .5) / SS / J.px + x0 - N[4], Y = (y * SS + sy + .5) / SS / J.px + y0 - N[5]; double P = (N[3] * X - N[1] * Y) / det / q.w * w2 - .5, Q = (-N[2] * X + N[0] * Y) / det / q.h * h2 - .5; if (!(P > -.5 && P < w2 - .5 && Q > -.5 && Q < h2 - .5)) continue; any = true;
					P = std::max(0.0, std::min(w2 - 1.0, P)); Q = std::max(0.0, std::min(h2 - 1.0, Q)); const int p0 = int(P), q0 = int(Q), p1 = std::min(p0 + 1, w2 - 1), q1 = std::min(q0 + 1, h2 - 1); const double fu = P - p0, fv = Q - q0, *A = a->at(p0, q0), *B = a->at(p1, q0), *C = a->at(p0, q1), *D = a->at(p1, q1);
					for (int m = 0; m < 4; ++m) r[m] += (A[m] * (1 - fu) + B[m] * fu) * (1 - fv) + (C[m] * (1 - fu) + D[m] * fu) * fv;
				}
				if (!any) continue; for (int m = 0; m < 4; ++m) { r[m] /= SS * SS; if (m < 3) r[m] *= q.col[m] / 255; r[m] *= q.al / 255; } double* to = img.at(x, y); const double keep = 1 - r[3] / 255; for (int m = 0; m < 4; ++m) to[m] = to[m] * keep + r[m];
			}
		}
		if (J.bars) { const int n = img.h; for (int y = 0; y < n; ++y) for (int x = 0; x < img.w; ++x) { double m = 0; for (int sy = 0; sy < 3; ++sy) for (int sx = 0; sx < 3; ++sx) { const double X = (x * 3 + sx + .5) / 3 / n - .5, Y = (y * 3 + sy + .5) / 3 / n - .5; m += fabs(fabs(X) - .073) < .038 && fabs(Y) < .155; } m /= 9; for (int k = 0; k < 4; ++k) { double& v = img.at(x, y)[k]; v = v * (1 - m) + 255 * m; } } }
		return img;
	}
	void Touch(const string& data, const string& ios, const string& out)
	{
		const Bytes toc = Toc(File(data + "/Frontend.toc")); Ios S(ios, kIos[0]); auto I = [](const char* n) { return Hash(string("HUD_1PLAYER_P1\\") + n); }; vector<Job> jobs;
		auto under = [&](Id group, bool pictures) { vector<Id> r; std::function<void(Id, int)> walk = [&](Id i, int deep) { auto q = S.obj.find(i); if (q == S.obj.end() || deep > 30) return; if (!pictures || q->second.type == "TXTR") r.push_back(i); for (Id k : S.Kids(q->second)) walk(k, deep + 1); }; walk(group, 0); return r; };
		auto part = [&](Id anchor, Id group, const vector<std::pair<Id, double>>& more)
		{
			Times t; for (const char* n : { "ANCHOR_BOTTOMLEFT", "ANCHOR_BOTTOMRIGHT", "ANCHOR_TOPRIGHT" }) t[I(n)] = 110; for (const char* n : { "STEER", "DRIFT", "PAUSE", "ITEM" }) t[I(n)] = 10; for (auto& q : more) t[q.first] = q.second;
			vector<Draw> L, r; S.Draws(anchor, t, L); const vector<Id> in = under(group, false); for (auto& q : L) if (std::find(in.begin(), in.end(), q.name) != in.end()) r.push_back(q); return r;
		};
		auto ring = [&](const vector<Draw>& L, Id name, double& cx, double& cy, double& w) { for (auto& q : L) if (q.name == name) { Middle(q, cx, cy); w = fabs(q.N[3]) * q.h; return; } Fail("a button is missing in the iOS version"); }; double cx, cy, w;
		auto button = [&](int kind, const char* anchor, const char* group, const char* surround, int start, int frames, double size, bool bars) { for (int k = 0; k <= frames; ++k) { vector<std::pair<Id, double>> more = { { I(group), start + k } }; for (Id q : under(I(group), true)) more.push_back({ q, start + k }); vector<Draw> L = part(I(anchor), I(group), more); ring(L, I(surround), cx, cy, w); jobs.push_back({ kFirst + kind * 256 + k, bars, L, cx, cy, w, w, size / w }); } };
		button(DRIFT, "ANCHOR_BOTTOMRIGHT", "DRIFT", "DRIFT_SURROUND", 460, 10, 368, false); button(PAUSE, "ANCHOR_TOPRIGHT", "PAUSE", "PAUSE_SURROUND", 20, 10, 180, true);
		const Id dome = I("STEER_DOME"), item = I("STEER_ITEM"), bl = I("ANCHOR_BOTTOMLEFT"), br = I("ANCHOR_BOTTOMRIGHT"); auto knob = [&](vector<Draw> L, bool is) { vector<Draw> r; for (auto& q : L) if ((q.name == dome || q.name == item) == is) r.push_back(q); return r; };
		vector<Draw> L = part(bl, I("STEER"), {}); ring(L, I("STEER_SURROUND"), cx, cy, w); jobs.push_back({ kFirst + STEER * 256, false, knob(L, false), cx, cy, w, w, 368 / w });
		for (int k = 0; k < 11; ++k) { L = knob(part(bl, I("STEER"), { { dome, 80 + k * 1.1 }, { item, 80 + k } }), true); if (L.empty()) Fail("the steering wheel is missing in the iOS version"); double mx, my; Middle(L[0], mx, my); const double d = w * 93.5 / 224.6 * 1.02; jobs.push_back({ kFirst + KNOB * 256 + k, false, L, mx, my, d, d, 200 / d }); }
		const Id blue = 0x38dc6ad2, red = 0x0d639b0e, plus = 0x8900aa2d, colour = I("WEAPONBUTTON_COLOUR"), back = I("WEAPON_BACK_GROUP"); const vector<Id> behind = under(back, true);
		for (int k = 0; k < 21; ++k) { const double on = 215 + std::max(k - 10, 0); L.clear(); for (auto& q : part(br, I("ITEM"), { { I("WEAPON_V2"), 0 }, { back, 20 }, { colour, k == 0 ? 0 : std::min(10 + k, 20) }, { blue, on }, { red, on } })) if (std::find(behind.begin(), behind.end(), q.name) != behind.end() || (q.name == plus && k == 0)) L.push_back(q); ring(L, I("WEAPON_RING"), cx, cy, w); jobs.push_back({ kFirst + ITEM * 256 + k, false, L, cx, cy, w, w, 200 / w }); }
		const Id arrows = I("ARROWUP_ANIM"); const vector<Id> each = under(arrows, true);
		for (int k = 0; k < 30; ++k) { vector<std::pair<Id, double>> more = { { arrows, 44 } }; for (Id q : each) more.push_back({ q, 45 + 5 * k }); L = part(br, arrows, more); if (L.empty()) Fail("the arrows are missing in the iOS version"); double sum = 0, lo = 1e9, hi = -1e9, mx, my; for (auto& q : L) { Middle(q, mx, my); sum += mx; lo = std::min(lo, my); hi = std::max(hi, my); } jobs.push_back({ kFirst + UP * 256 + k, false, L, sum / 5, (lo + hi) / 2, .1, .1452, 1322 }); }
		Pics pics; pics.push_back({ kFirst + NONE * 256, Pic(8, 8) }); Badges(data, toc, pics); Keep letters; Hud(S, data, toc, pics, letters, false, {}, out + "/hud_ios.bin");
		const Id tap = 0x58fcc9f2; vector<std::pair<string, string>> strings; 
		for (int i = 0; i < 5; ++i) { Pc p(data, toc, string("track_intro/track_intro_") + kLanguages[i]); Ios q(ios, kIos[1 + i]); string a = p.text[tap]; while (!a.empty() && (uint8_t(a[0]) == 0xef || uint8_t(a[0]) == 0x80)) a.erase(0, 1); strings.push_back({ a, q.text[tap] }); }
		{ Ios T(ios, kIos[1]); Hud(T, data, toc, pics, letters, true, strings, out + "/intro_ios.bin"); }
		Pause(ios, letters, out + "/pause_ios.bin");
		for (auto& j : jobs) for (auto& q : j.L) if (q.al > 0) S.Soft(q.tex); vector<Pic> done(jobs.size()); std::atomic<size_t> next{ 0 }; vector<std::thread> all; for (int i = 0; i < 6; ++i) all.emplace_back([&] { for (size_t k; (k = next++) < jobs.size(); ) done[k] = Bake(S.ready, jobs[k]); }); for (auto& t : all) t.join(); for (size_t i = 0; i < jobs.size(); ++i) pics.push_back({ jobs[i].name, std::move(done[i]) });
		// the pictures, side by side on one sheet, in the game's own kind of texture pack
		std::stable_sort(pics.begin(), pics.end(), [](const std::pair<Id, Pic>& a, const std::pair<Id, Pic>& b) { return a.second.h > b.second.h; }); const int SW = 2048; struct Rec { Id n; int x, y, w, h; }; vector<Rec> rec; int x = 1, y = 1, row = 0;
		for (auto& q : pics) { const Pic& a = q.second; if (x + a.w + 1 > SW) { x = 1; y += row + 2; row = 0; } if (y + a.h + 1 > 2 * SW) Fail("too many pictures"); rec.push_back({ q.first, x, y, a.w, a.h }); x += a.w + 2; row = std::max(row, a.h); }
		const int H = (y + row + 64) & ~63; Bytes px(size_t(SW) * H * 4, 255); for (size_t i = 3; i < px.size(); i += 4) px[i] = 0;
		for (size_t n = 0; n < pics.size(); ++n) { const Pic& a = pics[n].second; for (int v = 0; v < a.h; ++v) for (int u = 0; u < a.w; ++u) { const double* s = a.at(u, v); uint8_t* t = &px[(size_t(rec[n].y + v) * SW + rec[n].x + u) * 4]; for (int m = 0; m < 3; ++m) t[2 - m] = uint8_t(nearbyint(s[3] > .5 ? std::max(0.0, std::min(255.0, s[m] * 255 / std::max(s[3], .5))) : 255.0)); t[3] = uint8_t(nearbyint(std::max(0.0, std::min(255.0, s[3])))); } }
		const size_t count = rec.size(); for (size_t i = 0; i < count; ++i) if (rec[i].n >> 8 == (kFirst >> 8) + UP) { const Rec q = rec[i]; rec.push_back({ q.n - UP * 256 + DOWN * 256, q.x, q.y + q.h, q.w, -q.h }); }
		Bytes b; AddU(b, uint32_t(rec.size())); AddU(b, 1); AddU(b, 0); for (auto& q : rec) { AddU(b, q.n); const int c[8] = { q.x, q.y, q.x + q.w, q.y, q.x + q.w, q.y + q.h, q.x, q.y + q.h }; for (int k = 0; k < 8; ++k) AddF(b, double(c[k]) / (k & 1 ? H : SW)); AddU(b, 0); }
		Bytes head = { 'T', 'I', 'O', 'S' }; AddU(head, uint32_t(8 + b.size() + 8)); head.insert(head.end(), b.begin(), b.end()); AddU(head, 0); AddU(head, uint32_t(128 + px.size())); const size_t dds = head.size(); head.insert(head.end(), { 'D', 'D', 'S', ' ' }); for (uint32_t v : { 124u, 0x100fu, uint32_t(H), uint32_t(SW), uint32_t(SW * 4), 0u, 0u }) AddU(head, v); head.resize(head.size() + 44); for (uint32_t v : { 32u, 0x41u, 0u, 32u, 0xff0000u, 0xff00u, 0xffu, 0xff000000u, 0x1000u, 0u, 0u, 0u, 0u }) AddU(head, v); if (head.size() - dds != 128) Fail("a wrong head");
		Save(out + "/touch_ios.tex", head.data(), head.size(), px.data(), px.size());
	}

	// ---- Deflate64, as Windows packs large files in a zip: Deflate with a window of 64 KB and longer lengths; Android's own unpacker does not know it
	struct Unpack64
	{
		int from, to; int64_t at, left; Bytes in = Bytes(1 << 18), out = Bytes(1 << 18); size_t have = 0, pos = 0, w = 0, sent = 0; uint64_t bits = 0; int count = 0, over = 0;
		struct Codes { uint16_t first[17], start[17]; uint16_t n[17]; uint16_t sym[320]; uint16_t quick[1024]; };
		void Make(Codes& c, const uint8_t* len, int n)
		{
			memset(&c, 0, sizeof(c)); for (int i = 0; i < n; ++i) ++c.n[len[i]]; c.n[0] = 0; int code = 0, at = 0, left = 1; for (int l = 1; l < 17; ++l) { left = left * 2 - c.n[l]; if (left < 0) Fail("damaged"); code = (code + c.n[l - 1]) << 1; c.first[l] = uint16_t(code); c.start[l] = uint16_t(at); at += c.n[l]; }
			uint16_t next[17]; memcpy(next, c.start, sizeof(next)); for (int i = 0; i < n; ++i) if (len[i]) c.sym[next[len[i]]++] = uint16_t(i);
			for (int l = 1; l <= 10; ++l) for (int k = 0; k < c.n[l]; ++k) { const int v = c.first[l] + k; int r = 0; for (int b = 0; b < l; ++b) r |= (v >> b & 1) << (l - 1 - b); for (int f = r; f < 1024; f += 1 << l) c.quick[f] = uint16_t(c.sym[c.start[l] + k] << 4 | l); }  // (at most 319 << 4 | 10)
		}
		void Need(int n) { while (count < n) { if (pos == have) { have = size_t(std::max<ssize_t>(0, pread64(from, in.data(), size_t(std::min<int64_t>(in.size(), left)), at))); at += have; left -= have; pos = 0; if (!have) { if (++over > 8) Fail("cut off"); in[0] = 0; have = 1; } } bits |= uint64_t(in[pos++]) << count; count += 8; } }
		uint32_t Take(int n) { if (!n) return 0; Need(n); const uint32_t v = uint32_t(bits & ((1ull << n) - 1)); bits >>= n; count -= n; return v; }
		int Symbol(const Codes& c) { Need(16); if (const int q = c.quick[bits & 1023]) { bits >>= q & 15; count -= q & 15; return q >> 4; } int v = 0; for (int l = 1; l < 17; ++l) { v = v << 1 | int(bits >> (l - 1) & 1); const int k = v - c.first[l]; if (k >= 0 && k < c.n[l]) { bits >>= l; count -= l; return c.sym[c.start[l] + k]; } } Fail("damaged"); }
		void Send(size_t n) { while (n) { const size_t o = sent & (out.size() - 1), k = std::min(n, out.size() - o); const ssize_t g = write(to, &out[o], k); if (g <= 0) Fail("stopped"); sent += g; n -= g; } }
		void Put(uint8_t b) { out[w++ & (out.size() - 1)] = b; if (w - sent >= (1 << 17)) Send(1 << 17); }  // (64 KB and more stay behind to look back at)
		void Run()
		{
			static const uint16_t lb[31] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 3 }, le[31] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 16 }; Codes L, D; bool last = false;
			while (!last)
			{
				last = Take(1); const int kind = int(Take(2)); if (kind == 3) Fail("damaged");
				if (!kind) { Take(count & 7); const uint32_t n = Take(16), m = Take(16); if ((n ^ m) != 0xffff) Fail("damaged"); for (uint32_t i = 0; i < n; ++i) Put(uint8_t(Take(8))); continue; }
				uint8_t len[320] = {};
				if (kind == 1) { for (int i = 0; i < 288; ++i) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; Make(L, len, 288); memset(len, 5, 32); Make(D, len, 32); }
				else
				{
					const int nl = int(Take(5)) + 257, nd = int(Take(5)) + 1, nc = int(Take(4)) + 4; static const uint8_t order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 }; uint8_t cl[19] = {}; for (int i = 0; i < nc; ++i) cl[order[i]] = uint8_t(Take(3)); Codes C; Make(C, cl, 19);
					for (int i = 0; i < nl + nd; ) { const int s = Symbol(C); if (s < 16) { len[i++] = uint8_t(s); continue; } if (s == 16 && !i) Fail("damaged"); const uint8_t v = s == 16 ? len[i - 1] : 0; int n = s == 16 ? 3 + int(Take(2)) : s == 17 ? 3 + int(Take(3)) : 11 + int(Take(7)); if (i + n > nl + nd) Fail("damaged"); while (n--) len[i++] = v; }
					Make(L, len, nl); Make(D, len + nl, nd);
				}
				for (int s; (s = Symbol(L)) != 256; )
				{
					if (s < 256) { Put(uint8_t(s)); continue; } if ((s -= 257) > 28) Fail("damaged"); uint32_t n = lb[s] + Take(le[s]); const int d = Symbol(D); if (d > 31) Fail("damaged"); const int e = d < 2 ? 0 : d / 2 - 1; const uint32_t back = (d < 2 ? d + 1 : ((2 + (d & 1)) << e) + 1) + Take(e); if (back > w) Fail("damaged");
					while (n--) Put(out[(w - back) & (out.size() - 1)]);
				}
			}
			Send(w - sent);
		}
	};

	// ---- the start screen (menu_art.py)
	void Letters(Pc& p, Id font, const string& to)
	{
		const Font& f = FontOf(p.fonts, font); vector<Glyph> G; for (auto& g : f.glyphs) if (g.ch < 0x180 || g.ch == 0x20ac || g.ch == 0x2122 || g.ch == 0x2019 || g.ch == 0x2026) G.push_back(g); vector<Glyph> by = G; std::stable_sort(by.begin(), by.end(), [](const Glyph& a, const Glyph& b) { return a.h > b.h; });
		const int SW = 1024; int x = 0, y = 0, row = 0; struct At { Glyph g; int x, y; }; vector<At> at; for (auto& g : by) { if (x + g.w + 4 > SW) { x = 0; y += row; row = 0; } at.push_back({ g, x + 2, y + 2 }); x += g.w + 4; row = std::max(row, g.h + 4); }
		const int H = y + row; Bytes A(size_t(SW) * H * 4); string t = "line " + std::to_string(f.line); char s[200];
		for (auto& q : at)
		{
			const Glyph& g = q.g; if (g.w && g.h && g.shown) { Cut c; const Sheet& sh = p.Picture(g.pic, c); if (g.x < 0 || g.y < 0 || g.x + g.w > c.w() || g.y + g.h > c.h()) Fail("a letter of the PC version is damaged"); for (int v = 0; v < g.h; ++v) memcpy(&A[(size_t(q.y + v) * SW + q.x) * 4], &sh.px[(size_t(c.y0 + g.y + v) * sh.w + c.x0 + g.x) * 4], size_t(g.w) * 4); }
			snprintf(s, sizeof(s), "\ng %d %d %d %d %d %d %d %d", g.ch, q.x, q.y, g.w, g.h, g.left, g.up, g.step); t += s;
		}
		std::set<uint32_t> have; for (auto& g : G) have.insert(g.ch); for (size_t i = 0; i + 1 < f.pairs.size(); i += 2) { const uint32_t k = f.pairs[i], v = f.pairs[i + 1]; if (have.count(k & 0xffff) && have.count(k >> 16) && v) { snprintf(s, sizeof(s), "\nk %u %u %d", k & 0xffff, k >> 16, int32_t(v)); t += s; } }
		Png(to + ".png", SW, H, 4, A); Save(to + ".txt", t.data(), t.size());
	}
	void Menu(const string& data, const string& out)
	{
		const Bytes toc = Toc(File(data + "/Frontend.toc")); struct One { const char* n; Id k; };
		auto cut = [&](Pc& p, const One& q) { Cut c; const Sheet& s = p.Picture(q.k, c); Bytes b(size_t(c.w()) * c.h() * 4); for (int y = 0; y < c.h(); ++y) memcpy(&b[size_t(y) * c.w() * 4], &s.px[(size_t(c.y0 + y) * s.w + c.x0) * 4], size_t(c.w()) * 4); Png(out + "/" + q.n + ".png", c.w(), c.h(), 4, b); };
		{ Pc p(data, toc, "newfe/mainfe_en"); for (auto& q : { One{ "logo", 0xd60cd5ea }, { "gear", 0xf68d755e }, { "card", 0x1f83b825 }, { "globe", 0xbd91128f }, { "clock", 0xd61a5084 }, { "flag", 0x8b6afcee }, { "ribbon", 0x73ab7fda }, { "medal0", 0x475b3fd5 }, { "medal1", 0x73f91d3a }, { "medal2", 0xccebb2ad }, { "medal3", 0xb90e2a8d }, { "star", 0xfd404f79 }, { "tab", 0x67f914ce }, { "tab_lit", 0x4034614c }, { "tab_gloss", 0xc88ca39a }, { "tab_frame", 0xa0488927 }, { "ball", 0x30359781 }, { "ball_lit", 0x2848959f }, { "left", 0x3a4c1ca5 }, { "right", 0xf96317e4 }, { "mark", 0x4fccf415 }, { "mark_in", 0x9620401b } }) cut(p, q); Letters(p, 0x5704cd65, out + "/din"); }
		{ Pc p(data, toc, "fruitmachine/fruitmachine_en"); for (auto& q : { One{ "slot", 0x9e5084e4 }, { "slot_title", 0x9bc5c18b }, { "slot_bar", 0xa23275f5 }, { "slot_slit", 0x57bf72f1 }, { "coin", 0x40287b81 }, { "fruit1", 0x7d85101c }, { "fruit2", 0x3249e662 }, { "fruit3", 0x7ed33ee9 }, { "fruit4", 0x5e3eec07 }, { "fruit5", 0x7eb72907 }, { "fruit6", 0x5e647c16 }, { "fruit7", 0xe3e9c731 }, { "fruit8", 0x5e2d4385 } }) cut(p, q); }
		{ Pc p(data, toc, "pop_ups/pop_ups_en"); for (auto& q : { One{ "bar", 0x605ec411 }, { "bar_lit", 0xd648fca5 }, { "bar_gloss", 0x292700b9 }, { "bar_frame", 0x8582db65 }, { "box", 0x9df136ab }, { "box_lit", 0x0604d640 }, { "box_gloss", 0x46d54d6d }, { "box_frame", 0xa5b6d47c }, { "edge_square", 0xa0f4a7ab }, { "edge_round", 0xfb3cf121 }, { "edge_side", 0xf32ccfcb }, { "edge_low", 0xac31ee55 }, { "fill_round", 0x640100d6 }, { "stripes", 0xb4fd9616 } }) cut(p, q); }  // (the parts of the game's own warnings)
		{ Pc p(data, toc, "commonprojects/commonprojects_en"); for (auto& q : { One{ "save_back", 0xd497634d }, { "save_ring", 0xde409f5a }, { "save_star", 0x6998d7e2 }, { "save_disk", 0x55c1e69b }, { "back_ball", 0x1cc872a5 }, { "ball_shine", 0x6fbeebcc }, { "back_arrow", 0x052d29a7 }, { "line", 0xc8376cb6 }, { "line_lit", 0x9937748a }, { "knob", 0x95b7de27 }, { "value", 0x799d3eca }, { "value_gloss", 0x1c5cb5a3 }, { "scroll", 0xeff51a47 }, { "scroll_pill", 0x802d13c4 } }) cut(p, q); }
		{ Pc p(data, toc, "hud_elements/hud_elements_en"); Letters(p, 0xfcab1844, out + "/bold"); }
		{ Pc p(data, toc, "loading_frontend/loading_frontend_en"); const Sheet& s = p.SheetOf(1); Bytes b; b.reserve(s.px.size() / 4 * 3); for (size_t i = 0; i < s.px.size(); i += 4) b.insert(b.end(), &s.px[i], &s.px[i] + 3); Png(out + "/back.png", s.w, s.h, 3, b); }
	}
}

#ifdef ART_TEST
#include <chrono>
int main(int n, char** a)  // art_test <Data folder> <folder with the .sip files> <folder to write in, with a folder menu>
{
	if (n == 5 && !strcmp(a[1], "64")) { art::Unpack64 u{ 0, 1, atoll(a[2]), atoll(a[3]) }; try { u.Run(); } catch (const std::exception& e) { fprintf(stderr, "WRONG: %s\n", e.what()); return 1; } return 0; }
	if (n < 4) return 2; auto t = std::chrono::steady_clock::now(); auto lap = [&](const char* w) { const auto u = std::chrono::steady_clock::now(); printf("%s: %.2f s\n", w, std::chrono::duration<double>(u - t).count()); t = u; };
	try { art::Menu(a[1], std::string(a[3]) + "/menu"); lap("start screen"); art::Touch(a[1], a[2], a[3]); lap("buttons and race screen"); } catch (const std::exception& e) { printf("WRONG: %s\n", e.what()); return 1; } return 0;
}
#else
#include <jni.h>
namespace
{
	std::string Chars(JNIEnv* e, jstring s) { const char* c = e->GetStringUTFChars(s, nullptr); std::string r = c; e->ReleaseStringUTFChars(s, c); return r; }
	template <class T> jstring Try(JNIEnv* e, T does) { try { does(); return nullptr; } catch (const std::exception& x) { return e->NewStringUTF(x.what()); } }
}
#define ART(type, name) extern "C" JNIEXPORT type JNICALL Java_nl_sasrt_Art_##name
// What went wrong, or null.
ART(jstring, menu)(JNIEnv* e, jclass, jstring data, jstring out) { return Try(e, [&] { art::Menu(Chars(e, data), Chars(e, out)); }); }
ART(jstring, touch)(JNIEnv* e, jclass, jstring data, jstring ios, jstring out) { return Try(e, [&] { art::Touch(Chars(e, data), Chars(e, ios), Chars(e, out)); }); }
ART(jlongArray, sizes)(JNIEnv* e, jclass, jbyteArray toc)
{
	art::Bytes b(e->GetArrayLength(toc)); e->GetByteArrayRegion(toc, 0, jsize(b.size()), (jbyte*)b.data()); try { const auto v = art::Sizes(art::Toc(b)); jlongArray r = e->NewLongArray(jsize(v.size())); e->SetLongArrayRegion(r, 0, jsize(v.size()), (const jlong*)v.data()); return r; } catch (const std::exception&) { return nullptr; }
}
// (whoever reads the other end sees by the size and the sum whether all of it came)
ART(void, unpack64)(JNIEnv*, jclass, jint from, jlong at, jlong size, jint to) { try { std::unique_ptr<art::Unpack64> u(new art::Unpack64{ from, to, at, size }); u->Run(); } catch (const std::exception&) {} close(from); close(to); }
// Where a file is in a pack: its number, place and size; null when it is not there.
ART(jlongArray, find)(JNIEnv* e, jclass, jbyteArray toc, jstring name)
{
	art::Bytes b(e->GetArrayLength(toc)); e->GetByteArrayRegion(toc, 0, jsize(b.size()), (jbyte*)b.data()); art::Place p; try { if (!art::Find(art::Toc(b), Chars(e, name), p)) return nullptr; } catch (const std::exception&) { return nullptr; }
	const jlong v[3] = { p.pack, p.at, p.size }; jlongArray r = e->NewLongArray(3); e->SetLongArrayRegion(r, 0, 3, v); return r;
}
#endif
