# Dragon Lore on the Commander X16: a test

An experiment, kept on its own branch: can an 8 MHz 65C02 with a VERA draw a Dragon Lore scene as the
PC does? It shows one view (the farm, `CAB1.KFG` view 81) with the farmer walking from the gate up to
you and back. He is scaled by his distance, and the plant and the cart hide him. There is no
game here.

It has only been run in the emulator (x16emu, 512 KB of RAM), not on a real machine.

## Building

You need [cc65](https://github.com/cc65/cc65), Python 3, and your own copy of the game:

```bash
make KFG=/path/to/CAB1.KFG HNM=/path/to/FARM0001.HNM GAM=/path/to/TMP.GAM
```

`build/` then holds `FARM.PRG` and its five `.BIN` files. They contain the game's artwork, so they are
not in the repository.

## Running

Put `FARM.PRG` and the `.BIN` files in one directory, on the SD card or for the emulator:

```bash
x16emu -fsroot . -prg FARM.PRG -run
```

It needs 512 KB of RAM and VERA firmware 0.3.1 or later (for VERA FX).

| Key | |
|---|---|
| left, right | move him to the side |
| space | pause |
| T | turn round |
| F | as fast as it goes, instead of the game's 25 steps a second |
| H | hide the counter |
| Q | quit (resets the machine) |

## How it works

The 320x200 picture takes half of VERA's 128 KB, so there is no room for a second screen. The farmer is
drawn into sprites, two sets of them, one shown while the other is drawn:

1. his frame's 8x8 tiles are copied from banked RAM to VRAM;
2. VERA FX's affine helper steps through them at the scale wanted, four pixels a write;
3. where scenery stands in front of him, masked FX writes clear his pixels, so the picture shows through;
4. in the vertical blank the sprites are swapped.

`convert.py` works out the masks beforehand: one for each depth at which another overlay comes in front.

## What it costs

Cycles a step, averaged over the walk up and back (`make FLAGS=-DTEST=95` prints them in the emulator):

| | Cycles |
|---|---|
| Placing him | 14,000 |
| Copying the frame's tiles | 94,000 |
| Scaling | 37,000 |
| Hiding | 15,000 |
| Showing | 2,000 |
| **All** | **163,000** (239,000 at the worst, when he is nearest) |

The game's 25 steps a second leave 320,000 cycles each, so it keeps the PC's speed with about half the
time over. The copy is the largest part and the same at any distance.

His place on screen, his size and what hides him match the PC renderer. The
source pixels picked when shrinking can be one off, and colours have 12 bits instead of 18.

One view and one walk in two directions take 454 KB of RAM, uncompressed. That, not speed, is what a
whole game would have to solve.
