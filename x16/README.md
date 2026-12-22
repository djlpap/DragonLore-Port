# Dragon Lore on the Commander X16: a test

An experiment, kept on its own branch: can an 8 MHz 65C02 with a VERA draw Dragon Lore as the PC does?
It has the farm (`CAB1.KFG`), all of it that is out of doors: 176 views, to turn and step between as in
the game. The farmer walks a round of the middle of it, and you see him from wherever you stand: scaled by
his distance, turned the right way, hidden by whatever is in front of him.

There is no game here: no doors, objects, talking or sound, and his round is made up for the test. It has
only been run in the emulator (x16emu), not on a real machine.

It needs **2 MB of RAM** and VERA firmware 0.3.1 or later (for VERA FX). The first version, one view that
fitted a 512 KB machine, is in this branch's history.

## Building

You need [cc65](https://github.com/cc65/cc65), Python 3, and your own copy of the game:

```bash
make KFG=/path/to/CAB1.KFG HNM=/path/to/FARM0001.HNM GAM=/path/to/TMP.GAM
```

`build/` then holds `FARM.PRG`, three `.BIN` files and the `VIEWS` directory (15 MB in all). They contain the
game's artwork, so they are not in the repository.

## Running

Put `FARM.PRG`, the `.BIN` files and `VIEWS` in one directory, on the SD card or for the emulator:

```bash
x16emu -ram 2048 -fsroot . -prg FARM.PRG -run
```

From an SD card it takes about 15 seconds to load.

| Key | |
|---|---|
| left, right | turn |
| up, down | step forward, step back (where the game lets you) |
| space | the farmer stops, or goes on |
| F | as fast as it goes, instead of the game's 25 steps a second |
| H | hide the counter |
| Q | quit (resets the machine) |

## How it works

A 320x200 picture takes half of VERA's 128 KB, so there is no room for a second screen. The farmer is drawn
into sprites, two sets of them, one shown while the other is drawn:

1. his frame's 8x8 tiles are copied from banked RAM to VRAM;
2. VERA FX's affine helper steps through them at the scale wanted, four pixels a write;
3. where scenery stands in front of him, masked FX writes clear his pixels, so the picture shows through;
4. in the vertical blank the sprites are swapped.

The RAM holds his walk in all 8 directions (1.4 MB) and six views at 96 KB. In the time left over between his
steps the program reads the views you could go to next, so they are usually there when you turn.

## What it costs

A step of the farmer, in cycles, over 48 places on his round and views of him, 8 of them close up:

| | On average | At the worst |
|---|---|---|
| Placing him | 30,000 | 30,000 |
| Copying the frame's tiles | 91,000 | 83,000 |
| Scaling | 26,000 | 111,000 |
| Hiding | 15,000 | 32,000 |
| Showing | 2,000 | 3,000 |
| **All** (rounded separately) | **174,000** | **270,000** |

The game's 25 steps a second leave 320,000 cycles each, so it keeps the PC's speed, from any view.

| Changing view | |
|---|---|
| One that is in memory | under 0.1 s, dark for most of it: each view has its own 160 colours |
| One that is not | 0.7 s more, from an SD card by the KERNAL's routines (about 100 KB a second) |

His place on screen, his size and what hides him match the PC renderer. The source pixels picked when
shrinking can be one off, and colours have 12 bits instead of 18.

`test.h` is what measures: build with `FLAGS=-DTEST` and a `cases.h` naming the views and moments.
