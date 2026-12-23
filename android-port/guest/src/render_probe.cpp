// The Direct3D call profiler patches x86 vtables and samples x86 stacks: not on this build.
#include "SlRender/PcDx9/SlRenderProbe.h"
void SlRenderProbe_Attach(IDirect3DDevice9*) {}
void SlRenderProbe_FrameStart(unsigned int) {}
void SlRenderProbe_Lock(IDirect3DResource9*, unsigned long, unsigned int) {}
void SlRenderProbe_FrameEnd() {}
void SlRenderProbe_DeviceReset() {}
void SlRenderProbe_Close() {}
