# The host: the Android side of Transformed Mobile

Transformed Mobile runs the PC version of Sonic & All-Stars Racing Transformed on Android. It builds on the game source
of [Re-Transformed](https://github.com/Tyaap/Re-Transformed) by Tyaap.

That source is written for 32-bit Windows, and the game's data files count on it: pointers in them take 4 bytes. So the
game is compiled as ARM64 code with 32-bit pointers (`scripts/build_guest.py`, `scripts/link_guest.py`), into one image,
`build/game.macho`. It is called the *guest*. Everything in this folder is the *host*: ordinary 64-bit Android code that
loads that image, gives it what it expects of Windows, and shows and plays what it makes.

Both live in one process and call each other directly. How such a call goes, and what to mind when you write a function
for the game, is told at the top of `guest.h`. **Read that first.** In short: the game can only reach memory below 4 GB,
its sizes and longs have 32 bits, and it calls host functions by name through small thunks.

## From start to picture

1. The app starts `GameActivity`, which calls `start` in `app.cpp`: the log goes to a file, the options become arguments
   and environment variables. (`main.cpp` does the same for a run from a shell, without the app.)
2. `run.cpp` sets up the folders and the crash report, and lets `loader.cpp` load the image: copy it below 4 GB, adjust
   its addresses, and connect every function it wants to one of the host (`imports.cpp`). What the host doesn't have is
   listed in the log as "missing".
3. A thread with a stack below 4 GB (`guest_threads.cpp`) runs the game's constructors and then its `WinMain`.
4. The game opens its window (`user.cpp`), reads its files (`kernel_files.cpp`, with the paths from `host_path.cpp`),
   starts its threads (`kernel_threads.cpp`), and asks for Direct3D 9.
5. The graphics part gives it objects that look like Direct3D's, and passes every call on to DXVK, which draws with
   Vulkan on the app's window.
6. Each frame ends in `Present`. Before it, `HostFrameWait` holds the game while the app is away; after it,
   `HostFrameShown` counts the frame and tells Android what it cost.

Meanwhile the app passes on fingers, keys and pads (`app.cpp` to `input.cpp`); the game finds them as Windows would have
given them.

## Which file does what

| Files | Subject |
|---|---|
| `guest.h` | what every file builds on: types, the rules for calls, `Log`, the tables of functions (`EXPORTS`) |
| `run`, `crash_report` | the log, starting the game, and what is told when it crashes |
| `loader`, `imports`, `guest_threads`, `function_names` | the image: reading it, connecting it, its threads and their variables, names for the log |
| `lowmem.cpp` | memory below 4 GB, also the game's `malloc` |
| `kernel_*.cpp`, `host_path.cpp` | Windows' kernel32: handles and waiting (`objects`), `threads`, `files`, `time`, and the rest (`system`) |
| `user.cpp`, `input.cpp` | Windows' user32: the window and its messages; fingers, keys and pads |
| `crt_*.cpp` | the C library: memory and text, files, maths, zlib |
| `app.cpp`, `tilt.cpp` | the app's game screen; steering by tilting the device |
| `frame_cost`, `performance_hints`, `speed_test` | what a frame costs, told to Android and to the start screen's test |
| `archive.cpp`, `archive/` | reads the player's packed files (.7z, .rar, .tar ...), with libarchive and liblzma |
| `main.cpp`, `test_input.cpp` | the program for test runs without the app: pictures to files, pretended fingers |

And the larger subjects:

- **Sound** (`sound/`): plays the game's own sound banks, and mixes them for Android's audio output. The start screen uses
  it too. `sound/sound.h` explains the words and the files.
- **Direct3D 9** (`d3d9*.cpp`): the objects the game draws with. Most of their functions are generated
  (`scripts/gen_d3d9.py`); those that lock memory, make devices or present are written by hand. The work is done by DXVK,
  a library of its own (`scripts/build_dxvk.py`).
  - `dxt`, `astc`: the PC's packed pictures, made into the kind that phone video chips know.
  - `scene_scale`: how large the 3D scene is drawn.
  - Built into DXVK: `wsi_android` (its window), and `vk_compat`, `vk_empty_slots` (what many Android drivers lack).
- **Movies** (`movie.cpp`, `movie/`): plays the game's movie files (.usm). Both the picture (MPEG-1, `video`) and the
  sound (`adx`) are decoded here, a few pictures ahead, on a thread of their own.
- **Art** (`art/`): makes the app's look, from pictures and letters to touch buttons, out of the player's own copies of
  the game. `art/art.h` explains it.
- **Third-party code**, left as it is: `archive/libarchive`, `archive/liblzma`, `jxr` (JPEG XR pictures).

## Building and testing

`python scripts/build_host.py` compiles every `.cpp` here and links two things: `libsasrt.so` for the app, and `sasrt`,
the program for a shell. The few files that belong to only one of them are listed at the top of that script. A new `.cpp`
is found by itself; its name must differ from every other one, as the object files share a folder.

To give the game another function: write it in the file of its subject, with a prefix for where it comes from (`K_`,
`U_`, `C_`, or `h_` for the port's own), and add it to the table at the end of that file. The name in the table is the C
name with a `_` in front.
