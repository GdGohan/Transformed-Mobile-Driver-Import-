#pragma once
// Not in the original: the race HUD of the iOS version (position, lap counter, name tags, timers, messages), for the Android
// version. It is not part of the game's files: android-port/hud_ios.py makes hud_ios.bin from the player's own copy of the
// iOS version, and it lies in the game's folder beside touch_ios.tex, which has its pictures and letters (TouchPictures.h).
// The objects of the two versions have the same names: those of the file go in front of the Windows version's in the HUD's load
// set (SiffObjectDefManager looks in its newest library first), with key frames and fonts of their own names. Without the
// file the HUD keeps the Windows version's look.
// The track's introduction has a file of its own of the same kind, intro_ios.bin; its text uses the race HUD's letters.
#include <windows.h>
#include <stdio.h>
#include "TouchMode.h"
#include <string.h>
#include "SiffLoader.h"
#include "FontManager.h"
#include "ObjectDefManager.h"
#include "SiffScreenFit.h"

namespace HudOverlay
{
	const unsigned int kLapText = 0xA8AF411B;  // HUD_1PLAYER_P1\LAP_TITLE: the whole "LAP 1/3"
	const unsigned int kLapString = 0xCA18D1F2;  // the Windows version's "LAP"
	const unsigned int kTextScene = 0xD3C28454;  // HUD_1PLAYER_P1

	// a part of the screen that hangs from its left (-1) or right (1) edge, or goes over all of it (2), is as wide as it (3), or
	// comes in from beyond its edge, to its second key frame's place (4), or that and hangs from the left (5)
	struct Root
	{
		unsigned int m_id;
		int m_side;
		unsigned int m_keyFrames;
	};

	struct File
	{
		char m_mark[4];
		unsigned int m_size;
		unsigned int m_fixups;  // the places of its addresses
		unsigned int m_fixupCount;
		unsigned int m_library;
		unsigned int m_keyFrames;
		unsigned int m_keyFrameCount;
		unsigned int m_fonts;
		unsigned int m_roots;
		unsigned int m_rootCount;
		unsigned int m_mainObject;  // POS_GROUP: the library with it is the race HUD's
		float m_noticeLetters;  // the width of the iOS version's own letters in a notice, to these
		unsigned int m_firstKeyFrame;  // the names of the key frame lists, from here on
		unsigned int m_strings;  // pairs: what the Windows version says, and the iOS version
		unsigned int m_stringCount;
		unsigned int m_pad;
	};

	struct State
	{
		char* m_pFile;  // as read, or 0
		char* m_pLive;  // the copy in use
		SiffLoadSet* m_pLoadSet;  // that it is in, or 0
		bool m_read;
		bool m_fontsIn;
	};

	// The parts of the race HUD (HUD_1PLAYER_P1) and the screen's edges that each hangs from: left -1, right 1, neither 0; top
	// -1, bottom 1. On a screen of another shape than 16:9 they go to those edges, and slide out over them.
	struct Edge
	{
		unsigned int m_id;
		int m_across;
		int m_down;
	};

