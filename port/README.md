# Dragon Lore: C++/SDL2 port (work in progress)

This port reads the original game data from your own copy: the CD archives
`DRAGON1` / `DRAGON2`, or loose files extracted from them. No game data is
included here.

So far it contains the engine's file access and every decoder confirmed in
`../FORMATS.md`, plus `dlview`, a viewer for exploring the data. Navigation,
scripts, dialogue and characters work in `dlview walk`; combat is not ported yet.

## Build

Needs CMake 3.16+, a C++17 compiler and SDL2. The commands below are for this folder; from the one above, `--target sdl` builds the same (see the
main README), with the same options.

Linux:
```bash
sudo apt install cmake g++ libsdl2-dev
cmake -S . -B build
cmake --build build -j
```

Windows with MSYS2 (UCRT64 shell). Builds a single static `dlview.exe` that needs
no SDL2 or GCC DLLs, so you can copy it anywhere:
```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-SDL2
cmake -S . -B build -G Ninja
cmake --build build
```
In the MINGW64 shell, use the same packages with `mingw-w64-x86_64-` instead of
`mingw-w64-ucrt-x86_64-`.

Windows with Visual Studio and vcpkg (not tested yet):
```bat
vcpkg install sdl2:x64-windows-static
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static -DDL_STATIC=ON
cmake --build build --config Release
```

### Static linking (`DL_STATIC`)

| Platform | Default | With `DL_STATIC=ON` |
|---|---|---|
| MinGW / MSYS2 | ON | SDL2, libgcc, libstdc++ and winpthread are linked in; only Windows system DLLs remain |
| Linux / macOS | OFF | SDL2 and the C++ runtime are linked in; the system C library stays shared, because SDL needs it to load audio and video drivers |
| MSVC | OFF | SDL2 and the C++ runtime (`/MT`) are linked in |

Set it with `-DDL_STATIC=ON` or `-DDL_STATIC=OFF`. Static linking needs the static
SDL2 library (`SDL2::SDL2-static`); the configure step stops with a message if it
isn't installed.

## dragonlore: the game

`dragonlore` (`dragonlore.exe` on Windows, a window with no console) starts as the original
does: the Cryo and Mindscape logos, the intro, then the main menu (a click skips a logo or the
intro). Put it next to the CD archives `DRAGON1` and `DRAGON2`,
or in an installed game's folder; it also looks at the root of drives D: to Z: for a mounted
CD. Otherwise:
```
dragonlore [--archive PATH/DRAGON1] [--archive PATH/DRAGON2] [--data DIR] [--save-dir DIR]
           [--scale N] [--fullscreen] [--bars] [--better-enemies] [--no-damage] [--fade] [--smooth-scaling | --sharp-scaling | --ai-scaling]
           [--touch] [--autosave] [--map | --mini-map] [--clean-outlines] [--smooth-turning] [--goto LOC[:VIEW]]
```
Saves are `DRAGON.S1`..`DRAGON.S4` in the current folder (or `--save-dir`), in the game's own
format, so they work with the original too. Esc opens the game menu, F11 or Alt+Enter switches
fullscreen (so does Full screen in the Enhancement Options menu, F1).

Four location pictures are damaged on the CD (a stripe of garbage in FAA2 view 113, FEG1
views 8 and 114, MAGU view 53); the first release of the game had them intact, and the port puts
the 64 damaged bytes right as the location loads, so they look as they were meant to. In a
fifth, HELE view 64 (the mountain road), one standing stone has lost its 6-byte header on the CD and
showed as a black hole; the stone itself is intact, and the port draws it.

F1 opens the Enhancement Options menu (with a plain arrow pointer): changes that are not in the original, all off by default,
over the game, which stands still meanwhile. Its first page leads to three others:

| Page | Options |
|---|---|
| Picture | Scaling, Wide screen, Full screen, Smooth turning, Fade between scenes, Clean body outlines |
| Help in the game | Life and mana bars, Automatic map, Enemy improvements, No damage |
| Saves and controls | Autosave, Load an autosave, Restart after the ending, Touch controls |

