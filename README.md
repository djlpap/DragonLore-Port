# DragonLore-Port

A port of **Dragon Lore: The Legend Begins** (Cryo Interactive, 1994) to modern systems
in C++ and SDL2.

No game data is included. The port reads the files from your own copy of the game: the
CD archives `DRAGON1` / `DRAGON2`, or loose files extracted from them.

## Contents

| Path | What it is |
|---|---|
| [`FORMATS.md`](FORMATS.md) | The game's file formats, with code addresses in `TALES.EXE` |
| [`port/`](port/README.md) | C++/SDL2 port: file access, all decoders, and the `dlview` data viewer |
| [`x16/`](x16/README.md) | The game for the Commander X16 (2 MB), and the converter that makes its files from your copy of the game |
| [`3d/`](3d/README.md) | A trial: the farm, its cabin, the road, the standing stones, the stone gates, the circle of thrones, the burial chamber, the catacombs, the hall under them, the Dragon Knight's tomb, the kennel, the pasture and the tavern in 3D, to walk about in |
| `tools/` | Python reference decoders and research tools |
| `tools/verify/` | Checks: the original decompressor run under an emulator, and C++-vs-Python output hashes |

## Building

With [CMake](https://cmake.org) 3.16 or newer, from this folder:
```bash
cmake -S . -B build
```
Then what you want: the PC port, which needs a C++17 compiler and SDL2, into `build/port`:
```bash
cmake --build build --target sdl
```
or the Commander X16's program, which needs [cc65](https://cc65.github.io), into `x16`, beside the converter that makes the game's files:
```bash
cmake --build build --target x16
```
Where CMake uses make, `make sdl` and `make x16` in `build` do the same. Each needs only its own tools. For how to get them, and Windows, see
[`port/README.md`](port/README.md#build) and [`x16/README.md`](x16/README.md#making-it).

There is also a trial in 3D: the farm, its cabin, the road, the standing stones, the stone gates, the circle of thrones, the burial chamber, the catacombs, the hall under them, the Dragon Knight's tomb, the kennel, the pasture and the tavern, to walk about in ([3d/README.md](3d/README.md)). It needs SDL3, and
is made with `cmake --build build --target 3d`.

## Status

- Reading the CD archives, with the same fallback to loose files on disk as the game.
- Decoding the old Cryo HNM video and its two compression schemes, the HNM4 cutscene
  format, the KFG location views with their foreground overlays, sprite banks, the font,
  VOC/MUS audio, sound banks, GLD sound cues and PLS lip-sync.
- Navigation: the view graph, hotspots and cursors, moving between locations,
  doors (`VARIABLE.POR`) and transition animations.
- Save games: the full layout, with the location, view, satchel, object states and
  equipped weapon decoded; `dlview walk --save` starts from a save.
- Objects and obstacles drawn in views; taking objects, the satchel and equipping.
- The script system (`COND.*`): the format, an interpreter for most of the 62 opcodes,
  and scripts run from doors, obstacles, objects and VID hotspots.
- Dialogue: the 287 lines with their voice clips, lip-synced talking heads and
  subtitles, started from scripts; `dlview talk` plays any character's lines.
- Characters in the scenes: their positions and paths (KFG block g0), the camera
  projection and scaling, animation frames from `MO\*.HNM`, hiding behind nearer
  furniture, and clicking a character to run its `CONDCLIC.MON` script (e.g. to talk).
- Character behaviour as `TALES.EXE` runs it: walking their paths, waiting when you come near,
  chasing, stepping and attacking in a fight, going round obstacles with the location's collision
  map (KFG block g2), fetching dropped objects, and thieves throwing what they carry.
- Combat: the game's dice, hit chances, weapon and armour damage, weapon swings, the
  `CONDHIT`/`CONDTAPE`/`CONDDEAD.MON` scripts, characters hurt, parrying, dying and searched,
  and the player's death; weapon swings and blood from `AR\*.HNM`; magic with the Spell Book:
  the rune bar, spells recognised from three runes, mana, flying and bursting spells from `MN\*.HNM`,
  and their `COND.MAN` scripts; mana and skill regeneration.
- Music and background sounds for each location (`AMBI.BIN`), with the game's sequencer.
- All 62 script opcodes, including the final trial, the Spell Book and the special map places,
  and using objects on yourself (potions, the Spell Book) through the figure in the satchel.
- The game's menus (`MENU0001.HNM`): the main menu, the game menu (Esc), loading and saving in
  the four `DRAGON.S1`..`S4` slots, options, the intro, and a new game at the farm.
- Saving and loading games in the game's own format: saves the port writes are byte-for-byte
  what the game writes for the same state (all 8 saves seen so far rewrite identically).
- The satchel screen as the game draws it (click the top-left corner): your figure with what you
  wear, the satchel's 20 slots, and dead characters' bodies and belongings.
- The original's mouse: the left button moves and interacts, the right one fights, casts and drops
  the object held into the scene, where it stays (and is saved) until picked up again.
- Conversations over the scene in black and white, with yellow subtitles at the top.
- The stats screen (click your head in the satchel with an empty hand), object names on screen,
  characters' sound effects (`SD\*.SND`, cued per animation frame), the zoom when leaving a
  location forward and the jolt when you are hurt.
- Enhancements, in the Enhancement Options menu (F1; off by default, not in the original, kept in `DLPORT.CFG`):
  life and mana bars (`--bars`), enemy improvements, so characters don't go idle or freeze
  after blocked side-steps (`--better-enemies`), no damage (`--no-damage`), fades between scenes (`--fade`) and
  smooth scaling, plain (`--smooth-scaling`), sharpened (`--sharp-scaling`) or with views enlarged by AI (`--ai-scaling`), and touch
  controls (`--touch`): taps, hold-and-drag for objects, swipes to strike, and clean body
  outlines (`--clean-outlines`) without the blue fringe some bodies have in the satchel, and
  smooth turning (`--smooth-turning`): turning on the spot rotates the view, and on a wide
  screen (`--wide-screen`) the sides black, blurred, a stone border, or carried on from the
  neighbouring views, autosave (`--autosave`), on entering each location, and an automatic map (`--map`, M), also as a mini-map (`--mini-map`)
  drawn as you explore.
- `dragonlore`, the game itself: it starts like the original (intro, main menu) and finds the
  CD archives on its own.
- The whole game on the Commander X16, an 8-bit computer: see [`x16/`](x16/README.md).
- `dlview`, which plays videos, lets you walk around a location, and browses sprites and sounds.

## How the decoders are checked

1. `tools/le_load.py` loads `TALES.EXE` into memory, and `tools/verify/emu_decomp.py` runs
   the game's own decompressor under the Unicorn emulator, comparing every frame
   byte-for-byte with the Python decoder.
2. `port/tests/decode_test` and `tools/verify/hash_frames.py` hash every decoded frame,
   view, sprite and sound. The C++ and Python outputs must be identical.

The HNM4 decoder is checked visually only, because its code relies on segment registers
that the emulator setup doesn't reproduce.

## Python tools

They need Python 3 with Pillow (`pip install pillow`); the emulator check also needs `unicorn`.
How to run each tool is also written at the top of its file.

### Getting files out of the CD archives

The game keeps almost everything in two big archives on the CD, `DRAGON1` and `DRAGON2`.
`archive.py` lists and extracts them; files keep their folders (`A4\`, `MO\`, `SD\`, ...).
List everything in an archive (offset, size, name):
```bash
python3 tools/archive.py D:/DRAGON1 list
```
Extract both CDs into one folder (the tools below expect a file's companions next to it, so one
folder is simplest):
```bash
python3 tools/archive.py D:/DRAGON1 extract game
```
```bash
python3 tools/archive.py E:/DRAGON2 extract game
```
Or only the files matching a pattern (`*` and `?` wildcards, `/` between folder and name; quote it
so the shell leaves it alone):
```bash
python3 tools/archive.py D:/DRAGON1 extract out "*.KFG"
```
```bash
python3 tools/archive.py D:/DRAGON1 extract out "A4/VACHE*"
```
The port and `dlview` can read the extracted folders in place of the archives:
`--data game`.

### Turning pictures and videos into image files

`extract.py` goes through a folder of extracted files (and its subfolders) and writes PNGs, keeping
the folder layout:
- each video (`.HNM`, `.LIP`): every frame as `NAME_000.png`, `NAME_001.png`, ..., and for the
  cutscene format (`A4\`) also an animated `NAME_anim.gif`;
- each location (`.KFG`): every view, with its furniture drawn in, as `NAME_node01.png`, ...;
- each sprite bank (`.SPR`): every sprite as `NAME_000.png`, ... (transparent background).
```bash
python3 tools/extract.py game images
```
It can take a long time over a whole archive, so to get one video or location, put just that file in
a folder of its own first:
```bash
python3 tools/archive.py D:/DRAGON1 extract one "A4/VACHE02.HNM"
```
```bash
python3 tools/extract.py one images
```

### Reports on the game's data

These print what is in a file; most take the extracted files as arguments.

| Tool | What it shows | Example |
|---|---|---|
| `world.py` | The world table: locations, animations, characters | `python3 tools/world.py game/TMP.GAM` |
| `save.py` | A save game: location, view, satchel, objects | `python3 tools/save.py DRAGON.S1 game/TMP.GAM game/SMALLENG.BIN` |
| `cond.py` | A script file, decoded rule by rule (or one script) | `python3 tools/cond.py game/COND.POR 12` |
| `dialogue.py` | Every character's lines with their voice files | `python3 tools/dialogue.py game/DRAGENG.BIN game/TMP.GAM` |
| `actors.py` | Where a location's character stands in each view | `python3 tools/actors.py game/CAB1.KFG game/VARIABLE.MON game/TMP.GAM` |
| `ambience.py` | A location's music and background sounds | `python3 tools/ambience.py game/AMBI.BIN game/TMP.GAM game/SD CAB1` |
| `combat.py` | A fight with a location's character (by number, see `dlview locations`), blow by blow | `python3 tools/combat.py game 54 --weapon 2` |
| `upscale.py` | All views enlarged 4 times by a small AI model on your own computer, for the port's Scaling: AI upscaled; with `--people` the characters, for the [3D trial](3d/README.md) (see [below](#ai-upscaled-views)) | `python3 tools/upscale.py game` |

The decoders themselves are in
`cryo.py` (HNM, KFG, sprites, the HSQ codec) and `hnm4.py` (the cutscene video format), for use
from your own scripts.

### AI upscaled views

`upscale.py` enlarges the game's 9,000 views from 320x200 to 1280x800, once, on your own computer and from your own
copy of the game. The port then shows them with *Scaling: AI upscaled* (F1, Picture).

1. Install [Python](https://www.python.org/downloads/) 3.10 or newer.
2. Put `upscale.py`, `upscale.bat`, `upscale-better.bat`, `cryo.py` and `archive.py` from `tools/` in the folder of `dragonlore`, beside `DRAGON1` and
   `DRAGON2`. With the game on its CDs, have one in the drive: run it once for each.
3. On Windows, double-click `upscale.bat`. Elsewhere:
```bash
python3 -m pip install numpy pillow ncnn
```
```bash
python3 upscale.py
```

It needs no graphics card. On a processor with 4 cores it took 0.6 seconds a view, so about an hour and a half for all, and the pictures
take about 1.4 GB, all in one file, `UPSCALED.DAT`. Ctrl+C stops it; started again it carries on, and what is done can be used already.
The first version made a folder `UPSCALED` with a file for each view: its pictures are moved into the file, not made again.
To try a few places first (the farm and the tavern):
```bash
python3 upscale.py --only CAB1 OBRG
```

There is a better model too, `RealESRGAN_x4plus`, with cleaner edges and more texture:
```bash
python3 upscale.py --better --only CAB1 OBRG
```
(or `upscale-better.bat`, which does all without `--only`). It is about 20 times as much work: 13 seconds a view on the same processor, some 33 hours for
the whole game. It uses a graphics card (Vulkan) by itself if there is one that is faster; `--cpu` keeps it from that. Its pictures go to
`UPSCALED2.DAT`, which the port takes first, and what isn't in it comes from `UPSCALED.DAT`: so one can do the favourite places with it, or a
night's worth at a time. Deleting `UPSCALED2.DAT` goes back.

The characters can be enlarged too, outlines and talking heads with them. For now only the [3D trial](3d/README.md) uses them, for the farmer's skin and the dog's:
```bash
python3 upscale.py --only FARM0001 DOGI0001
```
They go to a file of their own, `UPPEOPLE.DAT` (`UPPEOPLE2.DAT` with `--better`). His 387 pictures took 6 minutes; `--people` does every character.

The pictures come from the game's: please don't share them.

## License & Legal

### Engine & Tools Source Code
**DragonLore-Port** (including the C++ engine and Python tools) is licensed under the **GNU General Public License v3.0 (GPLv3)**. See the [LICENSE](LICENSE) file for details.

### Third-Party Libraries (SDL2, SDL3)
Pre-compiled Windows binary releases statically link **Simple DirectMedia Layer** (SDL2; SDL3 for the 3D trial), which is distributed under the [zlib License](https://libsdl.org):

`port/third_party/stb_image.h`, which reads the enlarged pictures, is by Sean Barrett and others, in the public domain.
`tools/upscale.py` fetches a model of [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN), copyright (c) 2021 Xintao Wang, under the BSD 3-Clause License. The model is not in this repository.

> Simple DirectMedia Layer (SDL2)  
> Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>  
>  
> This software is provided 'as-is', without any express or implied warranty. In no event will the authors be held liable for any damages arising from the use of this software.  
>  
> Permission is granted to anyone to use this software for any purpose, including commercial applications, and to alter it and redistribute it freely, subject to the following restrictions:  
>  
> 1. The origin of this software must not be misrepresented; you must not claim that you wrote the original software. If you use this software in a product, an acknowledgment in the product documentation would be appreciated but is not required.  
> 2. Altered source versions must be plainly marked as such, and must not be misrepresented as being the original software.  
> 3. This notice may not be removed or altered from any source distribution.

### Original Game Assets & Disclaimer
* **No original code or assets included:** This repository contains only clean-room engine code and data analysis tools. You must supply your own legally obtained copy of *Dragon Lore: The Legend Begins* (`DRAGON1` / `DRAGON2` CD archives or extracted files) to play.
* **Unofficial project:** DragonLore-Port is an independent, fan-made reimplementation and is not affiliated with, endorsed by, or supported by Cryo Interactive or the current copyright holders of *Dragon Lore: The Legend Begins*.

