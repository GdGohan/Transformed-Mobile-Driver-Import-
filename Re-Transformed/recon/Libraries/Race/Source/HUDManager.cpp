// The HUD manager owns one HUD instance per viewport (up to five), the viewport overlay node and the overlay scene.
// OnMsg passes a racer's lap (message 0xD) and transform (0x18..0x1A, while the global flag is set) messages to that
// racer's viewport's instance (HUDInstance::OnLapComplete and HUDInstance::OnTransform; HUDInstance.cpp). Destroy
// leaves the scenes to OnDestroyCleanup, queued as a render task.
// The member names, kMsg_* and the local function names are descriptive.
#ifdef __ANDROID__
#include "GenHashTable_GameHashes.h"
#include "GameInfo.h"
#include "Inventory.h"
#include "ServiceList.h"
#include "GenHashTable_ServiceHashes.h"
#include <stdio.h>
#include <string.h>
#endif
#include "Libraries/SeSumoTool/SumoToolEm/ST_EmSumoToolManager.h"
#include "Libraries/Race/Source/RacingGame/Message.h"
#include "Libraries/Race/Source/RacingGame/RaceHandler.h"
#include "Libraries/Race/Source/RacingGame/Race_GameTypeBase.h"
#include "Racer.h"
#include "CarRaceStats.h"
#include "Libraries/SeSumoTool/SumoTool/Siff/SceneManager.h"
#include "SlRender/Common/SlRenderer.h"
#include "User.h"
#include "Libraries/Race/Source/Frontend/cFrontEndScene.h"
#include "DisplayListNode.h"
#include "HUDInstance.h"
#include "HUDManager.h"
#include "HUDObject.h"
#include "HUDOverlayScene.h"
#include "Libraries/Race/Source/RacingGame/HudMsgParam.h"
#include "HUDHashMap.h"
#include "MiniMapManager.h"
#include "SlCore/Common/SlStringT.h"
#include "SlMemory/Common/SlMemory.h"
#include "World.h"
#include "Libraries/Race/Source/RacingGame/ViewportOverlayNode.h"
#include "SeSceneGraph/Common/SeScene.h"
#include "SeCore/Common/SeCreateNode.h"
#include "Libraries/SeSumoTool/SumoTool/Hash.h"
#include "MsgID.h"
#include "MobilePauseMenu.h"
#include "VehicleAudioTweaks.h"
#include <new>
#include "GenHashTable_TextHashes.h"
#ifdef __ANDROID__
#include <stdlib.h>
#endif

namespace
{
	const unsigned int kMaxInstances = 5;

	const char* SceneNamePrefixes[kMaxInstances] = { "HUD_1PLAYER", "HUD_2PLAYER", "HUD_4PLAYER", "HUD_4PLAYER", "HUD_2PLAYER_DRC" };   // 0x00B6B4DC
}

namespace HUD
{
	void HUDManager::OnMsg(Message* message)
	{
		if (message == 0)
		{
			return;
		}
		const int kind = message->m_id;
		if (kind == MSG_LAP_COMPLETE)
		{
			Racer* const racer = message->m_pRacer;
			if (racer == 0 || racer->m_view >= kMaxInstances)
			{
				return;
			}
			m_instances[racer->m_view]->OnLapComplete(*racer);
			return;
		}
		if (static_cast<unsigned int>(kind - MSG_TRANSFORM_BOAT) > 2 || g_HUDInstance_SkipIntro == 0)
		{
			return;
		}
		Racer* const racer = message->m_pRacer;
		if (racer == 0 || racer->m_view >= kMaxInstances)
		{
			return;
		}
		m_instances[racer->m_view]->OnTransform(*racer);
	}

#ifdef __ANDROID__
	// Not in the original, a test (SART_GIVE=weapon,shots;weapon,shots...): the player gets each of these items in turn, three seconds each
	static void HUDManager_Give(float deltaTime)
	{
		static const char* const s_list = getenv("SART_GIVE");
		static const char* s_next = s_list;
		static float s_wait = 0.0f;
		Racer* const racer = s_list != 0 && RaceHandler::m_eRaceSituation == eRaceSituation_Racing ? RaceHandler::GetCarForViewport(0) : 0;
		Inventory* const inventory = racer != 0 ? static_cast<Inventory*>(racer->m_services.GetService(ServiceHash_INVENTORY)) : 0;
		if (inventory == 0 || (s_wait -= deltaTime) > 0.0f)
		{
			return;
		}
		s_wait = 3.0f;
		int weapon = 0;
		int shots = 0;
		if (sscanf(s_next, "%d,%d", &weapon, &shots) != 2)
		{
			return;
		}
		s_next = strchr(s_next, ';') != 0 ? strchr(s_next, ';') + 1 : s_list;
		inventory->RemoveWeapon(0);
		inventory->ClearEmptySlot();
		inventory->AddWeapon(weapon, shots, 0, 0, 0);
	}

