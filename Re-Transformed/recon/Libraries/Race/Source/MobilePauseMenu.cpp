#include "MobilePauseMenu.h"

#ifdef __ANDROID__
#include "CSizedStringGen.h"
#include "ErrorHandlingManager.h"
#include "GameModeInformation.h"
#include "GamePause.h"
#include "MobilePauseScenes.h"
#include "PauseHandler.h"
#include "RaceNetworkManager.h"
#include "Racer.h"
#include "ToolSceneManager.h"
#include "User.h"
#include "Libraries/Race/Source/Frontend/cASNProfile.h"
#include "Libraries/Race/Source/Frontend/cFrontEndScene.h"
#include "Libraries/Race/Source/Frontend/cTouchAreaList.h"
#include "Libraries/Race/Source/Frontend/cTouchMenuHelper.h"
#include "Libraries/Race/Source/RacingGame/RaceHandler.h"
#include "Libraries/Race/Source/RacingGame/cFrontEndManager.h"
#include "Libraries/SeSumoTool/SumoTool/Hash.h"
#include "Libraries/SeSumoTool/SumoTool/Siff/SceneManager.h"
#include "Libraries/SeSumoTool/SumoTool/Siff/SiffScreenFit.h"
#include "Libraries/SeSumoTool/SumoTool/Siff/TouchMode.h"
#include "SlInput/Common/SlSingleTouchTracker.h"
#include <stdio.h>
#include <string.h>

// The objects and key frames below are the iOS version's own, in its scenes. A number is the hash of a name that is not known.
namespace
{
	const unsigned int kMenuScene = Hash("PAUSEMENU");
	const unsigned int kBackerScene = Hash("PAUSE_BACKER");
	const unsigned int kTilesScene = Hash("IN_GAME_MENUBAR");
	// the button to go back; the Windows version has a BUTTON_BAR too, so pause_ios.py gives this one other names
	const unsigned int kOwnName = 0x70580000;
	const unsigned int kBackScene = Hash("BUTTON_BAR") ^ kOwnName;
	const unsigned int kBackGroup = Hash("BUTTON_BAR\\BACK_BUTTON") ^ kOwnName;
	const unsigned int kBackPressGroup = Hash("BUTTON_BAR\\BACK_BUTTON_GROUP") ^ kOwnName;
	const unsigned int kBackArea = Hash("BUTTON_BAR\\BACK_POINTER") ^ kOwnName;

	const unsigned int kMenuGroup = Hash("PAUSEMENU\\MAIN");
	const unsigned int kBackerGroup = Hash("PAUSE_BACKER\\MAIN");
	const unsigned int kBarGroup = Hash("IN_GAME_MENUBAR\\MENU_BAR");

	const unsigned int kPressStart = Hash("PRESS_START");
	const unsigned int kPressEnd = Hash("PRESS_END");
	const unsigned int kAnimOnStart = Hash("ANIM_ON_START");
	const unsigned int kAnimOnEnd = Hash("ANIM_ON_END");
	const unsigned int kAnimOffStart = Hash("ANIM_OFF_START");
	const unsigned int kAnimOffEnd = Hash("ANIM_OFF_END");

	// The round buttons.
	enum Button
	{
		Button_Resume,
		Button_Options,
		Button_Restart,
		Button_Quit,
		Button_Count
	};

	struct ButtonObjects
	{
		unsigned int m_group; // is pressed: from blue to red
		unsigned int m_ring;  // takes the touch
	};

	const ButtonObjects kButtons[Button_Count] = {
		{ Hash("PAUSEMENU\\RESUME_GROUP"), Hash("PAUSEMENU\\RESUME_RING") },
		{ Hash("PAUSEMENU\\OPTIONS_GROUP"), Hash("PAUSEMENU\\OPTIONS_RING") },
		{ Hash("PAUSEMENU\\RESTART_GROUP"), Hash("PAUSEMENU\\RESTART_RING") },
		{ Hash("PAUSEMENU\\QUIT_GROUP"), Hash("PAUSEMENU\\QUIT_RING") }
	};

	const unsigned int kRestartLabel = 0x67DB6AF7;
	const unsigned int kRestartLabelBox = 0x4619E483;
	const unsigned int kRestartIcon = 0x310DBBC5;
	const unsigned int kRestartText = 0x1E932FAD; // "RESTART" and its price in rings

	// what the port does not have: the restart button for who has too few rings, "get more rings" and "more games"
	const unsigned int kLeftOut[] = { 0x5F330F01, 0x6BC04452, 0xAC63D67F };

	// The pages of the options.
	enum Page
	{
		Page_Audio,
		Page_Tilt,
		Page_Touch,
		Page_Settings, // of the way of steering in use
		Page_Count,
		Page_None = Page_Count
	};
	const int kTileCount = 3; // the first pages have a tile

	struct PageObjects
	{
		unsigned int m_scene;
		unsigned int m_group; // slides in from the right, off to the left
		unsigned int m_onStart;
		unsigned int m_onEnd;
		unsigned int m_button; // the button under the page's picture: the settings, back from them, the sound's reset
		unsigned int m_buttonGroup;
		unsigned int m_title; // the options outside the pause have a title on the page
		unsigned int m_allStar[2]; // the all star move's button and label: the port does it with the item button
	};

