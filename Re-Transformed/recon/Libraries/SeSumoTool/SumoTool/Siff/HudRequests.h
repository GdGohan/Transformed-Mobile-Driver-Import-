#pragma once
// Not in the original: what the game last asked of each part of the race HUD. The Android version has two race HUDs with parts
// of the same names (HudOverlay.h), and goes from one to the other in the middle of a race. The new one's parts then get the
// same requests, in the same order; also those that the old one did not have.
#include "PLAYBACKTYPE.h"
#include <vector>

class CStringGenerator;
namespace Siff { namespace Object { struct Header; struct TableEntry; } }

namespace HudRequests
{
	// the Windows version's race HUD came in: its parts are the ones looked after, until it goes (0)
	void SetHud(const Siff::Object::Header* library);
	// the HUD starts anew
	void Clear();

	void NotePlay(unsigned int part, unsigned int from, unsigned int to, unsigned int next, PLAYBACKTYPE type, int loops, bool children);
	void NoteHold(unsigned int part, unsigned int from, unsigned int to, float share, bool children);
	void NoteShown(unsigned int part, bool shown, bool children);
	void NoteText(unsigned int part, unsigned int text, unsigned int scene);  // scene 0: the part's own
	void NoteText(unsigned int part, CStringGenerator* generator);
	void NotePicture(unsigned int part, unsigned int picture, unsigned int scene);

	// while there is one, nothing is noted: for what is asked of one of the two HUDs only
	class Unnoted
	{
	public:
		Unnoted();
		~Unnoted();
	};

	// the state of a scene's parts, taken before the scene goes and given to the one that comes in its place
	class KeptScene
	{
	public:
		explicit KeptScene(unsigned int scene);
		void GiveBack() const;

	private:
		struct Part;
		std::vector<Part> m_parts;  // in the order of their names
		const Part* Find(unsigned int name) const;
		void Repeat() const;

	public:
		~KeptScene();
	};
}
