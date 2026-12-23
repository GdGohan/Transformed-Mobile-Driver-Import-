// The PC touch / tilt HUD buttons. Each one follows the tablet layout of the HUD setup (GameDatabase::m_HUDSetup): its
// position for the racer's control mode (the racer's user record: 0..2) and its scale, applied through the HUD object's
// override 2 and override 8. Pressing shows the pressed texture and a touch feedback animation in the TOUCH_FEEDBACK
// scene; releasing restores the button's own texture. The steering button also moves the map out of the way (HUD message
// HUD_MSG_MINIMAP_SET_MARKER_POSITION with the layout's map offset) and has a stick and a base that follow the touch point.
#include "Libraries/SeSumoTool/SumoTool/Siff/ObjectEntry.h"
#include "ToolSceneManager.h"
#include "Libraries/SeSumoTool/SumoToolEm/ST_EmSumoToolManager.h"
#include "GameDatabase.h"
#include "HUDSetup.h"
#include "Libraries/Race/Source/RacingGame/RaceHandler.h"
#include "Racer.h"
#include "Libraries/SeSumoTool/SumoTool/Siff/SceneManager.h"
#include "User.h"
#include "World.h"
#include "HUDInstance.h"
#include "HUDManager.h"
#include "TabletObject.h"
#include "TabletSetup.h"
#include "HUDObjectNames.h"
#ifdef __ANDROID__
#include "TouchLayout.h"
#include "Libraries/SeSumoTool/SumoTool/Siff/TouchMode.h"
#include "Libraries/SeSumoTool/SumoTool/Siff/HudOverlay.h"
#include "Inventory.h"
#include "ServiceList.h"
#include "GenHashTable_ServiceHashes.h"
#include "WeaponManager.h"
#include "Libraries/Race/Source/RacingGame/WeaponHelpers.h"
#include "Libraries/Race/Source/RacingGame/WeaponLauncherManager.h"
#include "Libraries/Race/Source/InventorySlot.h"
#endif
#include "Libraries/Race/Source/RacingGame/HudMsgParam.h"
#include "SmoVector2.h"
#include "HUDObject_TabletPause.h"
#include "HUDObject_TabletWeaponBack.h"
#include "HUDObject_TabletWeaponForward.h"
#include "Libraries/SeSumoTool/SumoTool/Hash.h"
#include "GenHashTable_TextHashes.h"

namespace HUD
{
	namespace
	{
		const unsigned int kTexture_Pressed = DESC_Bubble_Cyan;
#ifdef __ANDROID__
		// what shows the item: the item display, and for the all star the star bar
		const HUD::ObjectID kDisplays[] = { HUD::HUD_OBJ_WEAPON_V2, HUD::HUD_OBJ_STARBAR_V2 };
		const unsigned int kDisplayCount = sizeof(kDisplays) / sizeof(kDisplays[0]);
		float g_displayPlaces[kDisplayCount][4];  // their own places and scales, while the touch layout has them elsewhere
#endif
	}

	void HUDObject::OffsetObjectPosition(float dx, float dy)
	{
		if (dx == 0.0f && dy == 0.0f)
		{
			return;
		}
		const unsigned int objectHash = g_HUDObjectNames[m_eObjectID].m_hashes[m_viewColumn];
		CObjectEntry* const object = ToolSceneManager()->GetSumoObject(objectHash);
		if (object != 0 && object->GetKeyFrameState() != 0)
		{
			CurrentKeyFrameState* const state = object->GetKeyFrameState();
			if (state != 0)
			{
				state->m_x = state->m_x + dx;
				state->m_y = state->m_y + dy;
			}
			object->SetOverrideType(static_cast<OverrideType>(object->GetOverrideType() | OverrideType_Position));
		}
	}