	const PageObjects kPages[Page_Count] = {
		{ Hash("AUDIO_OPTIONS"), Hash("AUDIO_OPTIONS\\CONTROLS_MENU"), Hash("ANIM_START"), Hash("ANIM_END"),
			0x3AD08FEB, 0x879EB774, Hash("AUDIO_OPTIONS\\TITLE_TEXT"), {} },
		{ Hash("CONTROLS_TILT"), Hash("CONTROLS_TILT\\MAINGROUP"), 0xC1E318E4, 0xA5815FB3,
			Hash("CONTROLS_TILT\\TOP_BUTTON"), Hash("CONTROLS_TILT\\TOP_BUTTON_GROUP"), Hash("CONTROLS_TILT\\TITLE_TEXT"),
			{ Hash("CONTROLS_TILT\\ALLSTAR"), 0x5BBB0B84 } },
		{ Hash("CONTROLS_OPTIONS"), Hash("CONTROLS_OPTIONS\\MAINGROUP"), 0x10144D3E, 0x3B96872F,
			Hash("CONTROLS_OPTIONS\\TOP_BUTTON"), Hash("CONTROLS_OPTIONS\\TOP_BUTTON_GROUP"), Hash("CONTROLS_OPTIONS\\TITLE_TEXT"),
			{ Hash("CONTROLS_OPTIONS\\ALLSTAR"), 0x30602BBB } },
		{ Hash("CONTROLS_MENU"), Hash("CONTROLS_MENU\\CONTROLS_MENU"), Hash("ANIM_START"), Hash("ANIM_END"),
			Hash("CONTROLS_MENU\\TOP_BUTTON"), Hash("CONTROLS_MENU\\TOP_BUTTON_GROUP"), Hash("CONTROLS_MENU\\TITLE_TEXT"), {} }
	};

	// The tiles under the pages. The scene has eight; a tile's place is its group's in every key frame.
	struct Tile
	{
		const char* m_icon;
		const char* m_text;
		float m_x;
	};

	const Tile kTiles[kTileCount] = {
		{ "MenuIcon_Audio.tga", "PAUSE_AUDIO", 307.2f },
		{ "MenuIcon_Tilt.tga", "PAUSE_TILT", 512.0f },
		{ "MenuIcon_Touch.tga", "PAUSE_TOUCH", 716.8f }
	};
	const int kSceneTiles = 8;
	const float kTileY = 595.0f;
	const unsigned int kTileSelected = 0x121342B7;
	const unsigned int kTileUnselected = 0x728350FD;

	// The sound page's rows: a bar with a handle.
	struct VolumeRow
	{
		unsigned int m_area; // the row's background
		void (PauseHandler::*m_change)(void*); // sets the sound's volume, with a test sound
		unsigned int PauseHandler::*m_volume;
		unsigned int cASNProfile::*m_saved;
	};

	const int kVolumeRows = 4;
	const VolumeRow kVolumes[kVolumeRows] = {
		{ 0x8B6ED4E9, &PauseHandler::ChangeSoundEffectVolume, &PauseHandler::m_soundEffectVolume, &cASNProfile::m_sFXVolume },
		{ 0xA82F9926, &PauseHandler::ChangeMusicVolume, &PauseHandler::m_musicVolume, &cASNProfile::m_musicVolume },
		{ 0xDAABA60F, &PauseHandler::ChangeVoiceVolume, &PauseHandler::m_voiceVolume, &cASNProfile::m_announcerVolume },
		{ 0xDAC37FDB, &PauseHandler::ChangeCrowdVolume, &PauseHandler::m_crowdVolume, &cASNProfile::m_audienceVolume }
	};
	const unsigned int kVolumeDefault = 75;
	const unsigned int kHandleFirst = 0x84968910; // the key frames of the handle at 0 and at 100
	const unsigned int kHandleLast = 0x4797C3B9;
	const unsigned int kBarFirst = 0x7B732764; // and of the bar
	const unsigned int kBarLast = 0x05D03F47;
	const float kHandleX = 513.5f; // the handle's middle at 0, and how far it goes
	const float kHandleWay = 389.5f;

	// The settings' rows with YES and NO.
	struct ToggleRow
	{
		unsigned int m_group;
		unsigned int m_yes;
		unsigned int m_no;
	};

	enum Toggle
	{
		Toggle_InvertFlight,
		Toggle_InvertStunts,
		Toggle_FlightAssist,
		Toggle_Count
	};

	const ToggleRow kToggles[Toggle_Count] = {
		{ 0x0C3467EF, 0xB1F4880D, 0xCAB493A1 },
		{ 0xEBDD0A3D, 0xD11A2E86, 0x29C0EB84 },
		{ 0x5E7B55AD, 0x43DDFCC5, 0x75191473 }
	};
	const unsigned int kToggleNo = 0x91A08944; // the key frames with NO and with YES in red
	const unsigned int kToggleYes = 0xBB9AFC3D;

	// and those with one of three choices between two arrows
	enum Choice
	{
		Choice_SteeringAssist,
		Choice_ButtonPosition,
		Choice_Count
	};
	const int kChoiceLast = 2;

