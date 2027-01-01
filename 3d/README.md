# The farm, the cabin, the road, the standing stones, the stone gates, the circle of thrones, the burial chamber, the catacombs, the hall under them, the Dragon Knight's tomb, the kennel, the pasture and the tavern in 3D

A trial: places of Dragon Lore to walk about in freely: the farm where the game begins, the cabin on it, the kennel down the road, the pasture beside that, the standing stones at the road's other end, the stone gates west of them, the circle of thrones on the hill over them, the burial chamber and the catacombs under them, the hall further down, and the tavern. It is a
program of its own, beside the port, and changes nothing in it.

The game shows a place as pictures from fixed spots, eight ways to look from each: 24 of the tavern, 176 of the farm, 8 of the fork outside its gate, 16 of the cabin, 160 of the kennel, 184 of the pasture, 120 of the road, 96 of the standing stones, 48 of the stone gates, 40 of the circle, 96 of the burial chamber, 98 of the catacombs, 48 of the hall under them, 112 of the Dragon Knight's tomb.
They were rendered with one exact camera, so a place's shape can be measured from them. `src/farm.cpp`,
`src/cabin.cpp`, `src/kennel.cpp`, `src/pasture.cpp`, `src/road.cpp`, `src/stones.cpp`, `src/gates.cpp`, `src/circle.cpp`, `src/chamber.cpp`, `src/catacombs.cpp`, `src/passage.cpp`, `src/dragontomb.cpp` and `src/tavern.cpp` are those shapes. The pictures are laid back on to them when the program starts, from **your own
game's files**; there are none in here.

## Running it

It needs a graphics card with Vulkan. Put the program beside `DRAGON1` and `DRAGON2` and start it, or name their
folder:

```bash
./lore3d /path/to/game
```

