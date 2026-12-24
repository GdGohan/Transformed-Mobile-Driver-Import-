# The guest: the game's own code, for ARM64

Transformed Mobile runs the PC version of Sonic & All-Stars Racing Transformed on Android. The game's source is not in
this folder: it is [Re-Transformed](https://github.com/Tyaap/Re-Transformed) by Tyaap, which this builds on. It was
written for 32-bit Windows, and it is compiled here nearly as it is. That compiled game is called the *guest*. The
Android program that loads it and stands in for Windows is the *host* (`host/README.md`).

This folder has what the compiler needs for that and a phone doesn't have: headers with the names of Windows, Wwise,
Steam and x86, and a handful of source files.

## From a source file to code on the phone

1. `scripts/build_guest.py` takes the list of files from Re-Transformed's Visual Studio projects and adds `src/*.cpp`.
   A few files are left out (`LEFT_OUT` in the script, and the table below).
2. Clang compiles each to ARM64 code **with pointers and longs of 4 bytes**. The game's data files and structures count
   on that size, so nothing in them has to be converted. Android's own compiler target has 8 bytes; the one that gives
   4 is Apple's for its watch, `arm64_32`. Only the format of the objects comes from there: the C headers are Android's.
3. Before every file comes `include/guest_prefix.h`, with what Microsoft's compiler knows by itself. The folder
   `include` is searched before all others, so `#include <windows.h>` in the game finds the one here.
4. `scripts/link_guest.py` links all objects to one image, `build/game.macho`. What is not in it, such as `CreateFileA`,
   `malloc` or `h_SndPost`, stays open; `build/undefined.txt` lists those names.
5. On the phone the host copies the image below 4 GB, connects each open name to a function of its own, and calls the
   game's `WinMain`.

After a change to a file here or in the game:

    python scripts/build_guest.py "<part of the path>" -v     (must end with "0 failed")
    python scripts/link_guest.py                              (must end with "0 errors")

A change to a header needs all files that include it; without a pattern everything is compiled, which takes minutes.

## include/

Stand-ins, written from what the game uses. **Names, values, sizes and layouts are those of the real interface**, as the
game's code and data depend on them. Many headers are only there because the game includes them, and say so in one line.

| Files | Stand in for |
|---|---|
| `guest_prefix.h` | what Microsoft's compiler and C library have and clang with Android's headers has not |
| `windows.h` | Windows, by subject in `win_types.h`, `win_kernel.h`, `win_user.h`, `win_shell.h`, `unknwn.h` (COM), `guiddef.h` |
| `dinput.h`, `xinput.h`, `sensorsapi.h` | keyboard and game pads, and the tilt sensor |
| `xmmintrin.h`, `emmintrin.h`, `intrin.h` | the vector instructions of x86, written with those of ARM |
| `AK/` | Wwise, the sound engine: `ak_min.h` and the files it takes in. The sound itself is made in the host |
| `steam_api.h` | Steam, which isn't there: no friends, no online play. Only the saved files do something |
| `SlSceneOnePass.h`, `SlSceneOcclusion.h` | nothing: what `src/` adds to the game's drawing |

Direct3D 9's headers come from DXVK (`third_party/dxvk`).

## src/

| File | What it is |
|---|---|
| `rt_text.cpp` | the C library's `printf`, `scanf`, `strtok`, `rand` and `qsort`, as Visual C++ has them. Functions with `...` pass their arguments in another way in the guest than in the host, so they can't be the host's |
| `rt_win.cpp` | locks, counting between threads, and what the C++ compiler and library ask for |
| `rt_sound.cpp` | the part of the Wwise stand-in that calls back into the game |
| `steam_storage.cpp` | the save game, as a file on the device |
| `inline_bodies.cpp` | functions that Visual C++ makes in some other file than where clang wants them |
| `SlSceneOnePass.cpp`, `SlSceneOnePassShaders.h` | added: the light of the scene drawn in one pass instead of four, which a phone's graphics chip needs |
| `SlSceneOcclusion.cpp` | added: a quicker program for the shade in corners |

The two that are added are called from the game's own drawing code in Re-Transformed. The texts of their programs may not
change by a byte without `scripts/shader_variants.py` and `scripts/make_shaders.py` after it, as they are compiled
beforehand and found by a sum of the text.

These files of the game are replaced:

| Left out | Why | Instead |
|---|---|---|
| `SlRenderProbe.cpp` | measures Direct3D by changing x86 code | `render_probe.cpp`, does nothing |
| `SlCallStack.cpp` | walks an x86 stack | `callstack.cpp`, does nothing |
| `CriSmpMvSoundPc.cpp`, `m2vamc`, `m2vaprd`, `dct/` | the movies' sound and x86 picture decoder | `rt_left_out.cpp`, empty: the host plays the movies |
| `DataConvert/`, `DataLayouts` | turns data files into the layout of a 64-bit build | `rt_plain.cpp`, does nothing: pointers have 32 bits here |
| `SlDisplayVrr.cpp`, `SlFrameLatency.cpp` | pace frames for PC screens and drivers | `rt_plain.cpp`, does nothing |
| `SlDxvk.cpp` | starts the DXVK that is linked into the PC version | `rt_plain.cpp`: the host's Direct3D 9 is DXVK already |

`rt_left_out.cpp` also has DirectInput (a keyboard and the pads) and one small function of Wwise.
