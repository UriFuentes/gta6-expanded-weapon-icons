# Building the Linux version (experimental)

One library (`.so`) has the ways in for both kinds of native Linux launcher: PengVIn's mod interface and
VISE plugins (nativ64). Launchers that run through Proton load the Windows `.asi`, which can be built on
Linux too.

1. `gun_art.bin` is not part of the source, because it is made from the game's models. Take it out of a
   released mod:

       python3 native/extract_art.py ExpandedWeaponIcons.asi src/preview/gun_art.bin

2. The library, with g++ or clang (C++20):

       bash native/build.sh

3. The `.asi`, with clang, lld, llvm and Microsoft's CRT and SDK files from xwin or cargo-xwin, whose
   license you have to accept there. Run it after step 2, which empties the output folder:

       WIN_SDK=/path/to/xwin bash native/build_proton.sh

Both end up in `native/dist/expanded-weapon-icons`. On Windows, `tools\build.ps1` builds the `.asi` as before.

## Tests

With GoogleTest installed and your own copy of the game (1.0.2.1):

    bash native/tests/run.sh /path/to/game_scarlett_master.exe
    bash native/tests/library.sh /path/to/game_scarlett_master.exe [folder of VISE's Linux bundle]

## Files

| File | What it is |
| --- | --- |
| `entry_pengvin.cpp`, `entry_vise.cpp` | The two ways in |
| `host.h`, `host.cpp` | What the mod needs from a launcher |
| `memory_guard.cpp`, `find_image.cpp` | Guarded memory and the search for the game, which VISE on Linux does not offer |
| `sdk/` | The launchers' interfaces: PengVIn (MIT) and VISE (MIT, `LICENSE-VISE`) |
