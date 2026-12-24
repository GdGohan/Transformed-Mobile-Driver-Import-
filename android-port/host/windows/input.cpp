// What the player presses: fingers, keys and pads, as Windows tells a game about them.
//
// The app calls HostTouch, HostKey and HostPad (GameActivity, through app/game_screen.cpp). Fingers reach the game as a
// message with a handle, with which it fetches them; the keys and pads it reads itself, each frame.
#include "run.h"
#include "user.h"
#include <algorithm>
#include <stdlib.h>

namespace
{
	const u32 kDeviceChange = 0x219, kDevicesChanged = 7; // WM_DEVICECHANGE, DBT_DEVNODES_CHANGED
	const u32 kTouch = 0x240;                             // WM_TOUCH

	// ---- fingers

	const int kMostFingers = 10;

	// TOUCHINPUT
	struct Finger
	{
		i32 x, y; // in hundredths of a pixel
		u32 source, id, flags, mask, time, extra, width, height;
	};

	static_assert(sizeof(Finger) == 40, "as the game has it");

	struct Fingers
	{
		int count;
		Finger fingers[kMostFingers];
	};

	// The last changes, one after the other in a ring: long enough for the game to fetch each in time. A handle tells
	// the place in the ring.
	const u32 kKeptChanges = 64;
	const u32 kFirstTouchHandle = 0x30000, kTouchHandleStep = 16;
	Fingers g_changes[kKeptChanges];
	u32 g_nextChange;

	int U_GetTouchInputInfo(u32 handle, u32 count, Finger* out, i32)
	{
		std::lock_guard<std::mutex> hold(g_userLock);
		const Fingers& change = g_changes[handle / kTouchHandleStep % kKeptChanges];
		if (handle < kFirstTouchHandle || int(count) > change.count)
		{
			return 0;
		}
		memcpy(out, change.fingers, count * sizeof(Finger));
		return 1;
	}

	int U_CloseTouchInputHandle()
	{
		return 1;
	}

	int U_RegisterTouchWindow()
	{
		return 1;
	}

	// ---- keys

	const int kKeys = 256;
	const u8 kDown = 0x80;
	u8 g_keys[kKeys]; // by DirectInput's number

	void h_KeyState(u8* out)
	{
		std::lock_guard<std::mutex> hold(g_userLock);
		memcpy(out, g_keys, sizeof g_keys);
	}

	// ---- pads

	const int kPads = 4;
	const u32 kNoSuchPad = 1167; // ERROR_DEVICE_NOT_CONNECTED

	// XINPUT_STATE
	struct PadState
	{
		u32 packet; // goes up with every change
		u16 buttons;
		u8 leftTrigger, rightTrigger;
		int16_t leftX, leftY, rightX, rightY;
	};

	static_assert(sizeof(PadState) == 16, "as the game has it");

	struct Pad
	{
		PadState state;
		bool isThere;
		u16 pressed; // since the game last read it: also what went down and up again in between
	};

	Pad g_pads[kPads];

	u32 U_XInputGetState(u32 number, PadState* out)
	{
		static u32 asked; // a bit for each pad
		if (number < kPads && !(asked >> number & 1))
		{
			asked |= 1u << number;
			Log("pad %u is read", number);
		}
		std::lock_guard<std::mutex> hold(g_userLock);
		if (number >= kPads || !g_pads[number].isThere)
		{
			return kNoSuchPad;
		}
		Pad& pad = g_pads[number];
		*out = pad.state;
		out->buttons |= pad.pressed;
		pad.pressed = 0;
		return 0;
	}

	// (the pad's motors: not used)
	u32 U_XInputSetState(u32 number, void*)
	{
		return number < kPads && g_pads[number].isThere ? 0 : kNoSuchPad;
	}

	int h_PadThere(u32 number)
	{
		std::lock_guard<std::mutex> hold(g_userLock);
		return number < kPads && g_pads[number].isThere;
	}

	int16_t StickValue(float part)
	{
		return int16_t(part < -1 ? -32767 : part > 1 ? 32767 : part * 32767);
	}

	u8 TriggerValue(float part)
	{
		return u8(part < 0 ? 0 : part > 1 ? 255 : part * 255);
	}

	const Export input[] = {
		USER_EXPORT(GetTouchInputInfo),
		USER_EXPORT(CloseTouchInputHandle),
		USER_EXPORT(RegisterTouchWindow),
		{"_h_KeyState", (void*)&h_KeyState},
		USER_EXPORT(XInputGetState),
		USER_EXPORT(XInputSetState),
		{"_h_PadThere", (void*)&h_PadThere},
	};
	EXPORTS(input);
} // namespace

void HostTouch(const int* idXYFlags, int count)
{
	count = std::min(count, kMostFingers);
	u32 handle;
	{
		std::lock_guard<std::mutex> hold(g_userLock);
		const u32 place = g_nextChange++ % kKeptChanges;
		Fingers& change = g_changes[place];
		change.count = count;
		for (int i = 0; i < count; ++i)
		{
			const int* const values = idXYFlags + i * 4;
			Finger& finger = change.fingers[i];
			finger = {};
			finger.id = u32(values[0]);
			finger.x = values[1] * 100;
			finger.y = values[2] * 100;
			finger.source = 1;
			finger.flags = u32(values[3]);
			finger.time = MessageTime();
		}
		handle = kFirstTouchHandle + place * kTouchHandleStep;
	}
	HostPostMessage(kTouch, u32(count), i32(handle));
}

void HostKey(int scanCode, bool isDown)
{
	std::lock_guard<std::mutex> hold(g_userLock);
	g_keys[scanCode & (kKeys - 1)] = isDown ? kDown : 0;
}

void HostPad(int number, int buttons, const float* triggersAndSticks)
{
	if (number < 0 || number >= kPads)
	{
		return;
	}
	const bool isThere = buttons >= 0;
	bool wasThere;
	{
		std::lock_guard<std::mutex> hold(g_userLock);
		wasThere = g_pads[number].isThere;
		g_pads[number].isThere = isThere;
	}
	if (wasThere != isThere)
	{
		Log("pad %d %s", number, isThere ? "there" : "gone");
		HostPostMessage(kDeviceChange, kDevicesChanged, 0);
	}

	if (!isThere)
	{
		buttons = 0;
	}
	const float* const values = triggersAndSticks;
	static const bool isLogged = getenv("SASRT_PADLOG") != nullptr;
	if (isLogged)
	{
		Log("pad %d: buttons %x, %.2f %.2f, %.2f %.2f %.2f %.2f", number, buttons, values[0], values[1], values[2],
			values[3], values[4], values[5]);
	}

	std::lock_guard<std::mutex> hold(g_userLock);
	Pad& pad = g_pads[number];
	pad.pressed |= u16(buttons);
	pad.state = {pad.state.packet + 1, u16(buttons), TriggerValue(values[0]), TriggerValue(values[1]),
		StickValue(values[2]), StickValue(values[3]), StickValue(values[4]), StickValue(values[5])};
}