	const char* const kChoiceTexts[Choice_Count][kChoiceLast + 1] = {
		{ "OFF", "LOW", "HIGH" },
		{ "LOW", "MEDIUM", "HIGH" }
	};
	const unsigned int kNextStart = 0xB2CFFEEE; // the key frames of a text making room for the next one, and for the one before
	const unsigned int kNextEnd = 0x87C12992;
	const unsigned int kPreviousStart = 0x768CB0BE;
	const unsigned int kPreviousEnd = 0x3194ED3B;

	// What a touch area is for: these and the number of the button, tile, row or choice.
	enum Area
	{
		Area_Button = 0x00,
		Area_Back = 0x10,
		Area_PageButton = 0x20,
		Area_Tile = 0x30,
		Area_Volume = 0x40,
		Area_Yes = 0x50,
		Area_No = 0x60,
		Area_Previous = 0x70,
		Area_Next = 0x80,
		Area_KindMask = 0xF0
	};

	enum State
	{
		State_Closed,
		State_MenuOn,       // the buttons are coming
		State_Menu,
		State_QuitQuestion,
		State_MenuOff,      // the buttons are going, for m_action
		State_Options,
		State_OptionsOff
	};

	unsigned int NumberedObject(const char* format, int number)
	{
		char name[64];
		sprintf_s(name, sizeof(name), format, number);
		return Hash(name);
	}

	void Play(unsigned int object, unsigned int from, unsigned int to, bool withChildren)
	{
		ToolSceneManager()->PlayObjectAnimByHash(object, from, to, PLAYBACK_LINEAR, withChildren);
	}

	void PlaySound(int sound)
	{
		cFrontEndScene::PlaySound(sound, OutputRouting_Main);
	}

	class Menu : public ITouchMenu
	{
	public:
		Menu() : m_state(State_Closed), m_pHandler(0), m_action(Button_Resume), m_page(Page_None), m_heldVolume(-1)
		{
			for (int row = 0; row < kVolumeRows; ++row)
			{
				m_volumeTexts[row] = 0;
			}
			m_pRestartText = 0;
		}

		void Open(PauseHandler* handler);
		void Update();
		void Close();
		void BackKey();

		virtual void TouchMenu_AreaPressed(unsigned int area) override;
		virtual void TouchMenu_AreaReleased(unsigned int area) override;
		virtual void TouchMenu_AreaReleasedOutside(unsigned int area) override;

		State m_state;

	private:
		User* GetUser() const
		{
			Racer* const racer = RaceHandler::GetCar(m_pHandler->m_racer);
			return racer != 0 ? racer->m_pUser : 0;
		}

		// the page of the way of steering in use
		Page GetControlPage() const
		{
			const User* const user = GetUser();
			return user != 0 && user->m_controlOptions.m_altControl == UserControlOptions::kAltControl_Tilt ? Page_Tilt : Page_Touch;
		}

		// the round buttons
		void OpenButtons();
		void ButtonReleased(Button button);
		void CloseButtons(Button action);
		void DoAction();
		void AskQuit();
		static void QuitAnswered(void* menu, int answer);

		// the options
		void OpenOptions();
		void CloseOptions();
		void ShowPage(Page page, bool back);
		void ShowTiles();
		void TileReleased(Page page);
		void PageButtonReleased();
		void BackReleased();
		bool IsSliding() const;

		// the sound page
		void ShowVolume(int row);
		void ChangeVolume(int row, unsigned int volume);
		void DragVolume();
		void SaveVolumes();

		// the settings page
		void ShowSettings();
		bool GetToggle(Toggle toggle) const;
		void SetToggle(Toggle toggle, bool on);
		int GetChoice(Choice choice) const;
		void StepChoice(Choice choice, int step);
		void ShowChoiceText(Choice choice, int text, int value);

		void UseTouch();
		void AddAreas();
		void AddArea(unsigned int object, unsigned int area);

		PauseHandler* m_pHandler;
		Button m_action;
		Page m_page;
		int m_heldVolume; // the row whose handle is held, or -1
		CSizedStringGen* m_volumeTexts[kVolumeRows];
		CSizedStringGen* m_pRestartText;
	};

	Menu s_menu;

	void Menu::Open(PauseHandler* handler)
	{
		m_pHandler = handler;
		MobilePauseScenes::Create(kBackerScene, PauseHandler::GetPauseRenderList());
		Play(kBackerGroup, kAnimOnStart, kAnimOnEnd, true);
		OpenButtons();
	}

