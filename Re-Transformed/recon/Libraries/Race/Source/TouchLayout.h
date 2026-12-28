#pragma once
// Not in the original: the touch buttons of the Android version are those of the iOS version: its pictures (TouchPictures.h),
// its places and its movements. The sizes are its scene's on a 16:9 screen (HudOverlay.h), and so are the places, off the screen's
// corners. As there, the steering wheel comes to where the left thumb comes down (kMove...); the others stay: the steering
// wheel bottom left, one big button for drift, brake and stunts bottom right, the item button beside it, pause top right.
// It has no look back button and no stunt button of its own, and its paid All-Star button is left out.
#include "HUDObjectID.h"
#include "TouchEdits.h"
#include "Libraries/Race/Source/RacingGame/WeaponType.h"
#include "Libraries/SeSumoTool/SumoTool/Siff/SiffScreenFit.h"

namespace TouchLayout
{
	struct Place
	{
		int m_object;
		bool m_right;  // hangs from the right (or left) edge of the screen
		bool m_bottom;  // and from the bottom (or top)
		float m_x;  // the middle's distance from those edges, in heights of the 16:9 area
		float m_y;
		float m_size;  // the picture's size, in the same unit
		float m_middleX;  // the picture's middle in the group at scale 1 (the Windows scene's units)
		float m_middleY;
		float m_pixels;  // the picture's size at scale 1, of 720
		float m_slide;  // where it comes in from: its distance to the right at first
	};

	const Place kPlaces[] =
	{
		{ HUD::HUD_OBJ_TABLET_STEERING, false, true, 0.211f, 0.172f, 0.3453f, 0.0524f, 0.0930f, 185.0f, -0.711f },
		{ HUD::HUD_OBJ_TABLET_ACCELERATION, true, true, 0.200f, 0.178f, 0.3453f, 0.0336f, 0.0583f, 91.9f, 0.719f },
		{ HUD::HUD_OBJ_TABLET_WEAPON, true, true, 0.414f, 0.3193f, 0.1876f, 0.0329f, 0.0583f, 91.9f, 0.712f },
		// the item's picture, which fills the ring there
		{ HUD::HUD_OBJ_WEAPON_V2, true, true, 0.414f, 0.3207f, 0.1784f, 1.1141f, 0.1548f, 174.0f, 0.712f },
		// the all star's picture, with the stars around it (the Windows version shows it in the item display's middle too)
		{ HUD::HUD_OBJ_STARBAR_V2, true, true, 0.414f, 0.3193f, 0.1568f, 1.1143f, 0.1618f, 100.0f, 0.712f },
		{ HUD::HUD_OBJ_TABLET_PAUSE, true, false, 0.0987f, 0.0926f, 0.1773f, 0.0290f, 0.0513f, 77.0f, 0.508f },
		// the arrows over and under the item button, on the Windows version's unused forward and backward buttons
		{ HUD::HUD_OBJ_TABLET_WEAPON_FORWARD, true, true, 0.414f, 0.4887f, 0.1742f, 0.0329f, 0.0583f, 91.9f, 0.712f },
		{ HUD::HUD_OBJ_TABLET_WEAPON_BACKWARD, true, true, 0.414f, 0.1497f, 0.1742f, 0.0329f, 0.0583f, 91.9f, 0.712f },
	};
	// how the wheel moves (HUDInstance, GameState_PlayGame and gamedata/hudsetup.zml of the iOS version; parts of the screen)
	const float kMoveSeconds = 0.01f;  // without a touch before
	const float kMoveMargin = 0.02f;  // from the edges
	const float kMoveRight = 0.35f;  // the furthest its middle goes
	const float kMoveTop = 0.4f;
	const float kMoveLeast = 0.01f;

	// how many shots are left: a badge on the ring's upper right, in the item display's group (there it is under the item on the right)
	const float kCountX = 1.1258f;
	const float kCountY = 0.0389f;
	const float kCountOwnX = 1.1242f;
	const float kCountOwnY = 0.1750f;

	const float kArrowsWidth = 0.1084f / 0.1574f;  // of their height

	// the pictures (touch_ios.tex: TouchPictures.h)
	enum Picture
	{
		kPicture_Drift = 0x70550000,  // 0 blue to 10 red, as the next two and the pause button
		kPicture_SteerArea = 0x70550100,
		kPicture_SteerKnob = 0x70550200,
		kPicture_Item = 0x70550300,  // 0 empty, 1 to 10 the blue comes with an item, to 20 it goes red
		kPicture_Pause = 0x70550400,
		kPicture_ArrowsUp = 0x70550500,  // 30 pictures of 5 frames each, over and over
		kPicture_ArrowsDown = 0x70550600,
		kPicture_None = 0x70550700,
		kPicture_Count = 0x70550700  // + 2 to 9
	};
	const float kFrameRate = 60.0f;
	const float kChangeFrames = 10.0f;  // to go red and back, for an item's blue to come, and to slide in
	const float kArrowFrames = 150.0f;