	// The tablet buttons' constructors: a TabletObject named after the button with its three HUD
	// objects (area, button, frame; no extra object) and the usual show / hide animations.
	TabletObject::TabletObject(const char* name, unsigned int index, ObjectID object, int object2C, int button, int object30,
		GenHashTable_HUDHashes showA, GenHashTable_HUDHashes showB,
		GenHashTable_HUDHashes hideA, GenHashTable_HUDHashes hideB)
		: HUDObject(name, index, object, showA, showB, hideA, hideB)
	{
		m_x = 0.0f;
		m_y = 0.0f;
		m_scaleX = 1.0f;
		m_buttonObject = button;
		m_scaleY = 1.0f;
		m_object2C = object2C;
		m_object30 = object30;
		m_pressed = 0;
#ifdef __ANDROID__
		m_slide = 0.0f;
		m_red = 0.0f;
		m_item = 0.0f;
		m_arrows = 0.0f;
		m_pictures[0] = m_pictures[1] = m_pictures[2] = 0;
		m_touchLayout = false;
		m_movedX = 0.0f;
		m_movedY = 0.0f;
#endif
	}

	unsigned int TabletObject::GetTexture()
	{
		return DESC_Bubble_Dark_Blue;
	}

	void TabletObject::Reset()
	{
		m_x = 0.0f;
		m_y = 0.0f;
		m_scaleX = 1.0f;
		m_scaleY = 1.0f;
	}

#ifdef __ANDROID__
	// Not in the original: the button as the iOS version has it (TouchLayout.h)
	// one of the pictures of the button's group: 0 the ring's, 1 the dome's, 2 the sign's
	void TabletObject::SetPicture(int part, unsigned int picture)
	{
		const TouchLayout::Parts* const parts = TouchLayout::GetParts(m_eObjectID);
		if (parts != 0 && m_pictures[part] != picture &&
			ToolSceneManager()->SetNewTexture(part == 0 ? parts->m_ring : part == 1 ? parts->m_dome : parts->m_sign, picture))
		{
			m_pictures[part] = picture;
		}
	}

	// the arrows over and under the item button, while its item can go both ways
	void TabletObject::ShowArrows(bool shown)
	{
		SceneManager* const scenes = ToolSceneManager();
		for (int i = 0; i < 2; ++i)
		{
			const ObjectID id = i == 0 ? HUD::HUD_OBJ_TABLET_WEAPON_FORWARD : HUD::HUD_OBJ_TABLET_WEAPON_BACKWARD;
			const unsigned int group = g_HUDObjectNames[id].m_hashes[m_viewColumn];
			const CObjectEntry* const object = scenes->GetSumoObject(group);
			if (object == 0)
			{
				continue;
			}
			if (!shown)
			{
				if (object->m_shown != 0)
				{
					scenes->HideObject(group, true);
				}
				continue;
			}
			float x;
			float y;
			float scale;
			TouchLayout::Get(id, &x, &y, &scale, 1.0f - m_slide / TouchLayout::kChangeFrames);
			// narrower than high: the group's middle stays where it is
			const float narrow = scale * TouchLayout::kArrowsWidth;
			x += (scale - narrow) * 0.0329f;
			const TouchLayout::Parts* const parts = TouchLayout::GetParts(id);
			scenes->SetNewTexture(parts->m_ring, (i == 0 ? TouchLayout::kPicture_ArrowsUp : TouchLayout::kPicture_ArrowsDown) + static_cast<unsigned int>(m_arrows / 5.0f));
			scenes->SetNewTexture(parts->m_dome, TouchLayout::kPicture_None);
			scenes->SetNewTexture(parts->m_sign, TouchLayout::kPicture_None);
			if (object->m_shown == 0)
			{
				scenes->ShowObject(group, true);
			}
			SetObjectOverride2(id, x, y);
			SetObjectOverride8(id, narrow, scale);
			SumoTool_ShowBesideArea(group);
		}
	}

	void TabletObject::Show(unsigned int flag)
	{
		const CObjectEntry* const object = ToolSceneManager()->GetSumoObject(g_HUDObjectNames[m_eObjectID].m_hashes[m_viewColumn]);
		if (object == 0 || object->m_shown == 0)
		{
			m_slide = 0.0f;
			m_pictures[0] = m_pictures[1] = m_pictures[2] = 0;
		}
		HUDObject::Show(flag);
	}

	void TabletObject::Hide(unsigned int flag)
	{
		HUDObject::Hide(flag);
		if (m_eObjectID == HUD::HUD_OBJ_TABLET_WEAPON && m_touchLayout)
		{
			ShowArrows(false);
		}
	}

	void PowerUp_UseTouchCount(unsigned int view, bool touch);  // HUDObject_PowerUp.cpp