	// Not in the original, a test (SART_HUDTEST): the race HUD's messages one after the other, from the start of a race on
	static void HUDManager_Test(HUDManager* manager, float deltaTime)
	{
		static const bool s_on = getenv("SART_HUDTEST") != 0;
		static float s_time = 0.0f;
		if (!s_on || RaceHandler::m_eRaceSituation != eRaceSituation_Racing)
		{
			return;
		}
		const float before = s_time;
		s_time += deltaTime;
		if (RaceHandler::m_pCurrentGame->m_mode == HASH_HotLapWT)  // the time attack panel: a second lap, and the last
		{
			for (int lap = 1; lap <= 2; ++lap)
			{
				if (before < lap * 5.0f && s_time >= lap * 5.0f)
				{
					const HUD::MsgParam shown[3] = { HUD::MsgParam(lap == 1 ? 61.5f : 58.25f), HUD::MsgParam(60.0f), HUD::MsgParam(lap) };
					manager->HandleMessage(HUD::HUD_MSG_TIME_ATTACK_WT_SET_TEXT, 0, shown, 3);
				}
			}
			return;
		}
		const float times[] = { 2.0f, 5.0f, 7.0f, 10.0f, 12.0f };
		for (unsigned int i = 0; i < 5; ++i)
		{
			if (!(before < times[i] && s_time >= times[i]))
			{
				continue;
			}
			HUD::MsgParam params[2];
			switch (i)
			{
			case 0:
				params[0].m_string = "DRIFT LEVEL 2";
				params[1].m_float = 2.0f;
				manager->HandleMessage(HUD::HUD_MSG_SCORING_MOVE_QUEUE, 0, params, 2);
				break;
			case 1:
			case 3:
				EmSumoToolManager::ms_pSE_RTTI_SINGLETON->GetSceneManager()->PlayObjectAnimByHash(Hash(i == 1 ? "HUD_1PLAYER_P1\\LAPS" : "HUD_1PLAYER_P1\\LAP_FINAL"), HUDHash_ANIM_ON_START, HUDHash_ANIM_OFF_END, PLAYBACK_LINEAR, true);
				break;
			case 2:
				params[0].m_int = 1;
				manager->HandleMessage(HUD::HUD_MSG_POSITION_SET, 0, params, 1);
				break;
			default:
				manager->HandleMessage(HUD::HUD_MSG_ELIMINATED_SHOW, 0, 0, 0);
				params[0].m_int = static_cast<int>(Hash("MODE_FINISHED"));
				manager->HandleMessage(HUD::HUD_MSG_ELIMINATED_SET_TEXT, 0, params, 1);
				break;
			}
		}
	}
#endif

	void HUDManager::Update(float deltaTime)
	{
#ifdef __ANDROID__
		HUDManager_Test(this, deltaTime);
		HUDManager_Give(deltaTime);
#endif
		for (unsigned int i = 0; i < kMaxInstances; ++i)
		{
			if (m_instances[i] != 0)
			{
				m_instances[i]->Update(deltaTime);
			}
		}
		if (m_overlayScene != 0)
		{
			m_overlayScene->Update(deltaTime);
		}
	}

	// the instances, the racers' tutorial icons, the overlay scene and the game type's own HUD
	void HUDManager::ShowHud()
	{
		m_visible = 1;
		for (unsigned int i = 0; i < kMaxInstances; ++i)
		{
			if (m_instances[i] != 0)
			{
				m_instances[i]->Show();
			}
		}
		for (int i = 0; i < RaceHandler::m_iNumActiveRacers; ++i)
		{
			Racer* const racer = RaceHandler::GetCar(i);
			::User* const user = racer != 0 ? racer->m_pUser : 0;
			if (user != 0)
			{
				user->ShowTutIcon();
			}
		}
		if (m_overlayScene != 0)
		{
			m_overlayScene->Show();
		}
		if (RaceHandler::m_pGameType != 0)
		{
			RaceHandler::m_pGameType->ShowHUD();
		}
	}

