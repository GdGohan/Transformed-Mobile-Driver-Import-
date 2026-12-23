// Parts of Re-Transformed for other computers: the data files turned into a 64-bit build's layouts (this build's pointers are 32
// bits, as the files'), the frame limit for a display with a variable refresh rate, and the wait for the GPU (the port has its own).
#include "Libraries/DataConvert/Common/DataConvert.h"
#include "SlRender/PcDx9/SlDisplayVrr.h"
#include "SlRender/PcDx9/SlFrameLatency.h"
static_assert(!DataConvert::kNeeded, "the files' layouts are this build's own");
namespace DataConvert
{
	const char* GetErrorText(Error) { return ""; }
	void FreeBlock(void*) {}
	void* OpenResources(void* data, unsigned int&, Failure*) { return data; }
	void* FindResources(void* data, unsigned int&) { return data; }
	void ReleaseResources(void*) {}
	bool ConvertSumoTool(const char*, unsigned int, const char*, unsigned int, SumoToolFile&, Failure*) { return false; }
	void* ConvertNavigation(const void*, unsigned int, unsigned int*, Failure*) { return 0; }
	void* ConvertTable(const void*, unsigned int) { return 0; }
}
double SlDisplayVrr_FramePeriod(HWND__*) { return 0.0; }
void SlDisplayVrr_FrameBuilt(__int64) {}
__int64 SlFrameLatency_BuildAt(__int64 now, __int64) { return now; }
void* SlFrameLatency_Event() { return 0; }
void SlFrameLatency_BeginFrame(__int64) {}
void SlFrameLatency_EndFrame() {}
void SlFrameLatency_BeforePresent(IDirect3DDevice9*) {}
void SlFrameLatency_AfterPresent() {}