	// a game pad took over: the item display and the star bar go back to their own places, and the display to its own ring
	void TabletObject_LeaveTouchLayout(unsigned int view)
	{
		SceneManager* const scenes = ToolSceneManager();
		PowerUp_UseTouchCount(view, false);
		for (unsigned int i = 0; i < kDisplayCount; ++i)
		{
			const unsigned int display = g_HUDObjectNames[kDisplays[i]].m_hashes[view];
			CurrentKeyFrameState* const state = scenes->GetObjectState(display);
			const unsigned int kept = scenes->GetOverrideType(display);
			if (state == 0 || (kept & OverrideType_Position) == 0)
			{
				continue;
			}
			state->m_x = g_displayPlaces[i][0];
			state->m_y = g_displayPlaces[i][1];
			state->m_scaleX = g_displayPlaces[i][2];
			state->m_scaleY = g_displayPlaces[i][3];
			scenes->SetOverrideType(display, static_cast<OverrideType>(kept & ~(OverrideType_Position | OverrideType_Scale)));
			if (kDisplays[i] == HUD::HUD_OBJ_WEAPON_V2)
			{
				scenes->ShowObject(g_HUDObjectNames[HUD::HUD_OBJ_WEAPON_BACK_GROUP].m_hashes[view], true);
			}
		}
	}

	// the steering wheel's middle goes to where a thumb came down, inside the iOS version's bounds (TouchLayout.h); 1 when it moved
	int TabletObject::MoveTo(float x, float y)
	{
		CObjectEntry* const area = ToolSceneManager()->GetSumoObject(g_HUDObjectNames[m_object2C].m_hashes[m_viewColumn]);
		if (area == 0)
		{
			return 0;
		}
		float corners[8];
		area->GetCornerVerts(corners);
		const SiffScreenFit::Fit fit = SiffScreenFit::Current();
		const float left = SiffScreenFit::First(fit.m_x) + (corners[2] - corners[0]) * 0.5f + TouchLayout::kMoveMargin;
		const float right = SiffScreenFit::FromScreen(TouchLayout::kMoveRight, fit.m_x);
		const float top = TouchLayout::kMoveTop;
		const float bottom = SiffScreenFit::Last(fit.m_y) - (corners[5] - corners[1]) * 0.5f - TouchLayout::kMoveMargin;
		x = x < left ? left : x > right ? right : x;
		y = y < top ? top : y > bottom ? bottom : y;
		const float dx = x - (corners[0] + corners[2]) * 0.5f;
		const float dy = y - (corners[1] + corners[5]) * 0.5f;
		if (fabsf(dx) < TouchLayout::kMoveLeast && fabsf(dy) < TouchLayout::kMoveLeast)
		{
			return 0;
		}
		m_movedX += dx;
		m_movedY += dy;
		m_x += dx;
		m_y += dy;
		SetOverride2(m_x, m_y);
		return 1;
	}

