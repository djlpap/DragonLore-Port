# The tavern in 3D

A trial: one room of Dragon Lore to walk about in freely. It is a program of its own, beside the port, and
changes nothing in it.

The game shows the tavern as 24 pictures: three standing spots, eight ways to look from each. They were rendered
with one exact camera, so the room's shape can be measured from them. `src/tavern.cpp` is that shape. The
pictures are laid back on to it when the program starts, from **your own game's files**; there are none in here.

## Running it

It needs a graphics card with Vulkan. Put the program beside `DRAGON1` and `DRAGON2` and start it, or name their
folder:

```bash
./tavern3d /path/to/game
```

On Windows it also looks at the CD drives. A folder with just `OBRG.KFG` is enough. If `UPSCALED2.DAT` or
`UPSCALED.DAT` is there too ([AI upscaled views](../README.md#ai-upscaled-views)), it takes those sharper pictures.

| | |
|---|---|
| Mouse (click to catch it, Esc lets it go) | look |
| W A S D or the arrows | walk; with Shift, run |
| Wheel | zoom |
| Tab, held | the game's own picture from the nearest spot, to compare |
| L | new light, or as the game painted it |
| F | the hearth's fire |
| X | shadows on or off (off is quicker on a slow graphics card) |
| F11, H, Esc | full screen, help, quit |

A gamepad's sticks work too (A compares), and on a touch screen the left half walks and the right half looks.

## Building it

With a C++17 compiler, CMake and SDL3 (3.2 or later):

```bash
cmake -S . -B build
```

```bash
cmake --build build --target 3d
```

in the repository's folder; the program is then `build/3d/tavern3d`. This folder also builds on its own. The
shaders are already compiled, in `src/shaders.h`; after changing one, `sh shaders/build.sh` does it again
(it needs `glslangValidator`).

## How it works

- `tavern.cpp`: the room's walls, timbers, roof, tables and so on, in patches (about 500,000 triangles, far more than
  the original's); where the candles are, and what one bumps into.
- `views.cpp`: the pictures, read with the port's own code, and the camera of each.
- `bake.cpp`: finds which pictures see each spot of each patch, and takes the sharpest. What none sees well is
  made of pieces of the same stuff that a picture does show (table wood, timber, rubble, paving, plaster), following its
  grain and as light as what is around it. Colours that a stuff never has came from something before it, and are left
  out. Then dark joints and cracks sink into the floor, the walls and the hearth. A blurred copy of the brightness is kept beside the colours.
- `gpu.cpp` and `shaders/`: draws it with SDL3's GPU calls: light in high range with 4x smoothing, candles and fire that
  light what is near them, the sun through the windows with haze and dust in it, green glass, and glow.
- Shadows (`shaders/shadow.glsl`): each candle, the fire and the sun have a picture of how far off everything is, made once
  at the start, as only the flames move. Their edges are sharp near the thing and soften further off, and sway with the flame.

## Known faults

- What no picture shows is a guess, if of the right wood or stone: under the tables, behind the bar, the far sides of stools.
- The pictures have shadows painted in them, which stay faintly under the new ones.
- A few plates, knives and edges have a speck of what was beside them in the picture.
- It takes some seconds to start, and about 200 MB of the graphics card's memory.
- Nobody is in, and the door doesn't open.

For tests: `--shot FILE.bmp [--size W,H] [--at X,Z,YAW,PITCH] [--view 1-24] [--old]` draws one picture without a
window, and `--walk` checks the way round the room.
