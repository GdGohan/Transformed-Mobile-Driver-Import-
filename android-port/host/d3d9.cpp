// Direct3D 9 for the game: small objects below 4 GB whose function tables lead here, each standing for one of DXVK's.
// Memory the game may write to (Lock) is a copy below 4 GB, written to DXVK's own when it is unlocked.
#include "astc.h"
#include "guest.h"
u64 (*g_gpuIdleTime)(); void HostFrameShown(); void HostFrameWait();  // after a frame is shown, and before (the app waits there while it is not in front)
#include <d3d9.h>
#include <dlfcn.h>
#include <algorithm>
#include <atomic>
#include <time.h>
#include <map>
#include <mutex>
#include <stdlib.h>
#include <unordered_map>
#include <vector>
namespace
{
	template <class T> struct KindOf;
#include "../build/gen/d3d9_kinds.inl"
	struct LockRecord { u32 level; u8* real; u8* copy; int realPitch, realSlice, rows, rowBytes, slices; bool readOnly; D3DFORMAT packed; int width, height; };
	struct Object { u32 table; u32 kind; u64 host; std::vector<LockRecord>* locks; u8* shadow; u32 size, usage; u32 lockAt, lockSize; u8* real; bool readOnly, temporary; D3DFORMAT packed; /* what the game made it as, when it is kept unpacked (Unpacked) */ };
	std::mutex g_lock; std::unordered_map<void*, Object*> g_objects; u32 g_tables[kKinds]; std::atomic<bool> g_trace;
	void Tables();
	// how often each method is called and how long it takes, for SASRT_D3D_STATS (HostD3DReport)
	struct Stat { const char* name; std::atomic<u64> calls{0}, time{0}; Stat* next; static std::atomic<Stat*> first; explicit Stat(const char* n) : name(n), next(first) { while (!first.compare_exchange_weak(next, this)) {} } }; std::atomic<Stat*> Stat::first;
	u64 Nanoseconds() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return u64(t.tv_sec) * 1000000000 + t.tv_nsec; }
	struct Timer { Stat* s; u64 from; explicit Timer(Stat& stat) : s(__builtin_expect(g_trace.load(std::memory_order_relaxed), 0) ? &stat : 0) { if (s) from = Nanoseconds(); } ~Timer() { if (s) { s->time += Nanoseconds() - from; ++s->calls; } } };
	template <class T> T* Host(u32 p) { return p ? reinterpret_cast<T*>(H<Object>(p)->host) : nullptr; }
	HWND Window(u32 h) { return h ? reinterpret_cast<HWND>(&g_window) : nullptr; }
	u32 WrapAs(void* host, int kind, bool fresh)
	{
		if (!host) return 0; std::lock_guard<std::mutex> hold(g_lock); Object*& o = g_objects[host]; if (o && int(o->kind) == kind && !fresh) return G(o);
		// (a container that went away took its surfaces with it: their places can be used again by something else)
		if (o) { low::Free(o->shadow); delete o->locks; if (int(o->kind) != kind) o = 0; } if (!o) o = (Object*)low::Alloc(sizeof(Object)); memset(o, 0, sizeof *o); o->table = g_tables[kind]; o->kind = kind; o->host = u64(uintptr_t(host)); return G(o);
	}
	template <class T> u32 Wrap(T* host, bool fresh = false) { return WrapAs(host, KindOf<T>::value, fresh); }
	template <> u32 Wrap(IDirect3DBaseTexture9* t, bool) { if (!t) return 0; const D3DRESOURCETYPE type = t->GetType(); return WrapAs(t, type == D3DRTYPE_CUBETEXTURE ? kCubeTexture9 : type == D3DRTYPE_VOLUMETEXTURE ? kVolumeTexture9 : kTexture9, false); }
	void Forget(Object* o) { auto it = g_objects.find(reinterpret_cast<void*>(o->host)); if (it == g_objects.end() || it->second != o) return; g_objects.erase(it); low::Free(o->shadow); delete o->locks; o->host = 0; low::Free(o); }
	template <class T> i32 Custom_QueryInterface(u32 self, const GUID*, u32* out) { Host<T>(self)->AddRef(); *out = self; return 0; }
	template <class T> u32 Custom_AddRef(u32 self) { return u32(Host<T>(self)->AddRef()); }
	template <class T> u32 Custom_Release(u32 self) { static Stat stat("Release"); Timer timer(stat); std::lock_guard<std::mutex> hold(g_lock);  /* (until it is forgotten: a new object can get the same address) */ const u32 left = u32(Host<T>(self)->Release()); if (!left) Forget(H<Object>(self)); return left; }
	template <int N> u32 NotUsed() { static bool once; if (!once) { once = true; Log("NOT AVAILABLE: Direct3D method %d", N); } return u32(D3DERR_INVALIDCALL); }

	// structures with a window in them
	struct GuestPresent { u32 width, height, format, count, sampleType, sampleQuality, swap, window, windowed, autoDepth, depthFormat, flags, refresh, interval; };
	D3DPRESENT_PARAMETERS In(const GuestPresent& g) { D3DPRESENT_PARAMETERS p = {}; memcpy(&p, &g, 28); p.hDeviceWindow = Window(g.window); p.Windowed = TRUE; p.EnableAutoDepthStencil = g.autoDepth; p.AutoDepthStencilFormat = D3DFORMAT(g.depthFormat); p.Flags = g.flags; p.FullScreen_RefreshRateInHz = 0; p.PresentationInterval = g.interval; return p; }
	void Out(GuestPresent& g, const D3DPRESENT_PARAMETERS& p) { const u32 window = g.window, windowed = g.windowed, refresh = g.refresh; memcpy(&g, &p, 28); g.window = window; g.windowed = windowed; g.refresh = refresh; g.autoDepth = p.EnableAutoDepthStencil; g.depthFormat = p.AutoDepthStencilFormat; g.flags = p.Flags; g.interval = p.PresentationInterval; }
	i32 Interface9_CreateDevice(u32 self, u32 adapter, u32 type, u32 window, u32 flags, GuestPresent* g, u32* out)
	{
		D3DPRESENT_PARAMETERS p = In(*g); IDirect3DDevice9* d = 0; const HRESULT r = Host<IDirect3D9>(self)->CreateDevice(adapter, D3DDEVTYPE(type), Window(window), flags | D3DCREATE_MULTITHREADED | D3DCREATE_FPU_PRESERVE, &p, &d);
		Log("Direct3D device %ux%u format %u: %08x", p.BackBufferWidth, p.BackBufferHeight, unsigned(p.BackBufferFormat), unsigned(r)); Out(*g, p); *out = Wrap(d, true); return i32(r);
	}
	i32 Device9_Reset(u32 self, GuestPresent* g) { D3DPRESENT_PARAMETERS p = In(*g); const HRESULT r = Host<IDirect3DDevice9>(self)->Reset(&p); Log("Direct3D reset %ux%u: %08x", p.BackBufferWidth, p.BackBufferHeight, unsigned(r)); Out(*g, p); return i32(r); }
	i32 Device9_CreateAdditionalSwapChain(u32 self, GuestPresent* g, u32* out) { D3DPRESENT_PARAMETERS p = In(*g); IDirect3DSwapChain9* s = 0; const HRESULT r = Host<IDirect3DDevice9>(self)->CreateAdditionalSwapChain(&p, &s); Out(*g, p); *out = Wrap(s, true); return i32(r); }
	i32 Device9_GetCreationParameters(u32 self, u32* out) { D3DDEVICE_CREATION_PARAMETERS p; const HRESULT r = Host<IDirect3DDevice9>(self)->GetCreationParameters(&p); out[0] = p.AdapterOrdinal; out[1] = p.DeviceType; out[2] = kWindowHandle; out[3] = p.BehaviorFlags; return i32(r); }
	i32 SwapChain9_GetPresentParameters(u32 self, GuestPresent* g) { D3DPRESENT_PARAMETERS p; g->window = kWindowHandle; g->windowed = 1; g->refresh = 0; const HRESULT r = Host<IDirect3DSwapChain9>(self)->GetPresentParameters(&p); Out(*g, p); return i32(r); }
	// How large the 3D scene is drawn, in percent of the screen's width and height (the menus, the HUD and the buttons always at full
	// size). Always full, unless asked for: SASRT_SCENE=<percent> fixes it, and with SASRT_SCENE=auto it goes down in steps of 5 while the video chip needs more than a 60th of
	// a second for a frame, and up again when it has had room enough for a while.
	int g_scene = 100; u64 (*g_gpuIdle)();
	void SceneStep()
	{
		static const char* const asked = getenv("SASRT_SCENE"); static const int fixed = !asked ? 100 : atoi(asked); if (fixed) { g_scene = fixed < 25 ? 25 : fixed > 100 ? 100 : fixed; return; } if (!g_gpuIdle) return;
		static double from = Nanoseconds() / 1e9; static u64 idle = g_gpuIdle(); static int frames, calm; const double now = Nanoseconds() / 1e9; ++frames; if (now - from < 1) return;
		const u64 i = g_gpuIdle(); const double ms = ((now - from) * 1000 - double(i - idle) / 1000) / frames, rate = frames / (now - from); from = now; idle = i; frames = 0; if (rate < 15) return;  // (loading)
		static const bool told = getenv("SASRT_SCENELOG"); if (told) Log("scene %d%%: %.1f ms, %.0f a second", g_scene, ms, rate);
		int to = g_scene; const double pixels = .8;  // the part of the time that goes with the number of pixels
		auto at = [&](int s) { const double k = double(s) / g_scene; return ms * (1 - pixels + pixels * k * k); };
		if (ms > 16.2 && rate < 58.5) { while (to > 65 && at(to) > 15.2) to -= 5; calm = 0; } else if (g_scene < 100 && at(g_scene + 5) < 14.2) { if (++calm >= 4) { to += 5; calm = 0; } } else calm = 0;
		if (to != g_scene) { Log("scene %d%% -> %d%% (%.1f ms, %.0f a second)", g_scene, to, ms, rate); g_scene = to; }
	}
	i32 h_SceneScale() { return g_scene; }
	i32 Presented(HRESULT r) { ::HostFrameShown(); SceneStep(); return i32(r); }
	i32 Device9_Present(u32 self, const RECT* a, const RECT* b, u32, u32) { static Stat stat("Present"); Timer timer(stat); ::HostFrameWait(); return Presented(Host<IDirect3DDevice9>(self)->Present(a, b, 0, 0)); }
	i32 SwapChain9_Present(u32 self, const RECT* a, const RECT* b, u32, u32, u32 flags) { ::HostFrameWait(); return Presented(Host<IDirect3DSwapChain9>(self)->Present(a, b, 0, 0, flags)); }

	// buffers
	std::map<std::string, std::pair<int, u64>> g_lockSizes;  // for SASRT_D3D_STATS
	template <class T, class Desc> i32 LockBuffer(u32 self, u32 at, u32 size, u32* out, u32 flags)
	{
static Stat stat("LockBuffer"); Timer timer(stat); 		Object* const o = H<Object>(self); T* const b = Host<T>(self); if (!o->size) { Desc d; b->GetDesc(&d); o->size = d.Size; o->usage = d.Usage; }
		void* real = 0; const HRESULT r = b->Lock(at, size, &real, flags); if (FAILED(r) || !real) { *out = 0; return i32(r); } if (!size || at + size > o->size) size = o->size - at;
		if (g_trace) { char t[100]; snprintf(t, sizeof t, "%s of %u, usage %x, flags %x, %s", at || size < o->size ? "part" : "whole", o->size, o->usage, flags, KindOf<T>::value == kVertexBuffer9 ? "vertices" : "indices"); std::lock_guard<std::mutex> hold(g_lock); auto& l = g_lockSizes[t]; ++l.first; l.second += size; }
		const bool keep = (o->usage & D3DUSAGE_DYNAMIC) != 0; o->temporary = !keep; bool filled = true;
		if (keep) { if (!o->shadow) { o->shadow = (u8*)low::Alloc(o->size, 64); filled = false; } } else { low::Free(o->shadow); o->shadow = (u8*)low::Alloc(size, 64); filled = false; }
		if (!o->shadow) { b->Unlock(); *out = 0; return i32(E_OUTOFMEMORY); } u8* const copy = o->shadow + (keep ? at : 0); if (!filled && !(flags & D3DLOCK_DISCARD)) memcpy(copy, real, size);
		o->real = (u8*)real; o->lockAt = keep ? at : 0; o->lockSize = size; o->readOnly = (flags & D3DLOCK_READONLY) != 0; *out = G(copy); return i32(r);
	}
	template <class T> i32 UnlockBuffer(u32 self) { static Stat stat("UnlockBuffer"); Timer timer(stat); Object* const o = H<Object>(self); if (o->real) { if (!o->readOnly) memcpy(o->real, o->shadow + o->lockAt, o->lockSize); o->real = 0; if (o->temporary) { low::Free(o->shadow); o->shadow = 0; } } return i32(Host<T>(self)->Unlock()); }
	i32 VertexBuffer9_Lock(u32 self, u32 at, u32 size, u32* out, u32 flags) { return LockBuffer<IDirect3DVertexBuffer9, D3DVERTEXBUFFER_DESC>(self, at, size, out, flags); }
	i32 IndexBuffer9_Lock(u32 self, u32 at, u32 size, u32* out, u32 flags) { return LockBuffer<IDirect3DIndexBuffer9, D3DINDEXBUFFER_DESC>(self, at, size, out, flags); }
	i32 VertexBuffer9_Unlock(u32 self) { return UnlockBuffer<IDirect3DVertexBuffer9>(self); }
	i32 IndexBuffer9_Unlock(u32 self) { return UnlockBuffer<IDirect3DIndexBuffer9>(self); }

	// pictures
	void Block(D3DFORMAT f, int& w, int& h, int& bytes)
	{
		w = h = 1; switch (u32(f))
		{
		case D3DFMT_DXT1: case MAKEFOURCC('A', 'T', 'I', '1'): w = h = 4; bytes = 8; break; case D3DFMT_DXT2: case D3DFMT_DXT3: case D3DFMT_DXT4: case D3DFMT_DXT5: case MAKEFOURCC('A', 'T', 'I', '2'): w = h = 4; bytes = 16; break;
		case D3DFMT_R8G8B8: bytes = 3; break; case D3DFMT_A8: case D3DFMT_L8: case D3DFMT_P8: case D3DFMT_A4L4: case D3DFMT_R3G3B2: bytes = 1; break;
		case D3DFMT_R5G6B5: case D3DFMT_X1R5G5B5: case D3DFMT_A1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_X4R4G4B4: case D3DFMT_A8R3G3B2: case D3DFMT_A8L8: case D3DFMT_V8U8: case D3DFMT_L6V5U5: case D3DFMT_L16: case D3DFMT_R16F: case D3DFMT_D16: case D3DFMT_D16_LOCKABLE: case D3DFMT_YUY2: case D3DFMT_UYVY: bytes = 2; break;
		case D3DFMT_A16B16G16R16: case D3DFMT_A16B16G16R16F: case D3DFMT_Q16W16V16U16: case D3DFMT_G32R32F: bytes = 8; break; case D3DFMT_A32B32G32R32F: bytes = 16; break; default: bytes = 4;
		}
	}
	// Phone video chips do not know the PC's DXT pictures: there they become ASTC ones (DXVK makes a DXT5 picture as ASTC then), or
	// plain 32-bit ones without ASTC, when the game has written them. The game goes on seeing its own format.
	bool g_unpack, g_astc;
	bool IsPacked(D3DFORMAT f) { return f == D3DFMT_DXT1 || f == D3DFMT_DXT2 || f == D3DFMT_DXT3 || f == D3DFMT_DXT4 || f == D3DFMT_DXT5; }
	D3DFORMAT Unpacked(D3DFORMAT f) { return !IsPacked(f) ? f : g_unpack ? D3DFMT_A8R8G8B8 : g_astc ? D3DFMT_DXT5 : f; }
	void Colours(const u8* s, bool four, u32* c)
	{
		const u32 a = s[0] | s[1] << 8, b = s[2] | s[3] << 8; u32 v[4][3]; const u32 w[2] = { a, b };
		for (int i = 0; i < 2; ++i) { const u32 r = w[i] >> 11, g = w[i] >> 5 & 63, l = w[i] & 31; v[i][0] = l << 3 | l >> 2; v[i][1] = g << 2 | g >> 4; v[i][2] = r << 3 | r >> 2; }
		const bool all = four || a > b; for (int k = 0; k < 3; ++k) { v[2][k] = all ? (2 * v[0][k] + v[1][k] + 1) / 3 : (v[0][k] + v[1][k]) / 2; v[3][k] = all ? (v[0][k] + 2 * v[1][k] + 1) / 3 : 0; }
		for (int i = 0; i < 4; ++i) c[i] = v[i][0] | v[i][1] << 8 | v[i][2] << 16 | (i == 3 && !all ? 0 : 0xFF000000u);
	}
	void UnpackBlock(D3DFORMAT f, const u8* s, u32* out)  // 16 pixels
	{
		u32 c[4]; const bool one = f == D3DFMT_DXT1; const u8* const col = one ? s : s + 8; Colours(col, !one, c); u32 bits; memcpy(&bits, col + 4, 4); for (int i = 0; i < 16; ++i) out[i] = c[bits >> (2 * i) & 3];
		if (one) return; if (f == D3DFMT_DXT2 || f == D3DFMT_DXT3) { u64 a; memcpy(&a, s, 8); for (int i = 0; i < 16; ++i) out[i] = (out[i] & 0xFFFFFF) | u32(a >> (4 * i) & 15) * 17 << 24; return; }
		u32 a[8] = { s[0], s[1] }; const bool seven = a[0] > a[1]; for (u32 i = 1; i < 7; ++i) a[i + 1] = seven ? ((7 - i) * a[0] + i * a[1] + 3) / 7 : i < 5 ? ((5 - i) * a[0] + i * a[1] + 2) / 5 : i == 5 ? 0 : 255;
		u64 x = 0; memcpy(&x, s + 2, 6); for (int i = 0; i < 16; ++i) out[i] = (out[i] & 0xFFFFFF) | a[x >> (3 * i) & 7] << 24;
	}
	void UnpackRows(const LockRecord& l)
	{
		const int bytes = l.packed == D3DFMT_DXT1 ? 8 : 16, pitch = (l.width + 3) / 4 * bytes;
		if (g_astc) { const int kind = bytes == 8 ? 1 : l.packed == D3DFMT_DXT2 || l.packed == D3DFMT_DXT3 ? 3 : 5; for (int z = 0; z < l.slices; ++z) for (int y = 0; y < l.rows; ++y) for (int x = 0; x * 4 < l.width; ++x) astc::FromDxt(kind, l.copy + size_t(pitch) * (l.rows * z + y) + x * bytes, l.real + size_t(l.realSlice) * z + size_t(l.realPitch) * y + x * 16); return; }
		for (int z = 0; z < l.slices; ++z) for (int y = 0; y < l.rows; ++y) for (int x = 0; x * 4 < l.width; ++x)
		{
			u32 p[16]; UnpackBlock(l.packed, l.copy + size_t(pitch) * (l.rows * z + y) + x * bytes, p); const int w = std::min(4, l.width - x * 4), h = std::min(4, l.height - y * 4);
			for (int k = 0; k < h; ++k) memcpy(l.real + size_t(l.realSlice) * z + size_t(l.realPitch) * (y * 4 + k) + x * 16, p + k * 4, w * 4);
		}
	}
	void CopyRows(const LockRecord& l, bool toGame) { const int pitch = l.realPitch; for (int z = 0; z < l.slices; ++z) for (int y = 0; y < l.rows; ++y) { u8* const real = l.real + size_t(l.realSlice) * z + size_t(pitch) * y; u8* const copy = l.copy + size_t(pitch) * (l.rows * z + y); if (toGame) memcpy(copy, real, l.rowBytes); else memcpy(real, copy, l.rowBytes); } }
	u32 AddLock(u32 self, u32 level, void* real, int pitch, int slice, D3DFORMAT format, int w, int h, int d, u32 flags)
	{
		const D3DFORMAT packed = H<Object>(self)->packed; if (packed) { const int gamePitch = (w + 3) / 4 * (packed == D3DFMT_DXT1 ? 8 : 16); LockRecord l = { level, (u8*)real, 0, pitch, slice, (h + 3) / 4, gamePitch, d, (flags & D3DLOCK_READONLY) != 0, packed, w, h }; const size_t size = size_t(gamePitch) * l.rows * d; l.copy = (u8*)low::Alloc(size, 64); if (!l.copy) Fatal("no memory for a picture of %dx%dx%d", w, h, d); memset(l.copy, 0, size); static bool once; if (l.readOnly && !once) { once = true; Log("NOT AVAILABLE: reading back an unpacked DXT picture"); } std::lock_guard<std::mutex> hold(g_lock); Object* const o = H<Object>(self); if (!o->locks) o->locks = new std::vector<LockRecord>; o->locks->push_back(l); return G(l.copy); }
		int bw, bh, bytes; Block(format, bw, bh, bytes); LockRecord l = { level, (u8*)real, 0, pitch, slice, (h + bh - 1) / bh, (w + bw - 1) / bw * bytes, d, (flags & D3DLOCK_READONLY) != 0 }; if (l.rowBytes > pitch) l.rowBytes = pitch;
		l.copy = (u8*)low::Alloc(size_t(pitch) * l.rows * d, 64); if (!l.copy) Fatal("no memory for a picture of %dx%dx%d", w, h, d); if (!(flags & D3DLOCK_DISCARD)) CopyRows(l, true);
		std::lock_guard<std::mutex> hold(g_lock); Object* const o = H<Object>(self); if (!o->locks) o->locks = new std::vector<LockRecord>; o->locks->push_back(l); return G(l.copy);
	}
	void EndLock(u32 self, u32 level)
	{
static Stat stat("EndLock"); Timer timer(stat); 		LockRecord l = {}; { std::lock_guard<std::mutex> hold(g_lock); Object* const o = H<Object>(self); if (!o->locks) return; for (size_t i = 0; i < o->locks->size(); ++i) if ((*o->locks)[i].level == level) { l = (*o->locks)[i]; o->locks->erase(o->locks->begin() + i); break; } }
		if (!l.copy) return; if (!l.readOnly) { if (l.packed) UnpackRows(l); else CopyRows(l, false); } low::Free(l.copy);
	}
	struct GuestLocked { i32 pitch; u32 bits; }; struct GuestBox { i32 pitch, slice; u32 bits; };
	template <class Fn> i32 LockPicture(u32 self, u32 level, const D3DSURFACE_DESC& d, GuestLocked* out, const RECT* rect, u32 flags, Fn lock) { static Stat stat("LockPicture"); Timer timer(stat); D3DLOCKED_RECT l = {}; const HRESULT r = lock(&l); const D3DFORMAT packed = H<Object>(self)->packed; out->pitch = packed ? ((rect ? rect->right - rect->left : d.Width) + 3) / 4 * (packed == D3DFMT_DXT1 ? 8 : 16) : l.Pitch; out->bits = FAILED(r) || !l.pBits ? 0 : AddLock(self, level, l.pBits, l.Pitch, 0, d.Format, rect ? rect->right - rect->left : d.Width, rect ? rect->bottom - rect->top : d.Height, 1, flags); return i32(r); }
	i32 Texture9_LockRect(u32 self, u32 level, GuestLocked* out, const RECT* rect, u32 flags) { IDirect3DTexture9* const t = Host<IDirect3DTexture9>(self); D3DSURFACE_DESC d; if (FAILED(t->GetLevelDesc(level, &d))) return i32(D3DERR_INVALIDCALL); return LockPicture(self, level, d, out, rect, flags, [&](D3DLOCKED_RECT* l) { return t->LockRect(level, l, rect, flags); }); }
	i32 Texture9_UnlockRect(u32 self, u32 level) { EndLock(self, level); return i32(Host<IDirect3DTexture9>(self)->UnlockRect(level)); }
	i32 CubeTexture9_LockRect(u32 self, u32 face, u32 level, GuestLocked* out, const RECT* rect, u32 flags) { IDirect3DCubeTexture9* const t = Host<IDirect3DCubeTexture9>(self); D3DSURFACE_DESC d; if (FAILED(t->GetLevelDesc(level, &d))) return i32(D3DERR_INVALIDCALL); return LockPicture(self, face << 8 | level, d, out, rect, flags, [&](D3DLOCKED_RECT* l) { return t->LockRect(D3DCUBEMAP_FACES(face), level, l, rect, flags); }); }
	i32 CubeTexture9_UnlockRect(u32 self, u32 face, u32 level) { EndLock(self, face << 8 | level); return i32(Host<IDirect3DCubeTexture9>(self)->UnlockRect(D3DCUBEMAP_FACES(face), level)); }
	i32 Surface9_LockRect(u32 self, GuestLocked* out, const RECT* rect, u32 flags) { IDirect3DSurface9* const s = Host<IDirect3DSurface9>(self); D3DSURFACE_DESC d; if (FAILED(s->GetDesc(&d))) return i32(D3DERR_INVALIDCALL); return LockPicture(self, 0, d, out, rect, flags, [&](D3DLOCKED_RECT* l) { return s->LockRect(l, rect, flags); }); }
	i32 Surface9_UnlockRect(u32 self) { EndLock(self, 0); return i32(Host<IDirect3DSurface9>(self)->UnlockRect()); }
	template <class Fn> i32 LockVolume(u32 self, u32 level, const D3DVOLUME_DESC& d, GuestBox* out, const D3DBOX* b, u32 flags, Fn lock) { D3DLOCKED_BOX l = {}; const HRESULT r = lock(&l); const int depth = b ? b->Back - b->Front : d.Depth, h = b ? b->Bottom - b->Top : d.Height, w = b ? b->Right - b->Left : d.Width; out->pitch = l.RowPitch; out->bits = FAILED(r) || !l.pBits ? 0 : AddLock(self, level, l.pBits, l.RowPitch, l.SlicePitch, d.Format, w, h, depth, flags); const D3DFORMAT packed = H<Object>(self)->packed; int bw, bh, bytes; Block(packed ? packed : d.Format, bw, bh, bytes); if (packed) out->pitch = (w + 3) / 4 * bytes; out->slice = out->pitch * ((h + bh - 1) / bh); return i32(r); }
	i32 VolumeTexture9_LockBox(u32 self, u32 level, GuestBox* out, const D3DBOX* b, u32 flags) { IDirect3DVolumeTexture9* const t = Host<IDirect3DVolumeTexture9>(self); D3DVOLUME_DESC d; if (FAILED(t->GetLevelDesc(level, &d))) return i32(D3DERR_INVALIDCALL); return LockVolume(self, level, d, out, b, flags, [&](D3DLOCKED_BOX* l) { return t->LockBox(level, l, b, flags); }); }
	i32 VolumeTexture9_UnlockBox(u32 self, u32 level) { EndLock(self, level); return i32(Host<IDirect3DVolumeTexture9>(self)->UnlockBox(level)); }
	i32 Volume9_LockBox(u32 self, GuestBox* out, const D3DBOX* b, u32 flags) { IDirect3DVolume9* const t = Host<IDirect3DVolume9>(self); D3DVOLUME_DESC d; if (FAILED(t->GetDesc(&d))) return i32(D3DERR_INVALIDCALL); return LockVolume(self, 0, d, out, b, flags, [&](D3DLOCKED_BOX* l) { return t->LockBox(l, b, flags); }); }
	i32 Volume9_UnlockBox(u32 self) { EndLock(self, 0); return i32(Host<IDirect3DVolume9>(self)->UnlockBox()); }
	u32 Made(u32 object, D3DFORMAT wanted) { if (object && (Unpacked(wanted) != wanted || (g_astc && IsPacked(wanted)))) H<Object>(object)->packed = wanted; return object; }
	template <class D> i32 Told(u32 self, HRESULT r, D* d) { if (SUCCEEDED(r) && d && H<Object>(self)->packed) d->Format = H<Object>(self)->packed; return i32(r); }
	u32 PartOf(u32 self, u32 part) { if (part) H<Object>(part)->packed = H<Object>(self)->packed; return part; }
	i32 Interface9_CheckDeviceFormat(u32 self, u32 adapter, u32 type, u32 display, u32 usage, u32 resource, u32 format) { return i32(Host<IDirect3D9>(self)->CheckDeviceFormat(adapter, D3DDEVTYPE(type), D3DFORMAT(display), usage, D3DRESOURCETYPE(resource), Unpacked(D3DFORMAT(format)))); }
	i32 Device9_CreateTexture(u32 self, u32 w, u32 h, u32 levels, u32 usage, u32 format, u32 pool, u32 out) { static Stat stat("CreateTexture"); Timer timer(stat); IDirect3DTexture9* t = 0; const HRESULT r = Host<IDirect3DDevice9>(self)->CreateTexture(w, h, levels, usage, Unpacked(D3DFORMAT(format)), D3DPOOL(pool), &t, nullptr); *H<u32>(out) = Made(Wrap(t, true), D3DFORMAT(format)); return i32(r); }
	i32 Device9_CreateCubeTexture(u32 self, u32 edge, u32 levels, u32 usage, u32 format, u32 pool, u32 out) { IDirect3DCubeTexture9* t = 0; const HRESULT r = Host<IDirect3DDevice9>(self)->CreateCubeTexture(edge, levels, usage, Unpacked(D3DFORMAT(format)), D3DPOOL(pool), &t, nullptr); *H<u32>(out) = Made(Wrap(t, true), D3DFORMAT(format)); return i32(r); }
	i32 Device9_CreateVolumeTexture(u32 self, u32 w, u32 h, u32 d, u32 levels, u32 usage, u32 format, u32 pool, u64 s0) { IDirect3DVolumeTexture9* t = 0; const HRESULT r = Host<IDirect3DDevice9>(self)->CreateVolumeTexture(w, h, d, levels, usage, Unpacked(D3DFORMAT(format)), D3DPOOL(pool), &t, nullptr); *H<u32>(u32(s0)) = Made(Wrap(t, true), D3DFORMAT(format)); return i32(r); }
	i32 Texture9_GetLevelDesc(u32 self, u32 level, D3DSURFACE_DESC* d) { return Told(self, Host<IDirect3DTexture9>(self)->GetLevelDesc(level, d), d); }
	i32 CubeTexture9_GetLevelDesc(u32 self, u32 level, D3DSURFACE_DESC* d) { return Told(self, Host<IDirect3DCubeTexture9>(self)->GetLevelDesc(level, d), d); }
	i32 VolumeTexture9_GetLevelDesc(u32 self, u32 level, D3DVOLUME_DESC* d) { return Told(self, Host<IDirect3DVolumeTexture9>(self)->GetLevelDesc(level, d), d); }
	i32 Surface9_GetDesc(u32 self, D3DSURFACE_DESC* d) { return Told(self, Host<IDirect3DSurface9>(self)->GetDesc(d), d); }
	i32 Volume9_GetDesc(u32 self, D3DVOLUME_DESC* d) { return Told(self, Host<IDirect3DVolume9>(self)->GetDesc(d), d); }
	i32 Texture9_GetSurfaceLevel(u32 self, u32 level, u32* out) { IDirect3DSurface9* s = 0; const HRESULT r = Host<IDirect3DTexture9>(self)->GetSurfaceLevel(level, &s); *out = PartOf(self, Wrap(s)); return i32(r); }
	i32 CubeTexture9_GetCubeMapSurface(u32 self, u32 face, u32 level, u32* out) { IDirect3DSurface9* s = 0; const HRESULT r = Host<IDirect3DCubeTexture9>(self)->GetCubeMapSurface(D3DCUBEMAP_FACES(face), level, &s); *out = PartOf(self, Wrap(s)); return i32(r); }
	i32 VolumeTexture9_GetVolumeLevel(u32 self, u32 level, u32* out) { IDirect3DVolume9* s = 0; const HRESULT r = Host<IDirect3DVolumeTexture9>(self)->GetVolumeLevel(level, &s); *out = PartOf(self, Wrap(s)); return i32(r); }
