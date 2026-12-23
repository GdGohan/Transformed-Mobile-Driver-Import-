// Parts of the PC game with no counterpart yet: the sound output, the movies' x86 decoder and its sound, DirectInput's data
// formats (pads come through XInput). What is left out has a body or data here; a function without one is reported by the loader.
#include <dinput.h>
extern "C" { extern const DIDATAFORMAT c_dfDIKeyboard = {}, c_dfDIMouse2 = {}, c_dfDIJoystick2 = {}; void* g_mpvmc_Table[256]; void* g_mpvmc_IdctTable[256]; }
struct CriSmpMvSound; struct _criheap_struct; _criheap_struct* g_criSmpMv_Heap;
CriSmpMvSound* criSmpMvSoundPc_Create() { return 0; }
void criSmpMvSoundPc_Initialize() {}
void criSmpMvSound_FinalizeDevice() {}
void criSmpMvSound_InitializeDevice() {}
// Wwise's hash of a name (FNV-1, lower case), which the game's own tables use
namespace AK { namespace SoundEngine {
template <class C> static unsigned long Hash(const C* s) { unsigned long h = 2166136261u; for (; *s; ++s) { unsigned c = *s; if (c >= 'A' && c <= 'Z') c += 32; h = h * 16777619u ^ (unsigned char)c; } return h; }
unsigned long GetIDFromString(const wchar_t* s) { return Hash(s); }
} }
// DirectInput: a keyboard whose state the host keeps, and the host's pads (read through XInput); no mouse
extern "C" void h_KeyState(unsigned char* keys); extern "C" int h_PadThere(unsigned int pad);
namespace
{
	struct Keyboard : IDirectInputDevice8A
	{
		HRESULT QueryInterface(REFIID, void**) { return E_NOINTERFACE; } ULONG AddRef() { return 1; } ULONG Release() { return 1; }
		HRESULT GetCapabilities(LPDIDEVCAPS) { return DI_OK; } HRESULT GetProperty(const GUID&, DIPROPHEADER*) { return DI_OK; } HRESULT SetProperty(const GUID&, const DIPROPHEADER*) { return DI_OK; } HRESULT Acquire() { return DI_OK; } HRESULT Unacquire() { return DI_OK; }
		HRESULT GetDeviceState(DWORD size, LPVOID data) { memset(data, 0, size); if (size == 256) h_KeyState((unsigned char*)data); return DI_OK; }
		HRESULT SetDataFormat(LPCDIDATAFORMAT) { return DI_OK; } HRESULT SetCooperativeLevel(HWND, DWORD) { return DI_OK; } HRESULT Poll() { return DI_OK; } HRESULT GetDeviceInfo(LPDIDEVICEINSTANCEA) { return E_FAIL; }
	} g_keyboard;
	struct Input : IDirectInput8A
	{
		HRESULT QueryInterface(REFIID, void**) { return E_NOINTERFACE; } ULONG AddRef() { return 1; } ULONG Release() { return 1; }
		HRESULT CreateDevice(REFGUID, IDirectInputDevice8A** out, LPUNKNOWN) { *out = &g_keyboard; return DI_OK; } HRESULT GetDeviceStatus(REFGUID) { return DI_OK; }
		HRESULT EnumDevices(DWORD, LPDIENUMDEVICESCALLBACKA found, LPVOID data, DWORD) { DIDEVICEINSTANCEA d; memset(&d, 0, sizeof d); d.dwSize = sizeof d; d.guidInstance = d.guidProduct = GUID_SysKeyboard; d.dwDevType = DI8DEVTYPE_KEYBOARD; strcpy_s(d.tszInstanceName, "Keyboard"); strcpy_s(d.tszProductName, "Keyboard"); found(&d, data);
			for (unsigned int i = 0; i < 4; ++i) if (h_PadThere(i)) { memset(&d.guidInstance, 0, sizeof d.guidInstance); d.guidInstance.Data1 = 0x50414400 + i; d.guidProduct = d.guidInstance; d.dwDevType = DI8DEVTYPE_GAMEPAD; strcpy_s(d.tszInstanceName, "Game pad"); strcpy_s(d.tszProductName, "Game pad"); found(&d, data); }
			return DI_OK; }
	} g_input;
}
extern "C" HRESULT DirectInput8Create(HINSTANCE, DWORD, REFIID, LPVOID* out, LPUNKNOWN) { static_assert(sizeof(void*) == 4, "the game's build"); *out = &g_input; return DI_OK; }