	// False when the layout does not know the button.
	bool TabletObject::ApplyTouchLayout(float deltaTime)
	{
		SceneManager* const scenes = ToolSceneManager();
		const unsigned int group = g_HUDObjectNames[m_eObjectID].m_hashes[m_viewColumn];
		const CObjectEntry* const object = scenes->GetSumoObject(group);
		const Racer* const player = RaceHandler::GetCarForViewport(m_viewColumn);
		const unsigned int position = player->m_pUser->m_controlOptions.m_buttonPosition;
		TouchLayout::GetTilt().m_on = player->IsUsingTiltControls() != 0;
		TouchLayout::GetTilt().m_raise = position < 3 ? TouchLayout::kTiltRaise[position] : 0.0f;
		if (TouchLayout::IsLeftOut(m_eObjectID))
		{
			if (object != 0 && object->m_shown != 0)
			{
				scenes->HideObject(group, true);
			}
			return true;
		}
		if (m_eObjectID == HUD::HUD_OBJ_TABLET_WEAPON_FORWARD || m_eObjectID == HUD::HUD_OBJ_TABLET_WEAPON_BACKWARD)
		{
			return true;  // the item button's arrows
		}
		const float frames = deltaTime * TouchLayout::kFrameRate;
		const float all = TouchLayout::kChangeFrames;
		const bool shown = object != 0 && object->m_shown != 0;
		m_slide = !shown ? 0.0f : m_slide + frames < all ? m_slide + frames : all;
		const float slide = 1.0f - m_slide / all;
		float x;
		float y;
		float scale;
		if (!TouchLayout::Get(m_eObjectID, &x, &y, &scale, slide))
		{
			return false;
		}
		m_touchLayout = true;
		x += m_movedX;
		y += m_movedY;
		SetOverride2(x, y);
		SetOverride8(scale, scale);
		m_x = x;
		m_y = y;
		m_scaleX = scale;
		m_scaleY = scale;
		SumoTool_ShowBesideArea(group);

		// the press turns the button red and back
		m_red += m_pressed != 0 ? frames : -frames;
		m_red = m_red < 0.0f ? 0.0f : m_red > all ? all : m_red;
		const unsigned int red = static_cast<unsigned int>(m_red + 0.5f);
		switch (static_cast<int>(m_eObjectID))
		{
		case HUD::HUD_OBJ_TABLET_STEERING:
			SetPicture(0, TouchLayout::kPicture_SteerArea);
			SetPicture(1, TouchLayout::kPicture_SteerKnob + red);
			break;
		case HUD::HUD_OBJ_TABLET_ACCELERATION:
			SetPicture(0, TouchLayout::kPicture_Drift + red);
			SetPicture(1, TouchLayout::kPicture_None);
			break;
		case HUD::HUD_OBJ_TABLET_PAUSE:
			SetPicture(0, TouchLayout::kPicture_Pause + red);
			SetPicture(1, TouchLayout::kPicture_None);
			break;
		}
		SetPicture(2, TouchLayout::kPicture_None);
		if (m_eObjectID != HUD::HUD_OBJ_TABLET_WEAPON)
		{
			return true;
		}

		// the item button: a plus while there is no item, then its blue comes; the item display stands in it
		Racer* const racer = RaceHandler::GetCarForViewport(m_viewColumn);
		Inventory* const inventory = racer != 0 ? static_cast<Inventory*>(racer->m_services.GetService(ServiceHash_INVENTORY)) : 0;
		WeaponLauncherBase* const launcher = inventory != 0 ? inventory->GetCurrentWeaponLauncher() : 0;
		if (launcher == 0)
		{
			m_item = 0.0f;
		}
		else
		{
			m_item = m_item + frames < all ? m_item + frames : all;
		}
		const unsigned int blue = static_cast<unsigned int>(m_item + 0.5f);
		SetPicture(0, TouchLayout::kPicture_Item + (launcher == 0 ? 0 : blue < 10 ? (blue < 1 ? 1 : blue) : 10 + red));
		SetPicture(1, TouchLayout::kPicture_None);
		unsigned int forwards = 1;
		const bool bothWays = launcher != 0 && TouchLayout::HasArrows(launcher->m_weaponType) && RaceHandler::m_pWorld->m_pWeaponManager->GetWeaponDefaultDirection(
			static_cast<WeaponType>(static_cast<int>(launcher->m_weaponType)),
			static_cast<WeaponSurfaceTypes>(WeaponHelpers::GetSurfaceTypeFromDriveMode(racer)), racer, forwards) != 0;
		m_arrows = bothWays ? m_arrows + frames : 0.0f;
		while (m_arrows >= TouchLayout::kArrowFrames)
		{
			m_arrows -= TouchLayout::kArrowFrames;
		}
		ShowArrows(shown && bothWays);
		for (unsigned int i = 0; i < kDisplayCount; ++i)
		{
			const unsigned int display = g_HUDObjectNames[kDisplays[i]].m_hashes[m_viewColumn];
			const CurrentKeyFrameState* const state = scenes->GetObjectState(display);
			if (state == 0 || !TouchLayout::Get(kDisplays[i], &x, &y, &scale, slide))
			{
				continue;
			}
			if ((scenes->GetOverrideType(display) & OverrideType_Position) == 0)
			{
				g_displayPlaces[i][0] = state->m_x;
				g_displayPlaces[i][1] = state->m_y;
				g_displayPlaces[i][2] = state->m_scaleX;
				g_displayPlaces[i][3] = state->m_scaleY;
			}
			SetObjectOverride2(kDisplays[i], x, y);
			SetObjectOverride8(kDisplays[i], scale, scale);
			SumoTool_ShowBesideArea(display);
		}
		PowerUp_UseTouchCount(m_viewColumn, true);
		// the display's own ring is the button's here
		const unsigned int back = g_HUDObjectNames[HUD::HUD_OBJ_WEAPON_BACK_GROUP].m_hashes[m_viewColumn];
		const CObjectEntry* const ring = scenes->GetSumoObject(back);
		if (ring != 0 && ring->m_shown != 0)
		{
			scenes->HideObject(back, true);
		}
		return true;
	}
#endif

