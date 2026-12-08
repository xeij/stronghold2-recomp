# stronghold2-recomp

A port of the Windows game *Stronghold 2* (Firefly Studios, 2005; the Steam
Edition) to Apple silicon Macs by static recompilation. The game's x86 machine
code, its engine DLLs and Microsoft's D3DX are translated into C++ ahead of time
and compiled to native arm64, with Windows and Direct3D 9 replaced by native code
on Metal. There is no emulator or Wine at run time.

> This project is not affiliated with, endorsed by or connected to Firefly
> Studios. *Stronghold* is a trademark of Firefly Studios. **No game files are
> in this repository**: a legally obtained copy of the game from Steam is needed.

## Status

**Playable**, played by hand on one Mac. What has been tried:

- the intro videos, the menus and the first-run player name screen;
- entering a level, with its opening cutscene;
- Kingmaker on the *Arena of Kings* map: placing buildings, the build-mode
  markers, moving troops, and play running on through in-game years.

Nothing has been played end to end. Multiplayer, achievements and the workshop
are off: the Steam stand-in tells the game that Steam is not running.

Known issues:

- Quitting ends with a crash report (`indirect call to 04e409bd`) inside the C
  runtime's `exit`, after the game has shut down. Nothing is lost.
- The frame rate is below the game's own cap. The game paces itself at 40 to 45
  updates a second. On an M5 at 1470x956 a level ran at about 27 fps before the
  x87 change described below, and at roughly 37 fps after it (a rough reading
  from frame timestamps, not a benchmark).
- Direct3D's fixed-function lighting and fog are not emulated, so the few
  materials that use them (`LightMapFF.fx`) look flatter than on Windows.
- The game's Windows settings dialog does not exist here: on first start the
  port writes a minimal settings file (windowed, dialog off), and the in-game
  options change the rest.

Tested on an Apple M5 with 16 GB, macOS 26.6.2, Xcode command-line tools
(Apple clang 21). Intel Macs are not supported.

## Getting the game

Stronghold 2 is Windows-only on Steam (app 40960), so the Mac client does not
install it. With the game owned, the Steam console (`steam://open/console`)
downloads the Windows depot:

```
download_depot 40960 40961
```

