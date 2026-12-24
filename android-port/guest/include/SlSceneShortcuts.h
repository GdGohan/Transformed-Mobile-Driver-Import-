// Not in the original: the ways in which the port draws a frame with less work than the PC version does, and a switch
// that leaves each of them out again. With all of them left out a frame is drawn as the PC version draws it. That is
// how the two are compared: every shortcut has to give the same picture (guest/src/test/ParityTest.cpp, dev/parity.py).
#pragma once

namespace SlSceneShortcut
{
	enum Which : unsigned int
	{
		kLightInOnePass = 1u << 0,      // guest/src/scene/SlSceneOnePass.cpp
		kSceneCopiedWhenRead = 1u << 1, // guest/src/scene/SlSceneLazyCopy.cpp
		kQuickOcclusion = 1u << 2,      // guest/src/scene/SlSceneOcclusion.cpp
		kQuickToneStep = 1u << 3,       // SlSceneTonalBloomColourGradingTask.cpp: QUICK
		kFourTexelsARead = 1u << 4,     // SlScenePSSMMaskTask.cpp: FOUR
		kTargetsCleared = 1u << 5,      // a target cleared where all of it is about to be drawn over
		kPassesJoined = 1u << 6,        // a depth target given to a pass that doesn't use it, so that it joins the next
		kAll = (1u << 7) - 1
	};

	// False: a test has asked for the original's way.
	bool IsTaken(Which which);

	// For the tests: these are left out of the frames drawn from now on (a sum of Which).
	void LeaveOut(unsigned int which);

	// What is left out now.
	unsigned int LeftOut();
} // namespace SlSceneShortcut