	const Edge kEdges[] =
	{
		{ 0x03D3FD72, -1, -1 },  // BATTLE_RACE
		{ 0x1162C9AE, -1, -1 },  // POS_GROUP
		{ 0xFB685D53, -1, -1 },  // POS_GROUP_RING
		{ 0x93AA63F9, -1, -1 },  // LAP_GROUP
		{ 0x48B1DA0B, -1, -1 },
		{ 0x5618A2FB, -1, -1 },  // PLAYER_LIFE_BAR
		{ 0x98190336, -1, -1 },  // SHINOBI_DRC
		{ 0x9AF3724E, -1, -1 },  // ARENA_DROPLET
		{ 0xA8B90A40, -1, -1 },  // CAPTURE_THE_CHAO
		{ 0x2FE8C99A, -1, -1 },  // FLARE_01
		{ 0x4B0EF48A, -1, -1 },  // TIME_ATTACK_WT
		{ 0x30B707EB, -1, 1 },  // MAP_STATIC_GROUP
		{ 0xA088B96D, -1, 1 },  // VERSUS_GAUGE
		{ 0x37A3BD57, 1, -1 },  // WEAPON_V2
		{ 0xCF0027FA, 1, -1 },  // MOD_GROUP
		{ 0xD2C7A6E6, 1, -1 },  // POWERUP_TOP_GROUP_SWITCH
		{ 0xE76811EB, 1, -1 },
		{ 0xF42930CB, 1, -1 },
		{ 0xFCBB01D4, 1, -1 },  // STARBAR_V2
		{ 0x2B7F60E8, 1, 0 },
		{ 0x9D4A3A93, 1, 0 },  // SCORING_GROUP_MAIN
		{ 0xDE5273C3, 1, 0 },  // MISSION_POP_UP_BOX
		{ 0x227FA704, 0, -1 },  // LAP_FINAL
		{ 0x3B826EE4, 0, -1 },  // WRONG_WAY
		{ 0x3E391DCE, 0, -1 },  // TIMER_CENTRAL_GOLDEN_AXE
		{ 0x769CA870, 0, -1 },  // TIME_ATTACK: the running time; its best time is a part of it, and goes to the left
		{ 0x871C7A12, -1, 0 },  // PERSONAL_BEST_TIME
		{ 0x14356116, -1, 0 },  // PB_ICON
		{ 0xDE40B9A0, -1, 0 },  // BACK_1, behind that icon
		{ 0x28B6004C, -1, 0 },  // PERSONAL_BEST_TIME_HEADER
		{ 0x721C3FFF, 0, -1 },  // DRIFT_TIMER
		{ 0xD0A7BA39, 0, -1 },  // LAPS
		{ 0xE29422E1, 0, -1 },  // TIMER_CENTRAL
		{ 0xF6485DC5, 0, -1 },  // VERSES_NUMBERS
		{ 0x9E78F0D4, 0, -1 },  // ENEMY_HEALTH
		{ 0xED7734FB, 0, -1 },  // STAR_MAIN_TEXT_GROUP
		{ 0x28C072EA, 0, 1 },  // NEW_WARNING_INDICATOR
		{ 0x7C5B507E, -1, 1 },  // MINI_MAP_GROUP
	};
	const unsigned int kEdgeCount = sizeof(kEdges) / sizeof(kEdges[0]);
	const unsigned int kVersusGauge = 0xA088B96D;  // (hangs from the top in the iOS version)

	inline const Edge* FindEdge(unsigned int id)
	{
		for (unsigned int i = 0; i < kEdgeCount; ++i)
		{
			if (kEdges[i].m_id == id)
			{
				return &kEdges[i];
			}
		}
		return 0;
	}

	inline float EdgeShift(int side, const SiffScreenFit::Axis& axis)
	{
		return side < 0 ? SiffScreenFit::First(axis) : (side > 0 ? SiffScreenFit::Last(axis) - 1.0f : 0.0f);
	}

	inline const Siff::Object::TableEntry* FindEntry(const Siff::Object::Header* library, unsigned int id)
	{
		if (library->m_count == 0)
		{
			return 0;
		}
		const Siff::Object::TableEntry* const entry = &library->m_pEntries[(library->m_pDisplacements[id % library->m_count] ^ id) % library->m_count];
		return entry->m_id == id ? entry : 0;
	}

	// the name of an object's key frame list: a group begins with it, a text or a picture has two other names first
	inline unsigned int GetKeyFrameList(const Siff::Object::TableEntry* entry)
	{
		const unsigned int kGroup = 0x504F5247;  // 'GROP'
		const unsigned int kOrderedGroup = 0x44524F47;  // 'GORD'
		const unsigned int* const data = static_cast<const unsigned int*>(entry->m_pData);
		return entry->m_type == kGroup || entry->m_type == kOrderedGroup ? data[0] : data[2];
	}

	inline void Shift(CKeyFrameEntry& frames, float across, float down)
	{
		for (unsigned int i = 0; i < frames.m_count; ++i)
		{
			frames.m_pFrames[i].m_x += across;
			frames.m_pFrames[i].m_y += down;
		}
	}