#include "../build/gen/d3d9_thunks.inl"
	void Tables() { if (g_tables[0]) return; for (int k = 0; k < kKinds; ++k) { u32* const t = (u32*)low::Alloc(kTables[k].count * 4); for (int i = 0; i < kTables[k].count; ++i) t[i] = GuestThunk(kTables[k].functions[i]); g_tables[k] = G(t); } }
	gptr Create(bool cached)
	{
		Tables(); g_trace = getenv("SASRT_D3D_STATS") != 0; std::string config = "d3d9.useFP16 = True;d3d9.dpiAware = False;d3d9.cachedWriteOnlyBuffers = "; config += cached ? "True" : "False"; if (const char* user = getenv("DXVK_CONFIG")) config += std::string(";") + user; setenv("DXVK_CONFIG", config.c_str(), 1); setenv("DXVK_LOG_PATH", "none", 0); setenv("XDG_CACHE_HOME", (g_saveFolder + "/../cache").c_str(), 0); setenv("HOME", g_saveFolder.c_str(), 0);
		const char* file = getenv("SASRT_DXVK"); void* const lib = dlopen(file ? file : "libdxvk_d3d9.so", RTLD_NOW); if (!lib) { Log("DXVK: %s", dlerror()); return 0; }
		g_gpuIdle = (u64 (*)())dlsym(lib, "SasrtGpuIdle"); ::g_gpuIdleTime = g_gpuIdle; IDirect3D9* const d3d = ((IDirect3D9* (*)(UINT))dlsym(lib, "Direct3DCreate9"))(D3D_SDK_VERSION); Log("DXVK: %u adapters", d3d ? d3d->GetAdapterCount() : 0); if (!d3d || !d3d->GetAdapterCount()) return 0; auto has = [&](D3DFORMAT f) { return SUCCEEDED(d3d->CheckDeviceFormat(0, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8, 0, D3DRTYPE_TEXTURE, f)); }; g_unpack = getenv("SASRT_UNPACK") || !has(D3DFMT_DXT5); g_astc = !g_unpack && !has(D3DFMT_DXT1); Log("DXT pictures: %s", g_unpack ? "unpacked" : g_astc ? "as ASTC" : "as they are"); return Wrap(d3d);
	}
	gptr D_Direct3DCreate9(u32) { return Create(false); }
	gptr D_SlDxvk(u32 cached) { return Create((cached & 1) != 0); }
	// ID3DBlob
	struct Blob { u32 table; u32 count, size, reserved; }; i32 B_Query(u32, void*, u32* out) { *out = 0; return i32(E_NOINTERFACE); } u32 B_AddRef(Blob* b) { return __atomic_add_fetch(&b->count, 1, __ATOMIC_SEQ_CST); } u32 B_Release(Blob* b) { const u32 n = __atomic_sub_fetch(&b->count, 1, __ATOMIC_SEQ_CST); if (!n) low::Free(b); return n; }
	gptr B_Pointer(Blob* b) { return G(b + 1); } u32 B_Size(Blob* b) { return b->size; }
	u32 MakeBlob(const void* data, u32 size) { static u32 table; if (!table) { u32* t = (u32*)low::Alloc(20); t[0] = GuestThunk((void*)&B_Query); t[1] = GuestThunk((void*)&B_AddRef); t[2] = GuestThunk((void*)&B_Release); t[3] = GuestThunk((void*)&B_Pointer); t[4] = GuestThunk((void*)&B_Size); table = G(t); } Blob* b = (Blob*)low::Alloc(sizeof(Blob) + size); b->table = table; b->count = 1; b->size = size; memcpy(b + 1, data, size); return G(b); }
	// The shaders the game compiles while it runs: compiled beforehand on the PC (make_shaders.py) and found by their text.
	i32 D_D3DCompile(const char* source, u32 size, const char* name, const u32* macros, u32, const char* entry, const char* target, u32, u64 stack0, u64 stack1)
	{
		const u32 code = u32(stack0 >> 32), errors = u32(stack1); std::string key = std::string(entry) + "\n" + target + "\n"; for (; macros && macros[0]; macros += 2) key += std::string(H<char>(macros[0])) + "=" + (macros[1] ? H<char>(macros[1]) : "") + "\n"; key += "\n"; key.append(source, size);
		u64 hash = 14695981039346656037ull; for (char c : key) hash = (hash ^ u8(c)) * 1099511628211ull; char file[64]; snprintf(file, sizeof file, "/shaders/%016llx", (unsigned long long)hash); const std::string base = g_saveFolder + "/.." + file; if (errors) *H<u32>(errors) = 0; *H<u32>(code) = 0;
		FILE* ready = fopen((base + ".cso").c_str(), "rb"); if (!ready) ready = fopen((g_gameFolder + file + ".cso").c_str(), "rb"); if (FILE* f = ready) { std::vector<char> d(1 << 18); const u32 n = u32(fread(d.data(), 1, d.size(), f)); fclose(f); *H<u32>(code) = MakeBlob(d.data(), n); return 0; }
		Log("shader %s %s: not compiled beforehand (%s)", name ? name : "", target, file); if (FILE* f = fopen((base + ".hlsl").c_str(), "wb")) { fwrite(key.data(), 1, key.size(), f); fclose(f); } if (errors) *H<u32>(errors) = MakeBlob("not available", 14); return i32(E_FAIL);
	}
	void h_BufferUsed(u32 buffer, u32 bytes) { Object* const o = H<Object>(buffer); if (o && o->real && bytes < o->lockSize) o->lockSize = bytes; }
	const Export d3d9[] = { { "_h_BufferUsed", (void*)&h_BufferUsed }, { "_h_SceneScale", (void*)&h_SceneScale }, { "_Direct3DCreate9", (void*)&D_Direct3DCreate9 }, { "__Z22SlDxvk_Direct3DCreate9b", (void*)&D_SlDxvk }, { "_D3DCompile", (void*)&D_D3DCompile } };
	EXPORTS(d3d9);
}
void HostD3DReport(int frames)
{
	std::vector<Stat*> all; for (Stat* s = Stat::first; s; s = s->next) all.push_back(s); std::sort(all.begin(), all.end(), [](Stat* a, Stat* b) { return a->time > b->time; }); if (!g_trace || !frames) return;
	for (size_t i = 0; i < all.size() && i < 14; ++i) if (all[i]->calls) Log("    %-34s %8.1f calls a frame, %8.3f ms a frame", all[i]->name, double(all[i]->calls) / frames, all[i]->time / 1e6 / frames); for (Stat* s : all) { s->calls = 0; s->time = 0; }
	std::lock_guard<std::mutex> hold(g_lock); std::vector<std::pair<u64, std::string>> l; for (auto& x : g_lockSizes) l.push_back({ x.second.second, x.first + " x" + std::to_string(x.second.first) }); std::sort(l.rbegin(), l.rend()); for (size_t i = 0; i < l.size() && i < 14; ++i) Log("    locked %8.1f KB a frame: %s", double(l[i].first) / 1024 / frames, l[i].second.c_str()); g_lockSizes.clear();
}
