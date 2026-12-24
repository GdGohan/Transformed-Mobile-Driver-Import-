# The app: the start screen, and the window of the game

Transformed Mobile runs the PC version of Sonic & All-Stars Racing Transformed on Android. This folder is its app,
"Sonic Transformed", in Java without any library. The game itself is native code; `../host/README.md` tells about that.

## Two apps

The app comes without any of the game's files. All of those are the player's own: a copy of the PC version, and the
`.ipa` file of the iOS version. That goes for the app's icon and the look of its menus too. But Android lets no app
change its own icon, so there are two:

1. **The shared app** (`nl.sasrt.app`), which players download. It has a plain look. Out of its own package it makes, on
   the device, a second app with the icon of the player's `.ipa`, and signs that with a key of this device.
2. **The player's own app** (`nl.sasrt.mijn`), which stays. It takes over what was chosen, copies the files, and has
   Android remove the shared app.

Both are this same code; `Own.isRunning` says which of them it is.

## From the first start to playing

1. `LauncherActivity` starts and shows the start screen (`MenuView`). Without the game's files it opens at Files.
2. The player chooses the two versions: a folder, a file, or something packed. `GameFiles.look` sees whether they are
   good (`Supply`, `PcVersion`, `IosVersion`).
3. In the shared app, `OwnAppMaker` makes the player's own app (`Own`, `ApkMaker`), and what that needs to look good at
   once (`FirstScreen`, `Ready`). Android asks whether it may be installed. Then it starts, with what was chosen.
4. In the player's own app, `TakeOver` receives that, and `FileCopier` copies the files. As soon as enough is there it
   has `Art` (native code) make the look of the menus, the touch buttons and the race screen, and `Sounds` the menu's
   sound. (The shared app can do all of this too, for an `.ipa` without an icon that can be used.)
5. The first time, the start screen offers a test: the game drives a race by itself, and `FrameRates` says which level
   of the picture suits the device.
6. Play: `GameStarter` starts `GameActivity` with the settings as text (`Options.environment`). It runs in a process of
   its own, so that every start is a fresh one. It unpacks the translated game once (`GameParts`, `Image`), starts it,
   and passes on fingers, keys and controllers (`GamePads`).

After an update of the app, step 4 makes anew what the new version makes in another way, out of the files on the device.

## Which class does what

| Classes | Subject |
|---|---|
| `LauncherActivity` | the start screen's activity; the work is in `FileIntake`, `OwnAppMaker`, `TakeOver`, `GameStarter`, `SaveTransfer`, `UpdateOffer`, `InstallPermission`, `MenuMusic` |
| `MenuView`, `MenuPage` | the start screen; its pages are `HomePage`, `SettingsPage`, `TestPage`, `FilesPage`, `CopyingPage`, `CreditsPage` and `QuestionPage` |
| `MenuTouch`, `MenuKeys`, `MenuItems`, `MenuScroll` | what fingers, keys and pads do there |
| `MenuPainter`, `Parts`, `Pictures`, `Letters`, `MenuLayout` | how it is drawn, and where; `SlotMachine` is the game's own, to pass the time |
| `Options`, `SettingList`, `LanguageChoice`, `DeviceTest`, `FrameRates` | the settings, and what the test says of them |
| `Words` | all texts, in every language. The code asks for them in English: `say("PLAY")`; `python dev/check_words.py` looks whether all is there |
| `GameFiles`, `FileCopier`, `Supply`, `ZipReader`, `Archive`, `Packs` | the player's files: finding, checking and copying them |
| `Art`, `Sound`, `Sounds`, `SoundPackage`, `CodeBooks` | the look and the sound out of those files |
| `Own`, `OwnKey`, `Ready`, `ApkMaker`, `ApkSignature`, `Certificate`, `AppIcon` | making the player's own app |
| `Updater`, `Release`, `AppInstaller` | new versions of the app |
| `SaveFile` | the player's progress, as a file that the PC version knows too |
| `GameActivity`, `GamePads`, `GameParts`, `Image` | the game's window |
| `Lying`, `SystemBars` | the picture always lies on its side; Android's bars are hidden |

A method that is `native` is in `../host`: `app.cpp` (`GameActivity`), `archive.cpp` (`Archive`), `art/` (`Art`) and
`sound/` (`Sound`). The two sides find each other by the names of the class and the method: change those on both.

## Where files are kept

| Where | What |
|---|---|
| the app's folder on the shared storage (`Android/data/<app>/files`) | the PC version's files, in `Data/` and the program beside it |
| the app's private folder (`getFilesDir`) | `menu/` and `sound/` for the start screen; `ios/`, `touch_ios.tex` and `*_ios.bin` for the touch buttons and the race screen; `menu_made.N` and `touch_made.N`, which say that those are whole, and of which version |
| the same | `save/ast_save.bin`, the progress, and `save_before.bin`, the one before the last that was loaded; `test.txt`, what the test found; `own.key`, the key of the player's own app |
| the same | `game.macho`, `game.macho.map` and `shaders/`, unpacked out of the app once for each version (`unpacked`) |
| the app's preferences (`menu`) | the settings |
| the cache folder | only what is being made or fetched |

A file that is being written has another name until it is whole (`SafeFiles`).