	void TabletObject::Update(float deltaTime)
	{
		if (m_on == 0)
		{
			return;
		}
		HUDObject::Update(deltaTime);
		float x = 0.0f;
		float y = 0.0f;
		Racer* const racer = RaceHandler::GetCarForViewport(m_viewColumn);
#ifdef __ANDROID__
		const bool iosLayout = racer != 0 && (racer->IsUsingTouchControls() != 0 || racer->IsUsingTiltControls() != 0) && TouchMode::IsMobile() && ApplyTouchLayout(deltaTime);
		if (!iosLayout && racer != 0)
#else
		if (racer != 0)
#endif
		{
			::User* const user = racer->m_pUser;
			if (user != 0 && GameDatabase::m_HUDSetup->m_tablet.GetPosition(m_eObjectID, user->m_controlOptions.m_buttonPosition, &x, &y) != 0 &&
#ifdef __ANDROID__
				(x += HudOverlay::EdgeShift(x > 0.5f ? 1 : -1, SiffScreenFit::Current().m_x), y += HudOverlay::EdgeShift(y > 0.5f ? 1 : -1, SiffScreenFit::Current().m_y), true) &&
#endif
				(x != m_x || y != m_y))
			{
#ifdef __ANDROID__
				SumoTool_ShowBesideArea(g_HUDObjectNames[m_eObjectID].m_hashes[m_viewColumn]);  // off the screen's corners
#endif
				SetOverride2(x, y);
				m_x = x;
				m_y = y;
			}
		}
		x = 1.0f;
		y = 1.0f;
#ifdef __ANDROID__
		if (!iosLayout)
#endif
		if (GameDatabase::m_HUDSetup->m_tablet.GetScale(m_eObjectID, &x, &y) != 0 && (x != m_scaleX || y != m_scaleY))
		{
			SetOverride8(x, y);
			m_scaleX = x;
			m_scaleY = y;
		}
		if (m_eObjectID == HUD::HUD_OBJ_TABLET_STEERING)
		{
			x = 0.0f;
			y = 0.0f;
			const unsigned int mapHash = g_HUDObjectNames[HUD::HUD_OBJ_TABLET_STEERING].m_hashes[m_viewColumn];
			CObjectEntry* const map = ToolSceneManager()->GetSumoObject(mapHash);
			if (map != 0 && map->GetKeyFrameState() != 0)
			{
				float steeringY = map->GetKeyFrameState()->m_y;
#ifdef __ANDROID__
				steeringY -= HudOverlay::EdgeShift(steeringY > 0.5f ? 1 : -1, SiffScreenFit::Current().m_y);
#endif
				if (GameDatabase::m_HUDSetup->m_tablet.GetMapOffset(steeringY, &x, &y) != 0)
				{
					const MsgParam offset[2] = { MsgParam(x), MsgParam(y) };
					RaceHandler::m_pWorld->m_pHUDManager->m_instances[m_viewColumn]->HandleMessage(HUD::HUD_MSG_MINIMAP_SET_MARKER_POSITION, offset, 2);
				}
			}
		}
	}

