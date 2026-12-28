# Transformed Mobile

![A race with the touch controls: Sonic on Ocean View, the steering wheel on the left, the item and drift buttons on the right](android-port/docs/race.jpg)

Unofficial Android port of *Sonic & All-Stars Racing Transformed*: the PC version running natively on 64-bit phones and tablets, with the touch controls, race screen and pause menu of the iOS version.

Built on [Re-Transformed](https://github.com/Tyaap/Re-Transformed) by Tyaap, the rebuilt C++ source of the PC version.
It is not an emulator: the game's own source is compiled for ARM64, and its Direct3D 9 runs on Vulkan through [DXVK](https://github.com/doitsujin/dxvk).

This repository contains no game files or assets, and neither does the app.
To play you need your own copy of both versions:

| Your copy of | Used for |
|---|---|
| The PC version (Steam) | the tracks, cars, sound, movies and menus |
| The iOS version (an `.ipa` file) | the touch buttons, race screen, track introduction, pause menu and options |

## What it does

- **Full resolution at 60 fps.** The default level runs at the screen's own resolution with the PC version's graphics. See [Performance](#performance).
- **The touch controls of the iOS version.** Automatic throttle, a steering wheel under the left thumb, one button for drifting and stunts, and an item button to tap or swipe. Steering by tilting the device works too: choose it in the settings of the app.
- **Or those of the Windows version.** One setting switches the buttons, the race screen, the pause menu and the options together.
- **Controllers.** Connect one at any moment and the game switches to it, with the race screen of the PC version; touch the screen in a race and your touch buttons are back. It shakes too, as on PC, and you can choose which button does what, for each controller.
- **Touch buttons where you want them.** Drag them over the screen, and pinch them to change their size.
- **Any screen shape.** The race screen hangs from the screen's real edges, from 4:3 tablets to ultrawide phones, and on a wide screen so do the menus.
- **Five picture levels.** Very low, Low, Medium, High and Ultra, each adjustable setting by setting, and a test that tells which one suits your device.
- **Its own start screen** in the style of the game, in six languages, with the game's own music, pictures and letters taken from your copy.
- **Quick start.** A setting that skips the logos and the movie, straight to the title screen.
- **DLC.** The DLC that comes with the PC version works: Outrun Bay, Metal Sonic and Ryo Hazuki.
- **Less pop-in.** Things that the PC version hides by mistake, such as Ocean View's rainbow at the start line, are always drawn.
- **Unlock everything.** A setting that opens all characters, tracks and modes. Your own progress is kept apart.
- **Your progress.** Loads the PC version's save file, and exports yours in the same format.
- **Updates from the app itself.** Your files, progress and settings stay.

## Installing

You need a 64-bit device with Android 11 or newer, Vulkan 1.3, and about 8 GB free besides your two copies. The app tells you when your device has no Vulkan 1.3: the game can't run on it then.

1. Put both copies on the device, for instance in Downloads: the PC version as a folder, `.zip`, `.7z`, `.rar` or `.tar`, and the iOS version as its `.ipa` (also fine in a `.zip`, or unpacked). iOS versions 1.1 and 2.0 were tried.
2. Install and open the app, choose both, and press **Start copying**. The app checks whether they are complete. Android first asks you to let the app install something: that is for step 4.
3. The app copies the 6 to 8 GB that the game needs, and gets the game's own look out of your files.
4. Then the app replaces itself by the same one with the icon of your iOS version, and closes. Open it again and play.

Another iOS version should work too. If the app does not know its icon, step 4 is left out and the plain icon stays. If its touch buttons are different, you get those of the Windows version.

What you chose is never changed, and may go afterwards.

## Controls

| | Mobile (default) | Windows |
|---|---|---|
| Throttle | automatic | automatic |
| Steer | wheel, comes to where the thumb lands | wheel, fixed |
| Drift and brake | hold the large button | hold its button |
| Stunts | flick on the large button | drag its own button |
| Items | tap; swipe up or down to throw forwards or backwards | tap; steer up or down |
| Pause | button top right, or Android's back | button, or Android's back |

The pause menu and the main menu have the option pages of the mobile version: sound, and the way of steering that you chose in the app.
*Inverted flight* and *inverted stunts* mean the same in every menu; the Windows version's stunt setting said the opposite of what it did.

## Picture levels

| Level | 3D resolution | Meant for |
|---|--:|---|
| Very low | 35% | devices on which Low is too slow: a coarse picture, with only the shadows of the track itself |
| Low | 60% | lighter devices, or long play on one charge |
| Medium | 75% | smooth, even when the device gets hot |
| **High** (default) | 100% | native resolution, with the PC version's graphics |
| Ultra | 100% | Re-Transformed's better shadows, reflections and filtering, for the fastest devices |

Buttons and texts always stay at full resolution. Nothing is lowered behind your back.

## Performance

The port is mainly tested and optimised on **Mali** (a Mali-G720 MC8 at 2772×1272). Other graphics chips should work, but have had far less testing.

| On that device, High, native resolution | Frames a second |
|---|--:|
| All twenty tracks, device cool, limit at 60 | about 60 |
| The heaviest tracks, no limit | 65 to 71 |
| The heaviest tracks, after 3 minutes at 40 °C or more | 40 to 57 |

What makes the difference is mostly lighting in one pass instead of four, shadows filtered at half size with exact edges, half precision where the game asks for it, and fewer full-screen passes and waits in DXVK. None of it lowers the picture's quality.

## What does not work

- Online play and leaderboards: they need Steam.
- The Yogscast DLC (Simon), which is sold separately.
- Everything the iOS version sold, such as buying All-Star moves, is left out.

## Building

See [BUILDING.md](android-port/BUILDING.md). It builds on Windows, and also asks for your own copies of both versions.

| Path | What |
|---|---|
| `Re-Transformed\` | The game's source, by Tyaap, with this port's changes |
| `android-port\guest\` | What that source needs to compile for Android: headers, runtime, additions to its drawing, and a few replaced files |
| `android-port\host\` | The Android side: loader, Windows calls, sound, movies, graphics, and what is made out of your files |
| `android-port\app\` | The start screen, installer and updater (Java) |
| `android-port\scripts\`, `build.py` | The build |
| `android-port\dev\`, `test\` | Tools to try things out with, and tests |

## Credits

- **[Tyaap](https://github.com/Tyaap/Re-Transformed)**: Re-Transformed, without which this would not exist. Used with permission, without its third-party upscalers.
- **JustMLC**: Android version.
- [DXVK](https://github.com/doitsujin/dxvk), [jxrlib](https://github.com/4creators/jxrlib), [libarchive](https://github.com/libarchive/libarchive) and [XZ Utils](https://github.com/tukaani-project/xz).
- SEGA and Sumo Digital made the game. This project is not made, approved or supported by them. *Sonic* is a trademark of SEGA.

## Licence

GPL 3, see [LICENSE.txt](LICENSE.txt). The libraries have their own licences, which are in the app.
