# Re-Transformed for Android

Runs [Re-Transformed](https://github.com/Tyaap/Re-Transformed), the rebuilt source of *Sonic & All-Stars Racing Transformed* for PC, on 64-bit Android phones, with the touch controls and race screen of the iOS version.

**There is nothing of the game in here, and nothing in the app. You need your own copy of both versions:**

| What | Used for |
|---|---|
| The PC version (Steam) | all tracks, cars, sound and movies, and the look of the start screen |
| The iOS version, as an `.ipa` file | touch buttons, race screen, track introduction |

## Installing

1. Put both on the phone, in Downloads for instance: the PC version as its folder or packed in a `.zip`, `.7z`, `.rar` or `.tar`, and the iOS version as the `.ipa` (or a folder or packed file with it). Something packed in parts has to be unpacked first.
2. Install the app and open it. Choose both; the app looks whether they are complete.
3. Press Start copying. It takes what it needs, about 6 to 8 GB, and makes its own look out of it. That happens once. What you chose stays as it is, and may go afterwards.

A 64-bit phone with Android 11 or newer and Vulkan is needed.

## Building (Windows)

Also needed: Python 3.12 or newer with `numpy`, git, a Java JDK (17 or newer), and in Android Studio's SDK folder (`%LOCALAPPDATA%\Android\Sdk`) the NDK `29.0.14206865`, the build-tools and a platform.

```
python build.py --ipa "C:\path\to\game.ipa" --pc "C:\Program Files (x86)\Steam\steamapps\common\Sonic & All-Stars Racing Transformed"
```

The two places are remembered in `paths.json`, so later `python build.py` is enough. `python build.py check` only looks whether everything is there; `python build.py install` also puts the app on the connected phone. The first time it downloads Re-Transformed and DXVK's source, and applies the changes in `patches`.

The app is `build/apk/sasrt.apk`.

## Releasing

`release.json` has the version and the GitHub repository (`"github": "name/repository"`) where the app looks for new ones; empty: it never looks. For each release:

1. Raise the version, such as 1.0 to 1.1, and run `python build.py`. It stops when anything of the game is in the app.
2. Run `python make_source.py`: the source that goes with it (GPL), in `build/share`.
3. Make a release on GitHub with the tag `v1.1`, what is new as its text, and `sasrt.apk` and the source as its files.

The app is signed with the key in `../release-key` (`sasrt.jks`, its password in `password.txt`, alias `sasrt`). Android only updates an app that was signed with the same key: keep a copy of that folder in a second place, and never share it.

## Start screen

The app opens with a start screen in the style of the game's own menus:

- **Play** starts the game with the chosen level.
- **Settings** has four picture levels: Low, Medium, High (native resolution with the PC version's graphics, the default) and Ultra. Each can be changed setting by setting, such as Low at native resolution. Only the arrows change something; a tap elsewhere explains the setting. Two buttons put a level back: to its defaults, or to those with a resolution that by the test stays smooth on your phone.
- **Settings > Language** has a language for the start screen (English, Dutch, French, German, Italian, Spanish) and one for the game (English, French, German, Italian, Spanish). Both follow the phone at first, and are English when they do not have its language. Speech in another language than English needs its `Streams*.pck` of the PC version; the app copies it with the rest.
- **Test** lets the phone drive a race for about a minute and shows how many frames a second to expect at each level, on a cool and on a hot phone, and which level fits. It only advises: nothing changes until you choose it.
- It plays the game's own menu music and sounds, and the music of the game's options in Settings, in Files and at the first start. While your files are copied you can play the slot machine of its loading screen, with its own music; it is only for fun and touches nothing of your progress. These come out of your PC version.
- **Files** shows whether your copies of the game are there, and takes what is needed from them.
- **Update** is there when there is a new version of the app. It is only fetched when you press it, Android asks before it installs, and your files, progress and settings stay. Without the internet everything works as well.

## What may be shared

The app and this source; not the files of the game, and not what the app made out of them on your phone.

## Licence

GPL 3, as Re-Transformed (`LICENSE.txt`). DXVK, jxrlib, libarchive and liblzma have their own licences (`assets/licenses.txt` in the app). Not made or approved by SEGA or Sumo Digital.