	// a touch ripple at the centre of an object row
	void TabletObject::ShowTouchFeedback(int row)
	{
		const unsigned int objectHash = g_HUDObjectNames[row].m_hashes[m_viewColumn];
		CObjectEntry* const object = ToolSceneManager()->GetSumoObject(objectHash);
		if (object == 0)
		{
			return;
		}
		SmoVector2 position;
		object->GetObjectPosition(position);
		position.x = object->GetObjectWidth() * 0.5f + position.x;
		position.y = object->GetObjectHeight() * 0.5f + position.y;
		if (!ToolSceneManager()->IsSceneCreated(Hash("TOUCH_FEEDBACK")))
		{
			ToolSceneManager()->CreateScene(Hash("TOUCH_FEEDBACK"), true, 0);
		}
		ToolSceneManager()->PlayObjectAnimByHash(Hash("TOUCH_FEEDBACK\\TABLET_FEEDBACK"),
			Hash("TOUCH_FEEDBACK_ANIM_START"), Hash("TOUCH_FEEDBACK_ANIM_END"), PLAYBACK_LINEAR, true);
		CObjectEntry* const feedback = ToolSceneManager()->GetSumoObject(Hash("TOUCH_FEEDBACK\\TABLET_FEEDBACK"));
		if (feedback != 0)
		{
			feedback->SetOverrideType(static_cast<OverrideType>(feedback->GetOverrideType() | OverrideType_Position));
			CurrentKeyFrameState* const state = feedback->GetKeyFrameState();
			if (state != 0)
			{
				state->m_x = position.x;
				state->m_y = position.y;
			}
		}
	}

	void TabletObject::ApplyPosition()
	{
#ifdef __ANDROID__
		// (the iOS version puts the wheel back at the same message, when the HUD is set up again)
		m_movedX = 0.0f;
		m_movedY = 0.0f;
		if (m_touchLayout)
		{
			return;  // its next update does it
		}
#endif
		const unsigned int objectHash = g_HUDObjectNames[m_eObjectID].m_hashes[m_viewColumn];
		CObjectEntry* const object = ToolSceneManager()->GetSumoObject(objectHash);
		if (object != 0 && object->GetKeyFrameState() != 0)
		{
			CurrentKeyFrameState* const state = object->GetKeyFrameState();
			if (state != 0)
			{
				state->m_x = m_x;
				state->m_y = m_y;
			}
			object->SetOverrideType(static_cast<OverrideType>(object->GetOverrideType() | OverrideType_Position));
		}
	}

	void TabletObject::Press()
	{
		if (m_buttonObject != -1 && m_pressed == 0)
		{
			m_pressed = 1;
#ifdef __ANDROID__
			if (m_touchLayout)
			{
				return;  // it turns red (ApplyTouchLayout)
			}
#endif
			const unsigned int button = g_HUDObjectNames[m_buttonObject].m_hashes[m_viewColumn];
			ToolSceneManager()->SetNewTexture(button, kTexture_Pressed);
			ShowTouchFeedback(m_buttonObject);
		}
	}

	void TabletObject::Release()
	{
		const int buttonObject = m_buttonObject;
		if (buttonObject != -1 && m_pressed == 1)
		{
			m_pressed = 0;
#ifdef __ANDROID__
			if (m_touchLayout)
			{
				return;
			}
#endif
			const unsigned int texture = GetTexture();
			const unsigned int button = g_HUDObjectNames[buttonObject].m_hashes[m_viewColumn];
			ToolSceneManager()->SetNewTexture(button, texture);
			ShowTouchFeedback(m_buttonObject);
		}
	}

	void HUDObject_TabletSteering::Update(float deltaTime)
	{
		TabletObject::Update(deltaTime);
	}

	HUDObject_TabletSteering::HUDObject_TabletSteering(unsigned int index)
		: TabletObject("TabletSteering", index, HUD::HUD_OBJ_TABLET_STEERING, HUD::HUD_OBJ_STEERING_POINTER,
			HUD::HUD_OBJ_TABLET_STEERING_ICON_DOME, HUD::HUD_OBJ_STEERING_EXTENT_POINTER,
			HUDHash_ANIM_ON_START, HUDHash_ANIM_ON_END,
			HUDHash_ANIM_OFF_START, HUDHash_ANIM_OFF_END)
	{
		m_stickX = 0.0f;
		m_stickY = 0.0f;
		m_areaObject = HUD::HUD_OBJ_STEERING_MOVE_AREA_POINTER;
		m_baseX = 0.0f;
		m_baseY = 0.0f;
	}

	unsigned int HUDObject_TabletSteering::GetTexture()
	{
		return DESC_Bubble_Green;
	}

	void HUDObject_TabletSteering::Show(unsigned int immediate)
	{
#ifdef __ANDROID__
		TabletObject::Show(immediate);
#else
		HUDObject::Show(immediate);
#endif
		const unsigned int areaHash = g_HUDObjectNames[m_areaObject].m_hashes[m_viewColumn];
		CObjectEntry* const area = ToolSceneManager()->GetSumoObject(areaHash);
		if (area != 0)
		{
			area->ShowObject();
		}
	}

