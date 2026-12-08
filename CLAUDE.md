# Working rules for this repository

## Publishing
- Meant to be public. Push, add remotes or publish only when asked.
- Nothing personal or machine-specific: no home paths, device IDs or email
  addresses. Use placeholders in docs.

## Game files never enter the repo
- Never commit Firefly's, RAD's, Microsoft's or anyone else's binaries, data,
  generated code or disassembly dumps. `.gitignore` blocks the usual names.
- Tests run from synthetic data alone (`tests/`), so they pass without the game.
- Work that needs the game reads it from outside the repository (by default
  `../steam_depot/40960/depot_40961`, Steam depot 40961 of app 40960).

## The engine
- `engine/` holds the translator, runtime, Windows layer and Direct3D 9 on
  Metal, copied from scimitar-recomp (GPL-2.0-or-later) and changed here; NOTICE
  lists the changes. This repository is standalone: it does not build against,
  or push to, a scimitar-recomp checkout. Keep NOTICE current when the engine
  changes.

## Target modules (reference facts)
- `Stronghold2.exe`: PE32, MSVC 10 (2020 Steam Edition build), image base
  0x400000 with base relocations, SHA-1 `4e0f4d29cd5cb553b9cdb6d2149b7c37325281eb`.
- The executable and the game's DLLs are prelinked into one image
  (`tools/sh2_link.py`); facts and the module list in docs/SH2_WINDOWS.md.

## Check
```bash
cmake -S . -B build && cmake --build build -j 10 && ctest --test-dir build --output-on-failure
```
