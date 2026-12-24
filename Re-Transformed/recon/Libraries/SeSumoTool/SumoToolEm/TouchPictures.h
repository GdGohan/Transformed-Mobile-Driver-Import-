#pragma once
// Not in the original: the touch buttons' pictures of the iOS version, for the Android version. They are not part of the
// game's files: the app makes touch_ios.tex on the device from the player's own copy of the iOS version
// (android-port/host/art/touch_buttons.cpp), and it lies in the game's folder. It is one texture pack (TexturePack in
// ST_EmTextureManager.cpp) after a mark and the place of its package record; the addresses in it are set here. Without the
// file the buttons keep the Windows version's pictures.
#include <windows.h>
#include <stdio.h>
#include <string.h>

namespace TouchPictures
{
	const unsigned int kFirst = 0x70550000;  // a picture's name: kFirst + its kind * 256 + its frame (TouchLayout.h)
	const unsigned int kHudPicture = 0xE29E45F5;  // DESC_Bubble_Blue: the pack with it is the race HUD's

	// the pack, or 0; read once and kept
	inline char* Pack()
	{
		static char* s_pack = 0;
		static bool s_read = false;
		if (s_read)
		{
			return s_pack;
		}
		s_read = true;
		FILE* const file = fopen("touch_ios.tex", "rb");
		if (file == 0)
		{
			OutputDebugStringA("touch_ios.tex is missing: the touch buttons keep the Windows pictures\n");
			return 0;
		}
		fseek(file, 0, SEEK_END);
		const unsigned int size = static_cast<unsigned int>(ftell(file));
		fseek(file, 0, SEEK_SET);
		char* const data = new char[size];
		const bool whole = size > 64 && fread(data, 1, size, file) == size && memcmp(data, "TIOS", 4) == 0;
		fclose(file);
		unsigned int* const words = reinterpret_cast<unsigned int*>(data);
		const unsigned int dds = whole ? words[1] : 0;
		if (!whole || (dds & 3) != 0 || dds < 64 || dds > size || words[3] != 1 || dds != 8 + 12 + words[2] * 40 + 8 ||
			words[dds / 4 - 1] != size - dds)
		{
			OutputDebugStringA("touch_ios.tex is damaged: the touch buttons keep the Windows pictures\n");
			delete[] data;
			return 0;
		}
		words[dds / 4 - 2] = reinterpret_cast<unsigned int>(data + dds);
		words[4] = reinterpret_cast<unsigned int>(&words[dds / 4 - 2]);
		s_pack = data + 8;
		return s_pack;
	}
}