	void HUDManager::HideHud()
	{
		m_visible = 0;
		for (unsigned int i = 0; i < kMaxInstances; ++i)
		{
			if (m_instances[i] != 0)
			{
				m_instances[i]->Hide();
			}
		}
		for (int i = 0; i < RaceHandler::m_iNumActiveRacers; ++i)
		{
			Racer* const racer = RaceHandler::GetCar(i);
			::User* const user = racer != 0 ? racer->m_pUser : 0;
			if (user != 0)
			{
				user->HideTutIcon();
			}
		}
		if (m_overlayScene != 0)
		{
			m_overlayScene->Hide();
		}
		if (RaceHandler::m_pGameType != 0)
		{
			RaceHandler::m_pGameType->HideHUD();
		}
	}

	// before a race: the instances and the overlay text start over and the racers' tutorial
	// icons go
	void HUDManager::Reset()
	{
		for (unsigned int i = 0; i < kMaxInstances; ++i)
		{
			if (m_instances[i] != 0)
			{
				m_instances[i]->Reset();
			}
		}
		if (m_overlayScene != 0)
		{
			m_overlayScene->Reset();
		}
		for (int i = 0; i < RaceHandler::m_iNumActiveRacers; ++i)
		{
			Racer* const racer = RaceHandler::GetCar(i);
			::User* const user = racer != 0 ? racer->m_pUser : 0;
			if (user != 0)
			{
				user->DestroyTutIcon();
			}
		}
	}

	// race world set-up: the HUD is created unless it is being kept (the last argument), then
	// reset, hidden, and each instance set up
	void HUDManager::Setup(unsigned int a, unsigned int b, unsigned int c, unsigned int keep)
	{
		if (keep == 0)
		{
			Create(a, b, c);
		}
		Reset();
		HideHud();
		for (unsigned int i = 0; i < kMaxInstances; ++i)
		{
			if (m_instances[i] != 0)
			{
				m_instances[i]->Setup(keep);
			}
		}
	}

	void HUDManager::HandleMessage(MsgID id, unsigned int viewport, const MsgParam* params, unsigned int count)
	{
		if (viewport != 0xFFFFFFFF && viewport <= 5 && m_instances[viewport] != 0)
		{
			m_instances[viewport]->HandleMessage(id, params, count);
		}
		if (m_overlayScene != 0)
		{
			m_overlayScene->HandleMessage(id, params, count);
		}
	}

	void HUDManager::ShowHudElements(unsigned int mask)
	{
		m_visible = 1;
		for (unsigned int i = 0; i < kMaxInstances; ++i)
		{
			if (m_instances[i] != 0)
			{
				m_instances[i]->ShowElements(mask);
			}
		}
	}

	void HUDManager::HideHudElements(unsigned int mask)
	{
		m_visible = 0;
		for (unsigned int i = 0; i < kMaxInstances; ++i)
		{
			if (m_instances[i] != 0)
			{
				m_instances[i]->HideElements(mask);
			}
		}
	}

	HUDManager::HUDManager()
	{
		m_visible = 0;
		m_numInstances = 0;
		m_running = 1;
		m_overlayScene = 0;
		for (unsigned int i = 0; i < kMaxInstances; ++i)
		{
			m_instances[i] = 0;
		}
	}

	HUDManager::~HUDManager()
	{
	}

	// removes the viewport overlay node, the overlay scene and every instance's scene and the
	// racers' tutorial icons; the instances themselves go in the queued cleanup task
	void HUDManager::Destroy()
	{
		if (m_overlayNode.Get() != 0)
		{
			m_overlayNode->RemoveFromGraph(1);
			m_overlayNode = static_cast<SeInstanceViewportOverlayNode*>(0);
		}
		if (m_overlayScene != 0)
		{
			m_overlayScene->Destroy();
		}
		for (unsigned int i = 0; i < kMaxInstances; ++i)
		{
			if (m_instances[i] != 0)
			{
				m_instances[i]->KillScene();
			}
		}
		for (int i = 0; i < RaceHandler::m_iNumActiveRacers; ++i)
		{
			Racer* const racer = RaceHandler::GetCar(i);
			::User* const user = racer != 0 ? racer->m_pUser : 0;
			if (user != 0)
			{
				user->DestroyTutIcon();
			}
		}
		SlRenderer::AddRenderTask(this, &HUDManager::OnDestroyCleanup, 0, 0);
	}

