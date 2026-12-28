#pragma once
// Not in the original: where the player wants the touch buttons and how large, chosen in the app's own screen for that
// (Android; the host keeps it, android-port/host/windows/button_edits.cpp). It goes for the buttons of the iOS version
// (TouchLayout.h) and for those of the Windows version (TabletObject.cpp).
#include "HUDObjectID.h"

extern "C"
{
	void h_TouchButton(int button, float* acrossDownSize);
	int h_WheelStays();  // whether the steering wheel stays where it is, also in the iOS version's layout
	int h_EditsButtons();  // whether that screen is open
	void h_TouchButtonShown(int button, const float* area);  // for it: left, top, right and bottom, as parts of the screen
}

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
		kButton_LookBack
	};

	struct Edit
	{
		float m_across;  // from its own place, in widths and heights of the 16:9 area
		float m_down;
		float m_size;  // 1: its own
	};

	inline Edit Get(Button button)
	{
		Edit edit;
		h_TouchButton(button, &edit.m_across);
		return edit;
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