	// the Windows version's own parts, as its library comes in (the key frames are the file's, read anew with it; should they
	// still be the ones that were moved, they stay)
	inline void MoveToEdges(const Siff::Object::Header* library, SiffLoadSet* loadSet)
	{
		static CKeyFrameEntry* s_moved[kEdgeCount];
		static float s_first[kEdgeCount][2];
		const SiffScreenFit::Fit fit = SiffScreenFit::Current();
		for (unsigned int i = 0; i < kEdgeCount && !fit.None(); ++i)
		{
			const Siff::Object::TableEntry* const entry = FindEntry(library, kEdges[i].m_id);
			CKeyFrameEntry* const frames = entry != 0 ? loadSet->m_keyFrames.GetKeyFrameEntry(GetKeyFrameList(entry)) : 0;
			if (frames == 0 || frames->m_count == 0 ||
				(s_moved[i] == frames && s_first[i][0] == frames->m_pFrames[0].m_x && s_first[i][1] == frames->m_pFrames[0].m_y))
			{
				continue;
			}
			Shift(*frames, EdgeShift(kEdges[i].m_across, fit.m_x), EdgeShift(kEdges[i].m_down, fit.m_y));
			s_moved[i] = frames;
			s_first[i][0] = frames->m_pFrames[0].m_x;
			s_first[i][1] = frames->m_pFrames[0].m_y;
		}
	}

	enum Screen
	{
		kScreen_Race,
		kScreen_Intro,
		kScreenCount
	};

	inline State& Get(int screen = kScreen_Race)
	{
		static State s_states[kScreenCount] = {};
		return s_states[screen];
	}

	inline void Read(State& state, int screen)
	{
		if (state.m_read)
		{
			return;
		}
		state.m_read = true;
		if (!TouchMode::IsMobile())
		{
			return;
		}
		FILE* const file = fopen(screen == kScreen_Race ? "hud_ios.bin" : "intro_ios.bin", "rb");
		if (file == 0)
		{
			OutputDebugStringA(screen == kScreen_Race ? "hud_ios.bin is missing: the race HUD keeps the Windows look (android-port/touch_ios.py makes it)\n" :
				"intro_ios.bin is missing: the track's introduction keeps the Windows look (android-port/touch_ios.py makes it)\n");
			return;
		}
		fseek(file, 0, SEEK_END);
		const unsigned int size = static_cast<unsigned int>(ftell(file));
		fseek(file, 0, SEEK_SET);
		char* const data = new char[size];
		const bool whole = size > sizeof(File) && fread(data, 1, size, file) == size && memcmp(data, "HIOS", 4) == 0 && reinterpret_cast<File*>(data)->m_size == size;
		fclose(file);
		if (!whole)
		{
			OutputDebugStringA("hud_ios.bin or intro_ios.bin is damaged: make it again with android-port/touch_ios.py\n");
			delete[] data;
			return;
		}
		state.m_pFile = data;
		state.m_pLive = new char[size];
	}

	template <class T>
	inline T* At(const State& state, unsigned int offset)
	{
		return reinterpret_cast<T*>(state.m_pLive + offset);
	}

	inline const File& Head(const State& state)
	{
		return *reinterpret_cast<const File*>(state.m_pFile);
	}

	inline void Detach(State& state)
	{
		if (state.m_pLoadSet == 0)
		{
			return;
		}
		state.m_pLoadSet->m_objectDefs.UnregisterObjectDefLibrary(At<Siff::Object::Header>(state, Head(state).m_library));
		if (state.m_fontsIn)
		{
			g_font_manager.UnregisterFontPack(At<Siff::Font::Header>(state, Head(state).m_fonts));
		}
		state.m_fontsIn = false;
		state.m_pLoadSet = 0;
	}

