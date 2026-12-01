# Dragon Lore: C++/SDL2 port (work in progress)

This port reads the original game data from your own copy: the CD archives
`DRAGON1` / `DRAGON2`, or loose files extracted from them. No game data is
included here.

So far it contains the engine's file access and every decoder confirmed in
`../FORMATS.md`, plus `dlview`, a viewer for exploring the data. The game
logic (scripts, navigation, dialogue, combat) is not ported yet.

## Build

Needs CMake 3.16+, a C++17 compiler and SDL2.

Linux:
```bash
sudo apt install cmake g++ libsdl2-dev
cmake -S . -B build
cmake --build build -j
```

Windows (Visual Studio with vcpkg):
```bat
vcpkg install sdl2:x64-windows
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake
cmake --build build --config Release
```

## dlview

```
dlview [--archive PATH]... [--data DIR]... [--scale N] COMMAND NAME
  list [TEXT]   list files, optionally only names containing TEXT
  play NAME     play a video: old HNM, HNM4 (with its .GLD sound cues), .LIP
  loc NAME      step through the viewpoints of a location (.KFG)
  spr NAME      browse a sprite bank (.SPR) or CURSOR.BIN
  sound NAME    play a .VOC/.MUS file or the clips in a .SND bank
  --shot FILE.bmp --after N   no window: run N steps, save a screenshot, exit
```
Names are case-insensitive and can use `\` or `/`, e.g. `A4/VACHE01.HNM`.
As in the game, archives are searched first, then loose-file folders.

Examples:
```bash
build/dlview --archive D:/DRAGON1 play A4/INTRO.HNM
build/dlview --archive D:/DRAGON1 loc OBRG.KFG
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 list KFG
```

Keys: Esc quits, Space pauses (or replays a sound), Left/Right step through frames,
views, sprite pages or sound clips. In `loc`, O toggles the furniture overlays. In
old-format videos, T toggles transparency and A toggles accumulating frames.

## Checking the decoders

`decode_test FILE...` prints a hash of every decoded frame, view, sprite and sound.
`../tools/verify/hash_frames.py` prints the same from the Python reference decoders,
which are themselves checked against the original TALES.EXE code
(`../tools/verify/emu_decomp.py`). The two outputs should be identical:
```bash
build/decode_test FILES... > cpp.txt
python3 ../tools/verify/hash_frames.py FILES... > py.txt
diff cpp.txt py.txt
```
