// The game's side of the app's device test (host/app/device_test.cpp has the rest, and says when): it holds the world
// still, takes over the settings of the next picture level, and lets the world go again. Also the still race under the
// app's screen in which the player moves the touch buttons (ButtonEditor.java).
#include "HeldWorld.h"
#include "ParityTest.h"
#include "SeCore/Common/SeTickRate.h"

extern "C" int h_TestAfterUpdate(); // true: the world is to be held from now on
extern "C" int h_TestHolds();
extern "C" int h_EditsButtons();
extern "C" int h_TestNewLevel(); // true: the environment has the settings of another level

void PcGameSettings_ApplyPictureAgain(); // PcGameSettings.cpp

namespace
{
	const unsigned int kRacing = 2;       // SeTickRate::g_statRace from the start of the race on
	const unsigned int kUntilStill = 150; // updates, by when the "GO" has gone and the buttons have come in

	bool s_isHeld;
	unsigned int s_updatesRaced;

	// The race under the buttons that the player moves: it doesn't go on again.
	bool ButtonEditor_HoldsWorld()
	{
		return s_updatesRaced >= kUntilStill && h_EditsButtons() != 0;
	}
} // namespace

void HeldWorld_AfterUpdate()
{
	ParityTest_AfterUpdate();
	s_updatesRaced += SeTickRate::g_statRace >= kRacing ? 1 : 0;
	if (SeTickRate::g_statRace >= kRacing && h_TestAfterUpdate() != 0)
	{
		s_isHeld = true;
	}
}

bool HeldWorld_IsHeld()
{
	return s_isHeld || ParityTest_HoldsWorld() || ButtonEditor_HoldsWorld();
}

void HeldWorld_BeforeFrame()
{
	ParityTest_BeforeFrame();
	if (h_TestNewLevel() != 0)
	{
		PcGameSettings_ApplyPictureAgain();
	}
	s_isHeld = s_isHeld && h_TestHolds() != 0;
}