	// a load set got an object library: with the race HUD's, the file's objects go in front of it
	inline void ObjectsLoaded(const Siff::Object::Header* library, SiffLoadSet* loadSet, int screen)
	{
		State& state = Get(screen);
		Read(state, screen);
		if (state.m_pFile == 0 || library->m_count == 0)
		{
			return;
		}
		const File& head = Head(state);
		const unsigned int slot = (library->m_pDisplacements[head.m_mainObject % library->m_count] ^ head.m_mainObject) % library->m_count;
		if (library->m_pEntries[slot].m_id != head.m_mainObject)
		{
			return;
		}
		if (screen == kScreen_Intro && (Get(kScreen_Race).m_pLoadSet == 0 || !Get(kScreen_Race).m_fontsIn))
		{
			OutputDebugStringA("the track's introduction keeps the Windows look: the race HUD's letters are not in\n");
			return;
		}
		Detach(state);
		memcpy(state.m_pLive, state.m_pFile, head.m_size);
		const unsigned int* const fixups = At<unsigned int>(state, head.m_fixups);
		for (unsigned int i = 0; i < head.m_fixupCount; ++i)
		{
			*At<unsigned int>(state, fixups[i]) += reinterpret_cast<unsigned int>(state.m_pLive);
		}
		// on a screen wider than 16:9 what hangs from its sides goes out with them, as the buttons do
		const SiffScreenFit::Fit fit = SiffScreenFit::Current();
		const Root* const roots = At<Root>(state, head.m_roots);
		for (unsigned int i = 0; i < head.m_rootCount; ++i)
		{
			CKeyFrameEntry& frames = At<CKeyFrameEntry>(state, head.m_keyFrames)[roots[i].m_keyFrames];
			const float rest = frames.m_count > 1 ? frames.m_pFrames[1].m_x : 0.0f;
			for (unsigned int j = 0; j < frames.m_count; ++j)
			{
				if (roots[i].m_side >= 3)
				{
					const float middle = roots[i].m_side == 3 ? 0.5f : rest;
					frames.m_pFrames[j].m_x = (frames.m_pFrames[j].m_x - middle) / fit.m_x.m_share + middle + (roots[i].m_side == 5 ? SiffScreenFit::First(fit.m_x) : 0.0f);
					frames.m_pFrames[j].m_scaleX /= roots[i].m_side == 3 ? fit.m_x.m_share : 1.0f;
					continue;
				}
				frames.m_pFrames[j].m_x += roots[i].m_side < 0 ? SiffScreenFit::First(fit.m_x) : (roots[i].m_side == 1 ? SiffScreenFit::Last(fit.m_x) - 1.0f : 0.0f);
			}
		}
		// and on a narrower one to its top and bottom
		const Siff::Object::Header* const own = At<Siff::Object::Header>(state, head.m_library);
		for (unsigned int i = 0; i < kEdgeCount && screen == kScreen_Race; ++i)
		{
			const Siff::Object::TableEntry* const entry = FindEntry(own, kEdges[i].m_id);
			if (entry != 0)
			{
				const unsigned int name = *static_cast<const unsigned int*>(entry->m_pData) - head.m_firstKeyFrame;
				Shift(At<CKeyFrameEntry>(state, head.m_keyFrames)[name], 0.0f, EdgeShift(kEdges[i].m_id == kVersusGauge ? -1 : kEdges[i].m_down, fit.m_y));
			}
		}
		state.m_pLoadSet = loadSet;
		loadSet->m_objectDefs.RegisterObjectDefLibrary(At<Siff::Object::Header>(state, head.m_library), loadSet);
	}

	inline void ObjectsLoaded(const Siff::Object::Header* library, SiffLoadSet* loadSet)
	{
		MoveToEdges(library, loadSet);
		for (int i = 0; i < kScreenCount; ++i)
		{
			ObjectsLoaded(library, loadSet, i);
		}
	}

	// the load set's fonts are in, its textures before them
	inline void FontsLoaded(SiffLoadSet* loadSet)
	{
		State& state = Get();
		if (state.m_pLoadSet == loadSet && loadSet != 0 && !state.m_fontsIn)
		{
			state.m_fontsIn = true;
			g_font_manager.RegisterFontPack(At<Siff::Font::Header>(state, Head(state).m_fonts), loadSet);
		}
	}

	inline void Unloaded(const SiffLoadSet* loadSet)
	{
		for (int i = 0; i < kScreenCount; ++i)
		{
			if (Get(i).m_pLoadSet == loadSet)
			{
				Detach(Get(i));
			}
		}
	}

