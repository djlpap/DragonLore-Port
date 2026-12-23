# Dragon Lore (Cryo, 1994): file formats

Engine: `TALES.EXE` is a Watcom C plus hand-written 386 assembly program that runs under DOS/4GW (LE format).
Object 1 (code) is loaded at `0x10000`, and object 2 (data and BSS) at `0x30000`.
`tools/le_load.py` builds a flat memory image with all relocations applied, so the addresses below match it.

All values are little-endian.

## Palette block (shared by HNM, SPR and probably KFG)
```
repeat:
  u8 first_index, u8 count (0 = 256)
  count × (u8 r, u8 g, u8 b)        6-bit VGA values (0..63)
until first_index == 0xFF && count == 0xFF
optional 0xFF pad byte to reach an even offset
```
A file only carries part of the palette. The missing entries come from the palette currently on screen.

## HNM animation (`*.HNM`)
```
u16  header_size
     palette block
u32  frame_offset[]   (relative to header_size; runs to header_size; last entry = end-of-file marker)
frame:
  u16 frame_size (includes this field)
  u16 width | flags<<9     bit 0x400 (flags&2): full screen, no x/y prefix
  u8  height
  u8  mode                 0xFE: blit opaque to the screen; any other value goes to a back buffer, blitted with colour 0 transparent
  payload (6-byte header + data):
    if sum(header bytes) & 0xFF == 0xAB  -> HSQ  (cryo.unhsq)
    else                                 -> RLE/LZ (cryo.unpack_rle_lz)
  decoded = [u16 x, u16 y] (unless full screen) + width*height pixels
```
A frame of size 0×0 (`06 00 00 02 00 fe`) is an empty placeholder.
Engine code: header parsing at `0x23d34`, decompressor dispatch at `0x24bfb`.

