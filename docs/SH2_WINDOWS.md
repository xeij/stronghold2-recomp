# Stronghold 2 (Steam Edition): assessment

Facts and notes for the recompiled Windows release of *Stronghold 2* (Firefly
Studios, 2005; Steam Edition build of 2020) on native arm64 macOS, with the
translator, runtime and Windows layer in `engine/` (from scimitar-recomp).
Started 2026-12-07; playable 2026-12-08.

## Getting the files

The game is Windows-only on Steam, so the Mac client does not install it. With
the game owned, the Steam console (`steam://open/console`) downloads the main
depot:

```
download_depot 40960 40961
```

About 1.6 GB, English included. Steam writes it under its own folder
(`.../Steam.AppBundle/Steam/Contents/MacOS/steamapps/content/app_40960/depot_40961`);
the build expects it at `../steam_depot/40960/depot_40961` by default.

Two pieces come from redistributables that ship inside the depot:

- `d3dx9_27.dll`, from `resources/directx/Aug2005_d3dx9_27_x86.cab`.
- The 32-bit `msvcr100.dll` and `msvcp100.dll`, from
  `resources/redist/vcredist_2010_x86.exe` (`vc_red.cab`). The copies in the
  depot's root folder are 64-bit and unused.

`bsdtar` (part of macOS) extracts both:

```bash
mkdir -p ../steam_depot/40960/redist && cd ../steam_depot/40960/redist
bsdtar -xf ../depot_40961/resources/directx/Aug2005_d3dx9_27_x86.cab d3dx9_27.dll
bsdtar -xf ../depot_40961/resources/redist/vcredist_2010_x86.exe vc_red.cab
bsdtar -xf vc_red.cab F_CENTRAL_msvcr100_x86 F_CENTRAL_msvcp100_x86
mv F_CENTRAL_msvcr100_x86 msvcr100.dll && mv F_CENTRAL_msvcp100_x86 msvcp100.dll && rm vc_red.cab
```

## How it differs from the Assassin's Creed ports

Assassin's Creed is one executable with its C runtime linked in. Stronghold 2 is
an executable (14 MB) and about twenty DLLs: the Dragonfly engine, the Direct3D
renderer, which is loaded as a plugin, Granny animation, Miles sound, the
LifeStudio face system, FreeType, ICU, zlib, and the DLL C runtime. Most of the
DLLs want the same base address (0x10000000).

