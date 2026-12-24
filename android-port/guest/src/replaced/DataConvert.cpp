// Replaces Libraries/DataConvert, which turns the game's data files into the layouts of a build with pointers of 64
// bits. Pointers have 32 bits here, so it does nothing.
#include "Libraries/DataConvert/Common/DataConvert.h"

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