	void Menu::OpenButtons()
	{
		MobilePauseScenes::Create(kMenuScene, PauseHandler::GetPauseRenderList());
		for (unsigned int object : kLeftOut)
		{
			ToolSceneManager()->HideObject(object, true);
		}
		const int mode = GetGameMode();
		if (mode == eGameMode_GrandPrix || mode == eGameMode_Online || mode == eGameMode_PartyPlay)
		{
			ToolSceneManager()->HideObject(kButtons[Button_Restart].m_group, true);
		}
		// "RESTART 200", with a ring: only the word
		const char* const priced = ToolSceneManager()->GetTextString(kMenuScene, kRestartText);
		if (m_pRestartText == 0)
		{
			m_pRestartText = new CSizedStringGen(64);
		}
		if (priced != 0)
		{
			const char* const space = strchr(priced, ' ');
			const size_t length = space != 0 ? static_cast<size_t>(space - priced) : strlen(priced);
			sprintf_s(m_pRestartText->m_pBuffer, m_pRestartText->m_uSize, "%.*s", static_cast<int>(length), priced);
			ToolSceneManager()->ChangeTextObjectString(kRestartLabel, m_pRestartText);
			// without the price's line the icon and the word go as low as on the button to resume
			MobilePauseScenes::Place(kRestartLabel, 4.5f, 51.0f);
			MobilePauseScenes::Place(kRestartIcon, -72.0f, -115.0f);
			// "RECOMMENCER" is wider than the box
			MobilePauseScenes::WidenTextBox(kRestartLabel, kRestartLabelBox, 190.0f);
		}
		Play(kMenuGroup, kAnimOnStart, kAnimOnEnd, true);
		m_state = State_MenuOn;
	}

	void Menu::ButtonReleased(Button button)
	{
		PlaySound(cFrontEndScene::kSound_Select);
		if (button == Button_Quit)
		{
			AskQuit();
		}
		else
		{
			CloseButtons(button);
		}
	}

	void Menu::AskQuit()
	{
		const unsigned int question = Hash("kQUIT");
		PopUpManager* const popUps = PopUpManager::ms_pSE_RTTI_SINGLETON;
		popUps->PostOpenRequest(question, QuitAnswered, this, RaceHandler::GetCar(m_pHandler->m_racer)->m_control, 0, 0, -1, 0);
		popUps->SetBackIndex(question, 0);
		m_state = State_QuitQuestion;
	}

	void Menu::QuitAnswered(void* menu, int answer)
	{
		Menu* const self = static_cast<Menu*>(menu);
		if (self->m_state != State_QuitQuestion)
		{
			return;
		}
		self->m_state = State_Menu;
		if (answer == 1)
		{
			self->CloseButtons(Button_Quit);
		}
		else
		{
			self->UseTouch();
		}
	}

	void Menu::CloseButtons(Button action)
	{
		PlaySound(cFrontEndScene::kSound_LargePaneOff);
		if (action != Button_Options)
		{
			Play(kBackerGroup, kAnimOffStart, kAnimOffEnd, true);
		}
		Play(kMenuGroup, kAnimOffStart, kAnimOffEnd, false);
		Play(kButtons[action].m_group, kPressStart, kPressEnd, true);
		m_action = action;
		m_state = State_MenuOff;
	}

	void Menu::DoAction()
	{
		PauseHandler* const handler = m_pHandler;
		switch (m_action)
		{
		case Button_Options:
			MobilePauseScenes::Kill(kMenuScene);
			OpenOptions();
			break;
		case Button_Restart:
			handler->EndPauseImmediately(0, 1);
			RaceHandler::RestartRace();
			break;
		case Button_Quit:
			handler->QuitRace(0);
			break;
		default:
			handler->EndPauseImmediately(1, 1);
			break;
		}
	}

	void Menu::OpenOptions()
	{
		const unsigned int renderList = PauseHandler::GetPauseRenderList();
		MobilePauseScenes::Create(kTilesScene, renderList);
		MobilePauseScenes::Create(kBackScene, renderList);
		for (const PageObjects& page : kPages)
		{
			MobilePauseScenes::Create(page.m_scene, renderList);
			ToolSceneManager()->HideObject(page.m_title, true);
			ToolSceneManager()->HideObject(page.m_allStar[0], true);
			ToolSceneManager()->HideObject(page.m_allStar[1], true);
		}
		ToolSceneManager()->HideObject(0xA4A68C59, true); // the settings' "SELECT" button, for a game pad

		for (int row = 0; row < kVolumeRows; ++row)
		{
			m_pHandler->*kVolumes[row].m_volume = g_ASNProfile != 0 ? g_ASNProfile->*kVolumes[row].m_saved : kVolumeDefault;
			if (m_volumeTexts[row] == 0)
			{
				m_volumeTexts[row] = new CSizedStringGen(8);
			}
			ToolSceneManager()->ChangeTextObjectString(NumberedObject("AUDIO_OPTIONS\\PERCENTSHUT_0%d", row + 1), m_volumeTexts[row]);
			ShowVolume(row);
		}

		Play(kBarGroup, kAnimOnStart, kAnimOnEnd, true);
		Play(kBackGroup, Hash("OFF"), Hash("ON"), false);
		m_state = State_Options;
		m_page = Page_None;
		ShowPage(GetControlPage(), false);
	}

	void Menu::CloseOptions()
	{
		SaveVolumes();
		PlaySound(cFrontEndScene::kSound_LargePaneOff);
		Play(kPages[m_page].m_group, kAnimOffStart, kAnimOffEnd, false);
		Play(kBackGroup, kAnimOffStart, kAnimOffEnd, false);
		Play(kBarGroup, kAnimOnEnd, kAnimOnStart, true);
		Play(kBackerGroup, kAnimOffStart, kAnimOffEnd, true);
		for (int tile = 0; tile < kTileCount; ++tile)
		{
			ToolSceneManager()->HideObject(NumberedObject("IN_GAME_MENUBAR\\GROUP_%d", tile), true);
		}
		m_state = State_OptionsOff;
	}

