# DragonLore-Port

A port of **Dragon Lore: The Legend Begins** (Cryo Interactive, 1994) to modern systems
in C++ and SDL2, built by reverse-engineering the original DOS executable `TALES.EXE`.

No game data is included. The port reads the files from your own copy of the game: the
CD archives `DRAGON1` / `DRAGON2`, or loose files extracted from them.

## Contents

| Path | What it is |
|---|---|
| [`FORMATS.md`](FORMATS.md) | The game's file formats, with code addresses in `TALES.EXE` |
| [`port/`](port/README.md) | C++/SDL2 port: file access, all decoders, and the `dlview` data viewer |
| `tools/` | Python reference decoders and research tools |
| `tools/verify/` | Checks: the original decompressor run under an emulator, and C++-vs-Python output hashes |

## Status

Done:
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
  smooth scaling, plain (`--smooth-scaling`) or sharpened (`--sharp-scaling`), and touch
  controls (`--touch`): taps, hold-and-drag for objects, swipes to strike, and clean body
  outlines (`--clean-outlines`) without the blue fringe some bodies have in the satchel, and
  smooth turning (`--smooth-turning`): turning on the spot rotates the view, and on a wide
  screen (`--wide-screen`) the sides black, blurred, a stone border, or carried on from the
  neighbouring views.
- `dragonlore`, the game itself: it starts like the original (intro, main menu) and finds the
  CD archives on its own.
- `dlview`, which plays videos, lets you walk around a location, and browses sprites and sounds.

Next:
- Checking more of the game against the original: most locations and characters have only been
  checked against the code.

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

The decoders themselves are in
`cryo.py` (HNM, KFG, sprites, the HSQ codec) and `hnm4.py` (the cutscene video format), for use
from your own scripts.