**Approach: prelink.** `tools/sh2_link.py` merges the executable and every DLL
the game uses into one PE image. It does at build time what the Windows loader
does at run time: it rebases each DLL with its relocations, binds imports
between the game's modules, and keeps the system-DLL imports in one import
directory. The translator and loader then see a single image, as they do for AC1.
The executable keeps 0x400000; the DLLs are packed from 0x03000000, below the
guest heap, which starts at 0x08000000 in the compact layout the port uses (so
the game's pointers stay in the low 2 GB, as D3DX requires).

The merged image has about 130 sections, more than fit in the executable's
4 KB header page. The translator reads the section table from the file, and
the port restores the executable's own header page in guest memory after
loading. Each DLL's rebased headers are mapped at its base, because the MSVC
runtime reads its own module's headers.

## Modules

| Module | Role | Translated or native |
|---|---|---|
| `Stronghold2.exe` | the game | translated |
| `dragonfly.dll` | Firefly's engine core (839 exports) | translated |
| `dxrenderer.dll` | Direct3D 9 renderer, loaded by name | translated, on the Direct3D 9 layer |
| `d3dx9_27.dll` | D3DX: math, textures, sprites, fonts, the effect framework and HLSL compiler | translated |
| `granny2.dll` | RAD Granny animation | translated |
| `milessound.dll`, `Mss32.dll`, `mssmp3.asi` | Miles Sound System (on WINMM `waveOut`) | translated; WINMM native |
| `LifeStudioHeadAPI.dll`, `GDPFile.dll`, `IMorphFile.dll`, `TriangLib.dll`, `TextureMixer.dll`, `UVPupil.dll` | LifeStudio faces | translated |
| `freetype6.dll`, `icuuc54.dll`, `icudt54.dll`, `zlib1.dll` | text and compression | translated |
| `msvcr100.dll`, `msvcp100.dll` | C and C++ runtime (32-bit, from the redistributable) | translated; also serves the older modules' `msvcrt` imports |
| `ffonlinelib.dll`, `SteamLib.dll` | Steam lobby, achievements, workshop | translated |
| `steam_api.dll` | Steamworks | native stand-in (`src/steam_api.cpp`): reports Steam not running |
| `binkw32.dll` | Bink video | native, the engine's FFmpeg Bink |
| KERNEL32, USER32, GDI32, ADVAPI32, SHELL32, SHFOLDER, COMCTL32, WS2_32, WINMM, d3d9 | Windows | native, the engine's Windows layer |

The executable's own imports: 695 functions from 17 DLLs, 274 of them from
`dragonfly.dll`, 118 from `MSVCR100`, 73 from `MSVCP100` and 34 from
`d3dx9_27`. `d3dx9_27` is the reason to translate Microsoft's DLL rather than
reimplement it: the game compiles 76 `.fx` effect files from HLSL source at run
time (`D3DXCreateEffectFromFile`), so it needs D3DX's compiler and effect
framework. The DLL's own imports are only `msvcrt`, GDI32, KERNEL32 and
ADVAPI32.

`_adjust_fdiv`, a `msvcrt` data flag for the 1994 Pentium FDIV workaround, is
missing from `msvcr100`; the prelinker binds it to a zeroed word.

## Translation coverage

The translator's coverage report (`scimitar-analyze IMAGE --coverage`) on the
merged image of 22 modules, 2026-12-08: 78,783 of 78,975 functions (99.8%),
3,390,910 of 3,504,940 instructions (96.7%). The functions that do not
translate are mostly AMD 3DNow! paths in `d3dx9_27` (`femms`, `pfmul`...),
chosen at run time by CPU features (the port reports no 3DNow!, so they never
run), and weak function starts in data that decode as junk.

## Problems solved on the way to playable

Each of these stopped the game or broke its picture, and was found by tracing
the running game.

| Symptom | Cause | Fix |
|---|---|---|
| Audio, black screen | Draws without shaders were skipped; no FVF declarations; transforms and texture stages started zeroed | Fixed-function pipeline as generated SM2 shaders (`d3d9_ffp.mm`), FVF declarations, Direct3D's default states |
| Black after D3DX effects | `IDirect3DStateBlock9::Capture` did nothing, so an effect's End restored a colour write mask of 0 | Capture records the device's current state |
| Name screen draws nothing | `CreateFileMappingW` missing: D3DX loaded textures from NULL | File mappings, holding their own file handle |
| `indirect call` into libjpeg | D3DX's JPEG decoder recovers with `longjmp` | Guest `setjmp`/`longjmp`: a host `setjmp` at each call site, the runtime restores the guest registers |
| `GetSwapChain` missing, no cursor | Unimplemented | Implicit swap chain; the D3D hardware cursor as an `NSCursor` |
| Crash entering a level | `movntq`; `StgOpenStorage` for the `.gdp` head models | MMX store; a read-only OLE compound-file reader |
| Level mostly black | 28 Shader Model 1 shaders fell back to an empty program | SM1 in the shader translator: instruction lengths, `a0`-relative constants, `ps_1_x` texture registers, source and result modifiers |
| UI function missing | Bytes after a call that never returns decoded as a far call, which marked the whole function as data | Such instructions become traps instead |
| Kingmaker froze | msvcr100's `atan` helpers return a result in ZF; the translator dropped flags at `ret`, a stale ZF made `atan` return its argument, and the game added 360 to -2.4e17 forever at single precision | Small leaf functions pass their flags back on return |
| Build-mode markers solid | A stage reading a texture it does not have read white (alpha 1); Direct3D passes the vertex colour through | Such stages pass the previous result on, as Direct3D documents and Wine does |
| About 27 fps | 60% of the game's own work in a level was software x87 | Single and double precision on float/double operands use the host FPU, exactly |

## Status

| Piece | Status |
|---|---|
| Files from Steam, the redistributables | done |
| Prelinker (`tools/sh2_link.py`, `tests/test_sh2_link.py`) | done |
| Translation of the merged image | done, 99.8% of functions |
| Loader, guest DLLs, `steam_api` stand-in (offline) | done |
| Audio (Miles on WINMM and DirectSound), Bink video | done |
| Direct3D 9 on Metal | done for what the game uses; fixed-function lighting and fog missing |
| Game | playable: menus, levels, Kingmaker |
| Exit | ends with a crash report inside msvcr100's `exit`, after the game has shut down |