	// The page in use slides off and another one in; back (from the settings) the other way.
	void Menu::ShowPage(Page page, bool back)
	{
		if (m_page != Page_None)
		{
			Play(kPages[m_page].m_group, back ? Hash("BACK_START") : kAnimOffStart, back ? Hash("BACK_END") : kAnimOffEnd, false);
		}
		if (page == Page_Settings)
		{
			ShowSettings();
		}
		const PageObjects& objects = kPages[page];
		Play(objects.m_buttonGroup, kPressStart, kPressStart, true);
		Play(objects.m_group, back ? kAnimOffEnd : objects.m_onStart, back ? kAnimOffStart : objects.m_onEnd, false);
		PlaySound(cFrontEndScene::kSound_SmallPaneOn);
		m_page = page;
		ShowTiles();
		UseTouch();
	}

	void Menu::ShowTiles()
	{
		const Page inUse = GetControlPage();
		const Page selected = m_page == Page_Settings ? inUse : m_page;
		for (int tile = 0; tile < kSceneTiles; ++tile)
		{
			const unsigned int group = NumberedObject("IN_GAME_MENUBAR\\GROUP_%d", tile);
			if (tile >= kTileCount)
			{
				ToolSceneManager()->HideObject(group, true);
				continue;
			}
			MobilePauseScenes::Place(group, kTiles[tile].m_x, kTileY);
			const unsigned int look = tile == selected ? kTileSelected : kTileUnselected;
			Play(group, look, look, true);
			ToolSceneManager()->SetNewTexture(NumberedObject("IN_GAME_MENUBAR\\FULL_SIZE_TEXTURE_%d", tile), Hash(kTiles[tile].m_icon));
			ToolSceneManager()->ChangeTextObjectString(NumberedObject("IN_GAME_MENUBAR\\TEXT_%d", tile), Hash(kTiles[tile].m_text));
			ToolSceneManager()->HideObject(NumberedObject("IN_GAME_MENUBAR\\DIFF_COMPLETE_%d", tile), true);
			const unsigned int tick = NumberedObject("IN_GAME_MENUBAR\\SELECTED_ICON_%d", tile);
			if (tile == inUse)
			{
				ToolSceneManager()->ShowObject(tick, true);
			}
			else
			{
				ToolSceneManager()->HideObject(tick, true);
			}
		}
	}

	// A tile of a way of steering switches to it at once.
	void Menu::TileReleased(Page page)
	{
		if (page == m_page)
		{
			return;
		}
		PlaySound(cFrontEndScene::kSound_Navigate);
		User* const user = GetUser();
		if (page != Page_Audio && user != 0)
		{
			const bool tilt = page == Page_Tilt;
			user->m_controlOptions.m_altControl = tilt ? UserControlOptions::kAltControl_Tilt : UserControlOptions::kAltControl_Touch;
			user->m_controlOptions.m_tiltOn = tilt;
		}
		ShowPage(page, false);
	}

	void Menu::PageButtonReleased()
	{
		PlaySound(cFrontEndScene::kSound_Select);
		if (m_page == Page_Audio)
		{
			Play(kPages[Page_Audio].m_buttonGroup, kPressEnd, kPressStart, true);
			for (int row = 0; row < kVolumeRows; ++row)
			{
				ChangeVolume(row, kVolumeDefault);
			}
		}
		else if (m_page == Page_Settings)
		{
			BackReleased();
		}
		else
		{
			ShowPage(Page_Settings, false);
		}
	}

	// From the settings back to their page; from the other pages back to the race.
	void Menu::BackReleased()
	{
		if (m_page != Page_Settings)
		{
			CloseOptions();
			return;
		}
		ShowPage(GetControlPage(), true);
	}

	void Menu::BackKey()
	{
		if (m_state == State_Menu)
		{
			ButtonReleased(Button_Resume);
		}
		else if (m_state == State_QuitQuestion)
		{
			PopUpManager::ms_pSE_RTTI_SINGLETON->PostCloseRequest(Hash("kQUIT"));
			QuitAnswered(this, 0);
		}
		else if (m_state == State_Options && !IsSliding())
		{
			PlaySound(cFrontEndScene::kSound_Select);
			BackReleased();
		}
	}

	bool Menu::IsSliding() const
	{
		SceneManager* const scenes = ToolSceneManager();
		for (const PageObjects& page : kPages)
		{
			if (!scenes->IsObjectAnimFinished(page.m_group))
			{
				return true;
			}
		}
		return !scenes->IsObjectAnimFinished(kBackGroup) || !scenes->IsObjectAnimFinished(kBarGroup);
	}

