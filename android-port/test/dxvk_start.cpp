// Loads DXVK and asks for its Direct3D 9 adapters: shows what it accepts or refuses on this device (its log).
#include <d3d9.h>
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
int main()
{
	setenv("DXVK_LOG_LEVEL", "debug", 1); setenv("DXVK_LOG_PATH", "none", 1);
	void* lib = dlopen("/data/local/tmp/libdxvk_d3d9.so", RTLD_NOW); if (!lib) { puts(dlerror()); return 1; }
	auto create = (IDirect3D9* (*)(UINT))dlsym(lib, "Direct3DCreate9"); printf("create %p\n", (void*)create); if (!create) return 1;
	IDirect3D9* d3d = create(D3D_SDK_VERSION); printf("d3d %p\n", (void*)d3d); if (!d3d) return 1;
	printf("adapters %u\n", d3d->GetAdapterCount());
	D3DADAPTER_IDENTIFIER9 id; if (d3d->GetAdapterCount() && SUCCEEDED(d3d->GetAdapterIdentifier(0, 0, &id))) printf("adapter: %s\n", id.Description);
	fflush(stdout); _Exit(d3d->GetAdapterCount() == 0);
}
