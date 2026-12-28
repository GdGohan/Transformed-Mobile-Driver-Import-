// Where the player wants the touch buttons and how large (TouchEdits.h in the game's source), and, while the app's screen
// for that is open (ButtonEditor.java), where they are now.
//
//   SART_BUTTONS=<button>:<across>:<down>:<size>;...   in widths and heights of the 16:9 area, from the button's own place
//   SART_WHEELSTAYS=1                                  the wheel doesn't come to the thumb
//   SASRT_EDITBUTTONS=1                                that screen is open: the race stands still, with the buttons on it
#include "run.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <stdlib.h>

namespace
{
	const int kButtons = 6; // TouchEdits::Button

	struct Edit
	{
		float across, down, size;
	};

	struct Area
	{
		float left, top, right, bottom; // parts of the screen
		bool isKnown;
	};

	std::mutex g_editLock;
	Edit g_edits[kButtons];
	Area g_areas[kButtons];
	std::atomic<bool> g_wheelStays;

	bool IsOn(const char* name)
	{
		const char* const value = getenv(name);
		return value && *value == '1';
	}

	void ReadEdits()
	{
		for (Edit& edit : g_edits)
		{
			edit = {0, 0, 1};
		}
		g_wheelStays = IsOn("SART_WHEELSTAYS");
		const char* text = getenv("SART_BUTTONS");
		while (text && *text)
		{
			int button;
			Edit edit;
			if (sscanf(text, "%d:%f:%f:%f", &button, &edit.across, &edit.down, &edit.size) == 4 && button >= 0 &&
				button < kButtons && edit.size > 0)
			{
				g_edits[button] = edit;
			}
			text = strchr(text, ';');
			text = text ? text + 1 : nullptr;
		}
	}

	// Once, by the first who asks (the environment is there by then).
	void NeedEdits()
	{
		static std::once_flag s_isRead;
		std::call_once(s_isRead, ReadEdits);
	}

	void h_TouchButton(int button, float* acrossDownSize)
	{
		NeedEdits();
		std::lock_guard<std::mutex> hold(g_editLock);
		const Edit edit = button >= 0 && button < kButtons ? g_edits[button] : Edit{0, 0, 1};
		memcpy(acrossDownSize, &edit, sizeof edit);
	}

	int h_WheelStays()
	{
		NeedEdits();
		return g_wheelStays;
	}

	int h_EditsButtons()
	{
		static const bool s_isOpen = IsOn("SASRT_EDITBUTTONS");
		return s_isOpen;
	}

	void h_TouchButtonShown(int button, const float* area)
	{
		if (button >= 0 && button < kButtons)
		{
			std::lock_guard<std::mutex> hold(g_editLock);
			g_areas[button] = {area[0], area[1], area[2], area[3], true};
		}
	}

	const Export buttonEdits[] = {
		{"_h_TouchButton", (void*)&h_TouchButton},
		{"_h_WheelStays", (void*)&h_WheelStays},
		{"_h_EditsButtons", (void*)&h_EditsButtons},
		{"_h_TouchButtonShown", (void*)&h_TouchButtonShown},
	};
	EXPORTS(buttonEdits);
} // namespace

void HostEditButton(int button, float across, float down, float size)
{
	NeedEdits();
	if (button >= 0 && button < kButtons)
	{
		std::lock_guard<std::mutex> hold(g_editLock);
		g_edits[button] = {across, down, size};
	}
}

bool HostButtonArea(int button, float* leftTopRightBottom)
{
	std::lock_guard<std::mutex> hold(g_editLock);
	if (button < 0 || button >= kButtons || !g_areas[button].isKnown)
	{
		return false;
	}
	memcpy(leftTopRightBottom, &g_areas[button], 4 * sizeof(float));
	return true;
}