Up/Down and Enter, or the mouse, choose; Left/Right change an option either way; below is a line on what it does. Esc (or
the right button) goes back a page, F1 to the game. They are kept in `DLPORT.CFG` next to the saves
(the saves themselves stay the game's own format):
- **Life and mana bars** (`--bars`): your life (and mana with the Spell Book) and the life of the
  character you fight, as bars at the top.
- **Enemy improvements** (`--better-enemies`; `--steady-foes` still works): a character that
  keeps side-stepping into walls beside you no longer forgets it was fighting. In the original its stack of modes can fill up, and it
  stays idle without striking back, or stands frozen (see FORMATS.md). A side-step into a wall
  is given up instead of going round, which in the original can freeze it on the spot.
- **No damage** (`--no-damage`): blows, traps and deadly scripts leave your life as it is.
- **Fade between scenes** (`--fade`): a new view, an animation or a conversation cross-fades in
  (0.6 s) instead of cutting. Menus and the satchel don't fade.
- **Smooth scaling** (`--smooth-scaling`): the 320x200 picture is enlarged 3x (960x720, with
  the 4:3 stretch) with a bicubic (Catmull-Rom) filter, then shown with linear filtering,
  instead of square pixels. The pictures are pre-rendered 3D rather than pixel art, so the
  pixel-art scalers (Scale2x, hqx, xBR) find little to work on; a bicubic suits them better.
  **Smooth and sharp** (`--sharp-scaling`), the third choice of the same option, first sharpens
  the 320x200 picture with a contrast-adaptive filter (after RCAS in AMD's FSR 1.0), so the
  enlarged picture keeps its edges and texture without halos. Both run every frame (about 5-6 ms
  a frame on one core) and need nothing prepared in advance.
  **AI upscaled** (`--ai-scaling`), the fourth, shows the views as a small AI model enlarged them beforehand, 4 times as wide and
  high: `../tools/upscale.py` makes them on your computer from your copy of the game (see the main README), and the port
  looks for their file `UPSCALED.DAT` (and `UPSCALED2.DAT`, of `--better`, which goes first) beside the game's files, the saves and in the current folder. They are shown wherever the
  frame is the bare view, also while turning, in fades and at the sides of a wide screen; characters, objects, the weapon,
  films and conversations are smooth and sharp. A view without a picture, or whose picture isn't of that view, is too.
- **Touch controls** (`--touch`): for a touch screen (fingers reach the game as the left
  button; with the option on, the left button of a mouse works the same way, to try it).
  Unlike the other options it follows the computer until you switch it in the Enhancement Options menu: on
  if the computer has a touch screen (on Windows the system is asked; elsewhere SDL's touch
  devices), or as soon as a finger touches it, else off. Once switched, your choice is kept
  in `DLPORT.CFG`.
  - **Tap**: a click: move, take, use, talk, skip. Tapping a second time straight away
    on an object just taken puts it in the first free slot of the satchel.
  - **Hold, then drag**: carry an object (lying in the scene, or in the satchel, or worn)
    and let go where it goes (in the satchel the object comes up once the finger moves, so a
    hold there without moving is the right button: on a bag it opens it): on a hotspot or a character it is used there, on the satchel
    corner it goes in the satchel, on bare ground it is put down. Holding an object already,
    a drag carries it the same way.
  - **Swipe** (a quick stroke): a blow toward that side, as a right-click in the weapon's
    zone on that side (left, right, or the middle: up for its upper half, down for its lower
    half). With the Spell Book a swipe casts the runes chosen.
  - **Hold** without moving, or a **two-finger tap**: the right button (put down what you
    hold, leave a map or the book, close the satchel).
  - **Top-left corner**: the satchel, as in the original (a tap there closes it too).
    **Top-right corner**: the game menu; hold it for the Enhancement Options menu. In that menu a tap
    on a line chooses it or switches it, and a tap on the bottom line goes back a page.
  The pointer isn't drawn after a touch (an object carried still is).
- **Full screen** (`--fullscreen`): the game fills the screen, as F11 or Alt+Enter do; for a
  touch screen with no keyboard. F11 and Alt+Enter switch the option too, and it is kept, so the
  game opens the way it was left.
- **Restart after the ending**: once the ending and the closing film have played, the game starts
  again from the Cryo logo, as when it is first opened, instead of quitting as the original does.
- **Smooth turning** (`--smooth-turning`): turning left or right on the spot
  rotates the view for 0.35 s instead of cutting. Each spot has views facing 8 ways, 45 degrees
  apart, and each sees 72 degrees across (focal length 220 on a 320-pixel picture), so two
  neighbours overlap; the angles between are made from the two pictures, each column cast as a
  ray into both. The pictures were rendered separately and never match exactly, so rather than
  switching from one to the other (a seam that sweeps across), they are mixed in the middle of
  the turn, each fading out near its own edges, and past one picture's top or bottom the other
  gives the pixel. The pictures don't always line up exactly: near things stand a little apart
  in the two, so they can show twice for a moment mid-turn. In the stair towers, where a turn's
  views carry no position or facing (ESC1 has all 0), the turn cursor decides it is a turn. Only the pictures as they were drawn
  turn (the weapon, the object in hand, the runes, the bars and the pointer stay where they are,
  over it). The location's character is taken out of both pictures and drawn once over the
  turn (with both copies in the mix it looked split mid-turn), turning with the scene: from
  whichever of the two views has it nearer its middle (each draws it as a flat picture facing
  that view, which carried far into the other would look squeezed), hidden where the views
  have something in front of it; other moving scenery is carried along with its picture and may look off
  until the turn ends, which lands exactly on the original view. Turns that play an animation, and
  steps forward or back, are as before. With fades on, a turn doesn't also fade.
- **Autosave** (`--autosave`): the game saves by itself when you enter a location, once you can act
  there, as `DRAGON.AUT` beside your own four saves (which it never touches); the one before is kept as `DRAGON.AU2`, should
  you have come in with no chance to live. When you die, or lose the trial, a page then asks whether to carry on
  from one of them or go to the main menu. **Load an autosave...** in the same menu shows that page at any
  time. They are in the game's own format: renamed to `DRAGON.S1` the original loads them.
- **Automatic map** (`--map`): **M** shows a map of the location, with an arrow where you are and
  the way you face (touch: hold the top left corner). It is drawn as you explore, from the game's own
  navigation table: the ground you have walked, thin lines for steps you have seen but not taken, and
  a letter at each way out you have seen, listed with where it leads once you have been there. The
  names are the port's: the game has none. The stair towers and some places under water have no positions in the
  game's data, so there only the list shows. What you have seen is kept beside each save while the option is on (`DRAGON.S1.MAP`),
  as the saves stay the game's own format; a save without it begins with an empty map.
  Its third setting, **M key and mini-map** (`--mini-map`), also shows what is around you in a small see-through panel, north
  up: ground walked, steps not taken yet, blue dots for ways out, and an arrow for you. It is at the picture's bottom right, or on a
  16:9 or wider screen beside the picture (with the wide view: in the screen's corner). It isn't there in films, conversations,
  menus and the satchel, nor where the game has no positions, and clicks go through it.
- **Clean body outlines** (`--clean-outlines`): some characters' bodies, shown when you search
  them, were drawn against blue and keep a fringe of bluish pixels along their edges (in the
  original too). With this on, a bluish pixel on the edge goes unless blue lies inside the
  figure within 2 pixels, so blue that belongs to it (a cloak, trousers) stays.
- **Wide screen** (`--wide-screen black|blurred|decorative|wide`): the picture is 4:3; on a wider
  window or screen the room either side of it can be **black** (as the original), **blurred**
  (the picture itself enlarged twice, blurred and darkened, so its colours carry on past its
  edges, as phone videos are shown on a TV; the pointer is left out of it, its place filled
  from the colours around), **decorative** (dressed
  stone blocks drawn by the port, in the colour of the game's own stone, taken from the wall in
  ENTR's first view when it's there, darker away from the picture, with a gilt edge beside it), or **wide view**: the scene carried on
  from the views a turn left and right would show, projected as smooth turning does (each view
  sees about 72 degrees, 45 apart, so they cover the sides of a 16:9 screen and more). A few
  sides where the next view doesn't carry the scene on properly stay blurred (in TOUR, beside
  the door: view 27's right, view 29's both and view 32's left). Wide view
  shows the views as they were drawn: objects lying about appear only in the middle picture.
  The location's character does carry on into the sides (while turning too), as far as they
  reach, in their projection, its outline smoothed: also when the game itself has it just off
  the picture; in the picture its outline is smoothed only where it ends (the game also smooths
  it along the screen's edge, a stripe once the sides carry it on). In the sides the side
  views' own overlays that stand nearer than it (seen from
  those views) hide it, as the game's do in the picture; the rest of a side picture has no
  depth, so where a view drew something as background, the character passes in front of it.
  Pointing at its part in a side acts on its part in the picture in that row (to talk or
  fight); one wholly out in the sides is out of the game's view and can't be reached. Weapon
  swings stay in the picture: the game's swing frames stop at the screen's edge. With any of
  the four, the pointer can move out into the sides, where it acts as at the picture's nearest
  edge (on the nearest hotspot within 32 columns of it, usually a turn), and it is drawn whole
  across the
  picture's edge. The sides are scaled up as the picture is (square pixels, or with smooth
  scaling through the same scaler), so they are as sharp; blurred sides are filtered. The views weren't all rendered alike:
  most locations see 72 degrees across (focal length 220), some more or less (FEG1 about 190,
  ENTR and TUNE about 265), and some only meet edge to edge, 45 degrees across (BAR1). The port
  works out each location's focal length from its views the first time it's needed (smooth
  turning uses it too), and lines each side picture up with the middle one where they see the
  same things, turning it up to 5 degrees and shifting it up to 14 rows. A side picture that
  still doesn't match (the turn leads somewhere the view doesn't carry on) is left out, and
  that side stays blurred, as do the rows a side picture doesn't reach (past its top or
  bottom). The last 16 columns either side of the picture (while turning too) fade into the side
  pictures' view of them, so the change is a blend rather than a cut (the scenery only:
  characters, bodies, objects, the weapon, the bars and the pointer are left alone). Past the picture's edges the
  sides are projected more gently than a flat view would carry on: the angle grows steadily
  across them, as it does at the edge, so turning doesn't sweep the far sides by ever faster.
  Where there are no views either side (animations, conversations, the satchel, menus, the
  Spell Book) it is blurred instead. During a
  smooth turn the sides turn with the picture, and with fades on they fade with it.

