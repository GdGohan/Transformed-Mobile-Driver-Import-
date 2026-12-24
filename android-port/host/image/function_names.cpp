// The names of the game's functions, for the log and the crash report: from the list that link_guest.py makes beside
// the image. Without that list a place in the game is told by its number.
#include "guest.h"
#include "loader.h"
#include <algorithm>
#include <vector>

namespace
{
	struct Function
	{
		u32 start; // from the image's start
		std::string name;
	};

	std::vector<Function> g_functions; // in the order of their places
	u32 g_imageStart, g_imageSize;
} // namespace

void SetImagePlace(u32 start, u32 size)
{
	g_imageStart = start;
	g_imageSize = size;
}

size_t ReadFunctionNames(const char* mapPath)
{
	FILE* const file = mapPath ? fopen(mapPath, "r") : nullptr;
	if (!file)
	{
		return 0;
	}
	char line[2048], name[1800];
	while (fgets(line, sizeof line, file))
	{
		u32 start, size, objectNumber;
		if (sscanf(line, "0x%x 0x%x [%u] %1799[^\n]", &start, &size, &objectNumber, name) == 4)
		{
			g_functions.push_back({start, name});
		}
	}
	fclose(file);
	std::stable_sort(
		g_functions.begin(), g_functions.end(), [](const Function& a, const Function& b) { return a.start < b.start; });
	return g_functions.size();
}

const char* GuestSymbol(u32 address, char* out, size_t size)
{
	const u32 place = address - g_imageStart;
	if (address < g_imageStart || place >= g_imageSize)
	{
		snprintf(out, size, "%08x", address);
		return out;
	}
	const auto next = std::upper_bound(g_functions.begin(), g_functions.end(), place,
		[](u32 wanted, const Function& function) { return wanted < function.start; });
	if (next == g_functions.begin())
	{
		snprintf(out, size, "game+%x", place);
		return out;
	}
	const Function& function = *std::prev(next);
	snprintf(out, size, "%s+%x", function.name.c_str(), place - function.start);
	return out;
}