	// the key frames with one of the file's names, or 0
	inline CKeyFrameEntry* FindKeyFrames(unsigned int hash)
	{
		for (int i = 0; i < kScreenCount; ++i)
		{
			const State& state = Get(i);
			if (state.m_pLoadSet != 0 && hash >= Head(state).m_firstKeyFrame && hash - Head(state).m_firstKeyFrame < Head(state).m_keyFrameCount)
			{
				return &At<CKeyFrameEntry>(state, Head(state).m_keyFrames)[hash - Head(state).m_firstKeyFrame];
			}
		}
		return 0;
	}

	// the iOS version's scene keeps its size in pixels, 768 of 640 high on a 16:9 screen
	const float kSceneScale = 768.0f / 640.0f;

	// whether the object is one of the file's
	inline bool Has(unsigned int id, int screen = kScreen_Race)
	{
		const State& state = Get(screen);
		if (state.m_pLoadSet == 0)
		{
			return false;
		}
		const Siff::Object::Header* const library = At<Siff::Object::Header>(state, Head(state).m_library);
		return library->m_pEntries[(library->m_pDisplacements[id % library->m_count] ^ id) % library->m_count].m_id == id;
	}

	// moves the key frames of one of the file's texts sideways, once in each copy of the file (the first frame, which the
	// text's animation leaves out, tells)
	inline void MoveTextFrames(unsigned int id, float across)
	{
		const State& state = Get(kScreen_Race);
		if (!Has(id))
		{
			return;
		}
		const Siff::Object::Header* const library = At<Siff::Object::Header>(state, Head(state).m_library);
		const void* const data = library->m_pEntries[(library->m_pDisplacements[id % library->m_count] ^ id) % library->m_count].m_pData;
		CKeyFrameEntry* const frames = FindKeyFrames(static_cast<const unsigned int*>(data)[2]);
		const float kMoved = -9.0f;
		if (frames == 0 || frames->m_count == 0 || frames->m_pFrames[0].m_x == kMoved)
		{
			return;
		}
		for (unsigned int i = 1; i < frames->m_count; ++i)
		{
			frames->m_pFrames[i].m_x += across;
		}
		frames->m_pFrames[0].m_x = kMoved;
	}

	// how much of its slide a notice with a text this wide makes, by the iOS version's numbers
	// (HUDObject_ScoringMoveText::Update at 0x316714: the bar from -150 to -1524, the text from -308)
	inline float NoticeSlide(unsigned int pixels)
	{
		const float width = static_cast<float>(pixels) * Head(Get()).m_noticeLetters * 2.0f / (1524.0f - 308.0f);
		const float share = width > 1.0f ? 1.0f : width;
		return (1.0f - share) * (308.0f - 150.0f) / (1524.0f - 150.0f) + share;
	}

	// whether it is one that hangs from the screen's side (drawn beside the 16:9 area too)
	inline bool IsAtSide(unsigned int id)
	{
		if (FindEdge(id) != 0)
		{
			return true;
		}
		for (int screen = 0; screen < kScreenCount; ++screen)
		{
			const State& state = Get(screen);
			if (state.m_pLoadSet == 0)
			{
				continue;
			}
			const Root* const roots = At<Root>(state, Head(state).m_roots);
			for (unsigned int i = 0; i < Head(state).m_rootCount; ++i)
			{
				if (roots[i].m_id == id)
				{
					return true;
				}
			}
		}
		return false;
	}

	// what the iOS version says on its introduction where the Windows version says this, with a button's sign in front: the
	// same without that sign where the iOS version has no text of its own (it is not in that language)
	inline const char* TapText(const char* text)
	{
		while (*text == '\xEF' || *text == '\x80')
		{
			++text;
		}
		const State& state = Get(kScreen_Intro);
		const char* const* const strings = At<const char*>(state, Head(state).m_strings);
		for (unsigned int i = 0; i < Head(state).m_stringCount; ++i)
		{
			if (strcmp(strings[i * 2], text) == 0)
			{
				return strings[i * 2 + 1];
			}
		}
		return text;
	}
}
