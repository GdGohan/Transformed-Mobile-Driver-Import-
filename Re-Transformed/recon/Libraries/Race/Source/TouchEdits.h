#pragma once
// Not in the original: where the player wants the touch buttons and how large, chosen on a page of the app (Android). It
// goes for the buttons of the iOS version (TouchLayout.h) and for those of the Windows version (TabletObject.cpp).
//   SART_BUTTONS=<button>:<across>:<down>:<size>;...   only those that were changed
//   SART_LOOKBACK=1                                    the Windows version's button to look back is there
//   SART_WHEELSTAYS=1 (or 0)                           the wheel stays in place (or comes to the thumb): unset, the iOS
//                                                      version's comes and the Windows version's stays, as in the originals
#include "HUDObjectID.h"
#include "Libraries/SeSumoTool/SumoTool/Siff/TouchMode.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace TouchEdits
{
	enum Button
	{
		kButton_None = -1,
		kButton_Steering,
		kButton_Drift,
		kButton_Item,
		kButton_Pause,
		kButton_Stunt,
		kButton_LookBack,
		kButton_Count
	};

	struct Edit
	{
		float m_across;  // from its own place, in widths and heights of the 16:9 area
		float m_down;
		float m_size;  // 1: its own
	};

	struct Edits
	{
		Edit m_buttons[kButton_Count];

		Edits()
		{
			for (int i = 0; i < kButton_Count; ++i)
			{
				m_buttons[i].m_across = 0.0f;
				m_buttons[i].m_down = 0.0f;
				m_buttons[i].m_size = 1.0f;
			}
			const char* text = getenv("SART_BUTTONS");
			while (text != 0 && *text != 0)
			{
				int button;
				Edit edit;
				if (sscanf(text, "%d:%f:%f:%f", &button, &edit.m_across, &edit.m_down, &edit.m_size) == 4 && button >= 0 &&
					button < kButton_Count && edit.m_size > 0.0f)
				{
					m_buttons[button] = edit;
				}
				text = strchr(text, ';');
				text = text != 0 ? text + 1 : 0;
			}
		}
	};

	inline const Edit& Get(Button button)
	{
		static const Edits s_edits;
		static const Edit s_none = { 0.0f, 0.0f, 1.0f };
		return button == kButton_None ? s_none : s_edits.m_buttons[button];
	}

	inline bool WheelStays()
	{
		static const char* const s_value = getenv("SART_WHEELSTAYS");
		return s_value != 0 ? *s_value == '1' : !TouchMode::IsMobile();
	}

	inline bool HasLookBack()
	{
		static const char* const s_value = getenv("SART_LOOKBACK");
		return s_value != 0 && *s_value == '1';
	}

	// the button that a HUD object is, or that it belongs to: the item's picture and arrows go with the item button
	inline Button Of(int object)
	{
		switch (object)
		{
		case HUD::HUD_OBJ_TABLET_STEERING: return kButton_Steering;
		case HUD::HUD_OBJ_TABLET_ACCELERATION: return kButton_Drift;
		case HUD::HUD_OBJ_TABLET_PAUSE: return kButton_Pause;
		case HUD::HUD_OBJ_TABLET_STUNT: return kButton_Stunt;
		case HUD::HUD_OBJ_TABLET_REAR_VIEW: return kButton_LookBack;
		case HUD::HUD_OBJ_TABLET_WEAPON: case HUD::HUD_OBJ_WEAPON_V2: case HUD::HUD_OBJ_STARBAR_V2:
		case HUD::HUD_OBJ_TABLET_WEAPON_FORWARD: case HUD::HUD_OBJ_TABLET_WEAPON_BACKWARD:
			return kButton_Item;
		}
		return kButton_None;
	}
}