	void Menu::ShowVolume(int row)
	{
		const unsigned int volume = m_pHandler->*kVolumes[row].m_volume;
		const float share = static_cast<float>(volume) / 100.0f;
		SceneManager* const scenes = ToolSceneManager();
		scenes->SetObjectKeyframeByHash(NumberedObject("AUDIO_OPTIONS\\SHUTTLE_0%d", row + 1), kHandleFirst, kHandleLast, share, false);
		scenes->SetObjectKeyframeByHash(NumberedObject("AUDIO_OPTIONS\\PERCENT_0%d", row + 1), kBarFirst, kBarLast, share, true);
		sprintf_s(m_volumeTexts[row]->m_pBuffer, m_volumeTexts[row]->m_uSize, "%u", volume);
	}

	void Menu::ChangeVolume(int row, unsigned int volume)
	{
		if (m_pHandler->*kVolumes[row].m_volume != volume)
		{
			(m_pHandler->*kVolumes[row].m_change)(&volume);
			ShowVolume(row);
		}
	}

	// the held handle follows the finger
	void Menu::DragVolume()
	{
		const SlSingleTouchTracker* const finger = cFrontEndManager::ms_pSE_RTTI_SINGLETON->m_pTouchHelperPtr->m_pTracker;
		float x = static_cast<float>(finger->m_x) / 1000.0f;
		float y = static_cast<float>(finger->m_y) / 1000.0f;
		SiffScreenFit::PointFromScreen(&x, &y);
		const float share = (MobilePauseScenes::FromAreaX(x) - kHandleX) / kHandleWay;
		const float inside = share < 0.0f ? 0.0f : (share > 1.0f ? 1.0f : share);
		ChangeVolume(m_heldVolume, static_cast<unsigned int>(inside * 100.0f + 0.5f));
	}

	void Menu::SaveVolumes()
	{
		if (g_ASNProfile == 0)
		{
			return;
		}
		for (const VolumeRow& row : kVolumes)
		{
			g_ASNProfile->*row.m_saved = m_pHandler->*row.m_volume;
		}
	}

	void Menu::ShowSettings()
	{
		const bool tilt = GetControlPage() == Page_Tilt;
		SceneManager* const scenes = ToolSceneManager();
		// (the buttons' height is a setting for tilting only)
		scenes->SetToKeyframe(Hash("CONTROLS_MENU\\OPTION_BARS"), tilt ? Hash("5_OPTIONS") : Hash("4_OPTIONS"), true);
		scenes->SetNewTexture(Hash("CONTROLS_MENU\\INFO_ICON"), Hash(kTiles[tilt ? Page_Tilt : Page_Touch].m_icon));
		for (int toggle = 0; toggle < Toggle_Count; ++toggle)
		{
			scenes->SetToKeyframe(kToggles[toggle].m_group, GetToggle(static_cast<Toggle>(toggle)) ? kToggleYes : kToggleNo, true);
		}
		for (int choice = 0; choice < Choice_Count; ++choice)
		{
			ShowChoiceText(static_cast<Choice>(choice), 1, GetChoice(static_cast<Choice>(choice)));
		}
	}

	// The rows' meaning is the iOS version's. (m_invertFlight 0 is YES, there and in the Windows version; m_invertStunts 0 is
	// NO, where the Windows version said ON for the same stunts.)
	bool Menu::GetToggle(Toggle toggle) const
	{
		const User* const user = GetUser();
		if (user == 0)
		{
			return false;
		}
		const UserControlOptions& options = user->m_controlOptions;
		switch (toggle)
		{
		case Toggle_InvertFlight:
			return options.m_invertFlight == 0;
		case Toggle_InvertStunts:
			return options.m_invertStunts != 0;
		default:
			return options.m_flightAssist != 0;
		}
	}

	void Menu::SetToggle(Toggle toggle, bool on)
	{
		User* const user = GetUser();
		if (user == 0 || GetToggle(toggle) == on)
		{
			return;
		}
		UserControlOptions& options = user->m_controlOptions;
		switch (toggle)
		{
		case Toggle_InvertFlight:
			options.m_invertFlight = !on;
			break;
		case Toggle_InvertStunts:
			options.m_invertStunts = on;
			break;
		default:
			options.m_flightAssist = on;
			break;
		}
		PlaySound(cFrontEndScene::kSound_Navigate);
		Play(kToggles[toggle].m_group, on ? kToggleNo : kToggleYes, on ? kToggleYes : kToggleNo, true);
	}

	// (the buttons' height counts down in the Windows version: 0 is high, 2 is low)
	int Menu::GetChoice(Choice choice) const
	{
		const User* const user = GetUser();
		if (user == 0)
		{
			return 0;
		}
		const UserControlOptions& options = user->m_controlOptions;
		return choice == Choice_SteeringAssist ? static_cast<int>(options.m_pilotAid) : kChoiceLast - static_cast<int>(options.m_buttonPosition);
	}

