// The C library's files. The game can't hold a pointer to a FILE of the host, which lies above 4 GB: it gets one to a
// small block below, with the host's pointer in it.
#include "crt.h"
#include "image/loader.h"

namespace
{
	struct GuestFile
	{
		FILE* file;
	};

	GuestFile* NewGuestFile(FILE* file)
	{
		GuestFile* const made = static_cast<GuestFile*>(low::Alloc(sizeof(GuestFile)));
		made->file = file;
		return made;
	}

	gptr C_fopen(const char* name, const char* mode)
	{
		const bool isForWriting = strpbrk(mode, "wa+") != nullptr;
		FILE* const file = fopen(HostPath(name, isForWriting).c_str(), mode);
		return file ? G(NewGuestFile(file)) : 0;
	}

	int C_fclose(GuestFile* guest)
	{
		if (!guest)
		{
			return -1;
		}
		const int result = fclose(guest->file);
		low::Free(guest);
		return result;
	}

	u32 C_fread(void* to, u32 size, u32 count, GuestFile* guest)
	{
		return u32(fread(to, size, count, guest->file));
	}

	u32 C_fwrite(const void* from, u32 size, u32 count, GuestFile* guest)
	{
		return u32(fwrite(from, size, count, guest->file));
	}

	int C_fseek(GuestFile* guest, i32 distance, i32 from)
	{
		return fseek(guest->file, distance, from);
	}

	i32 C_ftell(GuestFile* guest)
	{
		return i32(ftell(guest->file));
	}

	int C_fflush(GuestFile* guest)
	{
		return fflush(guest ? guest->file : nullptr); // (without one: all files)
	}

	int C_fputc(i32 letter, GuestFile* guest)
	{
		return fputc(letter, guest->file);
	}

	int C_fputs(const char* text, GuestFile* guest)
	{
		return fputs(text, guest->file);
	}

	int C_puts(const char* text)
	{
		return puts(text);
	}

	int C_setvbuf(GuestFile* guest, char*, i32 mode, u32 size)
	{
		return setvbuf(guest->file, nullptr, mode, size);
	}

	int C_remove(const char* name)
	{
		return remove(HostPath(name, true).c_str());
	}

	int C_rename(const char* from, const char* to)
	{
		return rename(HostPath(from, true).c_str(), HostPath(to, true).c_str());
	}

	const Export crtFiles[] = {
		CRT_EXPORT(fopen),
		CRT_EXPORT(fclose),
		CRT_EXPORT(fread),
		CRT_EXPORT(fwrite),
		CRT_EXPORT(fseek),
		CRT_EXPORT(ftell),
		CRT_EXPORT(fflush),
		CRT_EXPORT(fputc),
		CRT_EXPORT(fputs),
		CRT_EXPORT(puts),
		CRT_EXPORT(setvbuf),
		CRT_EXPORT(remove),
		CRT_EXPORT(rename),
	};
	EXPORTS(crtFiles);
} // namespace

// The game's stdout and stderr are variables with a pointer to such a block.
void RegisterStreams()
{
	u32* const variables = static_cast<u32*>(low::Alloc(2 * sizeof(u32)));
	variables[0] = G(NewGuestFile(stdout));
	variables[1] = G(NewGuestFile(stderr));
	const Export streams[] = {{"_stdout", &variables[0]}, {"_stderr", &variables[1]}};
	ExportList(streams, 2);
}