	// the three pictures of a button's group (HUD_1PLAYER_P1): the ring, which shows the whole button, the dome and the sign
	struct Parts
	{
		int m_object;
		unsigned int m_ring;
		unsigned int m_dome;
		unsigned int m_sign;
	};
	const Parts kParts[] =
	{
		{ HUD::HUD_OBJ_TABLET_STEERING, 0x109A1173, 0x85ED2D62, 0x1CF8A7E8 },
		{ HUD::HUD_OBJ_TABLET_ACCELERATION, 0xAA20A000, 0x8EEB9804, 0x6C3206DF },
		{ HUD::HUD_OBJ_TABLET_WEAPON, 0xD4E21B8E, 0x125CC056, 0x5B2321C1 },
		{ HUD::HUD_OBJ_TABLET_PAUSE, 0x5651D018, 0xF0F8EC89, 0x90364D55 },
		{ HUD::HUD_OBJ_TABLET_WEAPON_FORWARD, 0x820D6205, 0xD01D5899, 0x0F0F183D },
		{ HUD::HUD_OBJ_TABLET_WEAPON_BACKWARD, 0x06D28A19, 0x197D790B, 0x6DAE3550 },
	};
	inline const Parts* GetParts(int object)
	{
		for (unsigned int i = 0; i < sizeof(kParts) / sizeof(kParts[0]); ++i)
		{
			if (kParts[i].m_object == object)
			{
				return &kParts[i];
			}
		}
		return 0;
	}

	// the control by tilting the device: the item button is at the left, and the two buttons are higher when the player wants
	// them there (UserControlOptions::m_buttonPosition)
	struct Tilt
	{
		bool m_on;
		float m_raise;
	};
	inline Tilt& GetTilt()
	{
		static Tilt s_tilt = { false, 0.0f };
		return s_tilt;
	}
	const float kTiltItemX = 0.1411f;  // from the left edge
	const float kTiltItemDown = 0.1235f;  // lower than its place for touch
	const float kTiltRaise[3] = { 0.36f, 0.18f, 0.0f };  // high, middle, low
	inline void SetTilt(bool on, unsigned int buttonPosition)
	{
		GetTilt().m_on = on;
		GetTilt().m_raise = buttonPosition < 3 ? kTiltRaise[buttonPosition] : 0.0f;
	}

	// how much lower a place is than the item button, whose picture and arrows go along when the player makes it larger
	inline float BelowItem(const Place& place)
	{
		const float kItemUp = 0.3193f;
		return TouchEdits::Of(place.m_object) == TouchEdits::kButton_Item ? kItemUp - place.m_y : 0.0f;
	}

	// a group's position and scale for the screen's shape; slide: how much of its way in is still to go; false for an object
	// that the layout does not place
	inline bool Get(int object, float* x, float* y, float* scale, float slide = 0.0f)
	{
		for (unsigned int i = 0; i < sizeof(kPlaces) / sizeof(kPlaces[0]); ++i)
		{
			const Place& place = kPlaces[i];
			if (place.m_object != object)
			{
				continue;
			}
			const SiffScreenFit::Fit fit = SiffScreenFit::Current();
			float across = place.m_x / SiffScreenFit::kDesignAspect;
			float up = place.m_y;
			bool right = place.m_right;
			float slideX = place.m_slide;
			if (GetTilt().m_on && place.m_right && place.m_bottom)
			{
				up += GetTilt().m_raise;
				if (object != HUD::HUD_OBJ_TABLET_ACCELERATION)
				{
					up -= kTiltItemDown;
					across = kTiltItemX / SiffScreenFit::kDesignAspect;
					right = false;
					slideX = -slideX;
				}
			}
			float middleX = right ? SiffScreenFit::Last(fit.m_x) - across : SiffScreenFit::First(fit.m_x) + across;
			float middleY = place.m_bottom ? SiffScreenFit::Last(fit.m_y) - up : SiffScreenFit::First(fit.m_y) + up;
			*scale = place.m_size * 720.0f / place.m_pixels;
			const TouchEdits::Edit edit = TouchEdits::Get(TouchEdits::Of(object));
			if (right == place.m_right)  // (when tilting, the item button hangs elsewhere)
			{
				middleX += edit.m_across;
				middleY += edit.m_down;
			}
			middleY += BelowItem(place) * (edit.m_size - 1.0f);
			*scale *= edit.m_size;
			*x = middleX + slide * slideX / SiffScreenFit::kDesignAspect - *scale * place.m_middleX;
			*y = middleY - *scale * place.m_middleY;
			return true;
		}
		return false;
	}

	// whether the item button shows its arrows with this item: as the iOS version, not with one that cannot be aimed
	inline bool HasArrows(int weapon)
	{
		switch (weapon)
		{
		case kWPN_ALLSTAR: case kWPN_BOOST: case kWPN_SHIELD: case kWPN_MINE_ALLSTAR: case kWPN_BLAST: case kWPN_BLAST_ALLSTAR:
		case KWPN_1ST_PLACE_ATTACK: case kWPN_SUPER_GLOVE:
			return false;
		}
		return true;
	}

	// the buttons the iOS version does not have
	inline bool IsLeftOut(int object)
	{
		return object == HUD::HUD_OBJ_TABLET_STUNT || object == HUD::HUD_OBJ_TABLET_REAR_VIEW ||
			(GetTilt().m_on && object == HUD::HUD_OBJ_TABLET_STEERING);
	}
}