	// The row has two texts: the shown one goes to the side and fades, the new one comes from the other side.
	void Menu::StepChoice(Choice choice, int step)
	{
		User* const user = GetUser();
		const int shown = GetChoice(choice);
		const int wanted = shown + step;
		if (user == 0 || wanted < 0 || wanted > kChoiceLast)
		{
			return;
		}
		if (choice == Choice_SteeringAssist)
		{
			user->m_controlOptions.m_pilotAid = wanted;
		}
		else
		{
			user->m_controlOptions.m_buttonPosition = kChoiceLast - wanted;
		}
		PlaySound(cFrontEndScene::kSound_Navigate);
		ShowChoiceText(choice, 1, shown);
		ShowChoiceText(choice, 2, wanted);
		Play(NumberedObject("CONTROLS_MENU\\TOGGLE_TEXT_GROUP_%d", choice + 1), step > 0 ? kNextStart : kPreviousStart, step > 0 ? kNextEnd : kPreviousEnd, true);
	}

	void Menu::ShowChoiceText(Choice choice, int text, int value)
	{
		char name[64];
		sprintf_s(name, sizeof(name), "CONTROLS_MENU\\TEXT_TOGGLE_%d_%d", text, choice + 1);
		ToolSceneManager()->ChangeTextObjectString(Hash(name), Hash(kChoiceTexts[choice][value]));
	}

	void Menu::AddArea(unsigned int object, unsigned int area)
	{
		cFrontEndManager::ms_pSE_RTTI_SINGLETON->m_pTouchAreaList->AddArea(object, area, ::cTouchMenuArea::AreaType_Touch, TouchArea::kFlag_WhileShown);
	}

	void Menu::AddAreas()
	{
		if (m_state != State_Options)
		{
			for (int button = 0; button < Button_Count; ++button)
			{
				AddArea(kButtons[button].m_ring, Area_Button + button);
			}
			return;
		}
		AddArea(kBackArea, Area_Back);
		AddArea(kPages[m_page].m_button, Area_PageButton);
		for (int tile = 0; tile < kTileCount; ++tile)
		{
			AddArea(NumberedObject("IN_GAME_MENUBAR\\TILE_%d", tile), Area_Tile + tile);
		}
		if (m_page == Page_Audio)
		{
			for (int row = 0; row < kVolumeRows; ++row)
			{
				AddArea(kVolumes[row].m_area, Area_Volume + row);
			}
		}
		else if (m_page == Page_Settings)
		{
			for (int toggle = 0; toggle < Toggle_Count; ++toggle)
			{
				AddArea(kToggles[toggle].m_yes, Area_Yes + toggle);
				AddArea(kToggles[toggle].m_no, Area_No + toggle);
			}
			const int choices = GetControlPage() == Page_Tilt ? Choice_Count : Choice_ButtonPosition;
			for (int choice = 0; choice < choices; ++choice)
			{
				AddArea(NumberedObject("CONTROLS_MENU\\BUTTON_LEFT_POINTERAREA_%d", choice + 1), Area_Previous + choice);
				AddArea(NumberedObject("CONTROLS_MENU\\BUTTON_RIGHT_POINTERAREA_%d", choice + 1), Area_Next + choice);
			}
		}
	}

	void Menu::UseTouch()
	{
		cFrontEndManager* const frontEnd = cFrontEndManager::ms_pSE_RTTI_SINGLETON;
		frontEnd->m_pTouchAreaList->Clear();
		AddAreas();
		frontEnd->m_pTouchHelperPtr->SetDefaultPadAndTracker();
		frontEnd->m_pTouchHelperPtr->m_pListener = this;
		frontEnd->m_pTouchHelperPtr->Start();
	}

	void Menu::TouchMenu_AreaPressed(unsigned int area)
	{
		if (m_state != State_Options || IsSliding())
		{
			return;
		}
		const int number = area & ~Area_KindMask;
		switch (area & Area_KindMask)
		{
		case Area_Back:
			PlaySound(cFrontEndScene::kSound_Select);
			Play(kBackPressGroup, kPressStart, kPressEnd, true);
			break;
		case Area_PageButton:
			Play(kPages[m_page].m_buttonGroup, kPressStart, kPressEnd, true);
			break;
		case Area_Volume:
			Play(NumberedObject("AUDIO_OPTIONS\\SHUTTLE_BUTTON_GROUP_%d", number + 1), kPressStart, kPressEnd, true);
			m_heldVolume = number;
			break;
		case Area_Previous:
			Play(NumberedObject("CONTROLS_MENU\\LEFT_TOGGLE_BUTTON_%d", number + 1), kPressStart, kPressEnd, true);
			break;
		case Area_Next:
			Play(NumberedObject("CONTROLS_MENU\\RIGHT_TOGGLE_BUTTON_%d", number + 1), kPressStart, kPressEnd, true);
			break;
		}
	}

	// the end of a press, on the area or beside it: the button's own colour again
	void Menu::TouchMenu_AreaReleasedOutside(unsigned int area)
	{
		if (m_state != State_Options)
		{
			return;
		}
		const int number = area & ~Area_KindMask;
		switch (area & Area_KindMask)
		{
		case Area_PageButton:
			Play(kPages[m_page].m_buttonGroup, kPressEnd, kPressStart, true);
			break;
		case Area_Volume:
			if (m_heldVolume == number)
			{
				Play(NumberedObject("AUDIO_OPTIONS\\SHUTTLE_BUTTON_GROUP_%d", number + 1), kPressEnd, kPressStart, true);
				m_heldVolume = -1;
			}
			break;
		case Area_Previous:
			Play(NumberedObject("CONTROLS_MENU\\LEFT_TOGGLE_BUTTON_%d", number + 1), kPressEnd, kPressStart, true);
			break;
		case Area_Next:
			Play(NumberedObject("CONTROLS_MENU\\RIGHT_TOGGLE_BUTTON_%d", number + 1), kPressEnd, kPressStart, true);
			break;
		}
	}