On Windows it also looks at the CD drives. A folder with just `CAB1.KFG` (the farm and the cabin), `NICH.KFG` (the kennel), `PAT1.KFG` (the pasture), `RDOG.KFG` (the road), `DOL1.KFG` and `DOL2.KFG` (the standing stones), `DOL3.KFG` (the stone gates), `DOL4.KFG` (the circle), `CAT1.KFG` (the burial chamber), `CAT2.KFG` (the catacombs), `TRAP.KFG` (the hall under them), `TOMB.KFG` (the Dragon Knight's tomb) or `OBRG.KFG` (the tavern) is enough. If `UPSCALED2.DAT` or
`UPSCALED.DAT` is there too ([AI upscaled views](../README.md#ai-upscaled-views)), it takes those sharper pictures. It begins at the farm; `--place tavern`, `cabin`, `kennel`, `pasture`, `road`, `stones`, `chamber`, `catacombs`, `passage`, `tomb`, `circle` or `gates` begins there.
The farmer stands in front of his house if `MO\FARM0001.HNM` is there (and `LP\FARM0001.LIP`, for his face); without them the farm is empty.
`UPPEOPLE.DAT`, his pictures upscaled, makes his skin sharper: `python3 upscale.py --only FARM0001`, some minutes.

Walk up to him and press E to hear what he has to say, in the game's words and as its script has it. For that the game's own files `TMP.GAM`,
`DRAGENG.BIN`, `CONDCLIC.MON`, `VARIABLE.*` and `FONT.SPR` have to be there, and `LE\VOXAF*` (`.VOC` and `.PLS`) for his voice and how his
mouth moves with it. Without the voices there are only the words.
Walk into the cabin's door to go in, and into it again to come out. Outside the farm's gate, behind you when you start, the way parts: left to the road, right to the kennel.

### The bone, the dog and the bowl

The farmer wants a bowl, and his cabin is locked until he has it. It lies by the kennel's shed, and a dog stands in the gate to that. He
growls, and lets nobody by. In the pasture, through the kennel's other gate, a bone lies in the white shelter: go up to it, press E, and you carry it
(the game's picture of it is shown at the bottom right if `CURSOR.BIN` is there). Give it to the dog with E, and he walks off to the shed;
stay out of his way, he waits for you to move. Then take the bowl, and give it to the farmer the same way as you talk to him. The game's own script
decides what happens; then the farmer wants his cow.

### The rope and the cow

She stands by the road to the farm, near the pond. A rope hangs in the cabin, on the post by the door: take it with E, go up to her, and press E
again. She comes along then, beside you or behind, through the gates too. Lead her to the pasture, stand by the tree near the white
shelter and press E: she is tied to it. If you leave the pasture before you have tied her, she goes back to the road, as in the game. Then
the farmer has more to say, and gives you a ring and a whistle.

### The whistle and the ring

Q takes another of the things you have into your hand, with its name (from `SMALLENG.BIN`), and after the last puts it away. With the whistle in your hand, E blows it.
At the other end of the road, before the standing stones, stands a second dog, and lets nobody by. When he hears the whistle, anywhere on that
road, he looks up, turns and trots off along the stones, out of sight. The whistle is used up then, as in the game, and the way is free.

It leads on to the standing stones: a paved way through the mist between two rows of them, a round place at each end, and a hill with a circle of
great stones on it, where two giants' skulls lie over two doors. The western door leads down into the burial chamber. The eastern one leads down into the catacombs. The way on to the west
leads to the stone gates. The pictures begin just beyond the first round place; that place itself, by which
one comes in from the road, no picture shows but from afar, so it is made as the other one is.

Straight on up the hill, between its two tallest stones, one comes to the circle itself: fifteen tall stones with dolmens between them, and before them twelve stone
thrones that all face the middle, each with a dragon's shield carved on its back. From there one looks down over the mist and the way one came. In the game
it is where the Dragon Knights hold their trial at the very end; until then it lies empty, and so it does here.

### The stone gates and Chen Lai

The paved way goes on to the west, past the last stones, to a crossing, and from there north under three gates, each of two great stones with a third laid across.
Here Chen Lai, one of the twelve Dragon Knights, has his walk. He comes towards you, stops, and looks at you: talk to him with E, or a click or tap. What he says
comes from the game's own script: the first time who he is and what he thinks of power and wisdom, and after that how you have been judged so far. He wears his
sword on his back. A blow he wards off, and no more: to fight him, as one can in the game, isn't here yet. The way on under the last gate, to the north, leads to a place that isn't here yet either.

### The burial chamber and the old key

Behind the western door steps lead down into a passage between iron frames and skulls, past a skeleton and two great stones on chains, to a round
hall with a chandelier. On the hall's floor, straight on, lies an old key: take it with E. It opens the gate of the catacombs, behind the eastern door. In the game's pictures the candles aren't lit and much is plain black; in the new light they burn, and what was black
is filled with the same stone. Press L to see it as the game painted it.

### The catacombs

Behind the eastern door a gate of iron bars shuts the way. Open it with the old key (E). A skeleton in armour walks its round in there, and it
has heard you: it comes at you with its axe and strikes (see [Fighting](#fighting)). Round the corner runs a long corridor with rails on its floor and a great ball of stone at its end. A stone plate in the
wall opposite the last passage sets the ball rolling; stand aside. It breaks at the corridor's other end, and a key falls out of it. That key opens the second gate,
near where the ball lay. Behind it is a trapdoor: press E at it to open it and jump down.

If the skeleton is in the ball's way, the ball runs it down. That is an addition: in the game it does not. If the ball reaches you, it pushes you aside and does no harm.

The skeleton is there if `MO\SQUE0001.HNM` is, and is heard with `SD\SQUE.SND`. The gates sound with `SD\DOOR07.VOC`, and `SD\DRAMA1.MUS`, the music of the game's
film of the trap, plays while the ball rolls. The ball's rumble and crash are made by the program. If `CAT1.KFG`, where the old key lies, is missing, the first gate stands open; if the files for talking are, both do.

This dog is there if `COND.INV` and `VARIABLE.INV` are, and the first dog's files. The whistle sounds with `SD\SIFFLET.VOC`.

The cow is there if both `RDOG.KFG` and `PAT1.KFG` are: her pictures are parts of those places' own. She lows with `SD\COW01.VOC`. For the quest `COND.VID` and `VARIABLE.VID` have to be there too.

The dog is there if `MO\DOGI0001.HNM` is, and growls with `SD\DOGI.SND`. If `PAT1.KFG` or the files for talking are missing, he lets you by; if `NICH.KFG` or
those are, the cabin is open from the start.
The number keys and T go anywhere, locked or not.

### The hall under the catacombs

The trapdoor leads down to a landing, with stairs between two banisters of marble. Four torches burn there, and the polished floor mirrors them, the pillars
and the great door. With the farmer's ring, press E at that door: it opens on the tomb of the Dragon Knight, and stays open. To go back up, stand under the hatch
in the ceiling over the landing and press E.

How one jumps down and leaps up again follows the game's two films of it (`TRAPCUT2.HNM` and `TRAPCUT.HNM`), as seen with one's own eyes: the times and the sounds are
theirs, the films themselves aren't played. The hatch's frame and shaft are made up, as no view shows them. The ceiling, the outer sides of the banisters and the undersides
of things are black in them; here they are of the same stone, marble and oak.

### The Dragon Knight's tomb

A round vault with ten torches, four dead men in niches along the wall, a cart, a chariot and three chairs about a coffin. On the coffin's lid there is a ruby, and beside it an
empty place for another. The Dragon Knight himself walks round it all: a dragon on two legs. He stops when you come near and turns to you; he doesn't bite.

Touch the ruby (E): he asks what you want of it. Then speak to him, and he tells you where its twin is and what your ring can do, and gives you a page of the Spell Book. This follows
the game's own scripts and words. In the game the second ruby, found much later, opens the coffin. That isn't here yet, and the page can't be used yet either.

You can fight him, but needn't: he never begins it. Strike him and he roars, and then uses what he has in the game's pictures: he spits a ball of fire, throws one from each hand,
or strikes across with a blade of flame. The fire flies where you stood, so run aside; it bursts on the coffin, the cart and the chariot, so stand behind them. Step back from the blade,
which takes a moment to grow. He follows you round the coffin. Strike while he strikes: otherwise he may leap out of the way.
When he falls, E searches him; he has the page of the Spell Book, if he hadn't given it to you. As in the game, killing him counts heavily against you,
he stays dead, and what he hadn't told you is lost. How fast the fire flies, and that it can be dodged and stopped, are additions.

He is there if `MO\DRAS0001.HNM` is, and is heard with `SD\DRAS.SND`. For his talk the same files are needed as for the farmer's. Without those the door isn't locked.

### Fighting

| What | Where | Harm |
|---|---|---|
| Curved sword | in the cart by the farm's pond | 5 |
| War hammer | on the ground behind the farmer's house | 10 |
| Knife | the farmer has it: he must be beaten for it | 10 |
| Shield, leather armour | in the cabin: over the hearth, and on a stand | (less harm to you) |

E takes them; the shield and the armour are put on at once, a weapon goes into the hand. Click, tap or press Ctrl to strike, and R for another weapon.
Who is hit, and how badly, the game's own rules and dice decide, with the strength and skill of whoever fights. Two things are added, as here one walks freely:
you must stand near enough and face him, and whoever is just striking can't ward off your blow. So wait until he lifts his weapon, and strike then, or step back and let him miss.

Three can be fought: the skeleton in the catacombs, the farmer, and the [Dragon Knight](#the-dragon-knights-tomb), by far the strongest. The farmer never begins it, but once struck he fights back with his knife. When he falls, press E by him to
search him: knife, ring and whistle. His cabin is open then, as in the game, but **he stays dead**, and whatever he still wanted to say or be given is lost. Pressing E, or clicking with an empty hand, only ever talks to him; a click beside him talks too, while he is calm. Ctrl strikes.

If you are beaten, you come to where you came in, whole again, and so is whoever beat you: in the game one would have to load a save. Wounds close slowly while nobody fights you; that is an addition too.

The weapons are built by the program and take their colours from `MO\EPEE0001.HNM` and `MART0001.HNM`, if those are there. The blows sound with `SD\WOOSH04.VOC`, `KOUP34.VOC`, `METAL01.VOC` and `R_WERA03.VOC`.

### Saving

It saves by itself, and goes on where you were the next time: the place, where you stood and looked, what you carry, and all
that has happened. It does so whenever you take, give or do something, whenever you leave a place, every 20 seconds, and when
you quit. There is one save, `lore3d.save` (27 KB), beside the program; to keep a copy, copy that file.

To begin anew, press N twice, or start with `--new`. What you had done is then kept as `lore3d.save.before`, in place of an
earlier one; to go back to it, give it the name `lore3d.save` again while the program isn't running. A save that is damaged
is put aside as `lore3d.save.damaged`, and one that doesn't belong to the game files you have is left as it is; you are told so.
If the program's folder can't be written to, nothing is saved, and you are told that too.

| | |
|---|---|
| Mouse (click to catch it, Esc lets it go) | look |
| W A S D or the arrows | walk; with Shift, run |
| Wheel | zoom |
| E, Space or a click; a tap; a controller's X | near the farmer: talk to him, or give him the bowl. Again: his next words, or no more. Near the bone or the bowl: take it. Near the dog: give him the bone. Near the rope or a key: take it. By a gate in the catacombs, the stone plate, the trapdoor, or the hatch and the door in the hall under them: open it, push it, jump. By the coffin: touch the ruby. Near the Dragon Knight: talk to him. Near a weapon, the shield or the armour: take it. Near the cow, with the rope: lead her; by the tree in the pasture: tie her |
| Ctrl; a click or a tap when there is nothing to do nearby; a controller's right trigger | strike |
| R, a controller's right shoulder button | another weapon, or none |
| Q, the right mouse button, a controller's Y, or a tap on what you hold | another of your things into the hand, or none |
| Tab, held | the game's own picture from the nearest spot, to compare |
| L | new light, or as the game painted it |
| 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, T, C, G | to the farm, to the tavern, to the cabin, to the kennel, to the pasture, to the road, to the standing stones, to the burial chamber, to the catacombs, to the hall under them, to the Dragon Knight's tomb, to the circle of thrones, to the stone gates |
| F | the hearth's fire, in the tavern and the cabin |
| X | shadows on or off (off is quicker on a slow graphics card) |
| N, twice | begin anew |
| F11, H, Esc | full screen, help, quit |

The first time, a place is painted from your pictures: some seconds, for the farm perhaps half a minute. The painting
is then kept beside the program, in `farm.painted`, `cabin.painted`, `kennel.painted`, `pasture.painted`, `road.painted`, `stones.painted`, `gates.painted`, `circle.painted`, `chamber.painted`, `catacombs.painted`, `passage.painted`, `tomb.painted` and `tavern.painted` (10 to 75 MB each), and from then on
it opens in about a second. The farmer is kept too, in `farmer.painted` (about 12 MB), the dog in `dog.painted` (about 38 MB), the cow in `cow.painted` (about 12 MB) the Dragon Knight in `dragon.painted` (about 16 MB) and Chen Lai in `chenlai.painted` (about 3 MB). Apart from these and your save, nothing is written, and nothing anywhere else. If the program's folder can't be written to, it paints each time.

It is painted again by itself if the pictures change (say, once you have upscaled them), if a newer version of the program
paints differently, or if the file is damaged; and with `--again`. The files can be deleted at any time. They are made of the
game's pictures, so don't pass them on.

A gamepad's sticks work too (A compares), and on a touch screen the left half walks and the right half looks.

## Building it

With a C++17 compiler, CMake and SDL3 (3.4 or later):

```bash
cmake -S . -B build
```

```bash
cmake --build build --target 3d
```

in the repository's folder; the program is then `build/3d/lore3d`. This folder also builds on its own. The
shaders are already compiled, in `src/shaders.h`; after changing one, `sh shaders/build.sh` does it again
(it needs `glslangValidator`).

## How it works

- `farm.cpp`: the house, fence, gate, cart, pond and ground, where two or more pictures' lines of sight cross. The trees and
  plants are grown by the program where the pictures have them, of bark, planks and leaves cut out of a picture. About
  990,000 triangles.
- `kennel.cpp`: the shed, board by board, the fences, the two gates, the road, the pond, and how far off and how high the mountains
  are all round (about 590,000 triangles).
- `pasture.cpp`: the white shelter with its roof of straw, the bed and the bone in it, the fences, trees and mountains (about 670,000 triangles).
- `road.cpp`: the road with its broken gate, the standing stones, the pond, the fences and the hill in the west.
- `avenue.h`: the land of the standing stones, that both places on it are built from: the stones, the paving, the hill with its circle, the skulls.
- `gates.cpp`: the crossing west of the standing stones and the three gates (about 1,630,000 triangles).
- `circle.cpp`: the circle on that hill: its thrones, each carved of twelve parts; how it all is seen from up there, over the mist (about 1,750,000 triangles).
- `stones.cpp`: the standing stones, some 120 of them, the paving, the hill, the skulls and the great stones (about 1,280,000 triangles). The pictures
  have mist in them; how thick it is was measured, and it is taken out of them before they are laid on the stones, and put back when it is drawn.
- `chamber.cpp`: the round hall with its vault, ribs, chandelier and skulls, the passage and the steps (about 985,000 triangles).
- `catacombs.cpp`: the walls, the iron frames with their skulls, the two gates, the ball, its pieces and the plate (about 1,220,000 triangles). `tomb.h`: what it shares with the chamber.
- `passage.cpp`: the hall under the catacombs, its stairs, banisters, pillars, door and torches (about 400,000 triangles).
- `dragontomb.cpp`: the tomb, with its dome, niches, coffin, chairs, cart and chariot (about 400,000 triangles).
- `dragon.cpp`: the Dragon Knight. Where his bones are was measured from the game's pictures of him from eight sides. On your computer he is made as one skin about them (with horns, teeth and
  claws about 256,000 triangles) and painted from those pictures, with scales of the program's own; his torn wings are cut out of one of them. How he breathes, looks at you and rears up is made up.
- `knight.cpp`: what he does: his round, his talk, and how he fights, is hurt and falls, after the game's pictures of that, with their times. The fire is drawn by the program.
- `skeleton.cpp`: the skeleton. Its bones, armour and axe are built by the program (about 166,000 triangles) after the game's pictures of it, and take their colours from those;
  how it walks, threatens and falls to pieces.
- `swordsman.h`, `swordsman.cpp`: Chen Lai (about 610,000 triangles): his bones and how they move, measured from the game's 160 pictures of him walking; his clothes, each
  a part of its own; their colours, laid on from those pictures; and his round. His face is modelled and painted by the program, after the one that the game shows while he
  talks: that picture is flat and from the front only, and laid round a head it would be drawn out of shape. (There his skin is greenish, and his eyes are white.)
- `outdoor.h`: what the farm, the kennel, the pasture, the road and the standing stones share: ground, trees, plants, water and mountains.
- `cabin.cpp`: the same house inside, in the farm's own places, with what stands in it (about 290,000 triangles).
- `tavern.cpp`: the room's walls, timbers, roof, tables and so on, in patches (about 500,000 triangles, far more than
  the original's); where the candles are, and what one bumps into.
- `talk.cpp`: what he says and when, his voice, the words on the screen. When his mouth opens is in the game's files; his face stays the same
  picture and the model's jaw, lips and brows move.
- `farmer.cpp`: the farmer. The game has him as 136 pictures of walking, from eight sides, and one of his face close to. How his
  bones move and where the camera stood were measured from those, and are numbers in the program. On your computer his body is then
  cut out of all the outlines, his arms, neck and feet are run together into one skin (about 316,000 triangles), and it is painted from the pictures.
- `dog.cpp`: the dog. The game has him as 320 pictures of walking, from eight sides; his bones and how they move were measured from those as the farmer's
  were. His body is one skin, cut out of the outlines on your computer, with teeth, tongue, eyes and claws, and some 60,000
  tufts of hair that take their colour from the pictures. Also how he guards the gate, and walks off; the one by the standing stones is the same.
- `cow.cpp`: the cow. The game has no pictures of her walking, only 29 views of her standing in two places. Her shape was measured from those; on
  your computer it is made as one skin (about 117,000 triangles) and painted from the pictures. How she walks, grazes, chews and blinks is made up. Also how she follows on the rope.
- `arms.cpp`: the weapons, the hand that holds them and how it strikes. `duel.h`: when he strikes, and when he is open.
- `sheet.cpp`: a figure's pictures, sorted by side and step, for the farmer and the dog.
- `views.cpp`: the pictures, read with the port's own code, and the camera of each.
- `bake.cpp`: finds which pictures see each spot of each patch, and takes the sharpest. What none sees well is
  made of pieces of the same stuff that a picture does show (table wood, timber, rubble, paving, plaster), following its
  grain and as light as what is around it. Colours that a stuff never has came from something before it, and are left
  out. Then dark joints and cracks sink into the floor, the walls and the hearth. A blurred copy of the brightness is kept beside the colours.
  Out of doors, trees stand before everything: there it takes what most of the pictures of a spot agree on. The mountains
  are a ring far off, taken along it from the spot with the clearest sight of them.
- `keep.cpp`: keeps what you have done, in `lore3d.save`; the story in it is a save as the game itself writes them (`port/src/save.cpp`).
- `cache.cpp`: keeps the painted texture, packed, with a number that says what it was painted from and by.
- `gpu.cpp` and `shaders/`: draws it with SDL3's GPU calls: light in high range with 4x smoothing, candles and fire that
  light what is near them, the sun through the windows with haze and dust in it, green glass, and glow.
- Shadows (`shaders/shadow.glsl`): each candle, the fire and the sun have a picture of how far off everything is, made once
  at the start, as only the flames move; the farmer has a small one of his own, made anew for each picture. Their edges are sharp near the thing and soften further off, and sway with the flame.

- `shaders/land.frag` and `land.glsl`: the light out of doors: a low evening sun with soft shadows, haze, drifting clouds, a pond that
  mirrors what is round it, and wind in leaves and grass. `grass.vert` makes the grass, only near the camera.

## Known faults

- What no picture shows is a guess, if of the right wood or stone: under the tables, behind the bar, the far sides of stools,
  the top of the cabin's roof, the back of its bed and chest. No picture shows a fire in the cabin's hearth: it is an addition (F puts it out).
- The pictures have shadows painted in them, which stay faintly under the new ones.
- A few plates, knives and edges have a speck of what was beside them in the picture.
- The farm's trees have the right place and size, but not the same branches as in the pictures; higher up than those reach, the
  sky is made up. One can't walk beyond the fence.
- The farm needs up to 3 GB of memory while it is being painted (2 GB without upscaled pictures), the kennel nearly 4 GB, and probably more with
  upscaled pictures. That is only the first time.
- It takes about 200 MB of the graphics card's memory.
- The farmer only stands and carves, strolls a few steps when nobody is near, looks at whoever comes, and talks. He fights only when struck. The bone, the bowl, the rope, the ring, the whistle, the two keys, the weapons and the armour are the only things to carry yet, and
  he doesn't walk off to put it away, as he does in the game: a line of words says so.
  His neck is longer than in the game's pictures, where his beard lies on his chest. The stick he carves, the top of his head and what his arms
  always cover are guesses.
- In the game the dog also paces a step or two in the gate. His face is from pictures in which it is 40 dots wide, so close to he is a little blurred. He doesn't bite.
- Of the fork outside the farm's gate the game has one spot only: the ground further along both ways is filled in. The bowl's far side is a guess.
- What no picture shows of the cow is a guess, such as her far flank's patches. Led round a tight corner she may brush through a twig or a post: she never holds you up for long.
- The armour and the shield aren't seen on you, and only your right hand is seen.
- What the skeleton's armour hides, and its back close to, are guesses.
- The Dragon Knight's shape between the outlines, and the small scales, are guesses: the pictures of him are small. So is the round setting under the ruby.
- Nobody else is in the tavern, and the tavern's door doesn't open.

For tests: `--shot FILE.bmp [--size W,H] [--at X,Z,YAW,PITCH] [--view N] [--old]` draws one picture without a
window, and `--walk` checks the way round the place, out of doors once more with the cow on the rope. `--place farm|tavern|cabin|kennel|pasture|road|stones|chamber|catacombs|passage|tomb|circle|gates` says which.