Three DLLs come from redistributables inside the depot: `d3dx9_27.dll` and the
32-bit `msvcr100.dll` and `msvcp100.dll`. The build expects the depot at
`../steam_depot/40960/depot_40961` and the three DLLs in
`../steam_depot/40960/redist`. The extraction commands are in
[docs/SH2_WINDOWS.md](docs/SH2_WINDOWS.md#getting-the-files).

## Building

Requirements: an Apple silicon Mac, the Xcode command-line tools, CMake 3.20 or
later, Python 3, and from Homebrew `zydis` (the x86 decoder) and `ffmpeg` (Bink
video). `unicorn` is optional, for the x87 test. Tested with CMake 4.5,
Python 3.14, Zydis 4.1, FFmpeg 9.1 and Unicorn 2.1.

```bash
brew install cmake zydis ffmpeg unicorn
cmake -S . -B build
cmake --build build -j 10
```

The build prelinks the game's modules, translates every function of the result
(128 generated C++ files) and compiles them, which takes a while the first time.
Without the game files it builds the engine and its tests only.

Tests that need no game files:

```bash
ctest --test-dir build --output-on-failure
```

They cover the prelinker on synthetic PE files (`tests/test_sh2_link.py`), the
Direct3D shader translator on hand-assembled shaders drawn through OpenGL and
compiled as Metal shading language (`tests/engine/d3d9_arb_test.cpp`), and the
x87 arithmetic against real x87 instructions run in Unicorn
(`tests/engine/x87_test.cpp`).

## Playing

```bash
build/sh2                      # the game folder the build used
build/sh2 /path/to/depot_40961 # or another one
```

Saves, maps and settings go to
`~/Library/Application Support/scimitar-recomp/sh2/d/My Documents/Stronghold 2`,
the stand-in for the Windows Documents folder.

Environment variables:

| Variable | Effect |
|---|---|
| `SH2_GAME`, `SH2_IMAGE` | the game folder and the prelinked image to run |
| `SCIMITAR_SKIP_VIDEOS=1` | skip full-screen videos |
| `SCIMITAR_TRACE_WIN32=1` | log Windows calls and frame counts to stderr |
| `SCIMITAR_SCREENSHOT=DIR`, `SCIMITAR_SCREENSHOT_EVERY=N` | save every Nth frame as a PPM |
| `SCIMITAR_D3D_TRACE_FFP=1` | log each distinct fixed-function draw setup once |
| `SCIMITAR_D3D_SKIP_FILE=FILE` | skip draws whose shader id is in the range `LO HI` in FILE, reread every second (to find which shader draws something) |

## How it works

**One image from twenty-two modules.** Stronghold 2 is an executable plus about
twenty DLLs: Firefly's Dragonfly engine, the Direct3D renderer, Granny, Miles,
the LifeStudio face system, FreeType, ICU, zlib, the MSVC 2010 runtime and D3DX.
Most of them were built for the same base address. `tools/sh2_link.py` does at
build time what the Windows loader does at run time: it rebases each DLL with
its relocations, binds imports between the game's modules, and leaves one import
table for the system DLLs. The translator and loader then see a single image.
At run time the port registers the DLLs under their names, so `LoadLibrary`,
`GetProcAddress` and `DllMain` work as the game expects.

**D3DX is translated, not reimplemented.** The game compiles 76 HLSL effect
files at run time, so it needs Microsoft's compiler and effect framework. The
`d3dx9_27.dll` shipped in the game's redistributables is translated like the
game's own code.

**Static translation.** The translator (`engine/recomp`) finds every function,
including those reached only through pointers, and emits C++ for each one. Guest
registers live in a context struct; guest memory is addressed with the game's
own 32-bit pointers. Coverage on the merged image, measured with
`scimitar-analyze --coverage`: 78,783 of 78,975 functions (99.8%). The rest are
mostly AMD 3DNow! paths in D3DX, which the port never selects, and data that
only looks like code.

**The runtime** (`engine/runtime`) carries what C++ cannot express directly:
x87 floating point, SSE, and `setjmp`/`longjmp` across translated code (D3DX's
JPEG decoder recovers from errors that way). x87 arithmetic is exact, 80-bit
where the game asks for it. The game runs the FPU at single precision, and in
that case operations on float operands go to the Mac's own floating-point unit:
for normal results it gives the same bits, and everything else takes the exact
software path. Before that change, about 60% of the game's own work in a level
was x87 emulation.

**Windows and Direct3D 9** (`engine/platform/win32`) are native code. Windows
calls go to shims for KERNEL32, USER32, GDI32, WINMM, DirectSound, OLE storage
and others. The game's `.gdp` head models are OLE compound files, read by a
small read-only implementation of `StgOpenStorage`. Direct3D 9 runs on Metal:

- shader bytecode (Shader Models 1 to 3) is translated to ARB programs and then
  to Metal shading language; in the recent test runs no shader the game used
  failed to translate;
- the fixed-function pipeline becomes generated shaders built from the texture
  stage states;
- Bink videos play through FFmpeg.

**What made it hard.** Bugs that only show up once the whole game runs. A
translated function read the zero flag that the previous function set just
before it returned (msvcr100's `atan` helpers do this), and a stale flag froze
Kingmaker in an endless angle loop. Data placed after a call that never returns
decoded as a far call, which made the translator drop a whole UI function. A
stage reading a texture it does not have must pass the vertex colour through,
or the build-mode markers lose their transparency. Each one was found by
tracing the running game and is covered in [docs/SH2_WINDOWS.md](docs/SH2_WINDOWS.md).

## Layout

| Path | What |
|---|---|
| `src/` | the port: the loader for the prelinked image, the Steam stand-in |
| `tools/sh2_link.py` | the prelinker |
| `engine/recomp/` | the x86-to-C++ translator (`scimitar-recomp`) and its coverage tool (`scimitar-analyze`) |
| `engine/runtime/` | guest memory, x87 and SSE, calls between translated and native code |
| `engine/platform/win32/` | the Windows layer and Direct3D 9 on Metal |
| `engine/platform/src/` | the shader translators (D3D bytecode to ARB, ARB to MSL), Bink, audio, the Metal backend |
| `tests/` | the prelinker test and the engine tests |
| `docs/SH2_WINDOWS.md` | the game's modules, translation notes, and the problems solved |

## Origin and license

The engine comes from [scimitar-recomp](https://github.com/T01iK/scimitar-recomp),
which ports Ubisoft's Scimitar-engine games (*Assassin's Creed* 1, II,
Brotherhood, Revelations, *Prince of Persia*) the same way. It was copied into
this repository and extended for Stronghold 2; [NOTICE](NOTICE) lists the
changes. Like scimitar-recomp, this project is licensed under the GNU General
Public License, version 2 or later ([LICENSE](LICENSE)). The game is not covered
by it.