### HSQ codec (`0x24c1d`)
The LZ77 codec Cryo also used in *Dune*.
The 6-byte header is a 24-bit output size, a 16-bit packed size, and a checksum byte.
Control bits are read LSB-first from 16-bit words.
A few location overlays refer back to bytes before the start of the output (they read as 0:
the encoder's window was zero-filled) and decode to slightly more than the header size. The
engine ignores the size and uses width × height bytes; the decoders do the same.

### RLE/LZ codec (`0x24cd8`)
Header: `u16 out_size, u16 lit_size, u8 flags, u8 unused`.
- flags `0x04`: no x/y prefix.
- flags `0x40`: add `0x80` to non-zero literals. The original does this by patching the immediates at `0x24f17` and `0x24f45` through DPMI alias selectors.
- flags `0x80`: use run-code table B.

Stage 1 (`0x24ee8`) unpacks `lit_size` literal bytes. Each token is either a 7-bit literal, or a back-reference whose length and offset LSB are packed into a shared nibble byte.

Stage 2 reads control bits MSB-first from 16-bit words with a sentinel bit:
- `0` copies one literal.
- `1` reads a value `v`, then a run code:
  - table A: `0`→2, `10`→3, `110`→4, `111`→end check, then a long run
  - table B: `0`→long run, `10`→2, `110`→3, `111`→end check, then 4

Long-run lengths use a pending-nibble scheme. See `cryo.unpack_rle_lz`.

**Verification:** `tools/verify/emu_decomp.py` runs the original routine under Unicorn.
All 494 frames in the sample files match the Python output byte-for-byte.

## Sprite bank (`SP\*.SPR`, `MN\*.SPR`)
```
u16 header_size, palette block, u16 offset[] (relative to header_size, count = offset[0]/2)
sprite: u16 width, u8 height, u8 0xFF, width*height raw pixels (0 = transparent)
```
These are the animated dragon cursors (look, talk, take, use, sword and so on) and the menu runes.

## Text
- `SMALLxxx.BIN`: a table of `(u16 string_offset, u16 x, u16 y, u16 0)` followed by `u16 length` + text strings, drawn at (x, y) as their top left (`0x1624d`), glyph values + 0x5d: 1..4 LIFE, MANA, WISDOM, VIOLENCE (the stats screen), then object n's name at n + 4 (at 110, 20).
- `DRAGxxx.BIN`: dialogue, per character its lines and their voices; see "Dialogue".

## Game logic: state tables and scripts
- `VARIABLE.{OBJ,BLK,VID,POR,MON,ARM,MAN,INV,VAR}`: starting state (see the save game section and below).
- `COND.{POR,BLK,VID,OBJ,ARM,MAN,INV}`: condition/action scripts (what runs each one: the table below).
- `COND{CLIC,TAPE,HIT,VEC,DEAD}.MON`: monster scripts in the same format. `CONDCLIC.MON` runs
  when you click a character; the script number is the character record's u16 at +0x0f. `CONDVEC.MON` is
  loaded too (`0x1bb30`) but is empty (2 bytes, no scripts).
- `VARIABLE.MON`: characters ("monsters"), loader `0x2414a`:
  `u16 n` (124, one per location), n × 45 bytes; in memory and in saves each record is padded with
  zeros to 131 bytes. +0x00 u8 character type (1-based `TMP.GAM` monster type, e.g. 8 =
  `FARM0001.HNM`; 0 = nobody), +0x0f u16 click script (`CONDCLIC.MON`), +0x1e u8 number of carried
  objects, +0x1f..+0x22 carried objects (the first is also its weapon in a fight), +0x23 u16
  `CONDTAPE.MON` script (it hit the player), +0x25 u16 `CONDHIT.MON` script (the player hit it),
  +0x29 u16 `CONDDEAD.MON` script (it died), +0x11..+0x1d u8 stats (copied as words to `0x1ca5f9`..`0x1ca60f` by `0x13168`
  and written back by `0x13065`): +0x11 life, +0x12 maximum life, +0x13 skill, +0x15 what a spell
  must beat (see "Magic"). The others come in equal pairs in `VARIABLE.MON` (+0x13/+0x14,
  +0x15/+0x16, +0x18/+0x19, +0x1b/+0x1c, like life and its maximum) but the game only loads and
  stores them: no code reads +0x12, +0x14, +0x16..+0x19 or +0x1b..+0x1d. +0x1a u8
  behaviour mode (`0x1cb01e`, see "Character behaviour"). In memory and saves the record also keeps
  where the character is (`0x13065` writes it on leaving the location and on saving, `0x13168` reads
  it back): +0x01 u8 state (`0x1ca63d`), +0x02 path, +0x03 point, +0x04 facing, +0x05 s16 x and
  +0x07 s16 z of where its walk ends (`0x1ca619`, `0x1ca61b`), +0x09 x, +0x0b height, +0x0d z. In saves, +0x2d
  u16 is the size of a stack of saved states at +0x2f, 12 bytes each, pushed when a fight starts
  (`0x13de0`): {u8 mode, u8 state, u16 counter, s16 z, u8 animation, u8 facing, s16 x, s16 z}
  (e.g. the farmer's idle state 21 at -437, -4073 in a save made as his fight began).
  +0x2b u16 flags: bit 0 = away (opcodes 23 / 24, `0x15301` / `0x15350`; `0x13188` reads it on
  entering); characters 25, 69, 70 and 99 start away. +0x27 u16 is 0 everywhere and never read. The farmer is in `CAB1` (54), carrying
  objects 31 and 41 that his script hands over. Position fields (`0x13168`): +0x02 u8 path
  (1..5, KFG block g0), +0x03 u8 point on it, +0x04 u8 facing, +0x09 s16 x, +0x0b s16 height
  above the floor (150 for the farmer), +0x0d s16 z. With a path, x, z and facing come from the
  path point; see "Characters in a view" below.

### Scripts (`COND.*`)
Interpreter in TALES.EXE: rules `0x1473b`, conditions `0x14799`, actions `0x147b1`.
Disassembler: `tools/cond.py`; interpreter: `port/src/script.*`.
```
file:    u16 n_scripts, scripts (numbered from 1)
script:  u16 n_rules, rules
rule:    u16 length, u16 condition opcode, u16 condition length (incl. itself), args,
         u16 n_actions, actions; bytes after the last action up to `length` are junk
action:  u16 length (incl. itself), u16 opcode, args          (all values u16)
```
Each opcode has a condition handler and an action handler (table `0x1c4279`, 8 bytes per
opcode). Rules are tried in order. The first rule whose condition holds runs its actions and
ends the script (the "handled" result), unless an action (opcode 62) asks to skip the next rule,
in which case evaluation continues after it; running off the end means "not handled".

Which script runs (the script number is a u16 in the record):

| Trigger | Record | Script file | Code |
|---|---|---|---|
| clicking a door | `VARIABLE.POR` bytes 1–2 | `COND.POR` | `0x1453c`; afterwards the normal door move happens unless opcode 30 ran |
| clicking an obstacle | `VARIABLE.BLK` bytes 1–2 | `COND.BLK` | `0x1458b` |
| clicking a VID hotspot | `VARIABLE.VID` bytes 1–2 | `COND.VID` | `0x146d5` |
| taking / using an object | object record bytes 7–8 | `COND.OBJ` | `0x143e2`; then the object goes to the cursor unless opcode 30 ran |
| a swing of the weapon in hand ending | `VARIABLE.ARM` +0 of the weapon class | `COND.ARM` | `0x18451` → `0x1442e` (not with magic or an empty hand) |
| clicking, hitting, being hit by, killing the character | `VARIABLE.MON` +0x0f, +0x25, +0x23, +0x29 | `CONDCLIC`, `CONDHIT`, `CONDTAPE`, `CONDDEAD.MON` | see "Character behaviour" and "Combat" |
| using an object on your head | `VARIABLE.INV` entry 0, then the location's | `COND.INV` | `0x1a5ed` |
| a spell ending | `VARIABLE.MAN` +6 | `COND.MAN` | `0x14668` |

`COND.VID` (also on the CD, byte for byte) contains a 1 KB block of junk (mostly zeros) between
scripts 41 and 42, at offset 3290. Running the game's loader (`0x23ebb`) under the emulator shows
what happens: script 42 becomes one 1024-byte junk rule followed by 3327 zero-length rules (which
don't advance the read position), and scripts 43–79 load exactly where the parsers resynchronise.
Script 42 is never used (`VARIABLE.VID` refers to 1–41 and 45–79), so the port behaves the same.

Opcodes. "a, b, c" are the arguments; locations are `TMP.GAM` numbers, objects are item numbers,
"global" is one of the 42 script variables saved in the save game. `?` = meaning not certain.

| Op | Condition | Action |
|---|---|---|
| 0 | only in empty placeholder rules (no handler) | nothing (the dispatch lands on a `ret`, `0x179de`; `COND.MAN` 7) |
| 1 | holding object a on the cursor (a = 0: anything) | put object a on the cursor (state 2) |
| 2 | object a is gone (state 0) | remove object a |
| 3 / 4 | door b of location a is closed / open | close / open it |
| 5 | – | play animation a |
| 6 | global a == b | global a = b |
| 7 / 8 | global a bit b clear / set | clear / set it |
| 9 / 10 | global a > b / < b | – |
| 11 | at location a (and view b if b ≠ 0) | go to location a view b |
| 12 | the cursor (`0x1cafef`) is a − 1: the hotspot's cursor type, 1 over a character, object + 11 while holding one (`0x158be`; `COND.BLK` 2, `COND.VID` 57) | nothing |
| 13 | obstacle b of location a present with frame c | show it with frame c |
| 14 | obstacle b of location a gone | remove it |
| 15 | – | the character here starts along path a, from its first point (`0x1568a`); b unused |
| 16 | weapon class == a | set weapon class a (`0x156b2`): 0 also clears +0x45 and drops a class above 30; a class above 30 goes to +0x45 and is used only with nothing in hand |
| 17 / 18 | VID b of location a is spent (state 1) / clickable (state 0) | make it clickable again (state 0) / spent (state 1); a video hotspot answers only in state 0 (`0x18e3b`) |
| 19 | always | the object is used up (flag `0x1ca440`): not worn after a use-on-self script |
| 20 | – | talk to character a (dialogue block a) |
| 21 | – | say line a |
| 23 / 24 | never / the character here is away | the character here comes back / leaves (record +0x2b bit 0) |
| 25 | object a in its place (state 3) | put object a back in its place |
| 26 | – | a monster gives object a to the satchel |
| 27 | the monster here is a | set the monster here |
| 28 | – | hurt the player: animation a + random(4), life − 50, balance − 10 (`0x152c2`, `0x14fd7`) |
| 29 | – | the end of the game (flag `0x1ca433`, also set when the trial clears you) |
| 30 / 31 | – | skip / do the default action (flag `0x1ca441`) |
| 32 | object a in the satchel | add object a to the satchel |
| 33 / 34 | – | remember / return to the current position |
| 35 | – | open the satchel screen (`0x151de`; not used by the scripts) |
| 37 / 38 | – | set view b / redraw |
| 39 | holding something | – |
| 40 / 41 | – | destroy the object on the cursor, remembering it at +0x11 / bring that object back to the cursor (`0x15a50`, `0x15ab3`) |
| 36 | – | open the Spell Book: location 121, view = lowest set bit of global a + 1 (`0x15101`) |
| 42 / 43 | – | special places: location 41 / 123, the view picked by where you are (`0x1519d`, table `0x1c47a7`); a right-click returns (see "Special places") |
| 44 | – | b becomes the current location (`0x150dd`: swaps it with `0x1ca82a`, the old one going to `0x1ca82e`); if the one left is 123, the teleport map, the special place ends (`0x1cb031` = 0). The map's destinations (`COND.POR` 61..69) start with it, so their flight plays from `A4\` and the satchel, menu and right-click work as usual after |
| 45 | holding object a and the monster here is b | give object a to the monster (state 5) |
| 46 | – | the character here dies (combat event 7) |
| 47 | holding something and global a < b | – |
| 48 | holding an equippable object | – |
| 49 / 50 | – | balance − a / + a (0..256; towards VIOLENCE / towards WISDOM) |
| 51 | – | the final trial (see "The trial") |
| 54 | – | characters 24 and 23 answer in an order picked by random(256) > 128, setting global 35 bit 8 or 16 (`0x14f12`) |
| 55 | – | the witnesses appear in the trial hall (location 50, obstacles 1..10, `0x14887`) |
| 52 / 53 | balance < a / > a | – |
| 56 | object a not in its place | – |
| 57 / 58 | – | life + a (up to the maximum) / life = 0 |
| 59 | – | the character here attacks (unless dead) |
| 60 | not at location a and not at view b | – |
| 61 | – | the character here gets life a and attacks (`0x147ed`) |
| 62 | – | skip the next rule |

Variables used by scripts (offsets in the save's 144-byte block): life +0x23, maximum life
+0x25, the 0..256 balance +0x33 between VIOLENCE (0) and WISDOM (256), drawn on the stats screen
(starts at 128; giving the farmer his bowl adds 10), object on the cursor +0x4b (with the holding flag
at +0x00).

## Combat (the character's moves: "Character behaviour")
Python reference `tools/combat.py`, port `port/src/combat.*`; `dlview fight LOC.KFG` and `combat.py`
print the same blow-by-blow report.

- **Dice** (`0x137dd`): random(n) returns 0..n inclusive. A 16-bit seed (25656 at start, never
  reseeded) steps as seed = seed × 0xCBD1 + 1; the value is (low byte of the product's high word)
  × 256 + (high byte of the new seed), masked to n's bit width and redrawn while it is > n.
- **Does a blow land** (`0x1fa47` player, `0x1f9d5` character): the attacker's life + skill, plus a
  roll of random(256) (minus the roll if the sum is already > 256), must be > 256; then it must be
  ≥ the defender's life + skill plus (or minus, above 256) another roll. The player's numbers are
  variables +0x23 and +0x2b, the character's record +0x11 and +0x13.
- **Damage**: the player's blow (`0x1fb68`) does `VARIABLE.ARM[weapon class].damage +
  random(skill / 5)` and raises maximum life and +0x2d by 1 (up to 255); with no weapon class it
  does nothing. The character's blow (`0x1fb1d`) does the damage of the weapon class of its first
  carried object (details +0x1c flag, +0x1f class), else 20 (255 in location 46), + random(its skill
  / 5), less the armour (+0x5d) and shield (+0x54) protection; never below 0. Life reaching 0 ends
  the game (main-loop mode 7).
- **`VARIABLE.ARM`** (loader `0x24285`): `u16 n` (33), n × {u16 `COND.ARM` script, u16 damage,
  u16 (equal to the damage except class 5, 15 against 10; never read), u16 reach} by weapon class.
  The script (1 for most weapons, 3 for class 7, 2 for class 29, 0 for none) runs each time a swing
  ends (`0x18451` → `0x1442e`): in `BRUC` (98), which looks like the inside of a creature's mouth, any
  weapon plays animation 104 (`BROCHE08.HNM`) and leads out to `BROC` (77) view 45; class 7 in `TUNE`
  (105) view 13 digs away obstacle 1 (the earth), plays animation 230 (`TUNE.HNM`) and puts the
  Spell Book (object 43) there to be taken, and makes VID 1 (the earth) spent. Both checked in the port. The
  damage (+2) is used for the player's blows and the character's (`0x1fc75`); reach (2000 or 3000) is compared with the character's x and z distance from the camera.
- **Weapon records** (`TMP.GAM`, 113 bytes, by class, `0x1b302f`): `char name[13]` (`AR\` animation),
  at +0xd four swing zones {u16 first frame, u16 frames, s16 x, y, w, h}: a click inside a zone starts
  that swing (`0x183b7`); at +0x3d four {u16 hit frame, s16 x, y, w, h}: on the frame where frame + 2
  = hit frame, the swing hits a character whose screen box overlaps that rectangle (`0x1843a`).
  The swing plays frames first + 1 .. first + frames (`0x17d25`), 1-based in `AR\<name>`
  (index = number − 1; frame 1 is empty), each drawn at its own x, y with colour 0 transparent.
  Clicking with a weapon in hand swings it (`0x194c0`). The 5th entry at +0x3d is the hit effect,
  {u16 first frame, u16 frames} (DAGE: 121, 8; EPEE: 121, 7; a blood splash): when a blow does damage
  (`0x13901`) it plays centred (`0x17f12`) on the hit point, which on each axis is (`0x18521`):
  rectangle inside the box → its middle; rectangle starting inside the box and running past it →
  midway from its start to the box's end; starting before the box and ending inside → its middle;
  covering the box → midway from the box's start to the rectangle's end.
- **`AR\*.HNM`**: old-style HNM with a palette for colours 64..95; 30 frames per swing zone
  (DAGE, EPEE: 4 zones, frames 1..120, then the splash frames; MAIN, the bare hand: 4 zones of
  20, 20, 20 and 19 frames, then a 7-frame splash from 81).
- **Combat events** (variable +0x21, handlers at `0x1c422d`, run by `0x1f90a`): 1..3 the character's
  attack animations 2..4 strike, on the frame given by the u16 at monster type +0x5f + 4 × (anim − 1)
  (`0x12d08`): roll, damage, then its `CONDTAPE.MON` script; 5 the player's blow lands (damage);
  7 the character's life is set to 0 (opcode 46); 8 nothing (opcode 28 has already taken 50).
- **The character's side**: when the player's swing reaches it, its `CONDHIT.MON` script runs, it
  starts fighting (`0x13b2c`), and the roll decides between state 14 (hurt, animation 8) and 19
  (parry, animation 13). At life 0 it plays state 12 (animation 6), then lies in state 13
  (animation 7, one frame per direction) and its `CONDDEAD.MON` script runs (`0x12dc8`). While
  fighting it rolls random(20) whenever its animation starts over (`0x1397c`); see "Character
  behaviour" for that and how it closes in.
- Clicking a dead character puts what it carried on the cursor, one object at a time (`0x1a0c7`).
- **Magic** (`0x18ba1`, `0x175fa`, `0x1768d`, `0x179df`). Equipping the Spell Book (object 43,
  details class 255) puts weapon class 255 in the hand: instead of a weapon, a bar of 4 runes is
  drawn at y 170, x 5 + 38·k (`0x17c05`), from `MN\ARUNE01..03.SPR` (bank k for the k-th rune
  chosen; each bank has 4 runes × 10 frames of a flip, palette 64..94). Clicking a rune costs 5 mana
  (+0x27) and records symbol k + 1; the bar flips (frames 0..9, switching to the next bank at frame
  5, `0x17ba3`). The runes chosen so far are drawn top left, at y 5, x 5 + 38·i, each from its own
  bank at flip frame 0 (`0x17cae`). The bar's phase (`0x1ca690`, table `0x1c4259`): 0 / 2 / 4
  waiting for the 1st / 2nd / 3rd rune (saving the phase and bank in `0x1ca696` / `0x1ca698`), 1 /
  3 / 5 flipping; at frame 5 of the third flip it goes to 6: the bar is gone, only the chosen
  runes are drawn, and runes can't be clicked (`0x1ca447`) until the cast. A rune clicked while
  the bar flips still costs 5 mana but is not kept: the flip ends at once (phase = saved + 2,
  bank = saved + 1). Taking up the Spell Book (`0x1809e`, also on loading) starts it afresh.
  A click elsewhere (`0x1768d`) looks up the spell (`0x17706`): spell n (TMP.GAM
  order) needs bit b of script global 15 and runes r1 r2 r3:

  | n | spell | bit | runes |   | n | spell | bit | runes |
  |---|---|---|---|---|---|---|---|---|
  | 1 | FLOT | 0x20 | 2 1 1 | | 6 | ELEC | 0x01 | 3 3 1 |
  | 2 | FIRE | 0x02 | 1 2 1 | | 7 | POUS | 0x10 | 2 1 3 |
  | 3 | POIS | 0x08 | 1 4 3 | | 8 | VENT | 0x01 | 4 3 3 |
  | 4 | GLAC | 0x80 | 1 3 4 | | 9 | TELE | 0x40 | 1 3 2 |
  | 5 | HEAL | 0x04 | 2 3 – | | | | | |

  Then `0x1fadb` takes one roll (unused) and the spell's cost; with too little mana, mana becomes 0
  and nothing happens. A spell with impact frames flies (`0x16a38`): it starts 220 units ahead of
  the camera on each axis of its facing (`0x1e945`), at height 100, and moves 128 units a tick
  along the facing (`0x1e9a4`) playing its first frames in a loop. Within 800 units of an active
  character (`0x15d4e`) it plays its impact frames and the character is struck; leaving the
  location's bounds (g0 +2..+8) it bursts in the air (`0x17a8e`). Other spells play once, 880
  units ahead. Spell frames are drawn like characters (`0x16c42`, `0x237ca`) with their depth
  increased by a bias that starts at 256 and drops by 2 each cast (`0x1ca66f`). A struck
  character is hurt only if its record +0x15 is above 128 (`0x1fac5`: random(128) is drawn, but the
  code then compares the bound still in `bx`, 128, not the number; of the 35 characters only
  `MAGO` in location 46 and `EVER` in 99 have 255 there, so spells hurt no one else); the damage is the spell's
  damage + random(magic skill +0x2f / 5), and +0x29 and +0x31 rise by 1 (`0x1fbcb`). Then the
  spell's `COND.MAN` script runs (`0x14668`): Float crosses location 105, Teleport is the
  special trip to 123, Wind opens a door in the labyrinth, Fire burns an obstacle in location 63.
- **Regeneration** (`0x1ab9c`): every 0.75 s (each 150 ticks of the 200 Hz timer, `0x238e2`)
  mana + 5 up to +0x29, magic skill + 1 up to +0x31, skill + 1 up to +0x2d. Life does not come back.
  The main loop also draws random(0xFFFF) on every pass (`0x10fa8`), so the dice depend on timing.
- **Heal**: no code in `TALES.EXE` gives life back except opcode 57 in scripts; the Heal spell has
  `COND.MAN` script 0 and plays in place, so it only shows its animation (its table damage is 10).
- **Leaving a location** keeps the character as it is: `0x13065` writes its state, position, mode
  and stack into its record, and it carries on when you come back. (One save made after leaving a
  fight showed mode 0 and an empty stack; that fight had ended some other way.)
- **Mouse buttons**: the left button moves and interacts (hotspots, talking or giving to a character
  that talks, taking, runes, the satchel corner, picking up dropped objects); the right button is
  handled at `0x1942a`: in the satchel it closes it (`0x195d6`), in the top-left corner it opens the
  game menu, in a special place it goes back, holding an object it drops it into the scene
  (`0x168ce`, below), on a dead character it searches the body, with the Spell Book it casts the
  runes chosen, and otherwise it swings the weapon in hand (`0x18385`) where the click was.
- **Satchel screen** (a left-click in the top-left corner, x < 48 and y < 32, where the cursor is the
  satchel: main-loop modes 1 → 2 → 3, a right-click → 4 → 1;
  `0x18b10`, `0x19a74`, `0x195d6`; a right-click in that corner opens the game menu instead). The
  scene stays behind it in black and white (`0x1ee5c`, `0x1ee78`). `INVE0001.HNM` (palette 192..255): frame 1 is your figure, then the frames of what you
  wear (+0x5b, +0x5e, +0x52, +0x58, +0x55; frame 38, a bare hand, if +0x52 is 0) at their own
  positions (`0x1a891`); frames 46.. are the characters' bodies (type + 0x26). The 20 satchel slots
  (the save's first 20 bytes, `0x1c3333`) are 5 rows of 4 centred at x = 140 + 50·column,
  y = 20 + 40·row (`0x19ee1`); each object is frame number − 1 of `OBJE0001.HNM` (142 frames, one
  per object, palette 1..128) drawn at half size, every other pixel and row, centred (`0x17105`),
  its colours passed through a remap table (`0x1b2eb4`). Clicking a dead character opens the same
  screen in mode 5 with its body in place of your figure and its carried objects at x = 50,
  y = 60 + 40·i (`0x19b38`, `0x19e36`), drawn only while its count (+0x1e) is not 0.
  The scene behind is greyed and blurred (`0x1ee5c`, also behind a conversation, `0x155c7`):
  each colour becomes (r + g + b) / 3 of its 6-bit values (`0x2327f`), each pixel the mean of the
  3 × 3 around it (radius `0x1ca78f` = 1, along the screen's rows as they lie in memory) + 96, in
  64 greys in palette 96..159 (`0x232c5`); the top and bottom rows are black (`0x1eefa`).
  Under the mouse (`0x19b77`): x ≥ 120 the satchel, in cells 50 wide and 40 high
  ((x − 120) / 50 + 4·(y / 40), `0x19e12`); x < 120 your figure, or in mode 5 the body's 4 rows
  (y − 40) / 40 (`0x19d3b`), or with a bag open its 4 rows (`0x19cb8`).
- **Bags** (`0x19fea`): an object whose details +0xc is not 0 holds others, its 4 objects at
  +0xe.. (the Bag, 44: 102 and 103; the Gold Chest, 36: 12 and 132; object 127: 128). A right-click
  on one in the satchel, with nothing held and not in a body (mode 5), opens it (`0x1ca6cc`); a
  right-click while one is open only closes it (`0x1963a`), the next one closes the satchel. Open,
  it is drawn at (50, 20) instead of your figure (`0x1a8f8`) and its objects at x = 50,
  y = 60 + 40·i (`0x19f36`). A click on one takes it (state 2, `0x1a0c7`); with one held, it goes
  in (state 5) or swaps with the one there (`0x1a1fc`, `0x1a308`), but the bag never goes into
  itself. A body (mode 5) takes objects the same way, counting them in +0x1e (`0x1a129`,
  `0x1a24d`, `0x1a346`).
- **The panel** (`0x19e8f`) of a body or an open bag: a bar down the screen at x = 100..103
  (y 1..198) in colours 0x80, 0x90, 0x90, 0x80, and one across at y = 40..43 (x 0..99, 0..100,
  0..100, 0..99) in the same colours: greys 32 and 48 of the greyed scene.
- **The weapon in hand** is drawn only while it swings (`0x1843a`; its `AR\` file is loaded at
  `0x18199`); in the Spell Book and on the maps nothing of it shows.

## Timing
The game programs the PC timer to 200 Hz (PIT divisor `0x1745` = 5957, `0x2556a`); the interrupt
handler (`0x256d0`) adds 1 to a counter each time. A video frame waits `0x1ca86e` ticks
(`0x2385b`): 200 / rate from the video's cue file (`0x11ddf`), 8 for the intro and the ending,
6 at start-up; the sequencer, regeneration and video timings above use the 200 Hz ticks.

The main loop (`0x10fa8`) has no frame limit; parts of it wait for their own number of ticks since
they last ran (`0x23888`..`0x23988`, each {u16 last, u8 period}): characters 8 (25 steps a second,
`0x1ca5f8`), weapon swings 6 (`0x1ca713`), the rune bar 8 (`0x1ca68d`), the cursor 8 (`0x1ca81f`),
regeneration 150 (`0x1ca6a3` / `0x1ca6a4`). Everything else runs on every pass: the dice
(random(0xFFFF)), combat events, dropped objects, spells in flight, the blood splash, the ambience
sequencer (`0x23066` → `0x2319e` → `0x122bf`) and the characters' sound cues. Recordings agree: a
zombie and a fairy walking step 24.7 and 24.8 times a second (timed by their footstep sounds), and
a thrown object lands within 0.1 s, so the loop ran several hundred times a second there. The port
runs a 200 Hz step with two passes of the loop each.

## Start-up, intro and ending films
At start (`0x11acd`) the game plays `A4\CRYO.HNM` and `A4\MIND.HNM` (Mindscape), each skipped by
a click; then the intro (`0x11b2e`, also View Intro): `A4\INTENG.HNM` (`INTFRA`, `INTGER` in
French and German) with the narration `SD\INTROE.VOC` (`INTROF`, `INTROG`) and the music
`SD\DRAG01.VOC` streamed from its start (`0x21f6a`, `0x21fa6`) over `A4\INTRO.HNM`; a click skips
the whole intro. Then the main menu. Being cleared at the trial plays `A4\ENDING.HNM` with the music
`SD\DRAGMUS2.VOC` (`0x22bc2`).

## Menus (`MENU0001.HNM`)
Code `0x1107c` (loads the file, `0x111dd`), pages at `0x1cacc2`: per page `u32 n`, n × {u32 frame
(0-based), u32 action}; each button's rectangle is its frame's (`0x115b7`). Frame 0 is the title
picture (320×200); every button has 4 frames (dim → bright) at the same place.

| Page | Buttons (0-based first frame → what it does) |
|---|---|
| 1 main | 1 View Intro (`A4\INTRO.HNM`), 5 Start Game, 9 Load Game (→ 2), 13 Options (→ 5), 17 Quit Game |
| 2 load | 4 slots, 37 Exit; a slot loads `DRAGON.Sn` (`0x1af6b`) |
| 3 save | 4 slots, 37 Exit; a slot writes `DRAGON.Sn` (`0x1aed2`) and goes back |
| 4 in game | 57 Continue, 61 Load Game, 65 Save Game, 69 Options, 73 Restart, 17 Quit Game |
| 5 options | Sound, Music, Speech, Subtitles (on: 77, 81, 85, 89; off: 93, 97, 101, 105), 37 Exit |

A slot shows "Saved Game n" (frames 41, 45, 49, 53) if `DRAGON.Sn` exists and "Empty" (21, 25, 29,
33) if not (`0x119ea`). The option flags are at `0x1cb02d`.. (sound, music, subtitles, speech;
the subtitles flag is 1 when they are off). The game opens page 4 on Esc (scan code 1, `0x25609`)
or on a right-click in the top-left corner (x < 48, y < 32, where the cursor is sprite 11,
`0x18b10`); a death (main-loop mode 7, `0x1aa45`) returns to page 1. A new game starts at the
location and view given by `TMP.GAM`'s first two words (54 = CAB1, view 69; `0x1bc5f`), after
animation 111 (`INTROTES.HNM`, the door and the firewood; `0x11701`). The game begins with the
intro (`A4\INTRO.HNM`) and goes to the main menu. A death plays animation 177 (`MORT01.HNM`) and
a lost trial 214 (`DOLCUT.HNM`) before the main menu. `0x11c0b` plays `A4` animation `0x1ca86f`.

## Ambience: music and background sounds (`AMBI.BIN`)
Loader `0x1be00` (into 0xa08 bytes per location), location change `0x20459`, sequencer `0x122bf`.
Python `tools/ambience.py`, port `port/src/ambience.*`; `dlview ambience LOC.KFG [SECONDS]` and
`ambience.py` print the same report (the sounds, the channels, and what plays with the game's dice).
```
per location (124):
  48 x NUL-terminated name (an SD\ file: .MUS music or .VOC; "" = unused, a single 0 byte)
  4 channels:
    u8 kind (1 = random), u8 -, u8 off (1 = silent), u8 handler, u8 -, u8 interval (timer ticks)
    (the 6 bytes are copied as they are, `0x1be7d`; bytes 1 and 4 are never read)
    16 entries (random) or 64 (sequence), each a single 0 byte or {u8 sound (1-based), u8 volume 0..127, u8 extra}
```
- On entering a location (`0x20459`) whose names are not all empty (`0x206af`), its ambience
  replaces the current one: the sounds stop and the channels start again. A location without
  names (8 of them) keeps the previous ambience. Music (`.MUS`) is loaded only with Music on and
  the other sounds only with Sound on (`0x20521`); with Sound off nothing runs (`0x231a7`).
- Each channel takes a step every `interval` ticks of the 200 Hz timer (`0x1229c`). A random
  channel rolls random(100) for each entry in turn and plays the first whose chance (`extra`) is
  higher (`0x1248f`). A sequence plays its 64 slots in turn (`0x12450`, empty slots just pass).
- Handler 0 (`0x223ad`) stops the channel's sound and plays the new one; handler 1 (`0x223e2`,
  also used by random channels) plays it if the channel is quiet and otherwise queues it (4 at
  most; a sequence waits while the queue is full), so music pieces follow each other.
- 14 locations have music, e.g. BASR (`MERIA06..12`), the road (`CHEMIN01..06`), CARU (`BALLAD`),
  ROYA and PTIT (`MYLORD`), DOL4 (`GLORI2xx`). CAB1 has chickens, cows, a rooster and birds on two
  random channels and a background loop (`AMBEX01.VOC`) on a queued sequence.

## Using objects on yourself, special places and the trial
- **Your figure in the satchel** (`0x1a38a`) has five zones {x, y, w, h, drop, take} (`0x1c482d`):
  right hand 89,43 28×50 (weapon, +0x51), left hand 12,43 35×54 (shield, +0x54), head 52,12 30×31
  (+0x57), body 48,44 40×44 (armour, +0x5d), legs 48,90 42×53 (+0x5a). With an object in hand it
  goes there if its details have the slot's flag (weapon +0x1c, shield +0x17, head +0x21, legs
  +0x26, armour +0x12; the `INVE0001.HNM` frame is the u16 after the flag) and the slot is free
  (the weapon swaps); with an empty hand, what is worn there comes back to the cursor.
- **Dropping the held object on a satchel slot** (`0x1a194`): an empty slot takes it (state 1). On a
  slot with an object, that object's `COND.OBJ` script runs first, with the held object still on
  the cursor (`0x1a29e` → `0x143e2`); if a rule ran, nothing else happens. That is how spells are
  learnt: the Spell Book (43) has script 12, which for each spell page held (92, 93, 130..135)
  sets its bit in global 15 and removes the page. Otherwise the two swap (the held one goes in,
  state 1; the other comes to the cursor). Object 108, Fire, never goes into a slot: on an empty
  one it is simply let go.
- **The head zone uses the object** (`0x1a5ed`): first the `COND.INV` script of `VARIABLE.INV`
  entry 0 (anywhere: script 5, the Spell Book, a potion of life + 128, ...), else the entry of the
  current location (e.g. RDOG: the bowl for the dog). Unless the script used the object up
  (opcode 19), it is worn on the head if it can be; otherwise its name is shown.
- **Special places** (flag `0x1cb031`): the Spell Book (121), and locations 41 and 123 (maps).
  Leaving the teleport map (123) through a destination ends it too (opcode 44).
  A right-click goes back to the position remembered by opcode 33 (`0x15269`); from the book or
  location 41 its object (43 or 138) is put on the cursor again in the satchel (`0x194ee`, main
  loop mode 3). Inside, the object stays held (`0x1cafed`) but putting anything on the cursor in
  locations 121, 41 or 123 (`0x16ba8`) shows the plain dragon (cursor 8) and clears the holding
  flag (`0x1cafa2`), so hotspots show their own cursors and act as for an empty hand. The
  satchel corner does nothing there (`0x18b29`).
- **Moves in scripts**: opcode 11 (`0x1587e`) moves at once (`0x1b3b8` loads the place and sets
  the current location `0x1ca82a`), so the actions after it, "the character here comes back"
  included, act on the new place: picking a flower in REVE (`COND.OBJ` 11) flies you to CROI
  (70) and brings back the character there. Opcodes 34 and 37 only set where to go.
- **Animations named by scripts** (`0x21edb`): `A4\NAME.HNM` is played if it is HNM4
  (`0x20a61`), otherwise `AM\NAME.HNM`, an old-format HNM (`0x20ac1`); in the special places
  (`0x11cc0`) `AM\` is used straight away. This is how the Spell Book turns its pages
  (`AM\DISPELL.HNM` and the like, drawn over the page shown). Either way the sound cues come from
  `A4\NAME.GLD` (`0x11f8f`, e.g. `SD\BOOK01.VOC`, `BOOK02.VOC`) and its rate gives the frame time,
  200 / rate ticks (`0x11ddf`). Before each `AM\` frame the clean scene (`0x597f0`) is copied to the work
  screen (`0x497f0`, `0x233fc`) and the frame is drawn over it with colour 0 transparent
  (`0x23c20`), so a frame never shows what the previous one drew. In the special places the destination
  view is loaded before the animation (`0x11cc0` calls `0x1c70a` and `0x24a3f` first) when it is not
  before the view left (`0x1ca830`, which opcode 37 keeps at `0x150ca`): turning a Spell Book page
  forward, the old page (all `AM\NAME.HNM` holds, e.g. `DISPELL`) curls away over the new one;
  turning back, `NAMER.HNM` (the same frames reversed) curls the earlier page in over the one left,
  and the move comes after.
- **The trial** (opcode 51, `0x14af0`; `COND.POR` 80 when global 29 is 9): the judge (dialogue
  character 8) calls, for each deed bit of global 39 that is clear, a witness: bit 0x10 character
  7, 0x02 17, 0x20 14, 0x01 13, 0x80 23 and 24, 0x40 16, 0x08 2, 0x100 5, 0x04 6, 0x200 4. Each
  speaks well of you depending on a bit of global 35 or on the balance (above 156, below 100,
  ...). The count of good words must reach (witnesses + 2) / 2 + 1, the 0x80 deed counting twice
  (`0x14a7a`): if not, the judge says line 21 and the game is over (main-loop mode 7); if so,
  line 22, character 16's lines 16 and 17, and the end (`0x22bac`, flag `0x1ca433`). Opcode 55
  shows the witnesses who will speak well (obstacles of location 50).
  After the judge's last line on a win (character 8 line 22, and character 16 lines 16 and 17
  unless deed 0x40 is done, `0x14ed2`), `0x22bac` plays `A4\ENDING.HNM` with `SD\DRAGMUS2.VOC` and
  then `A4\GREETING.HNM` (8 ticks a frame; a click skips each), and `0x14f0a` sets `0x1ca433`: the
  main loop ends and the game quits to DOS (`0x11024`). On a loss: character 8 line 21,
  `A4\DOLCUT.HNM` (animation 0xd6), main-loop mode 7, the main menu.

## Dialogue
`DRAGENG.BIN` (also `DRAGFRA`, `DRAGGER`, `DRAGSPA`; chosen by the language setting at `0x1f7e6`).
Loader `0x1f848`, parsers `0x166b9` / `0x166e3`. Reader: `tools/dialogue.py`, `port/src/dialogue.*`.
```
u16 n_characters (29), then per character (numbered as the TMP.GAM heads):
  lines: u16 n, n x {u16 length, text (cp437)}
  nodes: u16 n (= lines), n x {u16 k, u16 voice, 8 bytes, k x 4 bytes}
```
- `voice` is a 1-based index into the `TMP.GAM` voice list. The clip is `L` + language letter +
  `\` + name (`LE\VOXAF01.VOC` for English, `0x16580`), and its lip-sync is the `.PLS` with the
  same stem (`0x125a3`). All but two of the 287 lines have both files on CD 1.
- Scripts drive conversations: opcode 20 picks the character (`0x15581`), opcode 21 says a line
  (`0x155e9` → `0x12651`). The line player shows the character's talking head (`LP\*.LIP`),
  plays the voice, and lays the text out in `FONT.SPR` (`0x1638c`: glyph = character − 0x20,
  except 0xE1 → 0x87, 0xA8 → 0x88, 0xAD → 0x89; wrapped at a space to fit 320 pixels; centred).
- Talking-head frame per `.PLS` frame (`0x12792`): mouth = byte 0 (0 = keep the frame; values
  above 3 count as 1), variant = byte 1. From the head's table, (first, count) = entry for the
  mouth; frame = first + (variant ? count × (variant − 1) : 0) + counter − 1, where the counter
  cycles 0..count−1 and is reset for mouth 2. For `DADY0001.LIP` (45 frames) the largest
  possible frame is exactly 44.
- Each head frame is a whole head, not a mouth patch: the loop (`0x1269b`) decodes only the
  current frame into the work screen (`0x16658`), then puts the scene back wherever that frame
  has a colour below 16 (`0x2343c`). The head moves a little between frames, so drawing the
  first frame underneath would leave its outline (the ears) around the others.
- Talking to characters is in the monster click scripts (`CONDCLIC.MON`, same format as the
  other `COND` files): script 1 is the farmer, who says line 1, 2, … depending on global 5.
- During a conversation the scene stays behind the head in black and white (the head's frames
  are transparent around it, palette 1..78) and the subtitle is at the top of the screen in
  yellow (from screenshots of the original).
- Of a node the game reads only the voice (`0x125a3`, `0x1654e`); the loader (`0x166e3`) keeps the
  other 8 bytes and the k × 4-byte entries but no code looks at them.

## Dropped objects (`0x168ce`, `0x15c09`)
A right-click while holding an object drops it into the scene. Not where the location is in the
table at `0x1c4489` (62 pairs of location, view; view 0 = all of it: the special places, the trial,
the labyrinth and others), and at most 15 a location (count `0x1c2f57`, entries `0x1c2f59`).
Object 108 is just let go of. Otherwise the object's state becomes 4 and an entry is made:

| offset | size | meaning |
|---|---|---|
| 0 | 1 | 1 = in use |
| 1 | 1 | object |
| 2 | 2 | x (engine units, 16-bit: wraps like the camera's) |
| 4 | 2 | height: the object's bottom, screen-like (grows downwards); starts at mouse y − 100 + h |
| 6 | 2 | z |
| 8 | 1 | facing (the camera's at first) |
| 9 | 1 | kind: 1 thrown (mouse y ≤ 110), 3 falling (below), 2 resting |
| 10 | 2 | w, the object's `OBJE0001.HNM` frame width (table `0x1bd6bb`, `0x171c8`) |
| 12 | 2 | h, its height |
| 14 | 2 | vertical speed, −10 |

It starts 880 units ahead of the camera (`0x1e945`), moved sideways by 4 × (mouse x + w/2 − 160).
Each pass of the main loop (not in the satchel) runs the kind's handler (table `0x1c4249`):
thrown (`0x15cc7`) moves 150 units (`0x1ca6de`) along its facing (sin/cos at `0x1e9a4`), height +=
speed, speed + 1; if the cell it moves into is blocked in the collision map (`0x22dcb`) it turns by
3 eighths first; then it turns the same way off the character within 800 units unless above −20 (`0x15dbc`), and off the camera
within 400 (`0x15e38`). Falling (`0x15c8d`) moves 60 units and 10 down. Resting (`0x15c69`) stays.
Then (`0x1681a`) past height 140 it rests; outside the location's bounds it turns and moves back.
It is drawn (`0x167c0`) at its depth like a character, but without the camera's height:
x = lateral·220/depth − w'/2 + 160, y = (height − h)·220/depth + 100 (`0x236b7`), with the nearer
furniture over it. A resting one on screen is clickable (`0x1687c`, list `0x1c323a`): a click picks
it up (`0x19304`), or swaps it with the object held (`0x188a4`). The entries are the save's
per-location lists.

## Screen effects and the stats screen
- **The weapon at rest**: frame 1 of the weapon's `AR\*.HNM` is a whole-screen frame with the
  weapon held ready (the Curved Sword on the right); it is drawn whenever no swing plays.
- **Leaving a location forward** (`0x19763`, `0x1edd0`): a forward hotspot (cursor 3) whose move
  names a location (byte +0xa) below 47 and plays no animation (+0xd) first zooms into the scene:
  15 frames, each clearing the screen and drawing it at depth 220, 204, ... (−16 a frame) through
  `0x1e9cd` (the whole 320 × 200 picture projected like a character, centred, no camera height).
  Moves inside a location and turns cut straight to the next view. There is no timer in the loop: in
  a recording the whole zoom, ending on the black 15th frame, takes about 70 ms.
- **Hurt** (`0x1f975` sets `0x1cafa8`; `0x249ec`, `0x1ec89`): the next frame shown is drawn at
  depth 220, 212, 204, 212, as fast as the machine draws (a 30 fps recording of the dragon in PONT
  catches one torn frame at about depth 208 for each blow that lands, none for a miss);
  for that frame a click in the satchel corner is ignored (`0x18b83`).
- **Stats screen** (`0x1a6bb` → `0x1a718`): in the satchel, a click on your head with nothing
  held and nothing worn there. Over the satchel's black-and-white scene and your figure
  (`0x1a891`), until a click: LIFE and MANA gauges (`0x22b54`: a black frame 14 wide from y 15 to
  80 at x 145 and 260; filled white from the bottom, 12 wide, value·(64 / max) or value / (max / 64)
  rows, at most 64), and the balance (`0x22afb`: a frame 129 × 14 at (144, 140); the fill from
  x 209, right by (balance − 128) / 2 towards WISDOM, or left by (128 − balance) / 2 towards
  VIOLENCE, at least 1). White and black are the palette's nearest (`0x1728d`, targets at
  `0x1c4753`). The labels are `SMALLENG.BIN` 1..4 at their positions, in yellow (glyph values +
  0x5d; yellow in a screenshot of the original).
- **An object's name** (`0x1a679`): dropping an object on your head that has no use there shows its
  name (`SMALLENG.BIN` n + 4, at 110, 20) until a click.
- **A quirk not copied**: with sound on, an animation started from a hotspot (`0x1ca86f`) clears the
  collision map's memory (`0x22f1b`) to load `AM\A<number>.SND`, which is not on the CD; the map
  stays blank (all walkable) until the location is entered again.

## Save games (`DRAGON.S1`–`S4`)
Writer at `0x1aed2`, reader at `0x1af6b`. A save is the game variables plus the live copies
of the `VARIABLE.*` tables, in this order (offsets for the 27,377-byte saves seen so far).

**Writing**: `tools/save.py` `serialize()` and `port/src/save.cpp` `SaveGame::serialize()` rebuild
all 8 saves seen so far byte for byte from their parsed sections. The u16 word lists that the
per-location tables (BLK, VID, POR) carry before their records are skipped by the reader; the
game writes them as in-memory offsets, 2 + 2k + record size × j for a location with k records.
Compared with the `VARIABLE.*` files, the saved objects differ only in runtime bytes (+2..+9),
details, `VARIABLE.ARM`, `VARIABLE.INV` and the first 80 bytes of `VARIABLE.MAN` are stored
as they are, and `VARIABLE.MON` records are padded to 131 bytes; so a new game's save can be built
from the files (`SaveGame::newGame`). Variable +0x3d (`0x1cafdf`) keeps the last character type
in locations that have none.

| Offset | Size | Section | Contents |
|---|---|---|---|
| 0 | 4 | header | `u32` file size |
| 4 | 20 | inventory (`0x1c3333`) | 20 satchel slots: object number, 0 = empty |
| 24 | 144 | variables (`0x1cafa2`) | see below |
| 168 | 2 + 11n | objects | `u16 n` (142), then 11-byte records: u8 state, u8 location, ..., u16 object number at +9 |
| 1732 | 41n | object details | per object; equip data at +0x1c (see below) |
| 7554 | 747 | `VARIABLE.BLK` | same per-location layout as the file (5-byte records) |
| 8301 | 680 | `VARIABLE.VID` | 3-byte records |
| 8981 | 1218 | `VARIABLE.POR` | doors, 6-byte records |
| 10199 | 2 + 131 × 124 | `VARIABLE.MON` (expanded) | characters, see "Game logic" (the 45-byte record, then where it is and its stack) |
| 26445 | 2 + 8n | `VARIABLE.ARM` | weapons, see "Combat" |
| 26711 | 80 | `VARIABLE.MAN` | spells: the file's first 80 bytes, as loaded (see "Other") |
| 26791 | 2 + 2 × 124 | `VARIABLE.INV` | `COND.INV` script per location, entry 0 = anywhere (see "Using objects on yourself") |
| 27041 | 2 + 2n | globals | `u16 n` (42) words; `VARIABLE.VAR` holds their names |
| 27127 | varies | per-location lists | `u16 n` (124), per location `u16 m` + m × 16 bytes: the objects dropped there (see "Dropped objects") |

Variables (offset in the 144-byte block = address − `0x1cafa2`):

| Offset | Type | Meaning |
|---|---|---|
| 0x21 | u16 | pending combat event (see "Combat") |
| 0x23 | u16 | life |
| 0x25 | u16 | maximum life (+1 for each blow that lands, up to 255). Life itself is never regenerated; only scripts heal (opcode 57) |
| 0x27, 0x29 | u16 | mana and maximum mana (64 at the start; maximum +1 for each spell that hurts; mana +5 per regeneration) |
| 0x2b | u16 | fighting skill (64 at the start; +1 per regeneration, up to +0x2d) |
| 0x2d | u16 | the skill's ceiling (+1 for each blow that lands; a save after one landed blow shows +0x25, +0x2b and +0x2d all 64 → 65) |
| 0x2f, 0x31 | u16 | magic skill (+1 per regeneration) and its ceiling (+1 for each spell that hurts) |
| 0x33 | u16 | the 0..256 balance meter |
| 0x35 | u16 | current location (1-based, `TMP.GAM` order) |
| 0x3B | u16 | current view (1-based) |
| 0x41 | u32 | weapon class, copied from the object's details +0x1f when equipping (`0x1a409`) |
| 0x51 | u8 | equipped object number (0 = none) |
| 0x52 | u16 | the weapon's `INVE0001.HNM` frame, copied from the object's details +0x1d |
| 0x51..0x5f | 5 × {u8 object, u16 frame} | what you wear, each with the `INVE0001.HNM` frame drawn on your figure: +0x51 the weapon in hand (the frame is the object's details +0x1d, e.g. Curved Sword 10), +0x54 the shield (details +0x17 flag, +0x1a u16 protection), +0x57, +0x5a, +0x5d the armour (details +0x12 flag, +0x15 u16 protection) |
| 0x4F | u16 | the satchel slot under the mouse, 1-based (`0x19bb8` via `0x19e12`; 0 = none, cleared when something goes to the cursor); hence 15 → 7 for the sword, 15 → 0 for the bone |
| 0x01 | u8 | 1 = the character is frozen: its steps are skipped (`0x1cafa3`, `0x1285d`) |
| 0x04 | u8 | the location's character is present (`0x1cafa6`; record +0x2b bit 0 clear) |
| 0x06 | u8 | the character's blow landed on you (`0x1cafa8`, `0x1f97c`) |
| 0x07 | u8 | a blow or spell reached the character: 1 pending, 2 handled (`0x1cafa9`, `0x13895`) |
| 0x08, 0x09, 0x0a | u8 | the character is within its reach of the camera, within 4 × reach (may be talked to), and within 100 of what it fetches (`0x1370e`, `0x13754`, `0x1379d`) |
| 0x0c | u8 | a swing is under way (`0x1cafae`, `0x1843a`) |
| 0x47 | u32 | the spell being cast, 1..9 (`0x1cafe9`, set by `0x17706`) |
| 0x62, 0x64 | u16 | the swing's frame counter and its `AR\` frame (`0x1cb004`, `0x1cb006`, `0x17d25`) |
| 0x13 | u32 | the main-loop mode when the menu was opened (`0x19599`; 1 playing, 3 in the satchel), put back on leaving it (`0x1ac26`): 0 sends the game back to its start-up (the logos) |
| 0x17 | u32 | the weapon class when the menu was opened, put back into +0x41 on leaving it |
| 0x1b | u16 | the cursor type when the menu was opened (8 default, 11 the menu corner, 3 forward) |
| 0x1d | u32 | that cursor's animation (`0x1c477b`, an entry of table `0x1c4583`) as a run-time address: the program's address + where DOS/4GW loaded it (0x15b000 or 0x177000 in the saves seen). The cursor code reads its frames through it (`0x196ae`); 0 makes it read low memory as frame numbers and crash ("Illegal read from 1000000"). It is replaced when the cursor type changes, so the port writes cursor 11 (the menu corner) with the 0x15b000 address, which is safe for any load base. |
| 0x37, 0x39 | u16 | `TMP.GAM`'s start view (69) and number of locations (124) (`0x1cafd9`, `0x1cafdb`) |
| 0x4d | u16 | the cursor type (`0x1cafef`; 10 while in the menu) |
| 0x66..0x7c | | the character's step: +0x66 point count, +0x68 path, +0x6a point, +0x6c / +0x70 u32 run-time addresses of what it aims at (the camera's x and z, the detour point, or a dropped object), +0x74 the object it throws, +0x76 / +0x77 fetch and step flags, +0x78 / +0x7a where it aims, +0x7c its mode |
| 0x8b..0x8f | u8 | options: sound, music, subtitles (1 = off), speech; +0x8f in a special place |

Object details +0x1c: u8 flag (8 = can be equipped), +0x1d u16 value, +0x1f u16 class. For example
Staff 4/0, Curved Sword 10/3, Double-Headed Axe 7/6, Moon Mace 11/9.

Object states (byte 0 of the 11-byte record), from saves taken before and after picking things up:
- 3 = lying in its location. Object hotspots are only active in this state (`0x19172`).
- 1 = in the satchel; exactly the objects listed in the inventory block have state 1.
  Taking the Bone changed it from 3 to 1 and put object 20 in slot 7.
- 2 = taken but not in the satchel: taking and equipping the Curved Sword changed it from 3 to 2.
  55 objects already have state 2 at the start of the game.
- 5 = held: on the cursor (`0x1a314`, `0x1a353`), or given to a character (opcode 45, `0x15091`;
  a character picking one up, `0x13460`).
- 4 = lying where it was dropped, in a location's dropped-object list (`0x1690d`, `0x16b14`; also
  when a script gives an object and the satchel is full, `0x15466`). 10 objects start in this state.
- 0 = not in the game (yet, or any more): opcode 2 removes an object this way and scripts bring
  them in later; 8 objects start so (the Spell Book, 43, among them).

`VARIABLE.OBJ` holds the starting values: `u16 n` (142), n × 11-byte states, n × 41-byte details
(same layouts as in the save), then 142 NUL-terminated names, one per object, of the sprite it came
from in Cryo's tools (`cab1.S01`, … `NULE.S08`; 1,278 bytes). The loader (`0x24755`) stops before
them.

Object numbers match the item names in `SMALLENG.BIN` (4 labels, then the items: 1 = A Wooden
Shield, 2 = A Staff, …, 5 = Curved Sword) and the sprites in `CURSOR.BIN`.

## Location (`*.KFG`, e.g. `OBRG.KFG` = the tavern)
A KFG file holds one location as a set of pre-rendered viewpoints ("nodes").
The game builds the name by patching the `CAB1.KFG` template at `0x1c095`.
```
u16 header_size, then u32 table (offsets are absolute in the file):
  [0] g0: u32 size + data: character paths, the bounds and the location scale (below)
  [1] g1: u32 size + data, loaded at 0x30414: the navigation table (below)
  [2] g2: u32 size + data: the collision map, 8000 bytes (below)
  [3] 0
  then 4 x u32 per node (node N at index 4+4*(N-1)):
  +0 view block      u32 size + data (loaded at 0x997f0, read at 0x24b1a)
  +4 actor block     12-byte header {u16 size, char name[4]} x 2, then the two colour tables
                     (`0x1c8b0`); the one whose name matches the location's character type
                     (3 bytes compared, `0x1c80b`) is loaded at 0x35a04 and turns on edge
                     smoothing (`0x1ca431` = 1): 256 x 48 bytes, table[background * 48 +
                     pixel - 16], used when drawing the character (see below)
  +8  objects        u16 n, n x {u16 object number, u32 file offset, u16 size}, then data:
                     u16 size, u16 x, u8 y, u8 -, u16 w, u8 h, u8 -, w*h raw pixels (0 = transparent)
                     drawn while the object's state is 3 (0x1b5dc, 0x1b9f1)
  +12 obstacles      u16 n, n x {u16 VARIABLE.BLK entry, u32 file offset, u16 size}, then data:
                     u16 frames, frames x u32 offset (the game reads the low word, `0x1ba64`); frame: u16 size, u16 x, u8 y,
                     u8 -, u16 w, u8 h, u8 -, packed image (HSQ or RLE/LZ) at +10
                     drawn while the BLK entry is active; frame = BLK record byte 4 (1-based,
                     0 or too large = 1) (0x1b643, 0x1ba34)
the table ends at the first entry that is 0 or >= g0
```
Collision map (g2, read into `0x1197f0` by `0x22c4e` / `0x1c038`): the location from above as
320 × 200 bits, 40 bytes a row, high bit first; a set bit is blocked. A point (x, z) in engine
units falls in column |x − minX| / ((maxX − minX) / 320) and row 200 − |z − minZ| / ((maxZ − minZ) / 200)
(16-bit arithmetic, divisors at least 1; `0x22cb8`, `0x22dcb`), with the bounds from g0. In `CAB1`
the walkable farmyard is a blob in the lower right with the cabin and other obstacles cut out; `OBRG` is all
set. Thrown objects use it (below); `0x22d2a` tests the character's moves the same way. Some locations have
none (`CAB2`, no character: offset 0); the loader then skips it (`0x1c04d`) and the previous
location's map stays in memory, used with the new bounds. The port treats such a location as
open everywhere.
View block:
```
u16 overlay_table_offset (T)
u8  palette[160*3]      6-bit colours for indices 96..255
    background          compressed (HSQ or RLE/LZ, same codecs as HNM): 320x200
at T: u16 base_delta, u16 count, count x 16-byte overlay:
      u16 x, u8 y, u8 -, u16 w, u8 h, u8 -, u16 depth, u16 -, u16 data_offset, u16 -
      pixels = decompress(view + T + base_delta + data_offset), w*h, 0 = transparent
```
Overlays are the foreground objects (tables, benches, chimney). Draw them in `depth` order so characters can stand between them.
Draw order: background, overlays, then the objects (+8) and obstacles (+12) on top. For example
the Curved Sword lies in the cart in `CAB1` view 27 and the Bone in the doghouse in `PAT1` view 42.
Colours 16–95 come from the interface palette (`0x1ca732`), not from the KFG.

### Character paths (block g0)
Loader `0x1c5d5`:
```
u16 n, s16 bounds[4], 8 bytes, n x u16 size, then the data those sizes cover
    (the loader skips the 8 bytes and the sized data, `0x1c607`..`0x1c61b`)
5 x path, each present only if its u16 number matches (1..5):
    u16 number, u16 count, count x 16-byte point:
      u16, u16 state, u16, u16, s16 x, s16 z, 4 x 0
      (only the state, x and z are read, `0x132de`; the other words look like map coordinates)
u32 scale (low word; 0 means 0x4000), u8 flag (0x1ca44b)
```
The flag is overwritten as soon as the location opens (`0x1c188`): 1 only if a `<name>.KF` file
opens, from which each view is then read through an 8-byte index (`0x1c778`), else 0. Neither CD has
`.KF` files, so from the CD it is always 0 and the views come from the KFG.
The first release of the game did ship `.KF` files (e.g. `FAA2.KF`, `FEG1.KF`): u16 count, then
count x {u32 offset, u16 size, u16 8}; each view's data is byte for byte the KFG node's view block
(without its u32 size), with 8 bytes after each view. On the later CD four views have 16 bytes
scrambled (four 4-byte words shuffled), which shows as a stripe of garbage: FAA2 view 113 (offset
1879 in the view), FEG1 view 114 (4608), FEG1 view 8 (14172) and MAGU view 53 (11127). The `.KF` copies are intact; the
port repairs these 16 bytes when the location loads (`kfg.cpp`), only if the view's size and the
damaged bytes match.
HELE view 64's sixth overlay (18 x 32 at 178,62) has a blank HSQ header (6 zero bytes), so its
checksum sends it to the wrong codec and 9 bytes come out; the stream after it is a whole HSQ picture. The
port and `tools/cryo.py` read it as one. No other picture on either CD is like that.
Paths are copied to `0x1bb267` (0x322 bytes each, pointers at `0x1b301b`). Positions in the file
are in location units; the engine multiplies camera and path coordinates (and overlay depths when
it compares them) by `0x4000 / scale` (CAB1: scale 4006, about x4.1). A character's `state` at a
point says what it does there: 0..7 walk towards the next point (the last leads back to the first)
in direction state (x/z steps 0:(0,+) 1:(+,+) 2:(+,0) 3:(+,-) 4:(0,-) 5:(-,-) 6:(-,0) 7:(-,+)), other
values play an animation (below). The character faces `(state + 4) & 7`.

### Characters in a view
Python reference `tools/actors.py`, port `port/src/actors.cpp`; `dlview actors LOC.KFG` and
`actors.py` print the same report.
- **Frames** (`0x134c7`): the 169-byte `TMP.GAM` monster type holds u16 +0x0d reach (see "Character
  behaviour"), u16 +0x0f walking
  speed, then at +0x11 a (u16 first frame, u16 count) pair per animation 1..38. Frame numbers are
  1-based in `MO\<type>.HNM` (index = number - 1). Animations 1, 7 and 14 have `count` frames for each
  of 8 directions: frame = first + count x direction + counter, where direction =
  (character facing - camera facing) & 7. The counter runs 0..count-1 and wraps (`0x13496`).
- **State to animation** (dispatch `0x1c415d` on `0x1ca63d`): 0..7 → 1 (walk), 8..19 → state - 6
  (13 → 7 is the dying/dead pose), 21..25 → state - 6. The farmer stands in state 21: animation
  15, frames 327..356 in a loop. `MO\*.HNM` palettes fill colours 16..63.
- **Camera space** (`0x14111`): with s, c = TRIG[facing x 128] (1.14 fixed point), dx = x - camX,
  dz = z - camZ (16-bit), lateral = (dx·c >> 16) - (dz·s >> 16), depth = (dx·s >> 16) + (dz·c >> 16).
  Drawn only if 50 < depth ≤ 2420.
- **Projection** (`0x23739`, focal length f = 220 at `0x1ca7e4`): a frame at (fx, fy) on its
  320x200 canvas, fw x fh, is drawn at
  `x = (lateral - (160 - fx))·f / depth + 160`, `y = (height - (200 - fy - camera height))·f / depth + 100`,
  size `fw·f / depth` x `fh·f / depth` (signed divisions truncate).
- **Scaling**: for depth ≥ 220 the engine uses column/row tables built at start-up for depths
  220, 228, 236, … (`0x235c8`): the depth is rounded down to that step, and output column j
  takes source column table[j] (an accumulator d = 219; for each source column d -= 220, and if
  d ≤ 0, d += step and the column is emitted, step = 320·220 / (320·220 / depth)). Nearer than
  220 it steps 16.16 fixed point by depth / 220 (`0x13ff2`). Colour 0 is transparent.
- **Clicking a character** (`0x191c9`, `0x192df`, `0x13754`): never while it fights (mode 1). With an
  object in hand any character takes the click (to be given it: the bone for the dog in `NICH`,
  `CONDCLIC.MON` 2, which takes the bone, opens door 3, sets the dog on path 2 and plays
  `A4\NICH.HNM`; the dog is put back at the gate (540, −9752) and walks off towards the barn,
  away from view 130, and the plain path rules apply: from a view within its reach it waits); with an empty hand only one whose type talks (one byte per type at `0x1c4469`:
  6, 8, 10, 13..18, 22, 24..28, 30..32) and which is within 4 × its type's +0xd (3200 units) of the
  camera on both axes, with the talk cursor. The click runs its `CONDCLIC.MON` script. Otherwise the
  hotspots under it count, and a weapon is swung with the right button.
- **Occlusion** (`0x1861b`): after the character, every overlay whose depth (x 0x4000 / scale) is ≤
  the character's depth is drawn again over it.
- **Edge smoothing** (`0x1f1cd` far, `0x1f372` near, when the view has a table for the character):
  each scaled row is written to a buffer (`0x1597f0`, the rows one after another), then for each
  non-zero pixel with neighbours b[-2..+2] on its row: if b[-1] or b[+1] is 0, the screen pixel
  becomes table[screen · 48 + pixel − 16]; else if b[-2] or b[+2] is 0, that twice
  (table[table[screen·48 + p − 16]·48 + p − 16]); else it becomes b[+1] (the next pixel, as the
  game does). Only the row is looked at, not the pixels above and below.

### Character behaviour (`0x12854`)
Port: `Actor::update` in `port/src/actors.cpp` (`DLVIEW_ACTORLOG=1` traces it). About 20 times a
second, unless the satchel is open or the character is away (+0x2b bit 0): `near` is set if it is
within its reach (type +0xd, 800) of the camera on both axes (`0x1370e`), then the mode logic runs
(`0x1383b`), then the state's handler (`0x1c415d`). 16-bit coordinates throughout.
- **Entering** (`0x13168`, `0x13290`): everything comes from the record, but the point on the path
  starts again at 1; a character never placed (x = 0, as in `VARIABLE.MON`) goes to point 1 of its
  path (`0x132de`: position, the point's state, facing = state + 4, walk ending at point 2).
- **Stack** (`0x13de0` push, `0x13e54` pop; depth `0x1ca5c7`, entries at `0x1bd54b`, at most 7):
  {u8 mode, u8 state, u16 counter, s16 z (not restored), u8 animation, u8 facing, s16 x, s16 z of
  the walk's end}. Saved as record +0x2d (depth in bytes) and +0x2f. A push onto a full stack
  is dropped (`0x13de8`), but its pop still happens; nothing but a new game (`0x1aaf9`) empties it
  otherwise. So a character beside you in a tight spot, whose steps keep getting stuck (mode 9
  pushes itself, then mode 4), fills the stack with {4, 9} pairs. Then a blow no longer saves
  "fighting": after the hurt animation it pops back to idle and never attacks. If you step away,
  it pops onto a stuck entry and stands still until you come back (seen in CAT2 with the
  skeleton). The port's enemy improvements (`--better-enemies`, enhanced, off by default) drops the oldest entry instead,
  and makes a step that gets stuck beside you pop back to what it was doing.
  A second trap: a side-step (mode 3) into a blocked cell goes round (push, mode 8), but mode 8
  pops at once while you are near (`0x13ad2`), back to the same blocked step, so the character
  stands frozen in its walk pose for good (seen in BAR1 with the GRUE). The enemy improvements give up
  such a step instead, back to the fight.
- **Changing the character** (opcode 27, `0x153a7`): when the type differs from the loaded one,
  the new type's `MO\` file and header are loaded (`0x141df`, `0x2030b`) but the character keeps
  its place and what it is doing. In BAR1 the DIAK (25) becomes the GRUE (11) this way after
  animation 219.
- **Before the mode**: at life 0 (and not dying) the stack is emptied, mode 5, state 12
  (`0x13856`). A blow that reached it (`0x1cafa9` = 1, set by a swing that struck, a thrown
  object, or a spell) is handled unless it is busy in mode 5 (other than drawing or putting away
  its weapon): it starts fighting (`0x13b2c`: unless fighting or chasing, push, mode 1, state 8,
  and chase if not near), then the roll `0x1fa47`: push, state 14 (hurt; combat event 5 does the
  damage) or 19 (parry), mode 5.
- **Modes** (`0x1cb01e`, table `0x1c41c9`):
  0 on its path: if near, push, state 21, mode 4.
  1 fighting: not near: with life > 50 chase, else pop and put the weapon away; near: draw the
  weapon (state 15, if the type has animation 8 and it is not out), else when the counter is 0
  roll random(20): 0..3 attack (states 8, 9, 10, 11, table `0x1c4825`), 4..10 step in direction
  r − 4, 11..20 fetch a dropped object (if it has animation 11, carries fewer than 4 and one lies
  in the location).
  3 a step: when it ends, pop. 4 near you, idle: not near, pop; else when the counter is 0 roll
  random(11): 4..11 step in direction r − 4. 5 a one-off animation (nothing). 6 chasing: aim at the
  camera; when near, pop and draw the weapon. 7 fetching: aim at the object; within 100 units,
  push, state 17 (animation 11); its event frame takes the object (`0x1341a`: state 5, into the
  first free carried slot +0x1f..+0x22); afterwards pop. 8 going round an obstacle: when near, pop
  and draw the weapon. 9 stuck: state 21; when near, push, mode 4.
- **A step** (`0x13c8a`): push, walk 150 units in direction d (facing d − 4); kept (mode 3) only if
  it ends more than 220 units from the camera and less than its reach, on both axes; else pop.
- **Chasing** (`0x13b8a`): push, aim at the camera, mode 6, put the weapon away.
- **Aiming** (`0x20142`): if |dx| and |dz| differ by more than 128, walk along the longer axis to
  the aim's coordinate on it (states 0, 2, 4, 6); else diagonally to the point (1, 3, 5, 7). A thief
  (type +0x3d set) walking diagonally, not fetching, with random(30) > 10, throws its first carried
  object whose details +6 are 0 (state 18, animation 12; at its event frame `0x16af1` throws it 200
  units ahead, like a thrown dropped object).
- **Walking** (states 0..7, `0x128de`..): each step of type +0x0f units is first tested against the
  collision map (`0x22d2a`). Free: it moves; when it reaches or passes the walk's end on the axes it
  moves on, a step (mode 3) ends, a detour (mode 8) ends (pop, again while the mode is 8; then
  chase unless near), a chase aims again, and otherwise it goes on to its path's next point.
  Blocked: in mode 8 it is stuck (mode 9); else it looks for a way round (`0x1fec3` along the
  blocked cell's row, `0x2000f` along its column: states 0 and 4 the row, 2 and 6 the column, the
  diagonals the row if the cell before (3, 5) or after (1, 7) it is free, else the column). Each
  scan walks out from the cell both ways to the first free cell, adding a cell's size per cell; of
  two candidates the game keeps one by their distances from the camera and the character (with
  its own quirks, kept in the port). Found: push, aim at it, mode 8. None: mode 9, stuck.
- **States** with their own handling: 8..10 attacks (animations 2..4; combat events 1..3 at
  the event frame, type +0x5f + 4·(animation − 1)); 12 dying, then 13 dead facing the camera and
  its `CONDDEAD.MON` script; 14 hurt, pushed back 10 units a step along the camera's facing (if not
  blocked); 15 / 16 draw and put away the weapon (animations 9 / 10); 17 pick up; 18 throw; 19
  parry. One-off states pop when their animation ends; 14 and 19 also clear the blow flag.
- Opcode 59 starts a fight (`0x13b2c`) unless it is dead; opcode 46 sets its life to 0; opcode 15
  puts it on a path at its first point, mode 0 if walking (`0x1568a`).

### Navigation table (block g1)
```
u16 n (= number of nodes), n x u16 offset (relative to the block)
entry: char name[13] ("obrg0002.HNF"), u16 hotspot_count,
       s16 x, s16 z (camera position), s16 camera height (0x1ca84a), u8 facing (0..7, 45 degree steps),
       hotspot_count x 18-byte hotspot:
         +0  u16 x, u16 y, u16 w, u16 h   screen rectangle
         +8  u8  action / cursor          see the cursor table below
         +9  u8  p9
         +10 u8  p10
         +11 u8  p11
         +12 u8  p12
         +13 u8  p13
         +14 4 bytes of leftover junk (often x86 code from Cryo's tools)
```
The engine (`0x18ae1`) tries five hotspot kinds in this order, each in its own loop
over the view's hotspots; the first hotspot under the mouse wins:

| Order | Pattern | Kind | Meaning |
|---|---|---|---|
| 1 | p10 = FF | video | `VARIABLE.VID` entry p11 (table `0x1c3ee3`): its `COND.VID` script (handler `0x146d5`); see "Cursors" for when it is active |
| 2 | p9 = 0 and p10 = 0 | object | `VARIABLE.OBJ` object p11 (table `0x1c3ed7`), active while the object's state is 3: its `COND.OBJ` script, then it goes to the cursor |
| 3 | p9 = FF | obstacle | `VARIABLE.BLK` entry p11 (table `0x1c3edf`); only active while its state byte is non-zero and only with an object held. Its sprite comes from the view's +12 list, e.g. the spider webs on the road in `CARU`; clicking runs its `COND.BLK` script (`0x1458b`) |
| 4 | p12 = FF, p10 = p11 = 0 | door | `VARIABLE.POR` door p9 (table `0x1c3ee7`): if the door's state is 0, go to its view/location/animation (handler `0x1980e`); a closed door shows the default cursor. The door's `COND.POR` script runs first (`0x1453c`) and its actions, moves and animations included, happen whatever the door's state; only flag `0x1ca441` skips the door's own move. So a closed door can still be crossed by its script (CARN door 1: the grappling hook, script 9, to view 2) |
| 5 | p11 = p12 = 0 | move | go to view p9 in location p10 (0 = this one), playing animation p13 first if non-zero (handler `0x1979b`) |

Animation numbers are 1-based indexes into the `TMP.GAM` animation list (`A4\*.HNM`, played with
its `.GLD` sound cues). In the tavern (`OBRG`, location 64) the door is a move to `CARU`
(location 63) view 101, and `CARU` view 100 leads back to `OBRG` view 7.

### Cursors
Hotspot cursor numbers index the pointer table at `0x1c4583`. Each entry points to
`u32 sprite file name` followed by a frame sequence ending `FF 00`; frame numbers with
bit `0x80` are drawn mirrored.

| # | Meaning | Sprite | # | Meaning | Sprite |
|---|---|---|---|---|---|
| 0 | look | `SP\VOIR.SPR` | 6 | use | `SP\USE.SPR` |
| 1 | talk | `SP\PARLER.SPR` | 7 | step back | `SP\BACK.SPR` |
| 2 | take | `SP\PREND.SPR` | 8 | default | `SP\BASE.SPR` |
| 3 | step forward | `SP\TDROIT.SPR` ("tout droit") | 9 | pull | `SP\TIRER.SPR` |
| 4 | turn right | `SP\GAUCHE.SPR`, mirrored | 10 | sword | `SP\EPEE.SPR` |
| 5 | turn left | `SP\GAUCHE.SPR` | 11 | satchel | `SP\SACOCHE.SPR` |

Which cursor a hotspot shows, and whether it counts (hover code `0x18ac5`, in this order: the menu
corner, the rune bar, dropped objects, the character, videos, objects, obstacles, doors, moves):
- **Video** hotspots (`0x18d96`) count only while their `VARIABLE.VID` state is 0, and show not
  their own cursor but: 7 → back (7), 1 → use (6), anything else → look (0); in locations 81 and 89
  always the default cursor. (The cow in location 65 shows "use".)
- **Objects** (`0x19092`) count while the object lies there (state 3), with their own cursor.
- **Obstacles** (`0x18fc9`) count only with an object in hand (to use it on them); with an empty
  hand the search goes on to the hotspots behind them (`0x19077`).
- **Doors** (`0x18ebd`) show the default cursor while the door's state is 1, else their own.

## CD archives `DRAGON1` / `DRAGON2` (index checked against the real DRAGON1)
```
u16 count (2621: a fixed table filling the first 64 KB; used slots first, then all-zero ones)
count x 25-byte entry { char name[16] (may include "SD\"), u32 size, u32 offset, u8 0 }
file data from 0x10000, each file aligned to 16 bytes
```
DRAGON1: 1,648 files (1,635 unique names; the duplicates are `xxxxxxxx.xxx*` placeholders). The last file ends 2 bytes before the end of the archive.
The names match the user's earlier extracted listing exactly.
Lookup at `0x1f07b` is case-insensitive. A missing name falls back to a loose file on disk, so the installed `SD\` folder overrides the CD.
Reader: `tools/archive.py`.

## HNM4 video (`A4\*.HNM`: cutscenes and location animations) (checked visually, not under the emulator)
Code: chunk dispatch `0x218e7`, `IZ` `0x21df1`, `IU` `0x21a8c` / `0x21d32`. Decoder: `tools/hnm4.py`.
```
64-byte header: "HNM4", u8 0, u8 1, u8 0, u8 8 (bpp), u16 w, u16 h, u32 file_size, u32 n_frames,
                ..., "-Copyright CRYO-" at 0x30
frame: u32 size (low 24 bits), then chunks: u32 size (low 24 bits), char tag[2], u16 flags, data
  PL  palette block (same format as everywhere else)
  IZ  keyframe: skip 4 bytes, then LZ like HSQ but control bits are read MSB-first from u32 words;
      afterwards copy the frame into the "previous" buffer too
  IU  change frame. If flags&1 == 0 (the variant seen so far):
      3-byte commands c = b0|b1<<8|b2<<16, count = c&31
      count>0: op = (c>>5)&15, off = (c>>9)&0x7FFF, src = pos + 2*off - 0x8000
               op&1 read from the previous buffer, op&2 shift one row (top=src[s-2w+1], bottom=src[s]),
               op&4 copy backwards, op&8 swap top/bottom; count pixel pairs
      count=0: b0<0x20 two literal pixels; ==0x20 skip b1 pairs; <0x60 skip u16 pairs;
               ==0x60 fill b1 pairs with b2; >0x60 end
      flags&1 == 1: a separate row-strip variant (implemented, but no sample has used it yet)
  IB  raw image (converted to the buffer layout)
```
The frame buffer stores each pair of rows interleaved (`buf[2x]` = row y, `buf[2x+1]` = row y+1).
Two buffers alternate by frame parity (`0x1ca859`).

## Sound cues (`A4\*.GLD`)
Plays sound effects alongside the HNM4 animation of the same name (parser at `0x11d99`, `cryo.read_gld`).
```
["FAB1".."FAB3"] u32 frames, u16 rate (ticks per frame = 200 / rate, so `rate` frames a second)
FABn: 4 bytes; FAB2+: 4 bytes; FAB3: u32
48 NUL-terminated file names (empty slot = one 0 byte)
4 tracks: u32 n, n x {u16 frame, u8 sound 1..48, u8 volume 0..127}
```
The 4 bytes after the rate in a `FAB` file are the tracks' modes (`0x11df7`); after the parse
each track becomes an array indexed by its cue's number, the last cue winning (`0x11f34`).
Each track has its own channel, 5..8 (`0x12154`..`0x121f9`, called once a frame by `0x12123`):
- mode 0 (`0x223ad`): the entry for the frame just shown, if any, stops the channel's sound and
  plays its own;
- mode 1 (`0x223e2`): the entries are taken in order, one a frame from the track's own counter
  (`0x1ca3ff`..), empty ones skipped, and queued on the channel to play one after another (up
  to 4 waiting; when full, the counter waits): music in pieces.
When the animation ends, the 4 channels are stopped (`0x11e94` -> `0x2205a`).

## Characters, voices and lip-sync
- `MO\*.HNM`: old-style HNM, full-body character animation (e.g. FARM, 356 frames).
- `LP\*.LIP`: old-style HNM, close-up talking-head frames (e.g. DADY, 45 frames).
- `LE\*.VOC`: voice line. The matching `LE\*.PLS` is `u32 fps (15), u32 n, n x {u8 mouth 1..6, u8 variant, u16 0}`.
  The frame count matches the VOC length exactly. Byte 1 is the variant; how the mouth and the variant
  pick a LIP frame is under "Dialogue".
- `SD\*.SND`: character sound bank, `u16 n, n x {u32 offset, u32 size}`, each entry a complete VOC file.

## Folders on the CD
| Folder | Contents |
|---|---|
| root `*.KFG` | locations (pre-rendered viewpoints) |
| `A4\*.HNM` + `*.GLD` | HNM4 location animations and cutscenes, plus their sound cue tracks |
| `AM\*.HNM` | spell and level effects, the Spell Book's page turns (old-format HNM) |
| `AR\*.HNM` | weapons and armour (combat views) |
| `MO\*.HNM` | characters and monsters |
| `LE\*.VOC` + `*.PLS` | voice lines + lip-sync timing |
| `LP\*.LIP` | talking-head frames |
| `SD\*.VOC`, `*.MUS`, `*.SND` | sound effects, music (`.MUS` is plain VOC audio, not MIDI), and character sound banks |

DRAGON1 has 1,648 files and DRAGON2 has 1,513. 1,282 names are on both; the 225 names only on CD 2 are mostly the later locations and their A4 animations.

## Other
- `CURSOR.BIN`: `u16 count` followed by `count` × (u32 offset, u32 size). Each entry is a complete SPR bank (142 in total).
- `FONT.SPR`: an SPR bank of 139 glyphs, 12 px tall, 3 colours.
- `TRIG`: sine/cosine table, 1,025 × (s16 sin, s16 cos) in 1.14 fixed point over a full circle.
- `*.VOC`: standard Creative Voice files (22,222 Hz 8-bit for the voices).
- `AMBI.BIN`: music and background sounds per location; see "Ambience".
- `VARIABLE.POR` (doors) and `VARIABLE.BLK`: per-location tables, loaders at `0x23f9a` and `0x245e9`:
  ```
  u16 n_locations (124), then per location: u16 k, k x u16 (skipped by the loader), k x record
  POR record (6 bytes): u8 state (0 = open), u16 `COND.POR` script (`0x14563`), u8 view, u8 location, u8 animation
  BLK record (5 bytes): u8 state (non-zero = obstacle present), u16 `COND.BLK` script (`0x145ab`),
                        u8 (never read), u8 frame to draw
  ```
  These hold the starting values for a new game; save files hold the live state.
- `TMP.GAM`: the world table, loaded at `0x1bc3b`; parser `tools/world.py`. In order:
  - `u16` start location (54), `u16` start view (69), `u16 n` (124), then `n` × 13-byte location
    names (`OBRG.VUE` is 64).
  - `u16` (0, skipped by the loader), `u16 m`, then `m` × 13-byte animation names (`A4\`, 255).
  - `u16 t` (32) × 169-byte monster types (`MO\` file name, then the animation table described
    under "Characters in a view"), then per type
    (`0x22fd4`) its sounds: `u16 c` + c words (numbers of loose sound files, for an installed game,
    `0x2088f`; from the CD the type's c sounds are entries 1..c of `SD\<first 4 letters>.SND`,
    `0x2098d`), and for animations 1..18 a list `u8 k`, k × {u8 frame, s8 m, |m| × 3 bytes}: when
    the animation's counter is at the frame (`0x23165`, every pass of the main loop), sound byte 0 of
    entry 0 plays on channel 5 (one sound at a time). A negative m looks meant to pick one of the
    |m| entries at random, but `0x23141` zero-extends the byte before its sign test (`mov bl, [esi]`;
    `or ebx, ebx`; `jns`), so the game always plays entry 0: MAGO's idle animation 15, for one,
    lists the silent sound 1 four times and a mutter (sound 6) once, and stays quiet. It plays at
    volume ((65535 − 8·(|dx| + |dz|)) / 2, or 0x100 beyond) >> 8 from the camera (`0x230c2`).
  - `u16` (1,147) × 13-byte voice names (`VOXAF01.VOC`; dialogue voice numbers are 1-based).
  - `u16` (33) × 113-byte weapon records, by weapon class (see "Combat").
  - `u16` (29) × 41-byte talking heads: `LP\` file name, 4 zero bytes, then at +0x11 six
    (u16 first frame, u16 frames) pairs for the lip-sync.
  - `u16` (9) × 23-byte spells (count at `0x1ca69c`, pointers at `0x1b54e4`): `MN\` animation name
    (FLOT, FIRE, POIS, GLAC, HEAL, ELEC, POUS, VENT, TELE), then {u16 first frame, u16 frames} for
    the flight (or the whole spell) and for the impact (`0x17db9`; FIRE: 1, 10 and 10, 9), u16 0;
    then 124 × 88 bytes, one per location (10,912 bytes): u16, u16 n, n × {u16 sound number (the
    same numbering as the loose sound files of the character lists), u8 volume, u8 chance} - an
    older form of the per-location ambience. The game skips it: `0x231b6` walks the locations but
    overwrites its read pointer with a constant, and `AMBI.BIN` is used instead.
- `VARIABLE.MAN`: u16 0, then 10 × {u16 mana cost, u16 damage, u16 (0, never read), u16 `COND.MAN`
  script} for spells 1..9 (+ one spare), with no count (loader `0x244c6` takes it from `TMP.GAM`).
  The game copies the file's first 80 bytes as 10 eight-byte entries from offset 0, then reads the
  cost at entry n − 1 +2 (`0x1fae4`), the damage at entry n − 1 +4 (`0x1fcf9`) and the script at
  entry n +0 (`0x14668`), which comes to the layout above read from offset 2. FIRE: cost 5,
  damage 5, script 8; GLAC: damage 40; HEAL: 10 (healing is not in the code found so far).
- `XXXXXXXX.XXX*`: entries of the archive index with a placeholder name (17 in `DRAGON1`, 8 in `DRAGON2`). The
  game opens files by name, so it can never reach them; they are left alone.
