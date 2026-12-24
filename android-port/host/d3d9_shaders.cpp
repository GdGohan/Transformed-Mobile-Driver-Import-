// The shaders that the game compiles while it runs. Android has no compiler for them, so every one that it can ask for
// is compiled beforehand on the PC (scripts/shader_variants.py and make_shaders.py) and found here by a sum of its
// text.
//
// What is summed up: the entry point, the target and the macros, one a line, an empty line, and the source.
#include "guest.h"
#include <cstdlib>
#include <d3d9.h>
#include <vector>

namespace
{
	const size_t kLargestShader = 1 << 18;

	// ---- an ID3DBlob, in which the game gets a shader or an error

	struct Blob
	{
		u32 functions;
		u32 references;
		u32 size;
		u32 unused; // so that the data after it starts at a multiple of 16
	};

	i32 Blob_QueryInterface(u32, void*, u32* out)
	{
		*out = 0;
		return i32(E_NOINTERFACE);
	}

	u32 Blob_AddRef(Blob* blob)
	{
		return __atomic_add_fetch(&blob->references, 1, __ATOMIC_SEQ_CST);
	}

	u32 Blob_Release(Blob* blob)
	{
		const u32 left = __atomic_sub_fetch(&blob->references, 1, __ATOMIC_SEQ_CST);
		if (!left)
		{
			low::Free(blob);
		}
		return left;
	}

	gptr Blob_GetBufferPointer(Blob* blob)
	{
		return G(blob + 1);
	}

	u32 Blob_GetBufferSize(Blob* blob)
	{
		return blob->size;
	}

	u32 BlobFunctions()
	{
		static u32 table;
		if (!table)
		{
			void* const functions[] = {(void*)&Blob_QueryInterface, (void*)&Blob_AddRef, (void*)&Blob_Release,
				(void*)&Blob_GetBufferPointer, (void*)&Blob_GetBufferSize};
			u32* const guest = (u32*)low::Alloc(sizeof(u32) * std::size(functions));
			for (size_t i = 0; i < std::size(functions); ++i)
			{
				guest[i] = GuestThunk(functions[i]);
			}
			table = G(guest);
		}
		return table;
	}

	u32 MakeBlob(const void* data, u32 size)
	{
		Blob* const blob = (Blob*)low::Alloc(sizeof(Blob) + size);
		blob->functions = BlobFunctions();
		blob->references = 1;
		blob->size = size;
		memcpy(blob + 1, data, size);
		return G(blob);
	}

	// ---- finding a shader

	// macros: names and values by turns, until a name that is 0 (D3D_SHADER_MACRO).
	std::string DescribeShader(
		const char* source, u32 size, const u32* macros, const char* entryPoint, const char* target)
	{
		std::string text = std::string(entryPoint) + "\n" + target + "\n";
		for (; macros && macros[0]; macros += 2)
		{
			const char* const value = macros[1] ? H<char>(macros[1]) : "";
			text += std::string(H<char>(macros[0])) + "=" + value + "\n";
		}
		text += "\n";
		text.append(source, size);
		return text;
	}

	// The file's name without its ending: the 64-bit FNV-1a sum of the text.
	std::string ShaderName(const std::string& text)
	{
		u64 sum = 14695981039346656037ull;
		for (const char c : text)
		{
			sum = (sum ^ u8(c)) * 1099511628211ull;
		}
		char name[64];
		snprintf(name, sizeof(name), "/shaders/%016llx", (unsigned long long)sum);
		return name;
	}

	FILE* OpenEither(const std::string& first, const std::string& second)
	{
		FILE* const file = fopen(first.c_str(), "rb");
		return file ? file : fopen(second.c_str(), "rb");
	}

	// Direct3D's D3DCompile. Its last arguments are packed: flags and code, then errors.
	i32 CompileShader(const char* source, u32 size, const char* name, const u32* macros, u32, const char* entryPoint,
		const char* target, u32, u64 flagsAndCode, u64 errorsPlace)
	{
		const u32 code = u32(flagsAndCode >> 32), errors = u32(errorsPlace);
		const std::string text = DescribeShader(source, size, macros, entryPoint, target);
		const std::string file = ShaderName(text);
		const std::string base = g_saveFolder + "/.." + file;
		if (errors)
		{
			*H<u32>(errors) = 0;
		}
		*H<u32>(code) = 0;
		if (FILE* const compiled = OpenEither(base + ".cso", g_gameFolder + file + ".cso"))
		{
			std::vector<char> data(kLargestShader);
			const u32 read = u32(fread(data.data(), 1, data.size(), compiled));
			fclose(compiled);
			*H<u32>(code) = MakeBlob(data.data(), read);
			return 0;
		}

		// Left there for make_shaders.py, which fetches and compiles it.
		Log("shader %s %s: not compiled beforehand (%s)", name ? name : "", target, file.c_str());
		if (FILE* const wanted = fopen((base + ".hlsl").c_str(), "wb"))
		{
			fwrite(text.data(), 1, text.size(), wanted);
			fclose(wanted);
		}
		if (errors)
		{
			static const char kMessage[] = "not available";
			*H<u32>(errors) = MakeBlob(kMessage, sizeof(kMessage));
		}
		return i32(E_FAIL);
	}

	const Export shaders[] = {{"_D3DCompile", (void*)&CompileShader}};
	EXPORTS(shaders);
} // namespace
