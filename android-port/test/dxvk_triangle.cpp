// Draws through DXVK without an app: a clear, an indexed textured quad, reads the pixels back and presents to an image reader.
#include <d3d9.h>
#include <dlfcn.h>
#include <media/NdkImageReader.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <time.h>
#define CHECK(x) do { HRESULT h = (x); if (FAILED(h)) { printf("FAIL %s = %08x\n", #x, unsigned(h)); fflush(stdout); _Exit(1); } } while (0)
struct Vertex { float x, y, z, w; DWORD color; float u, v; };
int main()
{
	setenv("DXVK_LOG_LEVEL", "info", 0); setenv("DXVK_LOG_PATH", "none", 1);
	void* lib = dlopen("/data/local/tmp/libdxvk_d3d9.so", RTLD_NOW); if (!lib) { puts(dlerror()); return 1; }
	AImageReader* reader = 0; ANativeWindow* window = 0;
	if (AImageReader_newWithUsage(640, 480, AIMAGE_FORMAT_RGBA_8888, 1ull << 8 | 3, 8, &reader) || AImageReader_getWindow(reader, &window)) { puts("no window"); return 1; }
	IDirect3D9* d3d = ((IDirect3D9* (*)(UINT))dlsym(lib, "Direct3DCreate9"))(D3D_SDK_VERSION); printf("adapters %u\n", d3d->GetAdapterCount());
	D3DPRESENT_PARAMETERS pp = {}; pp.BackBufferWidth = 640; pp.BackBufferHeight = 480; pp.BackBufferFormat = D3DFMT_X8R8G8B8; pp.BackBufferCount = 1;
	pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow = (HWND)&window; pp.Windowed = TRUE; pp.EnableAutoDepthStencil = TRUE; pp.AutoDepthStencilFormat = D3DFMT_D24S8; pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
	IDirect3DDevice9* dev = 0; CHECK(d3d->CreateDevice(0, D3DDEVTYPE_HAL, (HWND)window, D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_MULTITHREADED, &pp, &dev)); puts("device made");
	// a DXT1 texture: one solid green block (565: 0x07E0)
	IDirect3DTexture9* tex = 0; CHECK(dev->CreateTexture(4, 4, 1, 0, D3DFMT_DXT1, D3DPOOL_MANAGED, &tex, 0));
	D3DLOCKED_RECT lr; CHECK(tex->LockRect(0, &lr, 0, 0)); const unsigned char block[8] = { 0xE0, 0x07, 0xE0, 0x07, 0, 0, 0, 0 }; memcpy(lr.pBits, block, 8); CHECK(tex->UnlockRect(0));
	const Vertex v[4] = { { 160, 120, .5f, 1, ~0u, 0, 0 }, { 480, 120, .5f, 1, ~0u, 1, 0 }, { 160, 360, .5f, 1, ~0u, 0, 1 }, { 480, 360, .5f, 1, ~0u, 1, 1 } }; const WORD index[6] = { 0, 1, 2, 2, 1, 3 };
	IDirect3DVertexBuffer9* vb = 0; IDirect3DIndexBuffer9* ib = 0; void* p;
	CHECK(dev->CreateVertexBuffer(sizeof v, D3DUSAGE_WRITEONLY, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DPOOL_MANAGED, &vb, 0)); CHECK(vb->Lock(0, 0, &p, 0)); memcpy(p, v, sizeof v); vb->Unlock();
	CHECK(dev->CreateIndexBuffer(sizeof index, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &ib, 0)); CHECK(ib->Lock(0, 0, &p, 0)); memcpy(p, index, sizeof index); ib->Unlock();
	IDirect3DSurface9 *back = 0, *copy = 0; CHECK(dev->CreateOffscreenPlainSurface(640, 480, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, 0));
	unsigned inside = 0, outside = 0; int presented = 0;
	for (int frame = 0; frame < 10; ++frame)
	{
		CHECK(dev->BeginScene()); CHECK(dev->Clear(0, 0, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0xFF2040C0, 1, 0));
		dev->SetRenderState(D3DRS_LIGHTING, FALSE); dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE); CHECK(dev->SetTexture(0, tex)); dev->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
		dev->SetStreamSource(0, vb, 0, sizeof(Vertex)); dev->SetIndices(ib); CHECK(dev->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, 4, 0, 2)); CHECK(dev->EndScene());
		if (frame == 9)
		{
			CHECK(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)); CHECK(dev->GetRenderTargetData(back, copy)); CHECK(copy->LockRect(&lr, 0, D3DLOCK_READONLY));
			auto at = [&](int x, int y) { unsigned c; memcpy(&c, (char*)lr.pBits + y * lr.Pitch + x * 4, 4); return c & 0xFFFFFF; };
			inside = at(320, 240); outside = at(20, 20); copy->UnlockRect();
		}
		const HRESULT h = dev->Present(0, 0, 0, 0); if (FAILED(h)) printf("present %08x\n", unsigned(h));
		AImage* image = 0; for (int i = 0; i < 50 && !image; ++i) { if (AImageReader_acquireLatestImage(reader, &image)) { image = 0; timespec t = { 0, 4000000 }; nanosleep(&t, 0); } }
		if (image) { ++presented; AImage_delete(image); }
	}
	const bool ok = inside == 0x00FF00 && outside == 0x2040C0 && presented > 0;
	printf("%s: quad %06x (want 00ff00), background %06x (want 2040c0), %d of 10 frames shown\n", ok ? "ok" : "FAIL", inside, outside, presented); fflush(stdout); _Exit(!ok);
}