	void Menu::TouchMenu_AreaReleased(unsigned int area)
	{
		const int number = area & ~Area_KindMask;
		const unsigned int kind = area & Area_KindMask;
		if (m_state == State_Menu && kind == Area_Button)
		{
			ButtonReleased(static_cast<Button>(number));
			return;
		}
		if (m_state != State_Options)
		{
			return;
		}
		if (IsSliding() && kind != Area_Volume)
		{
			return;
		}
		switch (kind)
		{
		case Area_Back:
			BackReleased();
			break;
		case Area_PageButton:
			PageButtonReleased();
			break;
		case Area_Tile:
			TileReleased(static_cast<Page>(number));
			break;
		case Area_Yes:
			SetToggle(static_cast<Toggle>(number), true);
			break;
		case Area_No:
			SetToggle(static_cast<Toggle>(number), false);
			break;
		case Area_Previous:
			StepChoice(static_cast<Choice>(number), -1);
			TouchMenu_AreaReleasedOutside(area);
			break;
		case Area_Next:
			StepChoice(static_cast<Choice>(number), 1);
			TouchMenu_AreaReleasedOutside(area);
			break;
		default:
			TouchMenu_AreaReleasedOutside(area);
			break;
		}
	}

	void Menu::Update()
	{
		cFrontEndManager* const frontEnd = cFrontEndManager::ms_pSE_RTTI_SINGLETON;
		const Racer* const racer = RaceHandler::GetCar(m_pHandler->m_racer);
		const unsigned int buttons = racer != 0 ? frontEnd->GetControllerState(static_cast<unsigned int>(racer->m_control)) : 0;
		const bool back = (buttons & (cFrontEndManager::Button_Start | cFrontEndManager::Button_Cancel)) != 0; // the device's back key
		switch (m_state)
		{
		case State_MenuOn:
			if (ToolSceneManager()->IsObjectAnimFinished(kMenuGroup))
			{
				m_state = State_Menu;
				UseTouch();
			}
			break;
		case State_Menu:
			frontEnd->m_pTouchHelperPtr->Update(false);
			if (back && m_state == State_Menu)
			{
				ButtonReleased(Button_Resume);
			}
			break;
		case State_MenuOff:
			if (ToolSceneManager()->IsObjectAnimFinished(kMenuGroup))
			{
				DoAction();
			}
			break;
		case State_Options:
			frontEnd->m_pTouchHelperPtr->Update(false);
			if (m_heldVolume >= 0)
			{
				DragVolume();
			}
			if (back && m_state == State_Options && !IsSliding())
			{
				PlaySound(cFrontEndScene::kSound_Select);
				BackReleased();
			}
			break;
		case State_OptionsOff:
			if (!IsSliding())
			{
				m_pHandler->EndPauseImmediately(1, 1);
			}
			break;
		default:
			break;
		}
	}

	void Menu::Close()
	{
		if (m_state == State_Closed)
		{
			return;
		}
		if (m_state == State_Options)
		{
			SaveVolumes();
		}
		m_state = State_Closed;
		m_heldVolume = -1;
		cFrontEndManager* const frontEnd = cFrontEndManager::ms_pSE_RTTI_SINGLETON;
		if (frontEnd->m_pTouchHelperPtr->m_pListener == this)
		{
			frontEnd->m_pTouchHelperPtr->m_pListener = 0;
			frontEnd->m_pTouchAreaList->Clear();
		}
		MobilePauseScenes::Kill(kMenuScene);
		MobilePauseScenes::Kill(kBackerScene);
		MobilePauseScenes::Kill(kTilesScene);
		MobilePauseScenes::Kill(kBackScene);
		for (const PageObjects& page : kPages)
		{
			MobilePauseScenes::Kill(page.m_scene);
		}
	}
}

namespace MobilePauseMenu
{
	bool IsWanted(int racerIndex)
	{
		if (!TouchMode::IsMobile() || RaceHandler::GetNumLocalHumanRacers() != 1)
		{
			return false;
		}
		const Racer* const racer = RaceHandler::GetCar(racerIndex);
		if (racer == 0 || racer->m_pUser == 0 || racer->m_pUser->m_controlOptions.GetActiveAltControl() == UserControlOptions::kAltControl_Pad)
		{
			return false;
		}
		return MobilePauseScenes::Load();
	}

	void Prepare()
	{
		if (TouchMode::IsMobile())
		{
			MobilePauseScenes::Load();
		}
	}

	void Open(PauseHandler* handler)
	{
		s_menu.Open(handler);
	}

	bool IsOpen()
	{
		return s_menu.m_state != State_Closed;
	}

	void Update()
	{
		s_menu.Update();
	}

	void Back()
	{
		s_menu.BackKey();
	}

	void Close()
	{
		s_menu.Close();
	}
}
#endif