The switches turn an option on at the start, whatever the file says. Everything below about `walk` applies to the game.

To start somewhere else (for testing, or to make a save for the original without playing up
to that point), give `--goto` a location name or number and optionally a view:
```
dragonlore --goto PONT
dragonlore --goto GRAN:183
dragonlore --goto PONT --give 5 --give 1
```
`--give N` (repeatable) puts object N in the satchel first, for example 5, the Curved Sword, and
1, the Wooden Shield, so you can fight; `dlview objects` lists the numbers.
This starts a new game there with no intro (an empty satchel and the story at its start). Save
from the game menu (Esc, Save Game) or with F5; the `DRAGON.S1`..`S4` files work in the original
game too: copy them into its folder. `dlview locations` lists every location's number, name and
character (and how many views it has, if its file is available).

## dlview

```
dlview [--archive PATH]... [--data DIR]... [--scale N] COMMAND NAME
  list [TEXT]   list files, optionally only names containing TEXT
  play NAME     play a video: old HNM, HNM4 (with its .GLD sound cues), .LIP
  loc NAME      step through the viewpoints of a location (.KFG) in file order
  walk [NAME]   walk around a location: click hotspots or use the arrow keys;
                with --save FILE, starts where the save was (NAME optional)
  save FILE     print a summary of a save game (DRAGON.S1..S4)
  talk C [L]    play character C's lines (or only line L): talking head, voice, subtitle
  run COND.xxx N   run script N of COND.POR/BLK/VID/OBJ and report what it changed
                (with --save, against that save; --hold OBJECT puts an object on the cursor)
  game          start as the game does: the intro (a key or click skips it), then the main
                menu; Start Game plays the opening at the farm
  actors LOC.KFG   print where the location's character stands and how it is drawn in
                each view (the same report as ../tools/actors.py)
  ambience LOC.KFG [SECONDS]  the location's music and background sounds, and what plays
                over the first SECONDS (the same report as ../tools/ambience.py)
  fight LOC.KFG    fight the location's character blow by blow with the game's dice
                (the same report as ../tools/combat.py); --weapon N sets the weapon class,
                --spell N casts spell N each round
  spr NAME      browse a sprite bank (.SPR) or CURSOR.BIN
  sound NAME    play a .VOC/.MUS file or the clips in a .SND bank
  --shot FILE.bmp --after N   no window: run N steps, save a screenshot, exit
  --click X,Y   with --shot: click at X,Y (320x200 screen) first; may be repeated
  --key NAME    with --shot: press a key first (SDL key name, e.g. Right, PageDown)
  --wait N      with --shot: run N steps between clicks and keys
  --rclick X,Y  with --shot: right-click at X,Y
  --tap X,Y, --dtap X,Y, --press X,Y   with --shot and --touch: a tap, a double tap, a hold
  --swipe X,Y,X2,Y2, --drag X,Y,X2,Y2  with --shot and --touch: a swipe; a hold, then a drag
  --save-to FILE with walk: where F5 saves and F9 loads (default DLVIEW.S1)
  --save-dir DIR with walk: where the menus' DRAGON.S1..S4 slots are (default: current folder)
  --menu        with walk: start at the game's main menu
  --goto LOC[:VIEW] with game (and dragonlore): a new game at that location, no intro
  --give N      with game --goto: put object N in the satchel (repeatable)
  --no-smooth   draw characters with hard edges (the game smooths them, as the port does by default)
  locations     list every location: number, name, character, views
  objects       list every object's number and name
  --bars        with walk (and dragonlore): enhanced, not in the original: life and mana bars
  --better-enemies with walk (and dragonlore): enhanced: characters don't go idle or freeze after blocked side-steps
  --no-damage   with walk (and dragonlore): enhanced: nothing lowers your life
  --fade        with walk (and dragonlore): enhanced: cross-fades between scenes
  --smooth-scaling with walk (and dragonlore): enhanced: bicubic scaling instead of square pixels
  --sharp-scaling  with walk (and dragonlore): enhanced: the same, sharpened first
  --touch       with walk (and dragonlore): enhanced: touch controls (taps, holds, drags, swipes)
  --clean-outlines with walk (and dragonlore): enhanced: bodies in the satchel without their blue fringe
  --smooth-turning with walk (and dragonlore): enhanced: turning on the spot rotates the view
  --wide-screen black|blurred|decorative|wide  with walk (and dragonlore): enhanced: beside the
                picture on a wide screen (test: DLVIEW_ASPECT=16:9 makes --shot that wide)
                (test: DLVIEW_WINDOW=1280x720 opens the window that size, and DLVIEW_WINDOW_SHOT=F.bmp
                saves what it shows after 60 frames and quits)
                (all of these are also in the Enhancement Options menu, F1 in the game)
  --hold N      with walk: start holding object N
  F11, Alt+Enter   fullscreen on/off (dlview and dragonlore)
  F1               the Enhancement Options menu (walk and dragonlore)
  --weapon N    with walk, fight or game --goto: put weapon class N in the player's hand
                (255 = Spell Book, 32 = the cow on its rope)
  --global N=V  with walk or game --goto: set script variable N (1-based) to V, e.g. --global 2=1
                as after taking the cow, so NICH door 2 (view 157) lets it through to PAT1
  --spells MASK with walk: the spells known (script global 15, 0xff = all)
  --spell N     with fight: cast spell N each round instead of striking
  --save FILE   use a save game's position and state (walk, run)
  --hold N      with run: put object N on the cursor first
```
Names are case-insensitive and can use `\` or `/`, e.g. `A4/VACHE01.HNM`.
As in the game, archives are searched first, then loose-file folders.

### Examples

Every command needs to find the game's files: give the CD archives with `--archive` (as many
as you have) and/or folders of loose files with `--data`. On Windows use `dlview.exe` and paths
such as `D:/DRAGON1`; the examples below use `build/dlview` and a game installed in `~/dragon`.
If you extracted the archives to a folder with the Python tools (see the
[main README](../README.md#python-tools)), `--data game` does instead of the two `--archive`s.

**Find things.** What is there, and what the locations and objects are called:
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 list
```
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 list KFG
```
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 locations
```
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 objects
```
`list TEXT` shows only names containing TEXT (`list A4` lists the videos, `list KFG` the
locations). `locations` gives each location's number, its four-letter name (the `.KFG` file), its
character and how many views it has.

**Play the game.** As the original starts, with the intro and main menu:
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 game
```
Or jump straight into a new game at a location, optionally at one of its views (the number shown
in the window title as `view N/M`):
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 game --goto CAB1:5
```
Add objects to the satchel, a weapon in hand, or script variables to try a later part of the game:
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 game --goto NICH --give 12 --weapon 255
```
Enhancements can be switched on from the command line too (or with F1 once running):
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 game --smooth-turning --fade --wide-screen wide
```

**Walk around one location.** Starts at its first view, with the location's character:
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 walk OBRG.KFG
```
or from where a save game was (yours or the original game's `DRAGON.S1`..`S4`):
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 walk --save ~/dragon/DRAGON.S1
```
PgUp/PgDn step through the views in file order, H outlines the hotspots.

**Look at a location's pictures.** Every view in file order, without the game around it (Left/Right
step through, O toggles the furniture overlays):
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 loc FEG1.KFG
```

**Watch a video.** Cutscenes and location animations are in `A4\`, spell effects in `MN\`,
weapon swings in `AR\`, characters in `MO\`; the menus, satchel and others are at the top level:
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 play A4/VACHE02.HNM
```
Space pauses, Left/Right step a frame. `talk` plays a character's lines with its talking head and
voice, `sound` a sound file, `spr` a sprite bank:
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 talk 3
```
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 sound LE/VOXAF01.VOC
```
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 spr CURSOR.BIN
```

**Take a screenshot without a window.** `--shot` runs the command for `--after N` steps, saves a
320x200 BMP and quits; `--key` and `--click` act first:
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 --shot farm.bmp --after 30 play A4/VACHE02.HNM
```
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 --shot view.bmp game --goto FAA2:113 --key Right
```

**Look inside the game's data.** Reports that print to the console:
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 save ~/dragon/DRAGON.S1
```
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 actors CAB1.KFG
```
```bash
build/dlview --archive D:/DRAGON1 --archive E:/DRAGON2 fight CAB1.KFG --weapon 2
```

To save frames of a video or a location's views as image files, extract them with the Python
tools: see "Python tools" in the [main README](../README.md#python-tools).

Keys: Esc quits (in `walk` it opens the game menu; Quit Game leaves), Space pauses (or replays a sound), Left/Right step through frames,
views, sprite pages or sound clips. In `loc`, O toggles the furniture overlays. In
old-format videos, T toggles transparency and A toggles accumulating frames.

In `walk`, the mouse shows the game's animated cursor for the hotspot under it and a
click follows it; the window title says what the hotspot does. The arrow keys turn
and step, H outlines the hotspots (red = inactive), and
PgUp/PgDn step through the views in file order. As in the game, the left button moves
and interacts and the right button fights: a click in the top-left corner (where the
cursor turns into the satchel) opens the satchel, a right-click closes it. Holding an
object, a right-click drops it into the scene: thrown if you click high, let fall if low;
it lands, stays there (also in saves) and a click picks it up again. Some places do not
allow it, as in the game. Esc (or
a right-click in the top-left corner) opens the game menu: Continue, Load Game, Save Game, Options, Restart
and Quit Game; the load and save pages use the game's four slots, `DRAGON.S1`..`S4`, in
the current folder (or `--save-dir DIR`), so you can point it at the original game's
folder. `--menu` starts at the game's main menu (View Intro, Start Game, ...). Options
switch the sound effects, music, speech and subtitles. Each location plays its own music
and background sounds (`AMBI.BIN`: the farm has chickens, cows and birds; some places have
music) as the game sequences them; set `DLVIEW_SOUNDLOG=1` to list them on the console. `DLVIEW_DROPLOG=1` traces dropped objects, and `DLVIEW_DROP_ANYWHERE=1` allows dropping in the places the game forbids (for testing). Dying returns
to the main menu. F5 saves the game and F9 loads it
again, in the game's own save format (by default to `DLVIEW.S1` in the current
folder; `--save-to FILE` picks another file). To use a save in the original game,
copy it into the game's folder as `DRAGON.S1`..`DRAGON.S4`. The corner (or I)
opens the satchel screen, drawn over the scene in black and white as in the game:
your figure with what you wear, and 20 slots; click a slot
to put down or pick up an object, right-click to close. Your figure has five zones as in
the game: drop a weapon on the right hand, a shield on the left, armour on the body and
so on, or click a zone with an empty hand to take off what is there. Dropping an object
on your head uses it: a potion restores life, the Spell Book opens at the spells you
know (turning a page plays its animation and sound; right-click to close it again); an object with no use there shows its name at the top.
Clicking your head with an empty hand (and nothing worn there) shows the game's stats screen:
life and mana gauges and the balance between violence and wisdom; a click returns. Moving between locations needs
`TMP.GAM` and the destination `.KFG`; doors and scripts need the `VARIABLE.*` and
`COND.*` files.

The location's character (for example the farmer outside the cabin in `CAB1`) is
drawn with its animation, scaled for distance and hidden behind nearer furniture.
Clicking it runs its click script, which usually starts a conversation; T does the
same from anywhere in the location. The conversation shows the speaker's head over the
scene in black and white, with the subtitle at the top in yellow.

Characters that talk (the farmer, for example) are talked to with a left click even with a
weapon drawn, as in the game; over others the cursor shows the hotspot under them (the cow
takes the rope that way, and then follows you on it until a script takes it back). With a
weapon in hand (equip one with E), a right-click swings it; where you click picks the swing, as in the game. A blow that reaches the character
runs its hit script and the game's dice decide whether it is hurt or parries; once
attacked it fights back, and its blows take your life. Characters behave as in the game: they
come towards you when you are out of their reach, step about and attack with the game's dice,
go round obstacles using the location's collision map (or give up and wait when there is no way
round), pick up objects you dropped, and carry on where they were when you come back to a
location or load a save (`DLVIEW_ACTORLOG=1` traces what the character does). The original shows no life or
mana bars; the Enhancement Options menu (F1, or `--bars`) turns on bars at the top as an enhancement (yours on the left). A character whose life runs out dies, its death script runs (the farmer's
opens a door and costs balance), and clicking the body (either button) shows it with what it
carried, to take. Mana and fighting skill come back slowly over time (about every
0.75 seconds); life does not, only potions and other scripts restore it. With the Spell Book in hand, a bar of four runes appears at the bottom. Each rune
clicked costs 5 mana; three runes spell a spell (Fire is 1 2 1, Ice 1 3 4, Teleport
1 3 2 and so on, see `../FORMATS.md`), and a right-click casts it, if you have
learnt it (script global 15; `--spells 0xff` knows them all). Spells that fly hit the
character in their path; the others play in front of you, and every spell runs its
`COND.MAN` script. With the bars on, mana shows as a blue bar under the life bar.

If your
life runs out, Enter starts a new game. Combat messages are also printed on the console.
The weapon swing (`AR\*.HNM`) is drawn over the view, and a blow that does damage
leaves a blood splash where it struck. Characters need `MO\*.HNM`, `TMP.GAM`,
`VARIABLE.MON` and `TRIG`. Characters that follow longer paths walk along them, but
they step 25 times a second, as in the game (and as recordings of it show). Taking an object puts it on the cursor, as in the game. E (or dropping it on
yourself in the satchel) equips the held object if it is a weapon. Clicking a door, obstacle or other hotspot runs its script, so holding
the right object opens locked doors and clears obstacles, and conversations play
with the speaker's talking head, voice and subtitles. Script opcodes whose meaning
isn't known yet are skipped and reported on the console. Objects lying in a view
and obstacles such as spider webs are drawn while they are present. Moves with an
animation play it (click or Space skips). Without `--save`, the state is the start of
a new game.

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