	void HUDObject_TabletSteering::Hide(unsigned int immediate)
	{
		HUDObject::Hide(immediate);
		const unsigned int areaHash = g_HUDObjectNames[m_areaObject].m_hashes[m_viewColumn];
		CObjectEntry* const area = ToolSceneManager()->GetSumoObject(areaHash);
		if (area != 0)
		{
			area->HideObject();
		}
	}

	int HUDObject_TabletSteering::IsPointInside(float x, float y)
	{
		const unsigned int areaHash = g_HUDObjectNames[m_areaObject].m_hashes[m_viewColumn];
		CObjectEntry* const area = ToolSceneManager()->GetSumoObject(areaHash);
		if (area == 0)
		{
			return 0;
		}
		float corners[8];
		area->GetCornerVerts(corners);
#ifdef __ANDROID__
		x -= HudOverlay::EdgeShift(-1, SiffScreenFit::Current().m_x);  // from the screen's corner
		y -= HudOverlay::EdgeShift(1, SiffScreenFit::Current().m_y);
#endif
		return x >= corners[0] && x <= corners[2] && corners[1] <= y && y <= corners[5];
	}

	// the first enable remembers where the stick and its base start; later ones put them back
	void HUDObject_TabletSteering::Enable()
	{
		m_on = 1;
		const unsigned int stickHash = g_HUDObjectNames[HUD::HUD_OBJ_TABLET_STEERING_ICON_DOME].m_hashes[m_viewColumn];
		CObjectEntry* const stick = ToolSceneManager()->GetSumoObject(stickHash);
		if (stick != 0)
		{
			CurrentKeyFrameState* const state = stick->GetKeyFrameState();
			if (state != 0)
			{
				if (m_stickX == 0.0f && m_stickY == 0.0f)
				{
					m_stickX = state->m_x;
					m_stickY = state->m_y;
				}
				else
				{
					state->m_x = m_stickX;
					state->m_y = m_stickY;
				}
			}
		}
		const unsigned int baseHash = g_HUDObjectNames[HUD::HUD_OBJ_TABLET_STEERING_ICON].m_hashes[m_viewColumn];
		CObjectEntry* const base = ToolSceneManager()->GetSumoObject(baseHash);
		if (base != 0)
		{
			CurrentKeyFrameState* const state = base->GetKeyFrameState();
			if (state != 0)
			{
				if (m_baseX == 0.0f && m_baseY == 0.0f)
				{
					m_baseX = state->m_x;
					m_baseY = state->m_y;
					return;
				}
				state->m_x = m_baseX;
				state->m_y = m_baseY;
			}
		}
	}

	// moves the stick and its base by the touch point's offset from the steering area's centre
	void HUDObject_TabletSteering::SetStickPosition(float x, float y)
	{
		float dy = 0.0f;
		float dx = 0.0f;
		const unsigned int areaHash = g_HUDObjectNames[m_object2C].m_hashes[m_viewColumn];
		CObjectEntry* const area = ToolSceneManager()->GetSumoObject(areaHash);
		if (area != 0)
		{
			float corners[8];
			area->GetCornerVerts(corners);
			dx = x - (corners[2] + corners[0]) * 0.5f;
			dy = y - (corners[5] + corners[1]) * 0.5f;
		}
#ifdef __ANDROID__
		if (m_touchLayout)
		{
			// the group is scaled, so its parts move less far in it; and the knob rests in the ring's middle
			dx /= m_scaleX;
			dy /= m_scaleY;
			m_stickX = 0.0524f - 0.0430f;
			m_stickY = 0.0930f - 0.0764f;
		}
#endif
		const unsigned int stickHash = g_HUDObjectNames[HUD::HUD_OBJ_TABLET_STEERING_ICON_DOME].m_hashes[m_viewColumn];
		CObjectEntry* const stick = ToolSceneManager()->GetSumoObject(stickHash);
		if (stick != 0)
		{
			CurrentKeyFrameState* const state = stick->GetKeyFrameState();
			if (state != 0)
			{
				state->m_x = m_stickX + dx;
				state->m_y = m_stickY + dy;
			}
			stick->SetOverrideType(static_cast<OverrideType>(stick->GetOverrideType() | OverrideType_Position));
		}
		const unsigned int baseHash = g_HUDObjectNames[HUD::HUD_OBJ_TABLET_STEERING_ICON].m_hashes[m_viewColumn];
		CObjectEntry* const base = ToolSceneManager()->GetSumoObject(baseHash);
		if (base != 0)
		{
			CurrentKeyFrameState* const state = base->GetKeyFrameState();
			if (state != 0)
			{
				state->m_x = m_baseX + dx;
				state->m_y = m_baseY + dy;
			}
			base->SetOverrideType(static_cast<OverrideType>(base->GetOverrideType() | OverrideType_Position));
		}
	}

