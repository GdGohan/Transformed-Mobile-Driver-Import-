#pragma once
// Not in the original: the menus on a screen of another shape than 16:9 (SiffScreenFit.h), for the Android version. They are
// made for 16:9, where things wait just off the screen and slide in over its edge. On a wider screen that edge is somewhere
// in the picture, so as a file comes in its key frames are changed:
//   - what waits beside the 16:9 area waits beside the screen;
//   - what belongs at the screen's side (the table in ScreenEdges.cpp) goes there.
// The race HUD has this in its own way (HudOverlay.h).
class CObjectEntry;
class SiffLoadSet;
namespace Siff { namespace Object { struct Header; } }

namespace ScreenEdges
{
	struct Offset
	{
		float m_x;
		float m_y;
	};

	// a load set got an object library, its key frames before it; scale: how large its scenes come on the 16:9 area
	void ObjectsLoaded(const Siff::Object::Header* library, SiffLoadSet* loadSet, float scale);
	// how far an object is now from where it was made to be at rest, with the groups around it, in the 16:9 area's units:
	// whether it is one of the things to hide beside the area is told by that place (ST_EmRenderer.cpp)
	Offset FromRest(const CObjectEntry* object);
	// an object with this name was made: it keeps its place in the table
	void SetSide(CObjectEntry* object, unsigned int id);
}
