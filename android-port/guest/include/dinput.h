// DirectInput 8, only what the game's input code names; on Android pads come in through XInput, touch and keys through the host.
#pragma once
#include "unknwn.h"
#define DI_OK S_OK
#define DIENUM_CONTINUE 1
#define DIENUM_STOP 0
#define DISCL_EXCLUSIVE 1
#define DISCL_NONEXCLUSIVE 2
#define DISCL_FOREGROUND 4
#define DISCL_BACKGROUND 8
#define DISCL_NOWINKEY 16
#define DIEDFL_ATTACHEDONLY 1
#define DI8DEVCLASS_ALL 0
#define DI8DEVCLASS_GAMECTRL 4
#define DI8DEVTYPE_KEYBOARD 0x13
#define DI8DEVTYPE_JOYSTICK 0x14
#define DI8DEVTYPE_GAMEPAD 0x15
#define DIDEVTYPE_HID 0x10000
#define DIERR_INPUTLOST ((HRESULT)0x8007001EL)
#define DIERR_NOTACQUIRED ((HRESULT)0x8007000CL)
typedef struct DIDATAFORMAT { DWORD dwSize, dwObjSize, dwFlags, dwDataSize, dwNumObjs; void* rgodf; } DIDATAFORMAT; typedef const DIDATAFORMAT* LPCDIDATAFORMAT;
typedef struct DIDEVICEINSTANCEA { DWORD dwSize; GUID guidInstance, guidProduct; DWORD dwDevType; CHAR tszInstanceName[MAX_PATH], tszProductName[MAX_PATH]; GUID guidFFDriver; WORD wUsagePage, wUsage; } DIDEVICEINSTANCEA, *LPDIDEVICEINSTANCEA; typedef const DIDEVICEINSTANCEA* LPCDIDEVICEINSTANCEA; typedef DIDEVICEINSTANCEA DIDEVICEINSTANCE; typedef LPCDIDEVICEINSTANCEA LPCDIDEVICEINSTANCE;
typedef struct DIJOYSTATE2 { LONG lX, lY, lZ, lRx, lRy, lRz; LONG rglSlider[2]; DWORD rgdwPOV[4]; BYTE rgbButtons[128]; LONG lVX, lVY, lVZ, lVRx, lVRy, lVRz; LONG rglVSlider[2]; LONG lAX, lAY, lAZ, lARx, lARy, lARz; LONG rglASlider[2]; LONG lFX, lFY, lFZ, lFRx, lFRy, lFRz; LONG rglFSlider[2]; } DIJOYSTATE2;
typedef struct DIMOUSESTATE2 { LONG lX, lY, lZ; BYTE rgbButtons[8]; } DIMOUSESTATE2;
typedef struct DIPROPHEADER { DWORD dwSize, dwHeaderSize, dwObj, dwHow; } DIPROPHEADER; typedef struct DIDEVCAPS { DWORD dwSize, dwFlags, dwDevType, dwAxes, dwButtons, dwPOVs, a, b, c, d, e; } DIDEVCAPS, *LPDIDEVCAPS;
typedef BOOL (CALLBACK* LPDIENUMDEVICESCALLBACKA)(LPCDIDEVICEINSTANCEA, LPVOID);
struct IDirectInputDevice8A : IUnknown { virtual HRESULT GetCapabilities(LPDIDEVCAPS) = 0; virtual HRESULT GetProperty(const GUID&, DIPROPHEADER*) = 0; virtual HRESULT SetProperty(const GUID&, const DIPROPHEADER*) = 0; virtual HRESULT Acquire() = 0; virtual HRESULT Unacquire() = 0; virtual HRESULT GetDeviceState(DWORD, LPVOID) = 0; virtual HRESULT SetDataFormat(LPCDIDATAFORMAT) = 0; virtual HRESULT SetCooperativeLevel(HWND, DWORD) = 0; virtual HRESULT Poll() = 0; virtual HRESULT GetDeviceInfo(LPDIDEVICEINSTANCEA) = 0; };
struct IDirectInput8A : IUnknown { virtual HRESULT CreateDevice(REFGUID, IDirectInputDevice8A**, LPUNKNOWN) = 0; virtual HRESULT EnumDevices(DWORD, LPDIENUMDEVICESCALLBACKA, LPVOID, DWORD) = 0; virtual HRESULT GetDeviceStatus(REFGUID) = 0; };
typedef IDirectInput8A IDirectInput8, *LPDIRECTINPUT8, *LPDIRECTINPUT8A; typedef IDirectInputDevice8A IDirectInputDevice8, *LPDIRECTINPUTDEVICE8, *LPDIRECTINPUTDEVICE8A;
extern "C" HRESULT DirectInput8Create(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN); extern "C" const DIDATAFORMAT c_dfDIKeyboard, c_dfDIMouse2, c_dfDIJoystick2;
DEFINE_GUID(IID_IDirectInput8A, 0xBF798030, 0x483A, 0x4DA2, 0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00);
DEFINE_GUID(GUID_SysKeyboard, 0x6F1D2B61, 0xD5A0, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0); DEFINE_GUID(GUID_SysMouse, 0x6F1D2B60, 0xD5A0, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0);
DEFINE_GUID(GUID_SysKeyboardEm, 0x6F1D2B82, 0xD5A0, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0); DEFINE_GUID(GUID_SysKeyboardEm2, 0x6F1D2B83, 0xD5A0, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0);
DEFINE_GUID(GUID_SysMouseEm, 0x6F1D2B80, 0xD5A0, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0); DEFINE_GUID(GUID_SysMouseEm2, 0x6F1D2B81, 0xD5A0, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0);
#define DIK_ESCAPE 0x01
#define DIK_BACK 0x0E
#define DIK_RETURN 0x1C
#define DIK_SPACE 0x39