	unsigned int HUDObject_TabletWeapon::GetTexture()
	{
		return DESC_Bubble_Red;
	}

	unsigned int HUDObject_TabletStunt::GetTexture()
	{
		return DESC_Bubble_Purple;
	}

	unsigned int HUDObject_TabletRearView::GetTexture()
	{
		return DESC_Bubble_Yellow;
	}

	unsigned int HUDObject_TabletAcceleration::GetTexture()
	{
		return DESC_Bubble_Blue;
	}

	HUDObject_TabletAcceleration::HUDObject_TabletAcceleration(unsigned int index)
		: TabletObject("TabletAcceleration", index, HUD::HUD_OBJ_TABLET_ACCELERATION, 527, 528, -1,
			HUDHash_ANIM_ON_START, HUDHash_ANIM_ON_END,
			HUDHash_ANIM_OFF_START, HUDHash_ANIM_OFF_END)
	{
	}

	HUDObject_TabletPause::HUDObject_TabletPause(unsigned int index)
		: TabletObject("TabletPause", index, HUD::HUD_OBJ_TABLET_PAUSE, 530, 531, -1,
			HUDHash_ANIM_ON_START, HUDHash_ANIM_ON_END,
			HUDHash_ANIM_OFF_START, HUDHash_ANIM_OFF_END)
	{
	}

	HUDObject_TabletRearView::HUDObject_TabletRearView(unsigned int index)
		: TabletObject("TabletRearView", index, HUD::HUD_OBJ_TABLET_REAR_VIEW, 533, 534, -1,
			HUDHash_ANIM_ON_START, HUDHash_ANIM_ON_END,
			HUDHash_ANIM_OFF_START, HUDHash_ANIM_OFF_END)
	{
	}

	HUDObject_TabletStunt::HUDObject_TabletStunt(unsigned int index)
		: TabletObject("TabletStunt", index, HUD::HUD_OBJ_TABLET_STUNT, 542, 543, -1,
			HUDHash_ANIM_ON_START, HUDHash_ANIM_ON_END,
			HUDHash_ANIM_OFF_START, HUDHash_ANIM_OFF_END)
	{
	}

	HUDObject_TabletWeapon::HUDObject_TabletWeapon(unsigned int index)
		: TabletObject("TabletWeapon", index, HUD::HUD_OBJ_TABLET_WEAPON, 545, 546, -1,
			HUDHash_ANIM_ON_START, HUDHash_ANIM_ON_END,
			HUDHash_ANIM_OFF_START, HUDHash_ANIM_OFF_END)
	{
	}

	HUDObject_TabletWeaponBack::HUDObject_TabletWeaponBack(unsigned int index)
		: TabletObject("TabletWeaponBack", index, HUD::HUD_OBJ_TABLET_WEAPON_BACKWARD, 548, 549, -1,
			HUDHash_ANIM_ON_START, HUDHash_ANIM_ON_END,
			HUDHash_ANIM_OFF_START, HUDHash_ANIM_OFF_END)
	{
	}

	HUDObject_TabletWeaponForward::HUDObject_TabletWeaponForward(unsigned int index)
		: TabletObject("TabletWeaponForward", index, HUD::HUD_OBJ_TABLET_WEAPON_FORWARD, 551, 552, -1,
			HUDHash_ANIM_ON_START, HUDHash_ANIM_ON_END,
			HUDHash_ANIM_OFF_START, HUDHash_ANIM_OFF_END)
	{
	}
}
