// The save game: Steam's remote storage on the PC, files in the game's save folder here.
#include <windows.h>
#include <steam_api.h>
namespace
{
	const char* Path(const char* name) { static thread_local char path[300]; snprintf(path, sizeof path, "%s/%s", getenv("SASRT_SAVE"), name); return path; }
	struct Entry { char m_name[260]; int m_size; } g_entries[64]; int g_count;
	void List()
	{
		g_count = 0; WIN32_FIND_DATAA found; const HANDLE find = FindFirstFileExA(Path("*"), FindExInfoStandard, &found, FindExSearchNameMatch, 0, 0); if (find == INVALID_HANDLE_VALUE) return;
		do { if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && g_count < 64) { strcpy_s(g_entries[g_count].m_name, found.cFileName); g_entries[g_count++].m_size = found.nFileSizeLow; } } while (FindNextFileA(find, &found));
		FindClose(find);
	}
}
// written beside the old file first, so a stop halfway leaves the old save
bool ISteamRemoteStorage::FileWrite(const char* name, const void* data, int32 size)
{
	char temporary[320]; snprintf(temporary, sizeof temporary, "%s.new", Path(name)); FILE* const f = fopen(temporary, "wb"); if (!f) return false;
	const bool ok = fwrite(data, 1, size, f) == (size_t)size; if (fclose(f) != 0 || !ok) return false; return rename(temporary, Path(name)) == 0;
}
int32 ISteamRemoteStorage::FileRead(const char* name, void* data, int32 size) { FILE* const f = fopen(Path(name), "rb"); if (!f) return 0; const int32 n = (int32)fread(data, 1, size, f); fclose(f); return n; }
bool ISteamRemoteStorage::FileExists(const char* name) { FILE* const f = fopen(Path(name), "rb"); if (f) fclose(f); return f != 0; }
bool ISteamRemoteStorage::FileDelete(const char* name) { return remove(Path(name)) == 0; }
int32 ISteamRemoteStorage::GetFileCount() { List(); return g_count; }
const char* ISteamRemoteStorage::GetFileNameAndSize(int i, int32* size) { if (i < 0 || i >= g_count) return ""; *size = g_entries[i].m_size; return g_entries[i].m_name; }