	// Create: one HUD instance per viewport, each built on the scene named by the layout for that many players (by count;
	// a second screen (DRC) takes the last player's layout away and gives it HUD_2PLAYER_DRC) and the player number
	// ("<layout>_P<n>"; the DRC's is the bare name, player -1). The HUD hash map learns the names, the minimap its SumoTool
	// callback; then the viewport overlay instance and the overlay scene are made. Flag 0x10 marks the manager created.
	void HUDManager::Create(unsigned int players, unsigned int secondScreen, unsigned int flags)
	{
		m_mask |= 0x10;
		m_numInstances = players;
		const char* const layout = SceneNamePrefixes[(secondScreen != 0 ? players - 1 : players) - 1];
		const char* names[kMaxInstances];
		unsigned int numbers[6];
		if (players != 0)
		{
			for (unsigned int i = 0; i < players; ++i)
			{
				names[i] = layout;
			}
			for (unsigned int i = 0; i < players; ++i)
			{
				numbers[i] = i + 1;
			}
		}
		if (secondScreen != 0)
		{
			names[players - 1] = SceneNamePrefixes[4];
			numbers[players - 1] = 0xFFFFFFFF;
		}
		HUD::HUDHashMap::Initialise(names, numbers, players);
		RaceHandler::m_pWorld->m_pMiniMapManager->SetSumoToolCallback(DESC_MiniMap_Callback);
		for (int i = 0; i < 5; ++i)
		{
			m_instances[i] = 0;
		}
		SlStringT<char> name;
		for (unsigned int i = 0; i < m_numInstances; ++i)
		{
			if (numbers[i] == 0xFFFFFFFF)
			{
				name.Sprintf("%s", names[i]);
			}
			else
			{
				name.Sprintf("%s_P%u", names[i], numbers[i]);
			}
			m_instances[i] = new (16) HUD::HUDInstance(i);
			m_instances[i]->Create(flags, static_cast<GenHashTable_HUDHashes>(Hash(name.AsChar())));
		}
		CreateViewportOverlayInstance();
		m_overlayScene = new HUD::HUDOverlayScene();
		HUD::HUDOverlayScene::Create();
		MobilePauseMenu::Prepare();  // not in the original
	}

	// On the render thread: the instances and the overlay scene go.
	void HUDManager::OnDestroyCleanup(SlRenderContext& context, void* data)
	{
		for (unsigned int i = 0; i < kMaxInstances; ++i)
		{
			if (m_instances[i] != 0)
			{
				m_instances[i]->Destroy(context, data);
				delete m_instances[i];
				m_instances[i] = 0;
			}
		}
		delete m_overlayScene;
		m_running = 0;
		m_overlayScene = 0;
	}

	// the overlay's definition and instance exist once per game; the
	// first HUD to get here makes both and hangs the instance under the scene root.
	void HUDManager::CreateViewportOverlayInstance()
	{
		if (m_overlayNode.Get() != 0)
		{
			return;
		}
		if (SeManagerViewportOverlay::ms_pSE_RTTI_SINGLETON->FindDefinition("ViewportOverlayNodeManager").Get() == 0)
		{
			SeDefinitionViewportOverlayNode* const definition = SeCreateNode<SeDefinitionViewportOverlayNode>();
			if (definition == 0)
			{
				return;
			}
			definition->SetUidName(SlStringT<char>("ViewportOverlayNodeManager").AsChar(), 1);
			if (SeManagerViewportOverlay::ms_pSE_RTTI_SINGLETON->FindInstance("ViewportOverlayNodeInstance").Get() == 0)
			{
				m_overlayNode = SePtr<SeInstanceViewportOverlayNode>(definition->Instance("ViewportOverlayNodeInstance", 0, 1));
				if (m_overlayNode.Get() != 0)
				{
					const SePtr<SeGraphNode> root = SeSceneManager::ms_pSE_RTTI_SINGLETON->GetRootNode();
					root->AddChildTail(m_overlayNode);
				}
			}
		}
	}
}
