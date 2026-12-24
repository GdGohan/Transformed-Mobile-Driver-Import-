// Replaces the parts of Re-Transformed that are for other computers: they do nothing here.
#include "Libraries/DataConvert/Common/DataConvert.h"
#include "SlRender/PcDx9/SlDisplayVrr.h"
#include "SlRender/PcDx9/SlFrameLatency.h"
#include "ExternalLibraries/dxvk/SlDxvk.h"

// ---- Libraries/DataConvert: turns the game's data files into the layouts of a build with pointers of 64 bits

static_assert(!DataConvert::kNeeded, "the files' layouts are this build's own");

namespace DataConvert
{
	const char* GetErrorText(Error)
	{
		return "";
	}

	void FreeBlock(void*) {}

	void* OpenResources(void* data, unsigned int&, Failure*)
	{
		return data;
	}

	void* FindResources(void* data, unsigned int&)
	{
		return data;
	}

	void ReleaseResources(void*) {}

	bool ConvertSumoTool(const char*, unsigned int, const char*, unsigned int, SumoToolFile&, Failure*)
	{
		return false;
	}

	void* ConvertNavigation(const void*, unsigned int, unsigned int*, Failure*)
	{
		return 0;
	}

	void* ConvertTable(const void*, unsigned int)
	{
		return 0;
	}
} // namespace DataConvert

// ---- SlDisplayVrr.cpp: the limit on the frames a second for a screen that follows the game's own rate

double SlDisplayVrr_FramePeriod(HWND__*)
{
	return 0.0;
}

void SlDisplayVrr_FrameBuilt(__int64) {}

// ---- SlFrameLatency.cpp: holds a frame until the graphics chip can take it, so that the player's controls are read
// late. The port has a wait of its own

__int64 SlFrameLatency_BuildAt(__int64 now, __int64)
{
	return now;
}

void* SlFrameLatency_Event()
{
	return 0;
}

void SlFrameLatency_BeginFrame(__int64) {}

void SlFrameLatency_EndFrame() {}

void SlFrameLatency_BeforePresent(IDirect3DDevice9*) {}

void SlFrameLatency_AfterPresent() {}

// ---- SlDxvk.cpp: DXVK as a part of the game. Here the host's Direct3DCreate9 is DXVK already, and the game goes on to
// that when this gives nothing

IDirect3D9* SlDxvk_Direct3DCreate9(bool, bool)
{
	return 0;
}
