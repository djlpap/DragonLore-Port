#!/usr/bin/env python3
"""Make the files of Dragon Lore for the Commander X16 from your own copy of the game.

    python3 convert.py CD1 [RESULT] --cd2 CD2      all of it
    python3 convert.py CD1 [RESULT]                all but the castle, which is on the second CD
    python3 convert.py CD1 [RESULT] --menu         only the program and its menu, into what you made before

CD1 and CD2 are each one of these: the CD's drive or folder, an image of it (.iso or .bin), the file DRAGON1 or
DRAGON2 that is on it, or a folder with files that came out of that. With both in one folder no --cd2 is needed.
RESULT is the folder for what it makes, "build" beside this program if you leave it out. It takes about 660 MB.
Then copy all that is in there to the X16's SD card.

--details also says what only matters to who works on this.
Python needs numpy for it:  python3 -m pip install numpy     (On Windows, write py for python3.)

Both the pictures and the character are cut into 8x8 tiles of 4 bits a pixel, 0 and 15 colours, each
tile choosing one of a few sets of 15: half the size of 8 bits, and hardly to be told from it.

SCENE.BIN  the numbers the program needs about all this: main.c's `scene`.
HERE.BIN   who talks in each place, how many of the views' slots are lent there, who else talks; what each object is worth, worn, and where.
WORLD.BIN  what has which script, where the doors go, and how all is as the game begins (pack_world() below).
COND.BIN   the game's scripts (pack_scripts() below).
WAIT.BIN   D and N, for the word LOADING: the rest of it is in FONT.BIN.
PAL.BIN    colours 0-63, the counter's (3-15: what the objects lack of the character's) and the character's, as VERA has them (12 bits: the PC's have 18).
The farmer, standing, is in FOE054.BIN from the third bank on. A frame starts on a page: 23 rows of 18 tile
           numbers (0 is empty), how many of its tiles use each of the 8 sets, then at 448 the tiles in
           that order. The sets are picks of his own 47 colours: the program makes 8 bits a pixel of
           them again as it copies them to VERA (FX's affine helper can't change palettes by the tile).
SOUND.BIN  signed samples, 11063 a second, for RAM banks: in the first every value at 32 volumes, then
           what he is heard doing.
CURSORS.BIN  the mouse's cursors, and the mask of the cow led along.
DOG.BIN    the kennel's dog: his frames, growl and steps, read where he is.
LOOP054.BIN...  what is to be heard in each place, mixed into a loop that is read from the card as it plays.
FILM043.BIN...  the films between views and places, by the game's number, 160x96 and 15 pictures a second: a
           sector with VERA's 12 palettes and at 384 the number of frames, then FRAME bytes for each: 240 tiles
           and two of them to a byte their palettes. FILM043.SND is what is heard in it,
           the first 8.9 seconds, and .SN2 the rest.
           FILM144 is the intro, 12 pictures a second, with its scenes' palettes and what is heard between the pictures (intro_film() below).
OBJECTS.BIN  for the RAM banks before the head: each object that can be taken, packed; 64x32 pixels of 8 bits
           as it looks in the satchel, and from a new bank their names, 128x16 at 4 bits. FIGURE.BIN is yours: 6 sprites
           of 64x64 at 8 bits. WORN000.BIN up are what you can wear, by the object's number there (the one after the last is
           a bare hand): x, y, width, height, then its pixels, 0 where there is none. BODY001.BIN up: who lies dead, by his type, as you search him.
ARMS04.BIN...  a weapon, by the object's number: its pictures before you, and the blood (pack_weapon() below); or the Spell Book (pack_book()).
FOE054.BIN...  who can be fought in a place: his numbers, the ground he can't walk on, his frames and what is heard (pack_foe() below).
STATS.BIN  LIFE, MANA, WISDOM and VIOLENCE, for what a click on your head shows, 64x16 at 4 bits each, and the frames there.
MENU.BIN   what the menu says if a game was not saved, as an object's name is. PLACES/054/NAME.BIN: a place's. MENU/BTN*.BIN: its buttons (menu_picture()).
HEAD001.BIN...  who talks, by his number in the dialogue, for the RAM banks after the sounds: colours 0-63 while he does and else, his head's frames, each
           two bytes for every tile, and from a new bank the tiles (pack_head() below).
T001S001.BIN up  a line he says, by his number and its: a sector with how many pictures it has, how long each stays, its samples / 128 and at 4 which frame
           each picture is; the words as 5 sprites of 64x64; the voice, 11063 samples a second.
PLACES/054...  a directory for each of PLACES, by the game's number, with a file a view, V001.BIN up, for a run of RAM banks. The picture with its overlays drawn in:
           1000 tiles; in the fifth bank the high bytes of its tile map (VERA's 12 palettes from the
           fourth), at $A400 those palettes, at $A600 the view's record (view_file() below), and from
           $A900 the overlays' masks, then the tiles of what lies there and of its obstacles. In a mask a byte covers 4 pixels, 2 bits each, 00 where the overlay
           is and 11 elsewhere: VERA FX's write mask, so a byte written with an empty cache clears just
           the hidden pixels of the character.
"""
import concurrent.futures
import concurrent.futures.process
import contextlib
import errno
import functools
import os
import shutil
import struct
import sys
import traceback

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")     # a process a view is enough
try:
    import numpy as np   # noqa: E402
except ImportError:
    sys.exit('This needs numpy: python3 -m pip install numpy   (on Windows: py -m pip install numpy)')

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import actors, ambience, combat, cond, cryo, dialogue, hnm4, save, world   # noqa: E402
from game import Game   # noqa: E402
from progress import Progress, detail, ignore_stop, stop_on_ctrl_c, DETAILS   # noqa: E402

START = 81                   # the view it opens on (1-based)
TYPE = 8                     # the farmer
HEIGHT = 150                 # his VARIABLE.MON record's
FAR = 2420                   # nothing further is drawn
W, H = 320, 200
BANK = 8192
PICTURE = 4                  # banks of tiles, before the one with the record
MASKS = 0x900                # where in that one the masks start
SETS = 8                     # of 15 colours, for the character
PALETTES, FIRST_PALETTE = 12, 4   # VERA's, for a view
MAP_W, MAP_H, HEADER = 18, 23, 448
FRAME_TILES = 198            # most a frame may have
MAX_ITEMS = 32
VIEW_BANKS = 8               # a view may have
MASK_ROOM = 7 * BANK // 2     # that the masks may take before they are cut to what can matter
MAX_CUES = 5                 # of the dog's sounds
DOG_HEADER = 1024
MAX_PATCHES = 10             # of the obstacles in a view
MAX_THINGS = 5               # objects lying in a view
MAX_OBJECTS, MAX_POINTS = 132, 10
BAGS = 44, 36, 127           # what holds other things: the Bag, the Gold Chest and the Chalice
VERSION = 23                 # of SCENE.BIN: main.c has it too
MAX_FRAMES, MAX_HEADS = 90, 45
HEAD_TILES = 1001            # most tiles of a head, with an empty one: fx.s's LIST_SIZE
HEAD_BANKS = 23              # and most RAM for all of one
RATE = 48828.125 * 29 / 128  # samples a second (sound.s has the 29)
LOOP = 44                    # seconds of a place's sounds, at least: enough for all of them to be heard
# The places: their number in the game and its file. He is in the first.
PLACES = {54: 'CAB1', 55: 'CAB2', 66: 'NICH', 65: 'RDOG', 51: 'PAT1', 47: 'DOL1', 48: 'DOL2', 50: 'DOL4', 57: 'CAT1', 58: 'CAT2', 79: 'TRAP', 80: 'TOMB', 63: 'CARU', 64: 'OBRG',
          49: 'DOL3', 67: 'RUCH', 52: 'BAR1', 68: 'BAR2', 104: 'MAGI', 105: 'TUNE', 106: 'MAGU', 116: 'TUN2',
          69: 'CARN', 56: 'CHAM', 70: 'CROI', 73: 'FEXT', 75: 'FEG1', 76: 'FEG2', 71: 'FEE2', 72: 'FEE1', 82: 'REVE',
          78: 'LABY', 84: 'LYB1', 85: 'LYB2', 86: 'LYB3', 87: 'LYB4', 88: 'LYB7', 90: 'LYB5', 91: 'LYB6', 92: 'LYB8', 81: 'BAL1', 89: 'BAL2',
          108: 'CHEM', 77: 'BROC', 98: 'BRUC', 83: 'BRAC', 93: 'CHUT', 94: 'GROT', 95: 'HELE', 99: 'HEL2', 101: 'FALI', 103: 'FAI2', 102: 'FAA2', 97: 'LACK',
          1: 'BASR', 2: 'LAVE', 3: 'PONT', 4: 'GRAN', 13: 'PTIT', 15: '3CHA', 14: '2CHA', 7: 'CHAP', 8: 'BISH', 9: 'BIBL', 5: 'ESC1', 6: 'ESC2', 31: 'ESC3',
          10: 'GARD', 16: 'SAPR', 12: 'CHGA', 11: 'CHAG', 17: 'FORG', 23: 'ENTR', 19: 'LITS', 18: 'LIT2', 20: 'COUL', 22: 'CUIS', 21: 'SAMA',
          32: 'HALL', 33: 'STAI', 37: 'STA2', 34: 'SARO', 35: 'PORT', 38: 'ROYA', 39: 'COCO', 45: 'NURS', 40: 'DOMM', 42: 'DOCA', 43: 'AMIS', 44: 'TRAV',
          36: 'NIV2', 122: 'NI22', 46: 'MAGE', 53: 'NIV4', 100: 'NIV5',
          24: 'DEEP', 25: 'M2SP', 113: 'M2S2', 27: 'COTR', 28: 'TRES', 29: 'TORT', 30: 'ARMU', 74: 'ANTI', 26: 'PISC', 114: 'PIS2', 119: 'SAZA',
          112: 'SOUS', 124: 'SAZI', 118: 'SAZO', 115: 'TOUR', 107: 'FUKO', 120: 'TRAT', 41: 'MAPA', 123: 'TELE', 121: 'BOOK',
          59: 'CHA2', 60: 'ESKA', 61: 'ESKO', 62: 'ROOM', 109: 'ES2A', 110: 'ES2O', 111: 'ROO2'}
# Where a way leads on to that goes to a place that isn't here. (TUN2 is the tunnel once it is open; without it you are past it at once.)
BRIDGES = {116: (106, 7), (116, 18): (104, 98)}
FARM, KENNEL, ROAD = 54, 66, 65
CATACOMB, TOMB, TAVERN = 58, 80, 64      # the skeleton's, the Dragon Knight's, and of the giant with two heads
BEYOND, HIVE, FERRY, BRIDGE = 49, 67, 52, 68
VALLEY, MUSHROOMS, CROSS = 69, 56, 70
TREE, LAKE, HUT = 75, 71, 72              # the fairies', and the lake between
MAZE, CRYPT = 78, 91
ROCKS, PIKE, CAVE, SEATS, TRUNK, THIEVES, SHORE = 108, 83, 94, 99, 101, 102, 97        # on the way to the castle
DRAWBRIDGE, HALL = 3, 4      # the castle's
SERVANTS, MAGE = 40, 46
GIANTS, HOUSE = 59, 62       # the mushrooms, once you are small, and in one of them
DUNGEON, TORTURE = 25, 29
EAGLE = 34, 1               # an obstacle that is always there, as large as the view: its first picture is a part of that
# What is needed for all that is to be done in them (else the cabin is open, and the rest stays shut):
BOWL, BONE = 21, 20          # what the farmer wants, and the dog
CABIN = 54, 2                # its door
COW, PASTURE = (65, 1), (51, 1)       # the obstacles she is, on the road and there
GIVEN = (31, 41, 48)         # what the farmer has, to give you or to be taken
FIRST = (1, 2, 3, 4, 5, 6, 7, 8, 16, 20, 21)     # what lay in the first places there were
SULPHUR, FLINT, FIRE = 7, 8, 108      # what makes what, for a moment
# The scripts, in the order main.c's COND_DOOR and so on have them.
SCRIPTS = ('COND.POR', 'COND.BLK', 'COND.VID', 'COND.OBJ', 'COND.INV', 'COND.ARM', 'COND.MAN',
           'CONDCLIC.MON', 'CONDHIT.MON', 'CONDDEAD.MON', 'CONDTAPE.MON')
BY_DOOR, A_BLOCK, A_VID = 0x8000, 0x8100, 0x8200     # in place of a view: main.c has them too
NOBODY, CHARACTERS = 255, 36
A_LED_ONE = 255
SELF_SCRIPTS = 6             # so many there are (VARIABLE.INV has a number for DOL1 that is none), and as many places have one
WORLD_AT = 0xB560            # where WORLD.BIN goes (farm.cfg)
SAVED = 54                   # sizeof(Game)
# What you can wear, by your 5 places for it as a saved game has them (in the hand, on the arm, head, legs, body): where
# an object's details say that it goes there, and which picture of INVE0001.HNM that is.
WEAR = (0x1C, 0x17, 0x21, 0x26, 0x12)
FIGURE = 14, 4               # where the picture of you is on the screen
# The menu's words: main.c has them in this order. The places' are a file each.
MENU = ('Not saved',)
# The menu's buttons are MENU0001.HNM's, by their first picture there; and how high their rows are. The picture behind them has the
# first 10 of VERA's palettes, they have the last two: one for those that aren't chosen, one for the one that is.
BUTTONS = (*range(1, 109, 4),)
BUTTON_ROWS = 44, 69, 93, 118, 142, 166
# What the PC port has too and the game doesn't, in the game's own letters: lines, and whether it can be chosen (else it is always bright).
MORE_BUTTONS = {
    121: (('ENHANCEMENT OPTIONS', 'Port by Djlpap 2027'), False),
    129: (('[ ] No damage',), True),
    133: (('[ ] Life and mana bars',), True),
    137: (('[ ] Restart after the ending',), True),
    145: (('[x] No damage',), True),
    149: (('[x] Life and mana bars',), True),
    153: (('[x] Restart after the ending',), True),
}
PLACE_NAMES = ('The farm', 'The cabin', 'The kennel', 'The farm road', 'The pasture', 'The stones', 'The stone avenue', 'The stone circle',
               'The burial chamber', 'The catacombs', 'The trap', 'The tomb', 'The village', 'The tavern', 'Beyond the avenue', 'The hive', 'The ferry', 'The far bank',
               'The ruined tower', 'The tunnel', 'Above the village', 'The tunnel', 'The red valley', 'The mushrooms', 'The stone cross',
               'The tree house', 'In the tree', 'The bedroom', 'The white lake', 'The lake house', 'The flower garden',
               'The maze gate', 'The maze', 'A passage', 'The well', 'The locked door', 'The crossing', 'The red hall', 'The dark hall', 'The skull gate',
               'The silver scales', 'The golden scales',
               'The red rocks', 'The river cave', 'Inside the pike', 'Under water', 'The waterfall', 'The crystal cave', 'The mountain road', 'The high stones',
               'The dead tree', 'The fallen tree', 'The thieves\' wood', 'The castle\'s lake',
               'The castle gate', 'The lava cave', 'The drawbridge', 'The great hall', 'The small room', 'The third room', 'The second room', 'The chapel', 'The bishop\'s room', 'The library',
               'The stairs', 'The lower stairs', 'The upper stairs',
               'The guardroom', 'The pillared hall', 'The wine store', 'The guard\'s bedroom', 'The forge', 'The coal store', 'The dormitory', 'The second dormitory', 'The corridor', 'The kitchen', 'The dining hall',
               'The upper hall', 'The upper landing', 'The narrow stairs', 'The hall of the eagle', 'The red gallery', 'The royal rooms', 'The plant gallery', 'The nursery',
               'The servants\' room', 'The small bedroom', 'The balcony', 'The study', 'The battlements', 'The mage\'s door', 'The mage\'s room', 'The high walls', 'The top of the tower',
               'The rock passage', 'The dungeon', 'The dungeon', 'The long passage', 'The treasury', 'The torture chamber', 'The armoury', 'The flooded hall',
               'The cistern', 'The cistern', 'The cistern', 'Under water', 'Under water', 'The empty cistern', 'The cave', 'The dragon\'s lair', 'Diakonov\'s room',
               'The map', 'The map', 'The Spell Book',
               'Among giants', 'A hollow stalk', 'A hollow stalk', 'The little house', 'A hollow stalk', 'A hollow stalk', 'The empty house')
# Fighting. Who can be hit in which of the places, by his type; his animations: which are kept, one frame of so many
# (2-4 he strikes, 5 taunts, 6 dies, 7 lies there, 8 is hurt, 13 parries, 1 walks; the dog walks, taunts and stands with DOG.BIN's).
FOES = {FARM: TYPE, KENNEL: 12, ROAD: 12, CATACOMB: 1, TAVERN: 14, BEYOND: 16, HIVE: 21, FERRY: 25, BRIDGE: 6, VALLEY: 13, MUSHROOMS: 26, CROSS: 18,
        TREE: 15, LAKE: 23, HUT: 10, MAZE: 24, CRYPT: 17,
        ROCKS: 30, PIKE: 29, CAVE: 9, SEATS: 27, TRUNK: 25, THIEVES: 31, SHORE: 32, SERVANTS: 1, MAGE: 28, DUNGEON: 5, TORTURE: 20,
        GIANTS: 2, HOUSE: 22, HALL: 3, DRAWBRIDGE: 4, TOMB: 4}
FORMS = {FERRY: (11, 2), MAGE: (25, 2)}      # he turns into this, and then has that path: in a file of his own, by the place's number + 128
USUAL = {7: 1, 15: 3, 1: 4, 5: 3, 2: 2, 3: 2, 4: 2, 6: 3, 8: 3, 13: 4}       # for who isn't in FIGHTS, or fewer till they fit:
FOE_MOST = 39                # banks
FIGHTS = {TYPE: {7: 1, 1: 3, 2: 2, 3: 2, 4: 2, 5: 2, 6: 2, 8: 2, 13: 2}, 12: {7: 1, 2: 3, 3: 3, 4: 2, 6: 3, 8: 2, 13: 2},
          1: {7: 1, 15: 2, 1: 3, 5: 2, 2: 2, 3: 2, 4: 3, 6: 2, 8: 4, 13: 5},     # (all he does: he has no other file)
          4: {7: 1, 15: 3, 1: 5, 5: 3, 2: 4, 3: 4, 4: 4, 6: 4, 8: 4, 13: 5},
          14: {7: 1, 15: 3, 1: 5, 5: 3, 2: 2, 3: 2, 4: 2, 6: 3, 8: 3, 13: 4}}
DARK = (57, 58, 79, 80)         # places so dark that VERA has too few colours for them: see mixed()
DARK_FILM = 40               # and a film: half of it is darker than this, but not black
ORDER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]])
# Files that the game names but that were in none of the copies we have seen: nothing to tell anyone.
NEVER_THERE = 'SD\\BROC.SND', 'A4\\XXXXXXXX.HNM', 'A4\\XXXXXXXX.GLD', 'A4\\GREETING.GLD', 'A4\\CHEM.GLD'
ROOM = 660 * 10 ** 6         # bytes that it all takes
LENT = {TOMB, DRAWBRIDGE}                # who has some of the views' room there, as he is so large
HEIGHTS = {FERRY: 120, CROSS: 130}        # of who is there, where his view's masks are too much
PATROLS = (CATACOMB, TOMB, TAVERN, BEYOND, HIVE, FERRY, BRIDGE, VALLEY, MUSHROOMS, CROSS, TREE, LAKE, HUT, MAZE, CRYPT,
           ROCKS, PIKE, CAVE, SEATS, TRUNK, THIEVES, SHORE, DRAWBRIDGE, HALL, SERVANTS, MAGE, DUNGEON, TORTURE, GIANTS, HOUSE)        # where someone goes his round, or stands at the one point it has
FOE_POINTS, FOE_CUE_BANKS, FOE_SETS = 204, 132, 0x300      # where that is, in the head of his file, and his own colours
FOE_FRAMES, FOE_CUES, FOE_HEADER, FOE_BOX = 160, 24, 2 * BANK, 424      # (a frame's box is after its map: main.c's Pack)
DEATH_FILM = 177
# The trial: which film is of its loss, and those of the end. (The game has no number for the first of them.) main.c has them too.
LOST_FILM, END_FILM, LAST_FILM = 214, 6, 211
# What comes first: the two logos, the title with the intro, and as a new game begins the one with this number in the game. (The others have numbers that the game has no film for.)
LOGOS, INTRO_FILM, START_FILM = {39: 'CRYO', 40: 'MIND'}, 144, 111
INTRO_MUSIC = 'SD\\DRAG01.VOC'
INTRO_RATE = 25e6 / (800 * 525) / 5       # pictures a second: each is there for 5 of VERA's frames, a fifth less than in other films to have time for its sound
TITLES = ('INTENG', 'INTROE'), ('INTFRA', 'INTROF'), ('INTGER', 'INTROG')        # the title and what is said over it, in the CD's language
SCENE_PALETTES = 6           # of the intro's scenes: one has VERA's first six, the next the others
END_MUSIC, END_BANKS = 'SD\\DRAGMUS2.VOC', 92
# Who may be heard there: the judge, and those of rules.c's table.
TRIAL = {8: (*range(11, 16), *range(17, 23), *range(25, 29)), 7: (10, 11), 17: (5, 6), 14: (11, 12), 13: (10, 11), 23: (7, 8), 24: (7, 8), 16: (16, 17, 18, 19),
         2: (8, 9), 5: (6, 7), 6: (5, 6), 4: (6, 7)}
ARMS_TILES = 318             # most a picture of a weapon may have
SPLASH = 4                   # pictures of the blood
# Magic: the book, and the page it is read from; what its runes and the spells are drawn from; where they are drawn.
BOOK, READING = 43, 121
MAP, TELEPORT = 41, 123      # the map of the castle, and that a spell takes you by: like the book, places that you only look at
RUNES = tuple(f'MN\\ARUNE0{i}.SPR' for i in (1, 2, 3))
BAR, CHOSEN, RUNE_STEP = (5, 170), (5, 5), 38
FLIGHT, BURSTS = 16, (1, 3, 6, 11)      # main.c has them too: steps of a spell that flies till it is too far off to be seen, and where bursts are drawn
SPELL_HEIGHT, SPELL_AHEAD, SPELL_FROM, SPELL_STEP = 100, 880, 220, 128
EGG, EGG_FILE = 33, 99       # what you carry before you: a "weapon" too, but there is nothing to strike with. main.c has them
LED_ITEM = bytes(10)         # (hides nothing)
LED = 'AR\\VACH0001.HNM'     # she walks beside you: a picture over the view's,
LED_IN = (54, 55, 66, 65)    # in these (into the pasture she goes by herself, and never past the dog on the road)
STAND = 15                   # his animation as he waits
PACE = 4                     # so many frames of his walk are enough: a step to one side, now and then
PACE_X, PACE_Z = (440, 800), (220, 800)      # and how far from you that may bring him: main.c's Idle has it too
CURSORS = ('BASE', 'PARLER', 'PREND', 'TDROIT', 'GAUCHE', 'BACK', 'SACOCHE', 'USE')     # main.c has them in this order
USE, RIGHT, TALK = 7, 8, 1   # RIGHT is GAUCHE, mirrored
SPOTS = {1: TALK, 3: 3, 4: RIGHT, 5: 4, 6: USE, 7: 5}  # a hotspot's cursor in the game: in main.c
MAX_SPOTS = 11
FRAME = 7808                 # bytes of a film's frame
FARMER, LINES = 1, 10        # his number in the dialogue, and how many of his lines a script has him say
DOG = 12                     # the kennel's guard, and the one on the road
DOG_HEIGHT = 120             # his VARIABLE.MON records'
DOG_STANDS = (88, 48, 132, 148)      # where his frames are on their canvas: x, y, width, height
STANDS = (100, 16, 120, 184)  # and his
DOG_WALKS = (12, 12, 298, 184)
DOG_WALK = 40                # frames of each of his animations, 25 a second. Fewer are kept:
DOG_KEEP = (4, 4, 4, 2, 2, 2)    # one of so many: walking away 0, 1 .. 4 eighths of a turn from towards you; standing
DOG_ORDER = (5, 4, 3, 2, 1, 0)   # in the file: he can be drawn as soon as what he does is there
DOG_PLACES = {KENNEL: (0, 1), ROAD: (0,)}    # and his paths there (from 0) that are used
START_BANKS = 36             # the opening film's is longer than the others'
LOOP_BANKS, FILM_BANKS, REST_BANKS = 12, 12, 24   # what is in RAM of a loop, and a film's sound: 8.9 seconds
EXITS = (5, 4, 3, 7)         # cursors: left, right, forward, back


def crop(frame):
    x, y, w, h, px = frame
    ys = [r for r in range(h) if any(px[r * w:(r + 1) * w])]
    xs = [c for c in range(w) if any(px[c::w])]
    x0, y0, x1, y1 = xs[0], ys[0], xs[-1] + 1, ys[-1] + 1
    return x + x0, y + y0, x1 - x0, y1 - y0, b''.join(px[r * w + x0:r * w + x1] for r in range(y0, y1))


EYE = np.array([.55, .77, .34])    # how much red, green and blue count


def distances(a, b):
    return (((a[:, None] - b[None]) * EYE) ** 2).sum(2)


def snap(c):
    return np.clip(np.round(c / 17), 0, 15) * 17        # to VERA's 4 bits


def cluster(points, weights, k, rng, turns=12):
    """k-means: the k centres."""
    points = points.astype(float)
    if len(points) <= k:
        return np.vstack([points, np.zeros((k - len(points), points.shape[1]))])
    centres = points[rng.choice(len(points), k, replace=False, p=weights / weights.sum())]
    for _ in range(turns):
        nearest = distances(points, centres).argmin(1)
        for j in range(k):
            m = nearest == j
            centres[j] = np.average(points[m], axis=0, weights=weights[m]) if weights[m].sum() else \
                points[rng.integers(len(points))]
    return centres


def pick(weights, dist, k):
    """The k of the colours that stand in best for all of them: (indices)."""
    chosen, best = [], np.full(len(weights), 1e9)
    for _ in range(k):
        costs = (weights[:, None] * np.minimum(best[:, None], dist)).sum(0)
        costs[chosen] = np.inf
        chosen.append(int(costs.argmin()))
        best = np.minimum(best, dist[:, chosen[-1]])
    return sorted(chosen)


def share(hist, rgb, count, choose, seed=1, turns=12):
    """Sort blocks into `count` groups that share a palette. hist: blocks x colours, how many pixels;
    choose(weights, rng): a palette (k x 3) for that many of each colour. (group a block, palettes)."""
    rng = np.random.default_rng(seed)
    size = hist.sum(1)
    mean = hist @ rgb / np.maximum(size, 1)[:, None]
    group = distances(mean, cluster(mean, size, count, rng)).argmin(1)
    for _ in range(turns):
        palettes = [choose(hist[group == g].sum(0), rng) for g in range(count)]
        group = np.stack([hist @ distances(rgb, p).min(1) for p in palettes], 1).argmin(1)
    return group, palettes


def blocks(a):
    """An array of whole 8x8 tiles, as (tiles, 64)."""
    h, w = a.shape
    return a.reshape(h // 8, 8, w // 8, 8).swapaxes(1, 2).reshape(-1, 64)


def histograms(t):
    return np.bincount((np.arange(len(t))[:, None] * 256 + t).ravel(), minlength=len(t) * 256).reshape(-1, 256)


def nibbles(t):
    return (t[:, 0::2] << 4 | t[:, 1::2]).astype(np.uint8)


def settle(frame):
    """The frame moved on its canvas to where it touches the fewest of the grid's tiles."""
    x, y, w, h, px = frame
    a = np.frombuffer(px, np.uint8).reshape(h, w)
    best = None
    for dy in range(min(8, MAP_H * 8 - h + 1)):
        for dx in range(min(8, MAP_W * 8 - w + 1)):
            z = np.zeros((MAP_H * 8, MAP_W * 8), np.uint8)
            z[dy:dy + h, dx:dx + w] = a
            n = z.reshape(MAP_H, 8, MAP_W, 8).any((1, 3)).sum()
            if best is None or n < best[0]:
                best = n, dx, dy, z[:dy + h, :dx + w].tobytes()
    _, dx, dy, px = best
    return x - dx, y - dy, w + dx, h + dy, px


def pack_character(frames, colours):
    """(what pack_frames wants of him, the sets: 8 x 16 colour numbers)."""
    cut = []
    for x, y, w, h, px in frames:
        a = np.zeros((MAP_H * 8, MAP_W * 8), np.uint8)
        a[:h, :w] = np.frombuffer(px, np.uint8).reshape(h, w)
        cut.append(blocks(a))
    everything = np.concatenate(cut)
    hist = histograms(everything).astype(float)
    hist[:, 0] = 0
    used = np.flatnonzero(hist.sum(0))
    rgb = np.array(colours, float)[used]
    dist = distances(rgb, rgb)
    filled = hist.sum(1) > 0
    group = np.zeros(len(hist), int)
    group[filled], palettes = share(hist[filled][:, used], rgb, SETS, lambda w, rng: rgb[pick(w, dist, 15)])
    sets = [[0] + [int(used[(rgb == c).all(1).argmax()]) for c in p] for p in palettes]
    to = np.zeros((SETS, 256), np.uint8)
    for g, p in enumerate(palettes):
        to[g, used] = distances(rgb, p).argmin(1) + 1
    return (cut, group, to), sets


def pack_frames(cut, group, to, start, boxes=None, gap=0):
    """(the frames' data after `start` bytes, [(bank, page)]), none of them on both sides of bank `gap`. group: each tile's set; to: the colours in it."""
    data, at = bytearray(start), []
    for f, t in enumerate(cut):
        g = group[f * len(t):(f + 1) * len(t)]
        small = nibbles(to[g[:, None], t])
        tmap, order, counts, known = np.zeros(len(t), np.uint8), [], [], {}
        for s in range(SETS):
            before = len(order)
            for k in np.flatnonzero((g == s) & t.any(1)):
                key = small[k].tobytes()
                if (s, key) not in known:
                    order.append(key)
                    known[s, key] = len(order)
                tmap[k] = known[s, key]
            counts.append(len(order) - before)
        assert len(order) <= FRAME_TILES, f'a frame of {len(order)} tiles: the VRAM has room for {FRAME_TILES}'
        data += bytes(-len(data) % 256)
        if len(data) % BANK == BANK - 256:      # the header's two pages stay in one bank
            data += bytes(256)
        if len(data) < gap * BANK < len(data) + HEADER + 32 * len(order):
            data += bytes(gap * BANK - len(data))
        at.append((1 + len(data) // BANK, len(data) % BANK // 256))
        data += (tmap.tobytes() + bytes(counts)).ljust(FOE_BOX, b'\0') + (bytes(boxes[f]) if boxes else b'').ljust(HEADER - FOE_BOX, b'\0') \
            + b''.join(order)
    return data, at


def scaled(v, scale):
    """A place's own measure in the game's, which goes round at 16 bits (the tavern is that far out)."""
    return (actors.scaled(v, scale) + 0x8000 & 0xFFFF) - 0x8000


def half_size(hnm, n, own, colours):
    """Frame n, every second pixel of it, as wide as the sprites allow: (x, y, its colours)."""
    x, y, a, rgb = look(hnm, n)
    rows, cols = np.flatnonzero(a.any(1)), np.flatnonzero(a.any(0))
    if not len(rows):            # (the mage, once he has vanished)
        return W // 2, H // 2, np.zeros((1, 1), np.uint8)
    left, right, most = int(cols[0]), int(cols[-1]) + 1, MAP_W * 8 * 2
    if right - left > most:
        column = np.cumsum([0, *(a > 0).sum(0)])
        left = max(range(left, right - most + 1), key=lambda c: column[c + most] - column[c])
        right = left + most
    part = np.s_[rows[0]:rows[-1] + 1:2, left:right:2]
    a, rgb = a[part], rgb[part]
    return x + left, y + int(rows[0]), own[a] if own is not None else eight_bits(a, rgb, colours)


def pack_foe(game, gam, here, kfg, sets, colours, own, gap, form=None):
    """The same for him or what he turns into (`form`), with as many of his frames as fit."""
    kind = form[0] if form else FOES[here]
    each = FIGHTS.get(kind)
    if each:
        return one_foe(game, gam, here, kfg, sets, colours, own, gap, kind, each, form, {})
    known = {}
    for more in range(12):
        each = {anim: 1 if n == 1 else n + more for anim, n in USUAL.items()}
        data = one_foe(game, gam, here, kfg, sets, colours, own, gap, kind, each, form, known)
        if data is not None and len(data) <= FOE_MOST * BANK:
            return data
    sys.exit(f'Who is in place {here} is too large.')


def one_foe(game, gam, here, kfg, sets, colours, own, gap, kind, fights, form, known):
    """FOE*.BIN: who can be fought in place `here`: main.c's Pack, his frames' banks and pages, in the second bank which of
    the ground he can't walk on, then the frames, at half their size and in the sets of colours he has already, and what is heard."""
    name = gam['monster_types'][kind - 1][:13].split(b'\0')[0].decode()
    hnm, mon = game.read('MO\\' + name), game.read('VARIABLE.MON')
    arms, details = game.read('VARIABLE.ARM'), game.read('VARIABLE.OBJ')
    if not (hnm and mon and arms and details):
        return b''
    hnm, rec = cryo.Hnm(hnm), gam['monster_types'][kind - 1]
    fights = {anim: fights[anim] for anim in sorted(fights, key=lambda k: (15, 1, 7).index(k) if k in (15, 1, 7) else 99)}     # what is needed first
    frames, first, keep, count, event, walk = [], [255] * 16, [1] * 16, [0] * 16, [255] * 16, [255] * 8
    for anim in range(1, 16):
        count[anim] = actors.frame_number(rec, anim, 0, 0)[1]
        if 2 <= anim <= 4:
            event[anim] = struct.unpack_from('<H', rec, 0x5F + 4 * (anim - 1))[0]
    for anim, each in fights.items():
        first[anim], keep[anim] = len(frames), each
        twin = next((k for k in fights if k != anim and first[k] < len(frames) and
                     actors.frame_number(rec, k, 0, 0) == actors.frame_number(rec, anim, 0, 0)), 0)
        if twin:                 # (the same pictures)
            first[anim], keep[anim] = first[twin], keep[twin]
            continue
        for d in range(8) if anim in (1, 7) else (0,):
            if anim == 1:
                walk[d] = len(frames)
            n, _ = actors.frame_number(rec, anim, d, 0)
            for i in range(0, count[anim], each):
                if n - 1 + i not in known:
                    known[n - 1 + i] = half_size(hnm, n - 1 + i, own, colours)
                frames.append(known[n - 1 + i])
    if len(frames) > FOE_FRAMES:
        return None
    cut, boxes = [], []
    for x, y, a in frames:
        z = np.zeros((MAP_H * 8, MAP_W * 8), np.uint8)
        z[:a.shape[0], :a.shape[1]] = a
        z = blocks(z)
        full = (z > 0).sum(1)
        z[np.argsort(-full, kind='stable')[FRAME_TILES:]] = 0       # (too large: without what has least in it)
        cut.append(z)
        boxes.append((x, y, a.shape[1], a.shape[0]))
    rgb = np.array(colours, float)
    if not sets:
        used = np.arange(1, 64)
        near = distances(rgb[used], rgb[used])
        h = histograms(np.concatenate(cut)).astype(float)
        h[:, 0] = 0
        h = h[h.sum(1) > 0]
        _, picked = share(h[:, used], rgb[used], SETS, lambda w, rng: rgb[used][pick(w, near, 15)])
        sets = [[0] + [int(used[(rgb[used] == c).all(1).argmax()]) for c in p] for p in picked]
    hist = histograms(np.concatenate(cut)).astype(float)
    hist[:, 0] = 0
    far = np.stack([distances(rgb, rgb[p[1:]]) for p in sets])
    group = (hist @ far.min(2).T).argmin(1)
    to = far.argmin(2) + 1
    to[:, 0] = 0
    data, at = pack_frames(cut, group, to, FOE_HEADER, boxes, gap)
    cues, known = [], {}         # (animation, frame, bank, page, blocks of 128)
    bank = game.read('SD\\' + name[:4] + '.SND')
    heard = []
    for anim in fights if bank else ():
        some = gam['monster_animations'][kind - 1][anim - 1]
        for i, cue in enumerate(some):       # each ends the one before
            end = some[i + 1][0] if i + 1 < len(some) else 99
            heard.append((anim, cue[0], cue[2], min(254 * 128, int((end - cue[0]) * RATE / 25) + 256)))
    for anim, frame, sound, most in heard:
        p, size = struct.unpack_from('<II', bank, 2 + 8 * (sound - 1))
        if sound not in known:
            a = signed(samples(bank[p:p + size])[:max(h[3] for h in heard if h[2] == sound)])
            data += bytes(-len(data) % 256)
            if len(data) < gap * BANK < len(data) + len(a):
                data += bytes(gap * BANK - len(data))
            known[sound] = len(data) // BANK, 0xA0 + len(data) % BANK // 256, -(-len(a) // 128)
            data += a + bytes(-len(a) % 256)
        cues.append((anim, frame) + known[sound][:2] + (min(known[sound][2], most // 128),))
    while len(cues) > FOE_CUES:  # (the last of those he makes most of in one of his animations)
        some = [c[0] for c in cues]
        most = max(some, key=some.count)
        cues.pop(max(i for i, c in enumerate(cues) if c[0] == most))
    cues += [(0, 0, 0, 0, 0)] * (FOE_CUES - len(cues))
    m = mon[2 + 45 * (here - 1):][:45]
    held = details[2 + 11 * 142 + 41 * (m[0x1F] - 1):][:41] if m[0x1F] else bytes(41)
    damage = struct.unpack_from('<H', arms, 2 + 8 * (struct.unpack_from('<H', held, 0x1F)[0] - 1) + 2)[0] if held[0x1C] else 20
    part = lambda k: kfg.d[kfg.globals[k] + 4:][:cryo.u32(kfg.d, kfg.globals[k])]
    _, scale = actors.read_paths(kfg)
    x0, x1, z0, z1 = [scaled(v, scale) for v in struct.unpack_from('<4h', part(0), 2)]
    reach, speed = struct.unpack_from('<HH', rec, 13)
    head = bytes(first) + bytes(keep) + bytes(count) + bytes(event) + bytes(walk) + struct.pack(
        '<BBBBHhhBB', m[0x11], m[0x13], min(damage, 255), speed, reach, x0, z0, max(1, (x1 - x0 & 0xFFFF) // 320), max(1, (z1 - z0 & 0xFFFF) // 200)) \
        + b''.join(bytes(c[i] for c in cues) for i in range(5))
    assert len(head) == FOE_POINTS
    if here in PATROLS:
        path = actors.read_paths(kfg)[0][(form[1] if form else m[2]) - 1]
        head += bytes([m[0x0B], len(path)]) + bytes(p['state'] for p in path).ljust(MAX_POINTS, b'\0') \
            + b''.join(struct.pack(f'<{MAX_POINTS}h', *[scaled(p[k], scale) for p in path], *[0] * (MAX_POINTS - len(path))) for k in 'xz')
    assert len(head) <= 0x100
    data[:len(head)] = head
    data[FOE_SETS:FOE_SETS + 16 * SETS] = bytes(sum(sets, []))
    data[0x100:0x100 + len(at)] = bytes(b - 1 for b, _ in at)
    data[0x200:0x200 + len(at)] = bytes(p for _, p in at)
    if len(data) > FOE_MOST * BANK and kind not in FIGHTS:
        return None
    ground = part(2)[:8000] if kfg.globals[2] else b''       # (the tomb has none: he can go anywhere)
    data[BANK:BANK + 8000] = ground.ljust(8000, b'\0')
    detail(f'{name[:4].lower()} in place {here}: {len(frames)} frames, {len(data) // 1024} KB')
    return bytes(data)


def weapon_frame(hnm, n):
    """Frame n on the whole screen: (0 where nothing is, its colours)."""
    a, rgb = np.zeros((H, W), np.uint8), np.zeros((H, W, 3))
    x, y, b, c = look(hnm, n)
    x0, y0 = max(x, 0), max(y, 0)
    b, c = b[y0 - y:, x0 - x:][:H - y0, :W - x0], c[y0 - y:, x0 - x:][:H - y0, :W - x0]
    a[y0:y0 + b.shape[0], x0:x0 + b.shape[1]], rgb[y0:y0 + b.shape[0], x0:x0 + b.shape[1]] = b, c
    return a, rgb


def weapons(game, gam, objects):
    """{number in OBJECTS.BIN: (its animation, its record, its damage and reach)} of those that can be struck with."""
    details, arms = game.read('VARIABLE.OBJ'), game.read('VARIABLE.ARM')
    out = {}
    for i, o in enumerate(objects):
        d = details[2 + 11 * 142 + 41 * (o - 1):][:41]
        k = struct.unpack_from('<H', d, 0x1F)[0]
        if d[0x1C] and 0 < k <= len(gam['table113']) and arms:
            rec = bytes(gam['table113'][k - 1])
            hnm = game.read('AR\\' + rec[:13].split(b'\0')[0].decode())
            if hnm:
                _, damage, _, reach = struct.unpack_from('<4H', arms, 2 + 8 * (k - 1))
                out[i] = cryo.Hnm(hnm), rec, damage, reach
    return out


def swings(rec):
    """[(where a click starts it: x, y, w, h; which frames, from 0, every second; which of them hits; where)]"""
    out = []
    for k in range(4):
        first, count, *zone = struct.unpack_from('<HHhhhh', rec, 13 + 12 * k)
        hit, *box = struct.unpack_from('<Hhhhh', rec, 0x3D + 10 * k)
        kept = list(range((hit - 2 - first - 1) % 2 + first, first + count, 2)) if count else []
        out.append((zone, kept, kept.index(hit - 3) if hit - 3 in kept else 255, box))
    return out


def arrange(colours, arms):
    """The farmer's colours in another order, so that a weapon's tiles do well with one of VERA's palettes 1-3 (the first
    colour of each is none): (new number of each)."""
    some = []
    for hnm, rec, _, _ in arms.values():
        for _, kept, _, _ in swings(rec):
            for n in kept[::2]:
                a, rgb = weapon_frame(hnm, n)
                v = np.where(a > 0, a, 0)
                some.append((histograms(blocks(v)), np.array([rgb[a == i][0] if (a == i).any() else (0, 0, 0) for i in range(256)])))
    order = np.arange(256)
    if not some:
        return order
    hist = np.concatenate([h for h, _ in some]).astype(float)
    hist[:, 0] = 0
    rgb = np.max([c for _, c in some], 0)
    used = np.flatnonzero(hist.sum(0))
    hist = hist[hist.any(1)][:, used]
    rng = np.random.default_rng(1)
    if len(hist) > 500:
        hist = hist[rng.choice(len(hist), 500, replace=False)]
    dist = distances(bright(rgb[used]), bright(np.array(colours[16:63], float)))
    slots = np.arange(47)        # which colour is in 16 + i
    cost = lambda p: hist @ dist[:, slots[p * 16 + 1:min(47, p * 16 + 16)]].min(1)
    each = np.stack([cost(p) for p in range(3)])
    for _ in range(6000):
        i, k = rng.integers(47, size=2)
        if i // 16 == k // 16 and i % 16 and k % 16:
            continue
        slots[[i, k]] = slots[[k, i]]
        new = each.copy()
        for p in {i // 16, k // 16}:
            new[p] = cost(p)
        if new.min(0).sum() < each.min(0).sum():
            each = new
        else:
            slots[[i, k]] = slots[[k, i]]
    order[16 + slots] = 16 + np.arange(47)
    return order


def layer(pictures, pals):
    """Those as main.c's ArmsPicture() has them: (the start of the file, the bank of the tiles, the next one, how many tiles)"""
    def cut(a, rgb):             # (its tiles, the palette of each)
        t, c = blocks(a), bright(rgb).reshape(a.shape[0] // 8, 8, a.shape[1] // 8, 8, 3).swapaxes(1, 2).reshape(-1, 3)
        d = np.stack([distances(c, bright(p[1:])).reshape(len(t), 64, 15) for p in pals])
        return t, d
    known, lists = {bytes(32): 0}, []
    for one in pictures:
        t, d = cut(*one)
        there = t.any(1).reshape(25, 40)
        p = (d.min(3) * (t > 0)).sum(2).argmin(0)
        px = nibbles(np.where(t > 0, d[p, np.arange(1000)].argmin(2) + 1, 0))
        first, count, low, high = [], [], [], []
        for r, row in enumerate(there):
            c = np.flatnonzero(row)
            first.append(int(c[0]) if len(c) else 0)
            count.append(int(c[-1] - c[0] + 1) if len(c) else 0)
            for k in range(r * 40 + first[-1], r * 40 + first[-1] + count[-1]):
                i = known.setdefault(px[k].tobytes(), len(known))
                low.append(i & 255)
                high.append(i >> 8 | int(p[k]) << 5)
        assert len(low) <= ARMS_TILES
        lists.append(bytes(first) + bytes(count) + struct.pack('<H', len(low)) + bytes(low) + bytes(high))
    assert len(known) <= 32 * 256
    data, at = bytearray(0x200), []
    for one in lists:
        data += bytes(-len(data) % 256)
        if len(data) % BANK + len(one) > BANK:
            data += bytes(-len(data) % BANK)
        at.append((len(data) // BANK, 0xA0 + len(data) % BANK // 256))
        data += one
    data += bytes(-len(data) % BANK)
    tiles = len(data) // BANK
    data += b''.join(known)
    data += bytes(-len(data) % BANK)
    assert len(at) <= 192
    data[0x40:0x40 + len(at)] = bytes(b for b, _ in at)
    data[0x100:0x100 + len(at)] = bytes(p for _, p in at)
    return data, tiles, len(data) // BANK, len(known)


def fitting(a, rgb):
    """That picture of a weapon, or, if it takes more tiles than there is room for, as much smaller as it must be: from the side it is cut off at."""
    for size in np.arange(1, 0.5, -0.025):
        x = 0 if a[:, 0].any() else W - 1 if (a[:, -8:] > 0).sum() > 200 else np.flatnonzero(a[-1]).mean() if a[-1].any() else W / 2
        rows, cols = [np.rint(at + (np.arange(n) - at) / size).astype(int) for n, at in ((H, H - 1), (W, x))]
        inside = ((rows >= 0) & (rows < H))[:, None] & ((cols >= 0) & (cols < W))
        some = np.ix_(rows.clip(0, H - 1), cols.clip(0, W - 1))
        small = np.where(inside, a[some], 0)
        full = (small.reshape(H // 8, 8, W // 8, 8) > 0).any((1, 3))
        if sum(int(np.ptp(np.flatnonzero(row))) + 1 for row in full if row.any()) <= ARMS_TILES:
            return small, rgb[some]
    raise AssertionError('too large')


def pack_weapon(hnm, rec, damage, reach, colours):
    """ARMS*.BIN: main.c's Arms; from $A040 the bank, $A100 the page of each picture: at rest, then the swings' (as HEAD*.BIN's are, but
    with where each row starts and how many it has before it); the tiles; the blood."""
    ways = swings(rec)
    pals = [np.array(colours[16 * p:16 * p + 16], float) for p in range(4)]
    shown = [0] + [n for _, kept, _, _ in ways for n in kept]

    data, tiles, blood, known = layer((fitting(*weapon_frame(hnm, n)) for n in shown), pals)
    first, count = struct.unpack_from('<HH', rec, 0x3D + 40)
    drops = []
    for i in range(SPLASH):      # in the middle of 64 x 64
        a, rgb = np.zeros((64, 64), np.uint8), np.zeros((64, 64, 3))
        if first:
            _, _, b, c = look(hnm, first - 1 + i * (count - 1) // (SPLASH - 1))
            y, x = max(0, (b.shape[0] - 64) // 2), max(0, (b.shape[1] - 64) // 2)
            b, c = b[y:y + 64, x:x + 64], c[y:y + 64, x:x + 64]
            y, x = (64 - b.shape[0]) // 2, (64 - b.shape[1]) // 2
            a[y:y + b.shape[0], x:x + b.shape[1]], rgb[y:y + b.shape[0], x:x + b.shape[1]] = b, c
        drops.append((a, np.stack([distances(bright(rgb).reshape(-1, 3), bright(p[1:])).reshape(64, 64, 15) for p in pals])))
    bloody = int(np.argmin([sum((d[p].min(-1) * (a > 0)).sum() for a, d in drops) for p in range(4)]))    # the set of colours for it
    for a, d in drops:
        data += nibbles(np.where(a > 0, d[bloody].argmin(-1) + 1, 0)).tobytes()
    head, place = bytearray(b'AR'), 1
    for zone, kept, hit, box in ways:
        head += bytes(corners(*zone) + corners(*box) + (place, len(kept), hit)) if kept else bytes((255, 255, 0, 0) + (0,) * 7)
        place += len(kept)
    head += struct.pack('<BBBHB', tiles, blood, min(damage, 255), reach, bloody)
    data[:len(head)] = head
    detail(f'a weapon: {len(shown)} pictures, {known} different tiles, {len(data) // 1024} KB')
    return bytes(data)


def spells(game, gam):
    """[(its animation, first and count of what it is as it goes, first and count of its burst; what it costs, its script, its damage)]"""
    out, table = [], game.read('VARIABLE.MAN')
    for i, rec in enumerate(gam['table23'][:9]):
        hnm = game.read('MN\\' + bytes(rec[:13]).split(b'\0')[0].decode())
        if not (hnm and table):
            return None
        out.append((cryo.Hnm(hnm), *struct.unpack_from('<4H', rec, 13), *struct.unpack_from('<H4xH', table, 2 + 8 * i), struct.unpack_from('<H', table, 4 + 8 * i)[0]))
    return out


def spell_picture(hnm, n, depth):
    """Frame n (from 1) that far before you, on the whole screen."""
    a, rgb = np.zeros((H, W), np.uint8), np.zeros((H, W, 3))
    (x, y, w, h), px = actors.draw(hnm.frame(n - 1), 0, depth, SPELL_HEIGHT, 0)
    colours = np.zeros((256, 3))
    for i, c in hnm.palette.items() if isinstance(hnm.palette, dict) else enumerate(hnm.palette):
        colours[i] = tuple(c)[:3]
    if w and h:
        px = np.frombuffer(bytes(px), np.uint8).reshape(h, w)
        x0, y0, x1, y1 = max(x, 0), max(y, 0), min(x + w, W), min(y + h, H)
        a[y0:y1, x0:x1] = px[y0 - y:y1 - y, x0 - x:x1 - x]
    return a, colours[a]


def rune_pictures(game):
    """[in each of the three sets: [of each of the four: its 10 pictures as it turns over]]"""
    sets = []
    for name in RUNES:
        data = game.read(name)
        if not data:
            return None
        spr = cryo.Spr(data)
        colours = np.zeros((256, 3))
        for i, c in spr.palette.items():
            colours[i] = c
        one = []
        for i in range(40):
            w, h, px = spr.frame(i)
            a = np.frombuffer(bytes(px), np.uint8).reshape(h, w)
            one.append((a, colours[a]))
        sets.append([one[10 * k:10 * k + 10] for k in range(4)])
    return sets


def pack_book(game, gam, colours):
    """ARMS*.BIN for the Spell Book: main.c's Book, then as a weapon's: its pictures (the four runes to choose from, in three sets, and as
    they turn over; nothing; the spells); and in place of the blood the runes, 64x32, of all three sets."""
    runes, all_spells = rune_pictures(game), spells(game, gam)
    if not (runes and all_spells):
        return None
    pals = [np.array(colours[16 * p:16 * p + 16], float) for p in range(4)]
    pictures = []

    def bar(which, turn):
        a, rgb = np.zeros((H, W), np.uint8), np.zeros((H, W, 3))
        for k in range(4):
            b, c = runes[which][k][turn]
            x, y = BAR[0] + RUNE_STEP * k, BAR[1]
            a[y:y + b.shape[0], x:x + b.shape[1]], rgb[y:y + b.shape[0], x:x + b.shape[1]] = b, c
        pictures.append((a, rgb))
    for which, turn in ((0, 0), (0, 2), (0, 4), (1, 6), (1, 8), (1, 0), (1, 2), (1, 4), (2, 6), (2, 8), (2, 0), (2, 2), (2, 4)):
        bar(which, turn)
    pictures.append((np.zeros((H, W), np.uint8), np.zeros((H, W, 3))))
    firsts, counts = [], []
    for hnm, first, count, then, burst, *_ in all_spells:
        firsts.append(len(pictures))
        far = [SPELL_FROM + 256 + SPELL_STEP * k for k in range(FLIGHT)]     # (the game takes it for that much further off, at first)
        if burst:
            pictures += [spell_picture(hnm, first + k % count, d) for k, d in enumerate(far)]
            pictures += [spell_picture(hnm, then + k, far[at]) for at in BURSTS for k in range(0, burst, 2)]
        else:
            pictures += [spell_picture(hnm, first + k, SPELL_AHEAD) for k in range(0, count, 2)]
        counts.append(len(range(0, burst or count, 2)))
    data, tiles, at, known = layer(pictures, pals)
    small = [r[0] for one in runes for r in one]
    d = [np.stack([distances(bright(rgb).reshape(-1, 3), bright(p[1:])).reshape(*a.shape, 15) for p in pals]) for a, rgb in small]
    best = int(np.argmin([sum((e[p].min(-1) * (a > 0)).sum() for (a, _), e in zip(small, d)) for p in range(4)]))
    for (a, _), e in zip(small, d):
        b = np.zeros((32, 64), np.uint8)
        b[:a.shape[0], :a.shape[1]] = np.where(a > 0, e[best].argmin(-1) + 1, 0)
        data += nibbles(b).tobytes()
    head = b'BK' + bytes(firsts + counts + [min(s[5], 255) for s in all_spells] + [min(s[6], 255) for s in all_spells] + [min(s[7], 255) for s in all_spells[1:4]])      # (those three fly, and so hit)
    head = head.ljust(46, b'\0') + struct.pack('<BBBHB', tiles, at, 0, 0, best)
    data[:len(head)] = head
    detail(f'the Spell Book: {len(pictures)} pictures, {known} different tiles, {len(data) // 1024} KB')
    return bytes(data)


def flight(kfg, camera):
    """How many steps a spell flies from there till it is out of the place: as the game has them, along each axis by itself."""
    _, scale = actors.read_paths(kfg)
    bounds = [actors.scaled(v, scale) for v in struct.unpack_from('<4h', kfg.d, kfg.globals[0] + 6)]
    x, z, _, facing = camera
    dx, dz = [(0, 1, 1, 1, 0, -1, -1, -1)[(facing + k) & 7] for k in (0, 2)]
    by = SPELL_STEP if not (dx and dz) else 92
    x, z = x + dx * SPELL_FROM, z + dz * SPELL_FROM
    for n in range(1, 255):
        x, z = x + dx * by, z + dz * by
        if x <= bounds[0] or x >= bounds[1] or z <= bounds[2] or z >= bounds[3]:
            return n
    return 255


def bright(c):
    """A colour as bright as it looks: differences between dark ones count for more."""
    return 255 * (np.clip(c, 0, 255) / 255) ** .6


def mixed(images, rgb):
    """(whole pictures, their 256 colours) in VERA's colours, in a fine pattern of the two nearest where one is between them:
    a dark picture has only three or four steps of each, and one step off is another colour. 0 stays 0."""
    level = (np.tile(ORDER, (H // 4, W // 4)) + .5) / 16
    flat = [np.minimum(np.floor(rgb[a] / 17 + level[..., None]), 15).astype(int) @ (256, 16, 1) for a in images]
    count = np.bincount(np.concatenate([f[a > 0] if i else f.ravel() for i, (a, f) in enumerate(zip(images, flat))]), minlength=4096)
    kept = np.argsort(-count, kind='stable')[:min(255, (count > 0).sum())]
    new = np.zeros((256, 3))
    new[1:len(kept) + 1] = np.stack([kept >> 8, kept >> 4 & 15, kept & 15], 1) * 17
    every = np.arange(4096)
    to = distances(np.stack([every >> 8, every >> 4 & 15, every & 15], 1) * 17., new[1:len(kept) + 1]).argmin(1) + 1
    return [np.where((a > 0) | (i == 0), to[f], 0).astype(np.uint8) for i, (a, f) in enumerate(zip(images, flat))], new


def pack_picture(bg, pal, things=(), dark=False, most=PALETTES):
    """(1000 tiles, their palettes, the palettes: 12 x 16 colours, the things in them: tiles too).
    things: (a whole picture, 0 where it isn't, how much its colours count)."""
    a = np.frombuffer(bg, np.uint8).reshape(H, W)
    t = blocks(a)
    rgb = np.zeros((256, 3))
    for i, c in pal.items():
        rgb[i] = c
    if dark:
        (a, *those), rgb = mixed([a] + [thing for thing, _ in things], rgb)
        things = [(thing, weight) for thing, (_, weight) in zip(those, things)]
        t = blocks(a)

    # a wrong colour shows most where all is even: such pixels count three times
    p = np.pad(a, 1, mode='edge')
    even = (p[:-2, 1:-1] == a) & (p[2:, 1:-1] == a) & (p[1:-1, :-2] == a) & (p[1:-1, 2:] == a)
    hist = np.bincount((np.arange(len(t))[:, None] * 256 + t).ravel(), blocks(1. + 2 * even).ravel(),
                       len(t) * 256).reshape(-1, 256)
    for thing, weight in things: # its tiles have to do for it too
        some = histograms(blocks(thing)).astype(float)
        some[:, 0] = 0
        hist += some * weight
    seen = bright(rgb)

    def choose(w, rng):
        u = w > 0
        if not u.any():
            return np.zeros((15, 3))
        return bright(snap(255 * (cluster(seen[u], w[u], 15, rng) / 255) ** (1 / .6)))

    group, palettes = share(hist, seen, most, choose)
    to = np.stack([distances(seen, p).argmin(1) + 1 for p in palettes])
    colours = [snap(255 * (p / 255) ** (1 / .6)) for p in palettes]
    drawn = [nibbles(np.where(blocks(a) > 0, to[group[:, None], blocks(a)], 0)) for a, _ in things]
    return nibbles(to[group[:, None], t]).tobytes(), group, [[(0, 0, 0)] + [tuple(int(v) for v in c) for c in p]
                                                               for p in colours], drawn


def samples(voc, length=None):
    """A VOC file at RATE: signed samples, as floats. length: stretched to so many."""
    p, out, rate = voc[20] | voc[21] << 8, b'', 0
    while p < len(voc) and voc[p]:
        size = int.from_bytes(voc[p + 1:p + 4], 'little')
        b = voc[p + 4:p + 4 + size]
        if voc[p] == 1:
            rate, b = 1000000 / (256 - b[0]), b[2:]
        if voc[p] in (1, 2):
            out += b
        p += 4 + size
    a = np.frombuffer(out, np.uint8).astype(float) - 128
    n = length or int(len(a) * RATE / rate)
    # keep out what the lower rate can't hold, then read between the samples
    k = np.arange(-24, 25)
    low = .92 * RATE / rate
    f = np.sinc(k * low) * np.hamming(len(k))
    a = np.convolve(a, f / f.sum(), 'same') if len(a) >= len(k) else a
    return np.interp(np.arange(n) * len(a) / n, np.arange(len(a)), a)


def background(game, here):
    """The sounds of place `here` as the game would throw its dice for them, in a loop without a seam; and the same without the music."""
    ambi = game.read('AMBI.BIN')
    if not ambi:
        return np.zeros(512), np.zeros(512)
    sounds = ambience.parse(ambi)[here - 1]
    files = {i + 1: game.read('SD\\' + n) for i, n in enumerate(sounds['names']) if n}
    files = {i: f for i, f in files.items() if f}
    # what plays one after another, over and over: the music, and the wind and the like
    rounds = []
    for channel in sounds['channels']:
        if channel['kind'] == 1 or channel['off'] == 1:
            continue
        order = [(n, volume) for n, volume, _ in channel['entries'] if n in files]
        if len(set(order)) == 1:
            order = order[:1]
        if order:
            music = any(sounds['names'][n - 1].endswith('.MUS') for n, _ in order)
            rounds.append((music, np.concatenate([samples(files[n]) * volume / 127 for n, volume in order])))
        channel['off'] = 1
    # The loop is a whole number of times the music, else the longest: nothing is played faster or slower
    # to fit, which would put it out of tune.
    longest = len(max(rounds, key=lambda a: (a[0], len(a[1])))[1]) if rounds else int(RATE)
    length = -(-int(np.ceil(LOOP * RATE / longest)) * longest // 512) * 512
    out, tune = np.zeros(length), np.zeros(length)
    for music, a in rounds:
        fade = 0 if len(a) == longest else min(int(RATE), len(a) // 2)
        a = np.resize(a, length + fade)
        if fade:                 # what doesn't fit goes over into its own beginning
            up = np.sqrt(np.arange(fade) / fade)
            a[:fade] = a[:fade] * up + a[length:] * up[::-1]
        (tune if music else out)[:] += a[:length]

    class Host:
        now, last, ends, rng, begun = 0, 0, {}, combat.Rng(), []

        def random(self, n):
            return self.rng.next(n)

        def play(self, sound, volume):
            if sound not in files:
                return 0
            self.last += 1
            self.begun.append([self.now, sound, volume, None])
            self.ends[self.last] = self.now + ambience.voc_ticks(files[sound])
            return self.last

        def playing(self, i):
            return self.now < self.ends.get(i, 0)

        def stop(self, i):
            self.begun[i - 1][3] = self.now
            self.ends.pop(i, None)

    host = Host()
    host.ends, host.begun = {}, []
    player = ambience.Player(sounds, host)
    for host.now in range(int(length / RATE * 200)):
        player.update(host.now)
    for at, sound, volume, end in host.begun:
        a = samples(files[sound])
        if end:
            a = a[:int((end - at) * RATE / 200)]
        at = int(at * RATE / 200)
        np.add.at(out, (at + np.arange(len(a))) % length, a * volume / 127)   # past the end: into the start
    return out + tune, out


def film_picture(pal, px):
    """A picture of a film, 160 x 96: VERA shows it with pixels 4 wide and 400 / 96.875 high."""
    rgb = np.zeros((256, 3))
    for i, c in pal.items():
        rgb[i] = c
    a = rgb[np.frombuffer(px, np.uint8).reshape(H, W)]
    a = (a[:, 0::2] + a[:, 1::2]) / 2
    total = np.vstack([np.zeros((1, W // 2, 3)), a.cumsum(0)])
    edge = np.arange(97) * H / 96.875
    k = edge.astype(int)
    total = total[k] + (total[np.minimum(k + 1, H)] - total[k]) * (edge % 1)[:, None, None]
    return ((total[1:] - total[:-1]) * 96.875 / H).astype(np.float32)


def film_scene(small, most=PALETTES, first=FIRST_PALETTE):
    """(palettes, frames) of pictures that have the same `most` palettes, from `first` on, for all of them."""
    count = len(small)
    small = np.array(small, np.float32)
    if 0 < np.median(small[::8].max(3)) < DARK_FILM:     # as mixed() does
        level = (np.tile(ORDER, (96 // 4, 160 // 4)) + .5) / 16
        small = np.clip(np.floor(small / 17 + level[..., None]), 0, 15).astype(np.float32) * 17
    tiles = lambda a: a.reshape(-1, 12, 8, 20, 8, a.shape[-1]).swapaxes(2, 3).reshape(-1, 64, a.shape[-1])
    v = np.round(small / 17).astype(int)
    names, number = np.unique(tiles((v[..., 0] << 8 | v[..., 1] << 4 | v[..., 2])[..., None])[..., 0], return_inverse=True)
    number = number.reshape(-1, 64)
    colours = bright(np.stack([names >> 8, names >> 4 & 15, names & 15], 1) * 17.)
    some = number.reshape(count, 240, 64)[::-(-count // 40)].reshape(-1, 64)     # enough to choose by
    hist = np.zeros((len(some), len(names)), np.float32)
    np.add.at(hist, (np.arange(len(some))[:, None], some), 1)

    def choose(w, rng):
        u = w > 0
        if not u.any():
            return np.zeros((15, 3))
        return bright(snap(255 * (cluster(colours[u], w[u], 15, rng) / 255) ** (1 / .6)))

    _, palettes = share(hist, colours, most, choose)
    group = np.stack([distances(colours, p).min(1)[number].sum(1) for p in palettes], 1).argmin(1).reshape(count, 240)
    palettes = np.array(palettes)
    out = bytearray()
    for f in range(count):
        seen, own = bright(tiles(small[f:f + 1])), palettes[group[f]]
        px = np.stack([(((seen - own[:, i, None]) * EYE) ** 2).sum(2) for i in range(15)], 2).argmin(2) + 1
        g = group[f] + first
        out += (nibbles(px).tobytes() + (g[0::2] << 4 | g[1::2]).astype(np.uint8).tobytes()).ljust(FRAME, b'\0')
    return vera([c for p in palettes for c in [(0, 0, 0)] + [tuple(map(int, v)) for v in np.round(255 * (p / 255) ** (1 / .6))]]), bytes(out)


def film(hnm, rate):
    """A film as the X16 has it: 160 x 96 and 15 pictures a second, one set of palettes for all of it."""
    frames = hnm if isinstance(hnm, list) else list(hnm4.Hnm4(hnm).frames())
    small = [film_picture(*frames[int(k * rate / 15)]) for k in range(int(len(frames) * 15 / rate))]
    palettes, pictures = film_scene(small)
    return (palettes + struct.pack('<H', len(small))).ljust(512, b'\0') + pictures


def intro_film(files, voices, pool, show):
    """One of many scenes, each with colours of its own: where a scene begins its palettes come before its first picture,
    and behind the number of pictures is which those are. What is heard is between the pictures too: 48 x 512 bytes before
    the first, and 1 or 2 after each (main.c's WithIt), a little more than is played. Yields what is to be written."""
    todo, small, begins, n, k, before = [], [], [], 0, 0, None

    def finish():
        begins.append(k - len(small))
        todo.append(pool.submit(film_scene, np.array(small), SCENE_PALETTES, FIRST_PALETTE + (len(begins) + 1) % 2 * SCENE_PALETTES))

    whole = sum(struct.unpack_from('<I', file, 16)[0] for file in files)
    for file in files:
        for pal, px in hnm4.Hnm4(file).frames():
            show(n // 2, whole)      # (half of it is reading them)
            if int(k * 25 / INTRO_RATE) == n:
                colours = tuple(sorted(pal.items()))
                if small and colours != before and len(small) > 8:
                    finish()
                    small = []
                before = colours
                small.append(film_picture(pal, px))
                k += 1
            n += 1
    finish()
    assert len(begins) <= 60
    sound = np.zeros((48 + 2 * k) * 512)
    for voc in voices:
        a = samples(voc)[:int(k / INTRO_RATE * RATE)] if voc else []
        sound[:len(a)] += a
    sound, at = signed(sound), 48 * 512
    yield (todo[0].result()[0].ljust(384, b'\0') + struct.pack(f'<{len(begins)}H', k, *begins[1:])).ljust(512, b'\0') + sound[:at]
    k = 0
    for i, job in enumerate(todo):
        palettes, pictures = job.result()
        show(whole // 2 + (whole - whole // 2) * (i + 1) // len(todo), whole)
        if i:
            yield palettes
        for picture in range(0, len(pictures), FRAME):
            k += 1
            more = 512 if k % 11 in (0, 5) else 1024
            yield pictures[picture:picture + FRAME] + sound[at:at + more]
            at += more


def menu_picture(menu, spr):
    """The picture behind the menu, as a view's file with nothing in it, and the buttons: for each 192x32 pixels as 3 sprites that aren't
    chosen, and 3 that are."""
    rgb = np.array([menu.palette[i] if i in menu.palette else (0, 0, 0) for i in range(256)], float)
    whole = lambda f: np.frombuffer(f[4], np.uint8).reshape(f[3], f[2])
    back = whole(menu.frame(0))
    seen, shown = {}, {}
    for b in BUTTONS:
        for on in 0, 1:
            x, y, w, h, _ = f = menu.frame(b + 3 * on)
            a = whole(f)
            other = (np.abs(rgb[a] - rgb[back[y:y + h, x:x + w]]).max(2) > 24) & (a > 0)
            row = max(r for r in BUTTON_ROWS if r <= y)
            big, there = np.zeros((32, 192, 3)), np.zeros((32, 192), bool)
            big[y - row:y - row + h, x - 64:x - 64 + w] = rgb[a]
            there[y - row:y - row + h, x - 64:x - 64 + w] = other
            seen[b, on], shown[b, on] = big, there
    rng = np.random.default_rng(1)
    last, buttons = [], {}
    for on in 0, 1:
        some, count = np.unique(np.concatenate([seen[b, on][shown[b, on]] for b in BUTTONS]), axis=0, return_counts=True)
        p = bright(snap(255 * (cluster(bright(some), count.astype(float), 15, rng) / 255) ** (1 / .6)))
        last.append([(0, 0, 0)] + [tuple(int(v) for v in c) for c in snap(255 * (p / 255) ** (1 / .6))])
        for b in BUTTONS:
            px = np.where(shown[b, on], distances(bright(seen[b, on].reshape(-1, 3)), p).argmin(1).reshape(32, 192) + 1, 0)
            buttons[b] = buttons.get(b, b'') + b''.join(nibbles(px[:, i:i + 64]).tobytes() for i in (0, 64, 128))
    near = lambda p, colour: 1 + int(np.abs(np.array(p[1:], float) - colour).sum(1).argmin())
    for b, (lines, choice) in MORE_BUTTONS.items():
        data = b''
        for on in 0, 1:
            p = last[on or not choice]
            a = np.zeros((32, 192), np.uint8)
            for i, line in enumerate(lines):
                w = sum(spr.frame(ord(c) - 32)[0] for c in line)
                x = (192 - w) // 2
                for c in line:
                    w, h, px = spr.frame(ord(c) - 32)
                    g = np.frombuffer(bytes(px), np.uint8).reshape(h, w)
                    part = a[(4 if len(lines) > 1 else 10) + i * 13:, x:x + w][:h]
                    g = g[:part.shape[0]]
                    part[g == 1] = near(p, 0)
                    part[g > 1] = near(p, 255 if on or not choice else 220)
                    x += w
            data += b''.join(nibbles(a[:, x:x + 64]).tobytes() for x in (0, 64, 128))
        buttons[b] = data
    tiles, group, palettes, _ = pack_picture(back.tobytes(), menu.palette, most=PALETTES - 2)
    tmap = bytes((FIRST_PALETTE + g) << 4 | i >> 8 for i, g in enumerate(group))
    return tiles.ljust(PICTURE * BANK, b'\0') + (tmap.ljust(0x400, b'\0') + vera(sum(palettes + last, []))).ljust(MASKS, b'\0'), buttons


def page_films(game, kfgs, doors):
    """{(film, page under it): its frames} of the Spell Book, in the older format: a page turned forward curls
    away over the one you see next, and turned back over the one it hides. Pages you haven't found are passed over. The maps'
    sheets are the same (both maps have the same pictures, and so the same films)."""
    out = {}
    all_of, names = scripts(game, 'COND.POR'), world.parse(game.read('TMP.GAM'))['animations']
    for place, kfg in [(i, cryo.Kfg(kfgs[i])) for i in (READING, MAP) if i in kfgs]:
        for n, view in enumerate(kfg.navigation(), 1):
            turns = []           # (film, page under it)
            for h in view['hotspots']:
                kind, p = cryo.hotspot_kind(h)
                if kind == 'door':
                    turns += [(next((args[0] for op, args in rule['actions'] if op == 5), 0),
                               max([n] + [args[1] for op, args in rule['actions'] if op == 37])) for rule in all_of[doors[place - 1][p['door'] - 1][1] - 1]]
                elif kind == 'move':
                    turns.append((p['animation'], max(n, p['view'])))
            for f, page in turns:
                data = game.read('AM\\' + names[f - 1]) if f and (f, page) not in out else None
                if not data or data[:4] == b'HNM4':
                    continue
                hnm = cryo.Hnm(data)
                pal, under, _ = picture(kfg, page)
                pal, out[f, page] = {**pal, **hnm.palette}, []
                w = 0
                for i in range(len(hnm)):
                    with contextlib.suppress(struct.error, IndexError, ValueError):      # (LIGHTNIN's second is damaged)
                        x, y, w, high, px = hnm.frame(i)
                    a = np.frombuffer(bytearray(under), np.uint8).reshape(H, W)
                    if w:
                        own = np.frombuffer(bytes(px), np.uint8).reshape(high, w)[:H - y, :W - x]
                        there = a[y:y + own.shape[0], x:x + own.shape[1]]
                        there[own > 0] = own[own > 0]
                    out[f, page].append((pal, a.tobytes()))
    return out


def film_sound(gld, sounds, banks):
    """What its .GLD plays: on each track a sound cuts off the last."""
    each = RATE / gld['rate']
    out = np.zeros(-(-int(gld['frames'] * each) // 512) * 512)
    if len(out) > banks * BANK:
        detail('the end of a film is without sound')
        out = out[:banks * BANK]
    for track in gld['tracks']:
        for i, (frame, sound, volume) in enumerate(track):
            voc = sounds.get(sound)
            if not voc:
                continue
            at = int(frame * each)
            end = min(len(out), int(track[i + 1][0] * each) if i + 1 < len(track) else len(out))
            a = samples(voc)[:max(0, end - at)] * volume / 127
            out[at:at + len(a)] += a
    out[-256:] *= np.linspace(1, 0, 256)     # it stops with the film
    return signed(out)


def make_film(job):
    """(FILM*.BIN, FILM*.SND)"""
    hnm, gld, sounds, banks = job
    return film(hnm, gld['rate'] if gld else 15), film_sound(gld, sounds, banks) if gld and gld['tracks'] else b''


def lip_frames(pls, table):
    """(the head's frame, from 0, for each picture of a line: the port's lipFrame(); how many of VERA's 60 a second each stays)."""
    fps, n = struct.unpack_from('<II', pls)
    out, counter, now = [], 0, 0
    for i in range(n):
        mouth, variant = pls[8 + 4 * i], pls[9 + 4 * i]
        if mouth:
            mouth = mouth if mouth <= 3 else 1
            first, count = table[mouth - 1]
            counter = 0 if mouth == 2 or counter + 1 >= count else counter + 1
            now = first + (count * (variant - 1) if variant else 0) + counter - 1
        out.append(now)
    wait = max(round(60 / fps), int(n * 60 / fps / 249) + 1)          # (their number is a byte)
    return [out[int(k * wait * fps / 60)] for k in range(int(n * 60 / fps / wait))], wait


def label(text, spr):
    """A line in yellow with a black edge (colours 3 and 2): 2 sprites of 64 x 16."""
    return subtitle(text, spr, True)


def subtitle(text, spr, one_line=False):
    """The words, yellow with a black edge (colours 1 and 2), as the PC sets them: 5 sprites of 64 x 64."""
    glyph = lambda ch: {0xE1: 0x87, 0xA8: 0x88, 0xAD: 0x89}.get(ch, ch - 0x20 if ch >= 0x20 else 0)
    frames = {}

    def of(ch):
        if ch not in frames:
            frames[ch] = spr.frame(glyph(ch))
        return frames[ch]
    width = lambda t: sum(of(ch)[0] for ch in t.encode('cp437'))

    def write(a, x, y, row, ink):
        for ch in row.encode('cp437'):
            w, h, px = of(ch)
            g = np.frombuffer(bytes(px), np.uint8).reshape(h, w)
            part = a[y:y + h, x:x + w]
            g = g[:part.shape[0], :part.shape[1]]
            part[g == 1] = 2
            part[g > 1] = ink
            x += w
    if one_line:
        while width(text) > 128:             # one name is longer than there is room for
            text = text.split(' ', 1)[1]
        a = np.zeros((16, 128), np.uint8)
        write(a, 0, 2, text, 3)
        return b''.join(nibbles(a[:, x:x + 64]).tobytes() for x in range(0, 128, 64))
    rows = []
    for word in text.split():
        if rows and width(rows[-1] + ' ' + word) <= W - 8:
            rows[-1] += ' ' + word
        else:
            rows.append(word)
    a = np.zeros((64, W), np.uint8)
    top, step = (4, 12) if len(rows) < 6 else (1, 62 // len(rows))       # (two of the game's lines have six rows)
    for r, row in enumerate(rows):
        write(a, (W - width(row)) // 2, top + step * r, row, 1)
    return b''.join(nibbles(a[:, x:x + 64]).tobytes() for x in range(0, W, 64))


def alike(t, frames, rgb, most):
    """The tiles t of so many pictures, one after the other, with no more than `most` different: where one changes least from
    picture to picture it stays as it is in an earlier one."""
    if len(np.unique(t, axis=0)) <= most:
        return t
    by = t.reshape(frames, -1, 64).swapaxes(0, 1)            # place, picture
    c = rgb[by] * EYE
    apart = np.stack([((c - c[:, f:f + 1]) ** 2).sum(3).mean(2) for f in range(frames)], 2)      # place, picture, that one
    empty = ~by.any(2)
    apart[empty[:, :, None] != empty[:, None]] = 1e9
    low, high = 0., 1e4
    for _ in range(14):
        limit = (low + high) / 2
        use = np.tile(np.arange(frames), (len(by), 1))
        for f in range(1, frames):
            d = np.where(use[:, :f] == np.arange(f), apart[:, f, :f], np.inf)        # (those that are kept)
            best = d.argmin(1)
            use[:, f] = np.where(d.min(1) <= limit, best, f)
        made = np.take_along_axis(by, use[:, :, None], 1).swapaxes(0, 1).reshape(-1, 64)
        if len(np.unique(made, axis=0)) <= most:
            high, out = limit, made
        else:
            low = limit
    detail(f'shared up to {high ** .5:.1f} apart')
    return out


def pack_head(game, gam, colours, who, lines):
    """(HEAD*.BIN of number `who` in the dialogue, {line: its file}): None if anything is missing. The colours, then main.c's
    Face: the bank its tiles start in, the tiles in a frame, each row's first column and how many, and where the frames are.

    A frame has a tile for each place of the head's outline, all frames alike, row after row. For
    each: the low bytes of their numbers, then the high ones (5 bits) + 32 x the palette, 1-3."""
    needs = [game.read(n) for n in ('LP\\' + world.name13(gam['heads'][who - 1], 0), 'DRAGENG.BIN', 'FONT.SPR')]
    if None in needs:
        detail(f'number {who} does not talk')
        return None
    lip, words, spr = needs
    entry = struct.unpack('<12H', gam['heads'][who - 1][17:41])
    table = list(zip(entry[0::2], entry[1::2]))
    spr = cryo.Spr(spr)
    said = {}
    for n in sorted(lines):
        line = dialogue.parse(words)[who - 1][n - 1]
        name = gam['voices'][line['voice'] - 1].split('.')[0]
        voc = game.read(f'LE\\{name}.VOC')
        pls = game.read(f'LE\\{name}.PLS') if game.find(f'LE\\{name}.PLS') or not voc else None
        if voc and not pls:      # (two of the mage's have none: his mouth stays shut, as in the port)
            game.missing[:] = [m for m in game.missing if not m.upper().endswith(name.upper() + '.PLS')]
            pls = struct.pack('<II', 10, n10 := int(len(samples(voc)) / RATE * 10) + 1) + bytes(4 * n10)
        if not voc:
            detail(f'number {who} does not talk')
            return None
        said[n] = *lip_frames(pls, table), line['text'], signed(samples(voc))

    hnm = cryo.Hnm(lip)
    needed = sorted({f for frames, *_ in said.values() for f in frames})
    full = []
    for f in needed:
        x, y, w, h, px = hnm.frame(f)
        a = np.zeros((H, W), np.uint8)
        a[y:y + h, x:x + w] = np.frombuffer(bytes(px), np.uint8).reshape(h, w)
        a[a < 16] = 0            # the scene shows through these
        full.append(blocks(a))
    full = np.array(full)
    there = full.any((0, 2)).reshape(H // 8, W // 8)
    first, count = [], []
    for row in there:            # without gaps
        c = np.flatnonzero(row)
        first.append(int(c[0]) if len(c) else 0)
        count.append(int(c[-1] - c[0] + 1) if len(c) else 0)
    most = (full > 0).sum(2).max(0).reshape(H // 8, W // 8)
    while sum(count) >= HEAD_TILES:      # too large: without what has least in it at its edges
        _, r, right = min((most[r, c + (n - 1) * right], r, right) for r, (c, n) in enumerate(zip(first, count)) if n for right in (0, 1))
        first[r] += 1 - right
        count[r] -= 1
    places = np.concatenate([np.arange(c, c + n) + r * (W // 8) for r, (c, n) in enumerate(zip(first, count))]).astype(int)
    assert len(places) < HEAD_TILES
    t = full[:, places].reshape(-1, 64)
    rgb = np.zeros((256, 3))
    hp = hnm.palette
    for i, c in (hp.items() if isinstance(hp, dict) else enumerate(hp)):
        rgb[i] = tuple(c)[:3]
    seen = bright(rgb)
    maps = BANK // (-(-2 * len(places) // 128) * 128)        # of them in a bank, after the colours
    t = alike(t, len(needed), seen, (HEAD_BANKS - 1 - -(-len(needed) // maps)) * 256)
    hist = histograms(t).astype(float)
    hist[:, 0] = 0

    def choose(w, rng):
        u = w > 0
        if not u.any():
            return np.zeros((15, 3))
        return bright(snap(255 * (cluster(seen[u], w[u], 15, rng) / 255) ** (1 / .6)))

    filled = hist.any(1)
    group = np.zeros(len(t), int)
    group[filled], palettes = share(hist[filled], seen, 3, choose)
    to = np.stack([distances(seen, p).argmin(1) + 1 for p in palettes])
    to[:, 0] = 0
    small = nibbles(to[group[:, None], t])
    tiles, number = np.unique(small, axis=0, return_inverse=True)
    number = number.reshape(len(needed), -1)
    group = group.reshape(number.shape)
    assert len(tiles) <= 32 * 256
    talking = [(0, 0, 0), (255, 255, 0), (0, 0, 0)] + [(0, 0, 0)] * 13
    for p in palettes:
        talking += [(0, 0, 0)] + [tuple(int(v) for v in c) for c in snap(255 * (p / 255) ** (1 / .6))]
    data = bytearray(vera(talking) + vera(colours[:64])).ljust(0x200, b'\0')
    at = []
    assert len(needed) <= MAX_HEADS
    for n, g in zip(number, group):
        one = (n & 255).astype(np.uint8).tobytes() + (n >> 8 | (g + 1) << 5).astype(np.uint8).tobytes()
        data += bytes(-len(data) % 128)
        if len(data) % BANK + len(one) > BANK:
            data += bytes(-len(data) % BANK)
        at.append((len(data) // BANK, 0xA0 + len(data) % BANK // 256, len(data) % 256))
        data += one
    data += bytes(-len(data) % BANK)
    tile_bank = len(data) // BANK
    files = {}
    for n, (frames, wait, text, voice) in said.items():
        voice += bytes(-len(voice) % 512)
        assert len(frames) < 250
        files[n] = struct.pack('<BBH', len(frames), wait, len(voice) // 128) + bytes(needed.index(f) for f in frames)
        files[n] = files[n].ljust(512, b'\0') + subtitle(text, spr) + voice
    pad = lambda v: [*v] + [0] * (MAX_HEADS - len(at))
    face = struct.pack('<BBH', 0x48, tile_bank, len(places)) + bytes(first) + bytes(count) + bytes(pad(a[0] for a in at)) \
        + struct.pack(f'<{MAX_HEADS}H', *pad(a[1] << 8 | a[2] for a in at))
    data[0x100:0x100 + len(face)] = face
    data += tiles.tobytes()
    detail(f'head {who}: {len(needed)} frames of {len(places)} tiles, {len(tiles)} of them different, {len(data) // 1024} KB, {len(files)} lines')
    return bytes(data), files


def signed(a):
    return np.clip(np.round(a), -127, 127).astype(np.int8).tobytes()


def pack_sound(game, gam):
    """(SOUND.BIN's data, what he is heard doing: [(frame, bank from its first, page, blocks of 128)])."""
    data = bytearray(b''.join(signed(np.arange(256).astype(np.uint8).astype(np.int8).astype(float) * v / 127)
                              for v in range(3, 128, 4)))
    steps = []
    bank = game.read('SD\\FARM.SND')
    if bank:
        known = {}
        stands, walks = (gam['monster_animations'][TYPE - 1][k - 1] for k in (STAND, 1))
        for cue in [*stands[:3]] + [bytes([127 + c[0]]) + c[1:] for c in walks if 1 <= c[0] <= PACE][:1]:
            # a frame, how many sounds to choose from (the game plays the first), them
            if cue[2] not in known:
                at, size = struct.unpack_from('<II', bank, 2 + 8 * (cue[2] - 1))
                a = signed(samples(bank[at:at + size]))
                a += bytes(-len(a) % 256)
                assert len(a) // 128 < 256
                known[cue[2]] = len(data) // BANK, 0xA0 + len(data) % BANK // 256, len(a) // 128
                data += a
            steps.append((cue[0],) + known[cue[2]])
    return bytes(data), steps or [(255, 0, 0xA0, 0)]


def character(hnm, gam):
    """(his frames: standing there, then a step in each of 8 directions; how many the first are; his colours)."""
    hnm = cryo.Hnm(hnm)
    first, count = actors.frame_number(gam['monster_types'][TYPE - 1], STAND, 0, 0)
    numbers = [first + i for i in range(count)]
    for d in range(8):
        first, _ = actors.frame_number(gam['monster_types'][TYPE - 1], 1, d, 0)
        numbers += [first + 1 + i for i in range(PACE)]
    frames = [crop(hnm.frame(k - 1)) for k in numbers]
    colours = [(0, 0, 0)] * 256
    hp = hnm.palette
    for i, c in (hp.items() if isinstance(hp, dict) else enumerate(hp)):
        colours[i] = tuple(c)[:3]
    colours[0], colours[1], colours[2] = (0, 0, 0), (255, 255, 255), (0, 0, 0)   # the counter's
    return frames, count, colours


def pack_dog(game, gam, colours):
    """DOG.BIN, which takes the head's place in memory where he is: main.c's `dog`, his frames, his sounds.
    Walking he is only seen from afar: those frames are half as large. The other three directions are mirrored."""
    hnm = game.read('MO\\DOGI0001.HNM')
    if not hnm:
        return b'', None
    hnm = cryo.Hnm(hnm)
    rec = gam['monster_types'][DOG - 1]
    frames = []
    first = [0] * 6
    for k in DOG_ORDER:
        keep, first[k] = DOG_KEEP[k], len(frames)
        n, count = actors.frame_number(rec, *((1, k) if k < 5 else (15, 0)), 0)
        assert count == DOG_WALK
        for i in range(0, count, keep):
            x, y, a, rgb = look(hnm, n - 1 + i)
            rows, cols = np.flatnonzero(a.any(1)), np.flatnonzero(a.any(0))
            part = np.s_[rows[0]:rows[-1] + 1, cols[0]:cols[-1] + 1]
            a, rgb = a[part], rgb[part]
            if k < 5:
                a, rgb = a[::2, ::2], rgb[::2, ::2]
            frame = x + int(cols[0]), y + int(rows[0]), a.shape[1], a.shape[0], eight_bits(a, rgb, colours).tobytes()
            frames.append(frame if k < 5 else settle(frame))
    him, sets = pack_character(frames, colours)
    data, at = pack_frames(*him, DOG_HEADER)
    cues = []                    # (animation, frame, bank, page, blocks of 128)
    bank = game.read('SD\\DOGI.SND')
    for k, anim in (0, 1), (5, 15):
        walk = gam['monster_animations'][DOG - 1][anim - 1] if bank else []
        for i, cue in enumerate(walk):       # each ends the one before
            end = walk[i + 1][0] if i + 1 < len(walk) else walk[0][0] + DOG_WALK
            p, size = struct.unpack_from('<II', bank, 2 + 8 * (cue[2] - 1))
            a = signed(samples(bank[p:p + size])[:int((end - cue[0]) * RATE / 25) + 256])
            a += bytes(-len(a) % 256)
            data += bytes(-len(data) % 256)
            cues.append((k, cue[0], len(data) // BANK, 0xA0 + len(data) % BANK // 256, len(a) // 128))
            assert len(a) // 128 < 256
            data += a
    assert len(cues) <= MAX_CUES
    cues += [(255, 0, 0, 0, 0)] * (MAX_CUES - len(cues))
    head = cast(sets, [(b - 1, p) + f[:4] for (b, p), f in zip(at, frames)]) + bytes(first) + bytes(DOG_KEEP) \
        + b''.join(bytes(c[i] for c in cues) for i in range(5))
    assert len(head) <= DOG_HEADER
    data[:len(head)] = head
    detail(f'the dog: {len(frames)} frames, {len(data) // 1024} KB')
    return bytes(data), sets


def more_colours(images, colours):
    """Fill colours 3-15 with what these pictures (colours, 0 transparent) miss most among 16-62."""
    seen = np.concatenate([rgb[a > 0] for a, rgb in images]).astype(int)
    names, count = np.unique(seen // 4 * 4 + 2, axis=0, return_counts=True)
    names = bright(names)
    best = distances(names, bright(np.array(colours[16:63], float))).min(1)
    for i in range(4, 16):
        gain = (count[:, None] * np.maximum(0, best[:, None] - distances(names, names))).sum(0)
        k = gain.argmax()
        colours[i] = tuple(int(v) for v in snap(255 * (names[k] / 255) ** (1 / .6)))
        best = np.minimum(best, distances(names, names[k:k + 1])[:, 0])
    colours[3] = (255, 255, 0)   # the names'


def eight_bits(a, rgb, colours):
    """A picture (0 transparent) in colours 4-62."""
    out = distances(bright(rgb.reshape(-1, 3)), bright(np.array(colours[4:63], float))).argmin(1).reshape(a.shape) + 4
    return np.where(a > 0, out, 0).astype(np.uint8)


def look(hnm, n):
    """Frame n: (x, y, its colour numbers, its colours)."""
    x, y, w, h, px = hnm.frame(n)
    a = np.frombuffer(bytes(px), np.uint8).reshape(h, w)
    rgb = np.zeros((256, 3))
    for i, c in hnm.palette.items() if isinstance(hnm.palette, dict) else enumerate(hnm.palette):
        rgb[i] = tuple(c)[:3]
    return x, y, a, rgb[a]


def shrink(a, rgb, w, h):
    """The picture (0 transparent) at w x h, each pixel the average of those it covers."""
    H0, W0 = a.shape
    out, colour = np.zeros((h, w), np.uint8), np.zeros((h, w, 3))
    for y in range(h):
        for x in range(w):
            part = np.s_[y * H0 // h:max(y * H0 // h + 1, (y + 1) * H0 // h), x * W0 // w:max(x * W0 // w + 1, (x + 1) * W0 // w)]
            on = a[part] > 0
            if on.mean() >= .5:
                out[y, x], colour[y, x] = 1, rgb[part][on].mean(0)
    return out, colour


def cursors(game):
    """[[a cursor's pictures: (0 where nothing is, colours)]], 48x32 with the middle where it points."""
    out = []
    for name in CURSORS:
        data = game.read(f'SP\\{name}.SPR')
        if not data:
            if not out:          # a plain cross will do
                a = np.zeros((32, 48), np.uint8)
                a[16, 18:31] = a[10:23, 24] = 1
                out.append([(a, np.full((32, 48, 3), 255.))])
            else:
                out.append(out[0])
            continue
        spr = cryo.Spr(data)
        rgb = np.zeros((256, 3))
        for i, c in spr.palette.items() if isinstance(spr.palette, dict) else enumerate(spr.palette):
            rgb[i] = tuple(c)[:3]
        frames = []
        for i in range(0, len(spr), 2):      # (12 a second)
            w, h, px = spr.frame(i)
            frames.append(np.frombuffer(bytes(px), np.uint8).reshape(h, w))
        h, w = frames[0].shape
        size = min(1, 32 / h, 48 / w)
        w1, h1 = int(w * size), int(h * size)
        y, x = (32 - h1) // 2, (48 - w1) // 2
        pictures = []
        for a in frames:
            whole, whole_rgb = np.zeros((32, 48), np.uint8), np.zeros((32, 48, 3))
            whole[y:y + h1, x:x + w1], whole_rgb[y:y + h1, x:x + w1] = shrink(a, rgb[a], w1, h1)
            pictures.append((whole, whole_rgb))
        out.append(pictures)
    return out


def pack_cursors(pictures, colours):
    """(CURSORS.BIN's data, 5 pictures a bank; each one's first; how many it has)."""
    data, first = bytearray(), []
    for frames in pictures:
        first.append(len(data) // BANK * 5 + len(data) % BANK // 1536)
        for a, rgb in frames:
            if len(data) % BANK + 1536 > BANK:
                data += bytes(-len(data) % BANK)
            data += eight_bits(a, rgb, colours).tobytes()
    return bytes(data), first, [len(f) for f in pictures]


def lying(game, places):
    """The objects lying in the places, what the farmer has, and what you can make. (Saved games of version 1 and 2 go by the
    order of the first 14.)"""
    table = game.read('VARIABLE.OBJ')
    if not table or not game.read('COND.VID'):
        return []
    objects = {o for i, kfg in places.items() for n in range(len(kfg.nodes)) for o in kfg.object_sprites(n)
               if table[2 + 11 * (o - 1)] == 3}
    first = sorted(objects & {*FIRST})
    mon = game.read('VARIABLE.MON') or bytes(9999)
    vids, scripts = cryo.read_state_table(game.read('VARIABLE.VID'), 3), cond.parse_file(game.read('COND.VID'))
    carried = {o for i in PATROLS if i in places for o in mon[2 + 45 * (i - 1):][0x1F:0x23] if o}
    objects |= {args[0] for i in places for v in vids[i - 1] if v[1] for rule in scripts[v[1] - 1] for op, args in rule['actions'] if op in (1, 25, 26)}
    for name, at in (('CONDCLIC.MON', 0x0F), ('CONDHIT.MON', 0x25), ('CONDDEAD.MON', 0x29)):       # (and what those there give you)
        rules = cond.parse_file(game.read(name) or bytes(2))
        for m in (mon[2 + 45 * (i - 1):][:45] for i in PATROLS if i in places):
            n = struct.unpack_from('<H', m, at)[0]
            carried |= {args[0] for rule in (rules[n - 1] if m[0] and 0 < n <= len(rules) else ()) for op, args in rule['actions'] if op == 26 and args[0]}
    made = cond.parse_file(game.read('COND.OBJ') or bytes(2))
    here = set()
    while here != objects | carried:         # (what is made can be part of something again)
        here = objects | carried
        for o in here:           # (a script of its own makes another of it and what you hold)
            n = struct.unpack_from('<H', table, 2 + 11 * (o - 1) + 7)[0]
            for rule in made[n - 1] if 0 < n <= len(made) else ():
                if rule['cond'][0] == 1 and rule['cond'][1][0] in here:
                    objects |= {args[0] for op, args in rule['actions'] if op == 1 and args[0]}
            objects |= {*in_bag(table, o)}
    first += [*GIVEN] * (3 in first) + [FIRE] * ({SULPHUR, FLINT} <= set(first))
    return first + sorted((objects | carried) - {*FIRST, *first})


def in_bag(table, o):
    """What is in object o as the game begins, if it is one that can hold others."""
    details = table[2 + 11 * 142 + 41 * (o - 1):][:41]
    return [n for n in details[14:18] if n] if details[12] else []


def in_hand(game, o):
    """Object o's picture in CURSOR.BIN, the PC game's for while you hold it, and its colours."""
    data = game.read('CURSOR.BIN')
    if not data:
        return np.zeros((1, 1), np.uint8), np.zeros((1, 1, 3))
    at, size = struct.unpack_from('<II', data, 2 + 8 * (o - 1))
    spr = cryo.Spr(data[at:at + size])
    w, h, px = spr.frame(0)
    a = np.frombuffer(bytes(px), np.uint8).reshape(h, w)
    rgb = np.zeros((256, 3))
    for i, c in spr.palette.items() if isinstance(spr.palette, dict) else enumerate(spr.palette):
        rgb[i] = tuple(c)[:3]
    return a, rgb[a]


def panel(a, rgb):
    """The bars of the PC game's panel, around a picture of 128x192."""
    for i, grey in enumerate((130, 195, 195, 130)):
        across, down = (40 - FIGURE[1] + i, slice(0, 100 + (0 < i < 3))), (slice(0, 192), 100 + i)
        for at in across, down:
            a[at], rgb[at] = 1, grey


def bodies(figure):
    """{who: (his picture as he lies dead, on the panel of the PC game: 128x192, and its colours)}"""
    out = {}
    for who in {*FOES.values()} | {form[0] for form in FORMS.values()}:
        a, rgb = np.zeros((192, 128), np.uint8), np.zeros((192, 128, 3))
        x, y, body, body_rgb = look(figure, who + 0x25)
        y -= FIGURE[1]
        body, body_rgb = body[max(0, -y):, max(0, -x):][:192, :128 - max(0, x)], body_rgb[max(0, -y):, max(0, -x):][:192, :128 - max(0, x)]
        x, y = max(0, x), max(0, y)
        a[y:y + body.shape[0], x:x + body.shape[1]] = body
        rgb[y:y + body.shape[0], x:x + body.shape[1]] = body_rgb
        panel(a, rgb)
        out[who] = a, rgb
    return out


def packed(page):
    """256 bytes for fx.s's Unpack."""
    out, i = bytearray(), 0
    while i < 256:
        j = i + 1
        if page[i]:
            while j < min(256, i + 128) and (page[j] or (j < 255 and page[j + 1])):
                j += 1
            out += bytes([127 + j - i]) + page[i:j]
        else:
            while j < min(256, i + 128) and not page[j]:
                j += 1
            out.append(j - i - 1)
        i = j
    return struct.pack('<H', len(out) + 2) + out


def pack_objects(game, gam, places, colours, pointers, arms):
    """(the objects lying in the places, OBJECTS.BIN's data, FIGURE.BIN's), and colours 3-15 for them."""
    table, icons, names, spr = [game.read(n) for n in ('VARIABLE.OBJ', 'OBJE0001.HNM', 'SMALLENG.BIN', 'FONT.SPR')]
    figure = game.read('INVE0001.HNM')
    if None in (table, icons, names, spr, figure):
        detail('so there is nothing to take')
        return [], b'', b'', [], {}
    objects = lying(game, places)
    icons, figure, names, spr = cryo.Hnm(icons), cryo.Hnm(figure), save.item_names(names), cryo.Spr(spr)
    small = [tuple(v[::2, ::2] for v in look(icons, o - 1)[2:]) for o in objects]      # as the game does
    for i, o in enumerate(objects):
        if not small[i][0].any():            # (fire has none there)
            small[i] = in_hand(game, o)
    x, y, body, body_rgb = look(figure, 0)
    x, y = x - FIGURE[0], y - FIGURE[1]
    whole, whole_rgb = np.zeros((192, 128), np.uint8), np.zeros((192, 128, 3))
    whole[y:y + body.shape[0], x:x + body.shape[1]] = body
    whole_rgb[y:y + body.shape[0], x:x + body.shape[1]] = body_rgb
    worn = []                    # (the place it goes, its picture)
    for o in objects:
        details = table[2 + 11 * 142 + 41 * (o - 1):][:41]
        worn.append(next(((k, look(figure, struct.unpack_from('<H', details, at + 1)[0] - 1)) for k, at in enumerate(WEAR)
                          if details[at]), (255, None)))
    worn.append((0, look(figure, 37)))
    dead = bodies(figure)
    for o, (icon, icon_rgb) in zip(objects, small):
        if in_bag(table, o):     # (main.c shows it open in the same way, by its number + 128)
            assert o in BAGS, 'rules.c has those'
            a, rgb = np.zeros((192, 128), np.uint8), np.zeros((192, 128, 3))
            y, x = max(0, 20 - FIGURE[1] - icon.shape[0] // 2), 50 - icon.shape[1] // 2
            a[y:y + icon.shape[0], x:x + icon.shape[1]] = icon
            rgb[y:y + icon.shape[0], x:x + icon.shape[1]] = icon_rgb
            panel(a, rgb)
            dead[o + 128] = a, rgb
    more_colours(small * 4 + [(whole, whole_rgb)] + [*dead.values()] + [t[2:] for _, t in worn if t] + [p for f in pointers for p in f[::3]] * 4
                 + [weapon_frame(hnm, n) for hnm, rec, _, _ in arms.values() for _, kept, _, _ in swings(rec)[:2] for n in kept[2::4]]
                 + ([spell_picture(p[0], p[1] + p[2] * 2 // 3, SPELL_AHEAD // 3) for p in spells(game, gam) or ()] if BOOK in objects else []), colours)
    pieces = []
    words = [label(names[o - 1] if o <= len(names) else ' ', spr) for o in objects]     # (the last has none in the game)
    for (a, rgb), name in zip(small, words):
        a, rgb = a[:32, :64], rgb[:32, :64]
        icon = np.zeros((32, 64), np.uint8)
        y, x = (32 - a.shape[0]) // 2, (64 - a.shape[1]) // 2
        icon[y:y + a.shape[0], x:x + a.shape[1]] = eight_bits(a, rgb, colours)
        pieces.append(b''.join(packed((icon.tobytes() + name)[p:p + 256]) for p in range(0, 3072, 256)))
    ends, where = [3 * MAX_OBJECTS], [None] * len(pieces)    # none crosses from bank to bank: the largest first, where there is room
    for i in sorted(range(len(pieces)), key=lambda i: -len(pieces[i])):
        k = next((k for k, end in enumerate(ends) if end + len(pieces[i]) <= BANK), len(ends))
        ends += [0] * (k == len(ends))
        where[i] = k, ends[k]
        ends[k] += len(pieces[i])
    data = bytearray(BANK * len(ends))
    for i, (k, at) in enumerate(where):
        data[i], data[MAX_OBJECTS + i], data[2 * MAX_OBJECTS + i] = k, at & 255, 0xA0 + (at >> 8)
        data[k * BANK + at:k * BANK + at + len(pieces[i])] = pieces[i]
    data = data[:BANK * (len(ends) - 1) + ends[-1]]
    whole = eight_bits(whole, whole_rgb, colours)
    files = []
    for k, t in worn:
        if t:
            x, y, a, rgb = t
            x, y = x - FIGURE[0], y - FIGURE[1]
            assert 0 <= x and x + a.shape[1] <= 128 and 0 <= y and y + a.shape[0] <= 192
            t = bytes((x, y, a.shape[1], a.shape[0])) + eight_bits(a, rgb, colours).tobytes()
        files.append((k, t))
    sprites = lambda a: b''.join(a[y:y + 64, x:x + 64].tobytes() for y in (0, 64, 128) for x in (0, 64))
    return objects, bytes(data), sprites(whole), files, {who: sprites(eight_bits(*t, colours)) for who, t in dead.items()}


def led_cow(game):
    """(her picture as she walks beside you, its colours): None if it isn't there."""
    data = game.read(LED)
    if not data:
        return None
    hnm = cryo.Hnm(data)
    x, y, w, h, px = hnm.frame(0)
    a = np.zeros((H, W), np.uint8)
    a[y:y + h, x:x + w] = np.frombuffer(bytes(px), np.uint8).reshape(h, w)[:H - y, :W - x]
    hp = hnm.palette
    return a, {i: tuple(c)[:3] for i, c in (hp.items() if isinstance(hp, dict) else enumerate(hp))}


def whole(d):
    """A picture of the size of the view with this in it."""
    a = np.zeros((H, W), np.uint8)
    px = np.frombuffer(bytes(d['pixels']), np.uint8).reshape(d['h'], d['w'])
    part = a[d['y']:d['y'] + d['h'], d['x']:d['x'] + d['w']]
    part[:] = px[:part.shape[0], :part.shape[1]]
    return a


def obstacles(kfg, here, n, pal):
    """[(which obstacle of the game's, for which of its frames (1 << it), a whole picture, how much its colours count)]"""
    out = []
    sprites = kfg.block_sprites(n - 1)
    kinds = [cryo.hotspot_kind(h) for h in kfg.navigation()[n - 1]['hotspots']]
    for k in dict.fromkeys(p['entry'] for kind, p in kinds if kind == 'block'):      # in the order the game draws them
        if k not in sprites or not 0 < k <= len(blocks_of[here - 1]):
            continue
        frames = sprites[k]
        number = sum(map(len, blocks_of[:here - 1])) + k - 1
        if (here, k) == COW:     # one is all that is ever shown of her there
            frames = frames[:1]
        shown = [whole(f) if f else np.zeros((H, W), np.uint8) for f in frames]
        if (here, k) == PASTURE and shown:   # tied, she is as she was, but for a few colours nobody would tell apart
            loose, tied = (shown * 2)[:2]
            rgb = np.zeros((256, 3))
            for i, c in pal.items():
                rgb[i] = c
            differs = (tied > 0) & ((loose == 0) | (np.abs(rgb[tied] - rgb[loose]).max(2) > 24))
            out += [(number, 1 << 1 | 1 << 2, loose, 1), (number, 1 << 2, np.where(differs, tied, 0), 1)]
        else:
            # (where there are many a small one would get the scenery's colours, and a large one that isn't there would spoil those)
            many = len(blocks_of[here - 1]) > 2
            out += [(number, 1 << i, a, min(5, max(1, 6000 / max(1, (a > 0).sum()))) if many else 1) for i, a in enumerate(shown, 1)]
    if led and here in LED_IN:
        out.append((A_LED_ONE, 1 << 1, led[0], .5))
    return [t for t in out if t[2].any()]


def picture(kfg, n):
    """(colours 96-255, the picture with its overlays, the overlays with their depths scaled)."""
    pal, bg, overlays = kfg.view(n - 1)
    bg = bytearray(bg)
    _, scale = actors.read_paths(kfg)
    for o in overlays:
        o['depth'] = o['depth'] * 0x4000 // scale
    for o in sorted(overlays, key=lambda o: -o['depth']):
        for r in range(o['h']):
            for c in range(o['w']):
                v = o['pixels'][r * o['w'] + c]
                if v and o['y'] + r < H and o['x'] + c < W:
                    bg[(o['y'] + r) * W + o['x'] + c] = v
    return pal, bytes(bg), overlays


def mask(o):
    """(first column / 4, first row, bytes a row, rows): without its empty edges."""
    first, last = o['x'] // 4, min(W, o['x'] + o['w'] + 3) // 4
    rows = []
    for r in range(min(o['h'], H - o['y'])):
        row = bytearray()
        for g in range(first, last):
            b = 0
            for k in range(4):
                c = g * 4 + k - o['x']
                if not (0 <= c < o['w'] and o['pixels'][r * o['w'] + c]):
                    b |= 3 << 2 * k
            row.append(b)
        rows.append(bytes(row))
    y = o['y']
    blank = lambda row: all(b == 255 for b in row)
    while rows and blank(rows[0]):
        rows.pop(0)
        y += 1
    while rows and blank(rows[-1]):
        rows.pop()
    while rows and all(r[0] == 255 for r in rows):
        rows = [r[1:] for r in rows]
        first += 1
    while rows and all(r[-1] == 255 for r in rows):
        rows = [r[:-1] for r in rows]
    return first, y, len(rows[0]) if rows else 0, rows


def dog_paths(kfg):
    """[[(x, z)]]: the points of his paths, as the cameras have them."""
    paths, scale = actors.read_paths(kfg)
    return [[(scaled(p['x'], scale), scaled(p['z'], scale)) for p in path] for path in paths]


def dog_boxes(kfg, here, camera):
    """Where he may be on the screen: [(depth, x0, y0, x1, y1)]."""
    out = []
    trig = actors.trig_table()
    for k in DOG_PLACES[here]:
        path = dog_paths(kfg)[k]
        (x0, z0), (x1, z1) = path[0], path[-1]
        for i in range(41):
            lateral, depth = actors.to_camera(trig, camera, x0 + (x1 - x0) * i // 40, z0 + (z1 - z0) * i // 40)
            if 50 < depth <= FAR:
                x, y, w, h = actors.project(lateral, depth, DOG_HEIGHT, camera[2], *(DOG_STANDS if len(path) == 1 else DOG_WALKS))
                out.append((depth, x, y, x + w, y + h))
    return out


def farmer_boxes(kfg, here, camera):
    """The same for him, in the two places where he stands, and round the second where he may step."""
    trig, (first, second) = actors.trig_table(), [path[0] for path in dog_paths(kfg)[:2]]
    _, scale = actors.read_paths(kfg)
    x, z = min(((x, z) for x, z, _, _ in actors.cameras(kfg, scale)), key=lambda c: abs(c[0] - second[0]) + abs(c[1] - second[1]))
    sx, sz = 1 if second[0] > x else -1, 1 if second[1] > z else -1
    spots = [first, second] + [(x + sx * (PACE_X[0] + (PACE_X[1] - PACE_X[0]) * i // 4), z + sz * (PACE_Z[0] + (PACE_Z[1] - PACE_Z[0]) * k // 4))
                               for i in range(5) for k in range(5)]
    return [(d, x, y, x + w, y + h) for spot in spots for l, d in [actors.to_camera(trig, camera, *spot)] if 50 < d <= FAR
            for x, y, w, h in [actors.project(l, d, HEIGHT, camera[2], *STANDS)]]


def exits(places, doors, here, n):
    """From view n of place `here`, left, right, ahead and behind: (view, film) with a view as place * 256 +
    its number, or a door as BY_DOOR has it (0: none, or somewhere else). A door is a way ahead where there is no other, and so is a lever."""
    out = []
    found = ways(places, doors, here, n)
    for cursor in EXITS:
        out.append(next(((to, film) for k in ((3, 6) if cursor == 3 else (cursor,)) for c, _, to, film in found if c == k), (0, 0)))
    return out


def bridge(places, location, view=0):
    """The view that a way to that one leads to, of a place that isn't here (0: none)."""
    place, view = BRIDGES.get((location, view), BRIDGES.get(location, (0, 0)))
    return place << 8 | view if place in places else 0


def ways(places, doors, here, n):
    """All the ways from view n of `here`, in the order the game looks for them under the mouse: (cursor, (x, y, w, h),
    view, film)."""
    out = []
    spots = [(h['cursor'],) + cryo.hotspot_kind(h) for h in places[here].navigation()[n - 1]['hotspots']]
    boxes = [(h['x'], h['y'], h['w'], h['h']) for h in places[here].navigation()[n - 1]['hotspots']]
    for (c, kind, p), box in zip(spots, boxes):
        if kind == 'door':
            _, _, _, view, location, film = doors[here - 1][p['door'] - 1]
            if location in places:
                out.append((c, box, BY_DOOR | door_number(doors, here, p['door']), film))
            elif bridge(places, location, view):
                out.append((c, box, bridge(places, location, view), film))
    for (c, kind, p), box in zip(spots, boxes):
        location = p.get('location') or here
        if location != here and location in (READING, MAP, TELEPORT):
            continue             # (left over in four views: you would never get out)
        if kind == 'move' and location in places:
            out.append((c, box, location << 8 | p['view'], p['animation']))
        elif kind == 'move' and bridge(places, location, p['view']):
            out.append((c, box, bridge(places, location, p['view']), 0))
    return [w for w in out if w[0] in SPOTS]


def door_number(doors, here, k):
    """Door k of `here`, among all the game's from 0."""
    return sum(map(len, doors[:here - 1])) + k - 1


def vera(colours):
    out = bytearray()
    for r, g, b in colours:
        r, g, b = (min(15, (v + 8) // 17) for v in (r, g, b))
        out += bytes((g << 4 | b, r))
    return bytes(out)


led = None


def open_places(data, door_table, block_table, vid_table, object_list, cow):
    global places, doors, blocks_of, vids_of, objects, led, LED_ITEM
    ignore_stop()
    led, LED_ITEM = cow
    doors, blocks_of, vids_of, objects = door_table, block_table, vid_table, object_list
    places = {i: cryo.Kfg(d) for i, d in data.items()}


def compact(scripts):
    """A COND.* file's scripts, a list of bytes: for each rule how long it is, then its condition and its actions, each a
    byte with 64 x how many more there are, and those; and at the end a 0."""
    out = []
    for script in scripts:
        data = b''
        for rule in script:
            ops = b''
            for op, args in [rule['cond'], *rule['actions']]:
                args = [min(a, 255) for a in args[:3]]       # (the one that is more gives back all your life)
                ops += bytes([op | len(args) << 6, *args])
            data += bytes([len(ops)]) + ops
        out.append(data + b'\0')
    return out


def scripts(game, name):
    """A COND.* file's, with where they send you as BRIDGES has it."""
    there = [i for i, n in PLACES.items() if game.read(n + '.KFG')]
    all_of = cond.parse_file(game.read(name))
    for rule in (r for script in all_of for r in script):
        rule['actions'] = [(op, divmod(bridge(there, *args), 256)) if op == 11 and args[0] not in there and bridge(there, *args) else (op, args)
                           for op, args in rule['actions']]
    return all_of


def pack_scripts(game):
    """COND.BIN, for a bank: where each file's table is, those (where each script is), and the scripts. None: some are missing."""
    if None in [game.read(n) for n in SCRIPTS]:
        return None
    files = [compact(scripts(game, n)) for n in SCRIPTS]
    at = 0xA000 + 2 * len(files)
    tables, where, data = b'', [], b''
    first = at + 2 * sum(map(len, files))
    for f in files:
        where.append(at + len(tables))
        for script in f:
            tables += struct.pack('<H', first + len(data))
            data += script
    out = struct.pack(f'<{len(where)}H', *where) + tables + data
    assert len(out) <= BANK
    return out


def played(game, doors, blocks, vids, objects, places):
    """({the films that the scripts of these places show}, {the views they send you to}, {who talks: his lines}, {place: those who talk there})."""
    table, mon, inv = game.read('VARIABLE.OBJ'), game.read('VARIABLE.MON'), game.read('VARIABLE.INV')
    word = lambda d, at: struct.unpack_from('<H', d, at)[0]
    man = game.read('VARIABLE.MAN') or b''
    used = {'COND.MAN': [(word(man, 2 + 8 * i + 6), 0) for i in range(9) if BOOK in objects and len(man) >= 74],
            'COND.POR': [(r[1], p) for p in places for r in doors[p - 1]], 'COND.BLK': [(r[1], p) for p in places for r in blocks[p - 1]],
            'COND.VID': [(r[1], p) for p in places for r in vids[p - 1]], 'COND.OBJ': [(table[2 + 11 * (o - 1) + 7], 0) for o in objects],
            'COND.INV': [(word(inv, 2 + 2 * p), p) for p in places if p < 124]}
    used.update({n: [(word(mon, 2 + 45 * (p - 1) + at), p) for p in places]
                 for n, at in (('CONDCLIC.MON', 0x0F), ('CONDHIT.MON', 0x25), ('CONDDEAD.MON', 0x29), ('CONDTAPE.MON', 0x23))})
    out, views, said, talkers = set(), set(), {}, {}
    for name, numbers in used.items():
        all_of = scripts(game, name)
        for n, here in set(numbers):
            for rule in all_of[n - 1] if 0 < n <= len(all_of) else ():
                if (rule['cond'][0] != 1 or rule['cond'][1][0] in (0, *objects)) and (rule['cond'][0] != 11 or rule['cond'][1][0] in places):
                    out |= {args[0] for op, args in rule['actions'] if op == 5}
                    out |= {args[0] + n for op, args in rule['actions'] if op == 28 for n in range(5)}      # (any of them)
                    views |= {args[0] << 8 | args[1] for op, args in rule['actions'] if op == 11 and args[0] in places and args[1]}
                    if rule['cond'][0] == 11:        # (the same view of another place)
                        views |= {args[0] << 8 | rule['cond'][1][1] for op, args in rule['actions'] if op == 11 and args[0] in places and not args[1]}
                    if name == 'COND.INV':           # (from wherever you do it: to the same view, when you get small and large again)
                        views |= {args[0] << 8 | n for op, args in rule['actions'] if op == 11 and args[0] in places and args[0] != here and not args[1]
                                  for n in range(1, len(cryo.Kfg(places[args[0]]).nodes) + 1)}
                    views |= {here << 8 | args[1] for op, args in rule['actions'] if op == 37 and here and args[1]}
                    who = 0
                    for op, args in rule['actions']:
                        if op == 20:
                            who = args[0]
                        elif op == 21 and who:
                            said.setdefault(who, set()).add(args[0])
                            if name == 'CONDCLIC.MON':
                                talkers.setdefault(here, dict())[who] = 1
                    for op, _ in rule['actions']:
                        if op == 51:             # the trial
                            out |= {LOST_FILM, END_FILM, LAST_FILM}
                            for who, lines in TRIAL.items():
                                said.setdefault(who, set()).update(lines)
                        elif op == 54:           # two who both answer
                            for who in (23, 24):
                                said.setdefault(who, set()).update((5, 6))
    if BOOK in objects and READING in places:
        views |= {READING << 8 | n for n in range(1, 9)}
    views |= {i << 8 | n for i in (MAP, TELEPORT) if i in places for n in range(1, 9)}
    return out, views, said, talkers


def pack_world(game, doors, blocks, vids, objects, complete):
    """WORLD.BIN: main.c's World, as the game begins."""
    table, mon, inv = game.read('VARIABLE.OBJ'), game.read('VARIABLE.MON'), game.read('VARIABLE.INV')
    if None in (table, mon, inv):
        return None
    word = lambda d, at: struct.unpack_from('<H', d, at)[0]

    def fill(data, size):
        assert len(data) <= size
        return bytes(data).ljust(size, b'\0')

    def base(table):
        return fill([0] + [sum(map(len, table[:i])) for i in range(len(table))], 125)
    all_doors, all_blocks, all_vids = [sum(t, []) for t in (doors, blocks, vids)]
    people = [mon[2 + 45 * i:][:45] for i in range(word(mon, 0))]
    here = [i for i, m in enumerate(people) if m[0]]
    script = lambda at: fill([word(people[i], at) for i in here], CHARACTERS)
    out = base(doors) + base(blocks) + base(vids)
    out += fill([NOBODY] + [here.index(i) if i in here else NOBODY for i in range(len(people))], 125)
    out += fill([v for i, n in enumerate(struct.unpack_from('<124H', inv, 2)) if 0 < n <= SELF_SCRIPTS for v in (i, n)], 2 * SELF_SCRIPTS)
    out += fill(b''.join(struct.pack('<BBH', d[1], d[5], d[4] << 8 | d[3]) for d in all_doors), 4 * 124)
    out += fill([b[1] for b in all_blocks], 76) + fill([v[1] for v in all_vids], 92)
    out += fill([table[2 + 11 * i + 7] for i in range(142)], 142)
    out += script(0x0F) + script(0x25) + script(0x29) + script(0x23) + fill(objects, MAX_OBJECTS)
    out += bytes(2 + SAVED)
    states = bytearray(d[0] for d in all_doors)
    if not complete:
        states[door_number(doors, *CABIN)] = 0
    out += bytes(84) + struct.pack('<HHB', 128, 0, 0)
    out += fill(states, 124) + fill([b[4] if b[0] else 0 for b in all_blocks], 76) + fill([v[0] for v in all_vids], 92)
    out += fill([table[2 + 11 * i] for i in range(142)], 142)
    out += fill(b''.join(bytes([m[0], m[0x2B] & 1, 0, 0, 0, m[0x11]]) + bytes(5) + m[0x1F:0x23] for m in (people[i] for i in here)), 15 * CHARACTERS)
    assert len(out) <= 0xC000 - WORLD_AT, 'it is behind RULES.BIN'
    return out


def corners(x, y, w, h):
    """A box as main.c's Spot and Thing have it: left / 2, top, right / 2, bottom, all in it."""
    return x // 2, min(y, 199), min(x + max(w, 1) - 1, 319) // 2, min(y + max(h, 1) - 1, 199)


def rectangles(a, most):
    """What picture `a` has something in, as one rectangle of tiles or, if that leaves out enough that is empty, two."""
    full = (a.reshape(H // 8, 8, W // 8, 8) > 0).any((1, 3))

    def around(t, r, c):
        rows, cols = np.flatnonzero(t.any(1)), np.flatnonzero(t.any(0))
        return int(r + rows[0]), int(r + rows[-1] + 1), int(c + cols[0]), int(c + cols[-1] + 1)

    def size(boxes):
        return sum((r1 - r0) * (c1 - c0) for r0, r1, c0, c1 in boxes)
    one = [around(full, 0, 0)]
    r0, r1, c0, c1 = one[0]
    two = [[around(full[:r], 0, 0), around(full[r:], r, 0)] for r in range(r0 + 1, r1) if full[:r].any() and full[r:].any()]
    two += [[around(full[:, :c], 0, 0), around(full[:, c:], 0, c)] for c in range(c0 + 1, c1) if full[:, c0:c].any() and full[:, c:].any()]
    best = min(two, key=size, default=one) if most > 1 else one
    return best if size(best) < size(one) - 32 else one


@functools.cache
def on_ground(here):
    """Where he can get to in a place, from the points of his round (and of what he turns into): (x, z) of every fourth cell."""
    kfg = places[here]
    paths, scale = actors.read_paths(kfg)
    bounds, walls = [kfg.d[kfg.globals[k] + 4:][:cryo.u32(kfg.d, kfg.globals[k])] for k in (0, 2)]
    x0, x1, z0, z1 = [scaled(v, scale) for v in struct.unpack_from('<4h', bounds, 2)]
    w, h = max(1, (x1 - x0 & 0xFFFF) // 320), max(1, (z1 - z0 & 0xFFFF) // 200)
    free = np.unpackbits(np.frombuffer(walls[:8000], np.uint8)).reshape(200, 320) == 0
    seen = np.zeros_like(free)
    for path in paths:
        for p in path:
            row, col = 200 - abs(scaled(p['z'], scale) - z0) // h, abs(scaled(p['x'], scale) - x0) // w
            seen[max(0, row - 1):row + 2, max(0, col - 1):col + 2] = True
    while True:                  # (spreads till it does no more)
        more = seen.copy()
        more[1:] |= seen[:-1]
        more[:-1] |= seen[1:]
        more[:, 1:] |= seen[:, :-1]
        more[:, :-1] |= seen[:, 1:]
        more &= free | seen
        if (more == seen).all():
            break
        seen = more
    rows, cols = np.nonzero(seen)
    return np.stack([x0 + cols * w, z0 + (200 - rows) * h])[:, ::4]


def may_hide(o, ground, camera):
    """Can someone there be behind overlay `o`?"""
    x, z, _, facing = camera
    dx, dz = ground[0] - x, ground[1] - z
    sine, cosine = np.sin(facing * np.pi / 4), np.cos(facing * np.pi / 4)
    depth, lateral = (dx * sine + dz * cosine) / 4, (dx * cosine - dz * sine) / 4
    behind = (depth >= o['depth']) & (depth <= FAR)
    at, half = W // 2 + actors.FOCAL * lateral[behind] / depth[behind], actors.FOCAL * 75 / depth[behind]
    return bool(((at + half > o['x']) & (at - half < o['x'] + o['w'])).any())


def within(o, eye, here):
    """The rows of an overlay where someone behind it can be, wherever that is: None if there are none."""
    tall = (HEIGHTS[here]) - 200 + eye
    top = 100 + min(tall * actors.FOCAL // d for d in (max(o['depth'], 1), FAR))
    end = 100 + max((tall + 200) * actors.FOCAL // d for d in (max(o['depth'], 1), FAR)) + 1
    first, last = max(top - o['y'], 0), min(end - o['y'], o['h'])
    return dict(o, y=o['y'] + first, h=last - first, pixels=o['pixels'][first * o['w']:last * o['w']]) if first < last else None


def fewer(overlays, most):
    """At most so many, in the order of their depths: those that are nearly as far off as the next, and beside it, become one with it."""
    def together(a, b):
        x, y = min(a['x'], b['x']), min(a['y'], b['y'])
        return x, y, max(a['x'] + a['w'], b['x'] + b['w']) - x, max(a['y'] + a['h'], b['y'] + b['h']) - y

    def cost(a, b):
        _, _, w, h = together(a, b)
        return (b['depth'] - a['depth']) / b['depth'] * 20000 + w * h - a['w'] * a['h'] - b['w'] * b['h']
    out = list(overlays)
    while len(out) > most:
        i = min(range(len(out) - 1), key=lambda i: cost(out[i], out[i + 1]))
        a, b = out[i:i + 2]
        x, y, w, h = together(a, b)
        px = np.zeros((h, w), np.uint8)
        for o in (a, b):
            part = px[o['y'] - y:, o['x'] - x:][:o['h'], :o['w']]
            part[:] |= np.frombuffer(bytes(o['pixels']), np.uint8).reshape(o['h'], o['w'])
        out[i:i + 2] = [dict(b, x=x, y=y, w=w, h=h, pixels=px.tobytes())]
    return out


def view_file(view):
    here, n = view >> 8, view & 255
    kfg = places[here]
    pal, bg, overlays = picture(kfg, n)
    _, scale = actors.read_paths(kfg)
    x, z, height, facing = actors.cameras(kfg, scale)[n - 1]
    x, z = [(v + 0x8000 & 0xFFFF) - 0x8000 for v in (x, z)]      # (as scaled() has it)
    if here in PATROLS:          # he may be anywhere
        pass
    elif here in FOES:           # only what he can be behind
        boxes = (dog_boxes if here in DOG_PLACES else farmer_boxes)(kfg, here, (x, z, height, facing))
        overlays = [o for o in overlays if any(o['depth'] <= d and o['x'] < x1 and o['x'] + o['w'] > x0 and
                                               o['y'] < y1 and o['y'] + o['h'] > y0 for d, x0, y0, x1, y1 in boxes)]
    else:                        # there is nobody to hide
        overlays = []
    overlays = sorted((o for o in overlays if o['depth'] <= FAR), key=lambda o: o['depth'])
    if len(overlays) >= MAX_ITEMS:
        overlays = [o for o in overlays if may_hide(o, on_ground(here), (x, z, height, facing))]
    there = obstacles(kfg, here, n, pal)
    then = next((t for t in there if here == EAGLE[0] and t[1] == 1 << 2), None)
    first = next((t for t in there if then and t[0] == then[0] and t is not then), None)
    if first:
        a, b, empty = first[2], then[2], np.frombuffer(bg, np.uint8).reshape(H, W)
        bg = np.where(a > 0, a, empty).astype(np.uint8).tobytes()
        there = [then[:2] + (np.where(b > 0, b, np.where(a > 0, empty, 0)).astype(np.uint8), then[3]) if t is then else t for t in there if t is not first]
    room = min(MASK_ROOM, (VIEW_BANKS - PICTURE) * BANK - sum(((r1 - r0) * (c1 - c0) + 1) * 32 for _, _, a, _ in there
                                                              for r0, r1, c0, c1 in rectangles(a, 2 if len(there) <= 3 else 1)))
    for most in range(MAX_ITEMS - 1, 0, -2):     # (where two banks meet one becomes two)
        items, masks = [], bytearray(MASKS)
        for o in fewer(overlays, most):
            first, y, stride, rows = mask(o)
            while rows:              # none crosses from bank to bank
                at = len(masks) % BANK
                fit = (BANK - at) // stride
                if fit == 0:
                    masks += bytes(BANK - at)
                    continue
                part, rows = rows[:fit], rows[fit:]
                items.append(struct.pack('<BBBBHHBB', first, y, stride, len(part), o['depth'], 0xA000 + at,
                                         PICTURE + len(masks) // BANK, 0))
                masks += b''.join(part)
                y += len(part)
        if len(items) < MAX_ITEMS and len(masks) <= room:
            break
        if len(masks) > room and here in HEIGHTS:
            overlays = [t for o in overlays for t in [within(o, height, here)] if t]
    assert len(items) < MAX_ITEMS
    items.insert(0, LED_ITEM[:-1] + bytes([flight(kfg, (x, z, height, facing))]))
    lying, pictures, things = [], [], []
    boxes = {p['object']: (h['x'], h['y'], h['w'], h['h']) for h in kfg.navigation()[n - 1]['hotspots']
             for kind, p in [cryo.hotspot_kind(h)] if kind == 'object'}
    for o, d in kfg.object_sprites(n - 1).items():
        if o in objects:
            boxes.setdefault(o, (d['x'], d['y'], d['w'], d['h']))
            a = whole(d)
            if a.any():
                lying.append(objects.index(o))
                pictures.append(a)
    if led:
        pal = {**led[1], **pal}
    picture_tiles, group, palettes, drawn = pack_picture(bg, pal, [(a, 1) for a in pictures] + [t[2:] for t in there], here in DARK)
    for k, a, tiles in zip(lying, pictures, drawn):
        rows, cols = np.flatnonzero(a.any(1)), np.flatnonzero(a.any(0))
        r0, r1, c0, c1 = rows[0] // 8, rows[-1] // 8 + 1, cols[0] // 8, cols[-1] // 8 + 1
        piece = tiles.reshape(25, 40, 32)[r0:r1, c0:c1].tobytes()
        masks += bytes(-len(masks) % 32)         # (it may go on in the next bank: fx.s's Stamp)
        at = len(masks)
        masks += piece
        # one of a few pixels is too far off to take: the PC's mouse would have to be right on them
        near = cols[-1] - cols[0] >= 4 and (a > 0).sum() >= 14      # (the skull's stone in 19 is 5 x 5)
        things.append(struct.pack('<BBBBBBBBH', objects[k], (cols[0] + cols[-1]) // 4 if near else 255, rows[0], c0, r0, c1 - c0, r1 - r0,
                                  PICTURE + at // BANK, 0xA000 + at % BANK) + bytes(corners(*boxes[objects[k]])) + b'\0')
    assert len(things) <= MAX_THINGS
    patches = []
    for (number, when, a, _), tiles in zip(there, drawn[len(pictures):]):
        for r0, r1, c0, c1 in rectangles(a, 2 if len(there) <= 3 else 1):
            masks += bytes(-len(masks) % 32)
            patches.append(struct.pack('<BBBBBBBH', number, when, c0, r0, c1 - c0, r1 - r0, PICTURE + len(masks) // BANK, 0xA000 + len(masks) % BANK))
            masks += tiles.reshape(25, 40, 32)[r0:r1, c0:c1].tobytes()
    assert len(patches) <= MAX_PATCHES
    four, found = exits(places, doors, here, n), ways(places, doors, here, n)
    uses = []                    # what has a script
    for h in kfg.navigation()[n - 1]['hotspots']:
        kind, p = cryo.hotspot_kind(h)
        table, code = {'video': (vids_of, A_VID), 'block': (blocks_of, A_BLOCK)}.get(kind, (None, 0))
        if table and 0 < p['entry'] <= len(table[here - 1]) and table[here - 1][p['entry'] - 1][1]:
            uses.append(struct.pack('<BBBBBBH', TALK if h['cursor'] == 1 else USE, *corners(h['x'], h['y'], h['w'], h['h']), 0, code | door_number(table, here, p['entry'])))
    assert len(uses) + len(found) <= MAX_SPOTS
    spots = b''.join(uses) + b''.join(struct.pack('<BBBBBBH', SPOTS[c], *corners(*box), film, to) for c, box, to, film in found)
    record = struct.pack('<hhhB4H4BB', x, z, height, facing, *(w[0] for w in four), *(w[1] for w in four), len(uses) + len(found)) \
        + spots.ljust(8 * MAX_SPOTS, b'\0') + bytes([len(things)]) + b''.join(things).ljust(15 * MAX_THINGS, b'\0') \
        + bytes([len(patches)]) + b''.join(patches).ljust(9 * MAX_PATCHES, b'\0') + bytes([len(items)]) + b''.join(items)
    assert len(record) <= 0x300
    tmap = bytes((FIRST_PALETTE + g) << 4 | i >> 8 for i, g in enumerate(group))
    masks[:MASKS] = (tmap.ljust(0x400, b'\0') + vera(sum(palettes, []))).ljust(0x600, b'\0') + record.ljust(0x300, b'\0')
    return picture_tiles.ljust(PICTURE * BANK, b'\0') + masks


def reachable(places, doors, sent):
    """([views], {films on the way}); sent: where scripts take you."""
    all_doors = sum(doors, [])
    seen = {FARM << 8 | START, *sent}
    todo, films = [*seen], set()
    while todo:
        at = todo.pop()
        for _, _, to, film in ways(places, doors, at >> 8, at & 255):
            if to & BY_DOOR:
                _, _, _, view, location, _ = all_doors[to & 255]
                to = location << 8 | view
            films.add(film)
            if to not in seen:
                seen.add(to)
                todo.append(to)
    return sorted(seen), sorted(films - {0})


def font():
    """8x8 4-bpp sprites, white with a black edge: 0-9, then F P S, T A L K, E, an arrow down, G I V, U."""
    rows = ['0e1b1b1b1b1b0e', '0c1c0c0c0c0c1e', '0e1b03060c181f', '0e1b030e031b0e', '060e161b1f0606',
            '1f181e03031b0e', '0e181e1b1b1b0e', '1f03060c0c0c0c', '0e1b1b0e1b1b0e', '0e1b1b0f03030e',
            '1f18181e181818', '1e1b1b1e181818', '0f18180e03031e',
            '1f0e0e0e0e0e0e', '0e1b1b1f1b1b1b', '1818181818181f', '1b1b1e1c1e1b1b',
            '1f18181e18181f', '0404041f0e0400',
            '0f18181b1b1b0f', '1e0c0c0c0c0c1e', '1b1b1b1b1b0e04',
            '1b1b1b1b1b1b0e']
    return b''.join(map(glyph, rows))


def loading():
    """The letters of LOADING that font() lacks: D and N."""
    return glyph('1e1b1b1b1b1b1e') + glyph('1b1b1f1f1f1b1b')


def glyph(g):
    b = bytes.fromhex(g)
    on = {(c + 1, r) for r in range(7) for c in range(5) if b[r] >> (4 - c) & 1}
    edge = {(x + dx, y + dy) for x, y in on for dx in (-1, 0, 1) for dy in (-1, 0, 1)}
    px = [1 if (x, y) in on else 2 if (x, y) in edge else 0 for y in range(8) for x in range(8)]
    return bytes(px[i] << 4 | px[i + 1] for i in range(0, 64, 2))


def cast(sets, table):
    """main.c's Cast: how to draw someone's frames, of (bank, page, x, y, width, height)."""
    assert len(table) <= MAX_FRAMES
    return bytes(sum(sets, [])) + b''.join(bytes(t[i] for t in table).ljust(MAX_FRAMES, b'\0') for i in range(6))


def scene(**n):
    """SCENE.BIN: main.c's `scene`, in its order."""
    out = bytearray(b'DL' + struct.pack('<H', VERSION))
    b = lambda *names: out.extend(bytes(n[k] for k in names))
    h = lambda *names: out.extend(b''.join(struct.pack('<H', n[k] & 0xFFFF) for k in names))

    def array(kind, values, size):
        assert len(values) <= size
        out.extend(b''.join(struct.pack(kind, v) for v in [*values] + [0] * (size - len(values))))
    b('frames', 'speed', 'height', 'start', 'slot_bank', 'slot_banks', 'slots', 'sound_bank', 'loop_bank', 'film_bank', 'head_bank', 'voice_bank')
    b('dog_slots', 'dog_speed', 'dog_height')
    h('dog_reach')
    array('<h', n['dog_points'], 12)
    b('code_bank', 'arms_bank', 'foe_bank', 'foe_room', 'foe_jump')
    b('objects', 'object_bank', 'cursor_bank', 'led_bank')
    array('<B', n['cursor_first'], 8)
    array('<B', n['cursor_count'], 8)
    b('steps')
    for name in ('step_frame', 'step_banks', 'step_pages', 'step_size'):
        array('<B', n[name], 4)
    array('<h', n['homes'], 4)
    return bytes(out) + cast(n['sets'], n['table'])


def open_game(*paths):
    global GAME
    ignore_stop()
    GAME = Game(*paths)


def with_game(what, *args):
    """What the function of that name makes, in a process of its own; and what it said of missing files."""
    before = len(GAME.missing)
    return globals()[what](GAME, *args), GAME.missing[before:]


def without_game(what, *args):
    return globals()[what](*args), []


# Where each file goes, by the letters it starts with; else to SYSTEM.
FOLDERS = dict(FILM='FILMS', FIL='FILMS', LOOP='SOUNDS', BARE='SOUNDS', BTN='MENU', HEAD='PEOPLE', DOG='PEOPLE', FOE='PEOPLE', BODY='PEOPLE', T='SPEECH', WORN='THINGS', ARMS='THINGS')


def folder(name):
    return FOLDERS.get(name.split('.')[0].rstrip('0123456789S' if name[0] == 'T' else '0123456789'), 'SYSTEM')


def menus(game, spr, write):
    """The menu's picture and buttons, and the few words there are."""
    names, menu = game.read('SMALLENG.BIN'), game.read('MENU0001.HNM')
    if spr:
        write('MENU.BIN', b''.join(label(t, spr) for t in MENU))
    if spr and names:            # LIFE, MANA, WISDOM and VIOLENCE, 64 x 16 each, a gauge's frame and the balance's
        gauge, balance = np.zeros((72, 16), np.uint8), np.zeros((16, 192), np.uint8)
        gauge[:66, :14] = balance[:14, :129] = 2
        gauge[1:65, 1:13] = balance[1:13, 1:128] = 0
        write('STATS.BIN', b''.join(label(t, spr)[:512] for t in save.strings(names)[:4]) + nibbles(gauge).tobytes()
              + b''.join(nibbles(balance[:, x:x + 64]).tobytes() for x in (0, 64, 128)))
    if spr and menu:
        back, buttons = menu_picture(cryo.Hnm(menu), spr)
        write('PLACES/000/V001.BIN', back)
        for b, data in buttons.items():
            write(f'BTN{b:03}.BIN', data)


NO_PROGRAM = 'The program (LORE.PRG and six .BIN files) is not beside convert.py. Unpack the whole kit again, or make it with cc65 ("make").'


def put_program(out):
    """False: it isn't here."""
    program = [os.path.join(HERE, n) for n in ('LORE.PRG', 'FIGHT.BIN', 'RULES.BIN', 'SEEN.BIN', 'OVER.BIN', 'OLD.BIN', 'TITLE.BIN')]
    if all(map(os.path.exists, program)):
        if os.path.abspath(out) != HERE:
            shutil.copy(program[0], out)
        for name in program[1:]:
            shutil.copy(name, os.path.join(out, 'SYSTEM'))
        return True
    return False


def only_menus(game, out):
    """--menu: what a new version of the program needs that is quickly made, in a folder that has all the rest."""
    try:
        with open(os.path.join(out, 'SYSTEM', 'SCENE.BIN'), 'rb') as f:
            version = f.read(4)
    except OSError:
        sys.exit(f'{os.path.abspath(out)} has nothing converted yet: leave --menu out.')
    if version != b'DL' + struct.pack('<H', VERSION):
        sys.exit(f'What is in {os.path.abspath(out)} is of an earlier version, and has to be made again: leave --menu out.')
    if not (game.read('MENU0001.HNM') and game.read('FONT.SPR') and game.read('SMALLENG.BIN')):
        sys.exit("The menu's files are not there: it takes Dragon Lore's first CD.")
    for name in ('MENU', os.path.join('PLACES', '000')):
        os.makedirs(os.path.join(out, name), exist_ok=True)
    menus(game, cryo.Spr(game.read('FONT.SPR')), writer(out))
    if not put_program(out):
        sys.exit(NO_PROGRAM)
    print(f'Done. In {os.path.abspath(out)} these are new; copy them over those on the card:\n  LORE.PRG, SYSTEM, MENU, PLACES/000')


def missing_note(missing, castle):
    """What to say of the files that weren't there, or None."""
    names = list(PLACES.values())
    second = () if castle else {n + '.KFG' for n in names[names.index('BASR'):names.index('TRAT') + 1]}      # (what is on the second CD)
    missing = [n for n in missing if n not in NEVER_THERE and n not in second]
    if not missing:
        return None
    text = f"{len(missing)} of the game's files are missing, and what needs them was left out"
    text += ':' if castle else ' (some of them may be on the second CD):'
    more = f' and {len(missing) - 12} more (--details names them all)' if len(missing) > 12 else ''
    return text + ' ' + ', '.join(missing[:12]) + more


def size_of(out):
    """What was made there takes, in bytes."""
    return sum(os.path.getsize(os.path.join(at, name)) for part in {*FOLDERS.values(), 'SYSTEM', 'PLACES'}
               for at, _, names in os.walk(os.path.join(out, part)) for name in names)


def writer(out):
    def write(name, data):
        with open(os.path.join(out, name if '/' in name else os.path.join(folder(name), name)), 'wb') as f:
            f.write(data)
    return write


def main():
    args, second = sys.argv[1:], []
    if '--cd2' in args[:-1]:
        at = args.index('--cd2')
        second = [args[at + 1]]
        del args[at:at + 2]
    quick = '--menu' in args
    if quick:
        args.remove('--menu')
    if '--details' in args:
        args.remove('--details')
        os.environ[DETAILS] = '1'
    if len(args) not in (1, 2) or args[0].startswith('-') or args[-1].startswith('-'):
        sys.exit(__doc__.split('\n\nBoth ')[0])
    out = args[1] if len(args) > 1 else os.path.join(HERE, 'build')
    game = None
    for path in args[:1] + second:           # (each by itself first, to say which it is that can't be read)
        try:
            game = Game(path)
        except OSError as e:
            sys.exit(f'{path}: {e.strerror or e}')
    if quick:
        return only_menus(game, out)
    if second:
        if game.find('GRAN.KFG') is None:
            sys.exit(f"{second[0]} doesn't look like Dragon Lore's second CD: it should have the file DRAGON2.")
        game = Game(args[0], second[0])
    kfgs = [game.read(n + '.KFG') for n in PLACES.values()]
    hnm, gam, por = [game.read(n) for n in ('MO\\FARM0001.HNM', 'TMP.GAM', 'VARIABLE.POR')]
    if not (kfgs[0] and hnm and gam and por):
        sys.exit("That doesn't look like Dragon Lore's first CD: it should have the file DRAGON1.")
    needed = [n for n in (*SCRIPTS, 'VARIABLE.BLK', 'VARIABLE.VID', 'VARIABLE.INV') if not game.read(n)]
    if needed:
        sys.exit('These files of the game are missing, and there is no game without them: ' + ', '.join(needed))
    gam = world.parse(gam)
    kfgs = {i: d for i, d in zip(PLACES, kfgs) if d}
    for i in kfgs:
        os.makedirs(os.path.join(out, 'PLACES', f'{i:03}'), exist_ok=True)
    for name in {*FOLDERS.values(), 'SYSTEM', os.path.join('PLACES', '000')}:
        os.makedirs(os.path.join(out, name), exist_ok=True)

    write = writer(out)
    if os.path.exists(os.path.join(out, 'SYSTEM', 'SCENE.BIN')):
        os.remove(os.path.join(out, 'SYSTEM', 'SCENE.BIN'))  # (it is written last: without it neither the program nor --menu takes this for complete)
    room, have = shutil.disk_usage(out).free, size_of(out)
    if room + have < (ROOM if HALL in kfgs else ROOM * 3 // 5):
        sys.exit(f'There is not enough room in {os.path.abspath(out)}: it takes about {ROOM // 10 ** 6} MB, and {(room + have) // 10 ** 6} MB are free.')
    progress = Progress(9)
    stop_on_ctrl_c(progress, os.path.abspath(out))
    print('Dragon Lore for the Commander X16')
    print('  from', args[0], *(['and', second[0]] if second else []))
    print('  to  ', os.path.abspath(out))
    if HALL not in kfgs:
        print('  without the castle, which is on the second CD (--cd2 and where that is)')
    print('The locations, at the end, take by far the longest. Ctrl+C stops it.\n')
    place_names = dict(zip(PLACES, PLACE_NAMES))
    progress.step('Reading the game')
    frames, count, colours = character(hnm, gam)
    opened = {i: cryo.Kfg(d) for i, d in kfgs.items()}
    objects = lying(game, opened)
    arms = weapons(game, gam, objects) if objects else {}
    order = arrange(colours, arms).astype(np.uint8)
    frames = [f[:4] + (order[np.frombuffer(bytes(f[4]), np.uint8)].tobytes(),) for f in frames]
    colours = [colours[k] for k in np.argsort(order, kind='stable')]
    farmer, sets = pack_character(frames, colours)
    write('FONT.BIN', font())
    write('WAIT.BIN', loading())
    progress.done(f'{len(kfgs)} locations, {len(objects)} objects')
    progress.step('Sounds and music')
    sound, steps = pack_sound(game, gam)
    write('SOUND.BIN', sound)
    for k, i in enumerate(kfgs, 1):
        whole, bare = map(signed, background(game, i))
        write(f'LOOP{i:03}.BIN', whole)
        if bare != whole:
            write(f'BARE{i:03}.BIN', bare)
        progress.show(k, len(kfgs), place_names[i])
    progress.done(f'for {len(kfgs)} locations')
    progress.step('Objects and menus')
    pointers = cursors(game)
    objects, object_data, figure, worn, dead = pack_objects(game, gam, opened, colours, pointers, arms)
    cursor_data, cursor_first, cursor_count = pack_cursors(pointers, colours)
    cow = led_cow(game)
    led_bank = 0
    if cow:                      # what she hides of who is behind her
        cursor_data = cursor_data.ljust(-(-len(cursor_data) // BANK) * BANK, b'\0')
        led_bank = len(cursor_data) // BANK
        first, y, stride, rows = mask(dict(x=0, y=0, w=W, h=H, pixels=cow[0].tobytes()))
        cursor_data += b''.join(rows)
        global LED_ITEM
        LED_ITEM = struct.pack('<BBBBHHBB', first, y, stride, len(rows), 0, 0xA000, 0, 0)
        assert len(rows) * stride <= BANK
    write('CURSORS.BIN', cursor_data)
    if objects:
        write('OBJECTS.BIN', object_data)
        write('FIGURE.BIN', figure)
        for who, data in dead.items():
            write(f'BODY{who:03}.BIN', data)
        for i, (_, data) in enumerate(worn):
            if data:
                write(f'WORN{i:03}.BIN', data)
    spr = game.read('FONT.SPR')
    if spr:
        spr = cryo.Spr(spr)
        for place, t in zip(PLACES, PLACE_NAMES):
            if place in kfgs:
                write(f'PLACES/{place:03}/NAME.BIN', label(t, spr))
    write('PAL.BIN', vera(colours[:64]))
    menus(game, spr, write)
    dog, dog_sets = pack_dog(game, gam, colours)
    if dog:
        write('DOG.BIN', dog)
    progress.done(f'{len(objects)} objects')
    progress.step('Weapons')
    foe_banks = arms_banks = 0
    foes = {}
    workers = min(os.cpu_count() or 1, 61)
    crew = concurrent.futures.ProcessPoolExecutor(workers, initializer=open_game, initargs=(args[0], *second))

    def done(job):
        made, missing = job.result()
        game.missing += [m for m in missing if m not in game.missing]
        return made

    if objects:
        packed = {i: crew.submit(without_game, 'pack_weapon', *a, colours) for i, a in arms.items()}
        spells = crew.submit(with_game, 'pack_book', gam, colours) if BOOK in objects else None
        rec = bytes(gam['table113'][EGG - 1])
        egg = game.read('AR\\' + world.name13(rec, 0)) if 39 in opened else None
        if egg:
            egg = crew.submit(without_game, 'pack_weapon', cryo.Hnm(egg), rec, 0, 0, colours)
        fight = {}
        for i, kind in FOES.items():
            if i in opened and (i not in DOG_PLACES or dog) and i not in LENT:
                fight[i] = crew.submit(with_game, 'pack_foe', gam, i, opened[i], sets if i == FARM else dog_sets if i in DOG_PLACES else None, colours,
                                       order if i == FARM else None, 0)
                if i in FORMS:
                    fight[i + 128] = crew.submit(with_game, 'pack_foe', gam, i, opened[i], None, colours, None, 0, FORMS[i])
        total, k = len(arms) + bool(egg) + bool(spells), 0
        for i, a in arms.items():
            data = done(packed[i])
            k += 1
            progress.show(k, total)
            write(f'ARMS{i:02}.BIN', data)
            arms_banks = max(arms_banks, -(-len(data) // BANK))
        assert max(arms) < EGG_FILE
        if egg:
            data = b'EG' + done(egg)[2:]
            write(f'ARMS{EGG_FILE}.BIN', data)
            arms_banks = max(arms_banks, -(-len(data) // BANK))
        if spells:
            data = done(spells)
            if data:
                write(f'ARMS{objects.index(BOOK):02}.BIN', data)
                arms_banks = max(arms_banks, -(-len(data) // BANK))
        progress.done(f'{total} to strike, throw or cast with')
        progress.step('Characters')
        for k, (i, kind) in enumerate(FOES.items(), 1):
            progress.show(k, len(FOES), place_names.get(i, ''))
            if i in opened and (i not in DOG_PLACES or dog):
                data = done(fight[i]) if i in fight else pack_foe(game, gam, i, opened[i], None, colours, None, foe_banks)
                assert i in LENT or not LENT & {*foes}, 'they come last'
                if data:
                    foes[i] = data
                    if i in FORMS:
                        foes[i + 128] = done(fight[i + 128])
                        foe_banks = max(foe_banks, -(-len(foes[i + 128]) // BANK))
                    if i not in LENT:
                        foe_banks = max(foe_banks, -(-len(data) // BANK))
    else:
        progress.done('none: the files of the objects are missing')
        progress.step('Characters')
    progress.done(f'{sum(i < 128 for i in foes)} who can be fought' if foes else 'none')
    progress.step('Faces and voices')
    doors, blocks_table, vids_table = [cryo.read_state_table(game.read('VARIABLE.' + n), size) for n, size in (('POR', 6), ('BLK', 5), ('VID', 3))]
    shown, sent, said, talkers = played(game, doors, blocks_table, vids_table, objects, kfgs)
    said[FARMER] = {*range(1, LINES + 1)}
    talkers[FARM] = {FARMER: 1}
    heads, head_banks = {}, 0
    talk = {who: crew.submit(with_game, 'pack_head', gam, colours, who, lines) for who, lines in said.items()}
    voices = 0
    for k, who in enumerate(said, 1):
        head = done(talk[who])
        progress.show(k, len(said))
        if head:
            heads[who] = head[0]
            head_banks = max(head_banks, -(-len(head[0]) // BANK))
            for n, data in head[1].items():
                write(f'T{who:03}S{n:03}.BIN', data)
                voices += 1
    crew.shutdown()
    progress.done(f'{len(heads)} who talk, {voices} lines')
    progress.step('Films')
    talkers = {i: [w for w in t if w in heads] for i, t in talkers.items()}
    second = {i: t[1] for i, t in talkers.items() if len(t) > 1}
    for who, data in heads.items():          # (two who talk in one place are in one file)
        with_him = next((second[i] for i in second if talkers[i][0] == who), 0)
        if who not in second.values() or who in TRIAL or who in [t[0] for t in talkers.values() if t]:
            write(f'HEAD{who:03}.BIN', data)
        if with_him:
            write(f'HEAD{who + 100}.BIN', data.ljust(head_banks * BANK, b'\0') + heads[with_him])
    world_data = pack_world(game, doors, blocks_table, vids_table, objects,
                            bool(FARMER in heads and dog and {BONE, BOWL} <= set(objects) and {54, 55, 66, 51} <= set(kfgs)))
    script_data = pack_scripts(game)
    if not (world_data and script_data):
        sys.exit('Without those there is no game.')
    write('WORLD.BIN', world_data)
    write('COND.BIN', script_data)
    views, films = reachable({i: cryo.Kfg(d) for i, d in kfgs.items()}, doors, sent)
    jobs = {}
    films = sorted({*films} | shown | {START_FILM}) + [DEATH_FILM] * bool(foes and arms_banks)
    pages = page_films(game, kfgs, doors) if BOOK in objects else {}
    assert not {*LOGOS, INTRO_FILM} & {*films}
    for n, name in LOGOS.items():
        logo = game.read(f'A4\\{name}.HNM')
        if logo:
            jobs[f'FILM{n:03}'] = logo, dict(rate=200 / 6, tracks=[]), {}, 0
    for n in films:
        name = gam['animations'][n - 1].split('.')[0]
        turned = {f'FIL{page}{n:03}': frames for (f, page), frames in pages.items() if f == n}
        film_file, gld = None if turned else game.read(f'A4\\{name}.HNM'), game.read(f'A4\\{name}.GLD')
        if n in (END_FILM, LAST_FILM):
            film_file = game.read('A4\\ENDING.HNM') if n == END_FILM else film_file
            music = game.read(END_MUSIC) if n == END_FILM and film_file else None
            gld = dict(rate=25, frames=struct.unpack_from('<I', film_file, 16)[0] if film_file else 0, tracks=[[(0, 1, 127)]] if music else [])
            if film_file:
                jobs[f'FILM{n:03}'] = film_file, gld, {1: music}, END_BANKS
            continue
        for file, film_file in (turned or {f'FILM{n:03}': film_file}).items():
            if not film_file or not isinstance(film_file, list) and film_file[:4] != b'HNM4':
                continue
            gld = cryo.read_gld(gld) if isinstance(gld, bytes) else gld
            used = {c[1] for t in gld['tracks'] for c in t} if gld else ()
            jobs[file] = film_file, gld, {i: game.read('SD\\' + gld['names'][i - 1]) for i in used}, FILM_BANKS + (START_BANKS if n == START_FILM else REST_BANKS)
    sizes = []
    with concurrent.futures.ProcessPoolExecutor(min(workers, 4), initializer=ignore_stop) as pool:        # (each takes a lot of memory)
        for k, (n, made) in enumerate(zip(jobs, pool.map(make_film, jobs.values())), 1):
            write(f'{n}.BIN', made[0])
            write(f'FILM{n[4:]}.SND', made[1][:FILM_BANKS * BANK])
            if len(made[1]) > FILM_BANKS * BANK:             # (main.c puts it where views were)
                write(f'FILM{n[4:]}.SN2', made[1][FILM_BANKS * BANK:])
            progress.show(k, len(jobs))
        progress.done(f'{len(jobs)} films')
        progress.step('The intro')
        intro = game.read('A4\\INTRO.HNM')
        title, voice = next(((t, v) for t, v in TITLES if game.find(f'A4\\{t}.HNM') is not None), (None, None))
        if intro and title:
            with open(os.path.join(out, 'FILMS', f'FILM{INTRO_FILM}.BIN'), 'wb') as f:
                f.writelines(intro_film([game.read(f'A4\\{title}.HNM'), intro],
                                        [game.read(f'SD\\{voice}.VOC'), game.read(INTRO_MUSIC)], pool, lambda k, n: progress.show(k, n, counted=False)))
            write(f'FILM{INTRO_FILM}.SND', b'')
        progress.done('made' if intro and title else 'left out, as its files are missing')
    progress.step('Locations')
    with concurrent.futures.ProcessPoolExecutor(workers, initializer=open_places, initargs=(kfgs, doors, blocks_table, vids_table, objects, (cow, LED_ITEM))) as pool:
        for v, made in zip(views, pool.map(view_file, views, chunksize=4)):
            write(f'PLACES/{v >> 8:03}/V{v & 255:03}.BIN', made)
            sizes.append(len(made))
            progress.show(len(sizes), len(views), place_names[v >> 8], True)
    progress.done(f'{len(kfgs)} locations, {len(views)} views')
    sound_bank = 1
    loop_bank = sound_bank + -(-len(sound) // BANK)
    voice_bank = loop_bank + LOOP_BANKS
    film_bank = voice_bank + FILM_BANKS      # (one for a film's or a line's first sector)
    code_bank = film_bank + 1                # (FIGHT.BIN, RULES.BIN with WORLD.BIN, COND.BIN, SEEN.BIN)
    arms_bank = code_bank + 4
    foe_bank = arms_bank + arms_banks
    # The farmer at his work comes before how he fights, behind the two banks of tables.
    if FARM not in foes:
        sys.exit('Without the farmer there is no game.')
    anim, at = pack_frames(*farmer, 0, None, foe_banks - 2)
    anim += bytes(-len(anim) % BANK)
    more, data = len(anim) // BANK, bytearray(foes[FARM])
    for k in range(FOE_FRAMES):
        data[0x100 + k] += more * (data[0x100 + k] > 1)
    for k in range(FOE_CUES):
        data[FOE_CUE_BANKS + k] += more * (data[FOE_CUE_BANKS + k] > 1)
    foes[FARM] = bytes(data[:FOE_HEADER] + anim + data[FOE_HEADER:])
    object_bank = foe_bank + foe_banks
    details = game.read('VARIABLE.OBJ') or bytes(9999)
    guard = [d[0x15] if d[0x12] else d[0x1A] if d[0x17] else 0 for o in objects for d in [details[2 + 11 * 142 + 41 * (o - 1):][:41]]]
    cursor_bank = object_bank + -(-len(object_data) // BANK)
    head_bank = cursor_bank + -(-len(cursor_data) // BANK)
    first = head_bank + head_banks
    banks = -(-max(sizes) // BANK)
    slots = min(24, (256 - first) // banks)
    detail(f'{first} banks before the views, {banks} a view, {slots} views in memory at a time')
    dog_slots = max(0, -(-(head_bank + -(-len(dog) // BANK) - first) // banks))      # he takes these too
    assert 3 * banks >= REST_BANKS
    assert slots - dog_slots >= 6, 'a view, its four neighbours and one to replace must fit'
    lent = {}
    for i, data in foes.items():             # what doesn't fit goes on where the first views would be
        lent[i] = max(0, -(-(-(-len(data) // BANK) - foe_banks) // banks))
        assert slots - lent[i] >= 6
        if lent[i]:
            put = lambda at, n: bytes(b if b < foe_banks else b + first - object_bank for b in data[at:at + n])
            data = bytearray(data)
            data[0x100:0x200] = put(0x100, 256)
            data[FOE_CUE_BANKS:FOE_CUE_BANKS + FOE_CUES] = put(FOE_CUE_BANKS, FOE_CUES)
        write(f'FOE{i:03}.BIN', data)
    for i, who in second.items():
        assert not lent.get(i)
        lent[i] = -(-len(heads[who]) // BANK // banks)
        assert slots - lent[i] >= 6
    walks = {i: dog_paths(cryo.Kfg(kfgs[i])) for i in DOG_PLACES if i in kfgs}      # where he waits, and goes from and to
    dog_points = [v for i in DOG_PLACES for p in ((walks[i][0][0], walks[i][1][0], walks[i][1][-1]) if i in walks else ((0, 0),) * 3)
                  for v in p]
    write('HERE.BIN', b''.join(bytes(of(i) for i in range(125)) for of in (             # main.c: TALKER() and so on
        lambda i: (talkers.get(i) or [0])[0], lambda i: lent.get(i, 0), lambda i: second.get(i, 0)))
        + bytes(guard).ljust(142, b'\0') + bytes(k for k, _ in worn[:-1]).ljust(142, b'\xff'))
    write('SCENE.BIN', scene(
        frames=count, speed=int.from_bytes(gam['monster_types'][TYPE - 1][15:17], 'little'), height=HEIGHT, start=START, slot_bank=first, slot_banks=banks, slots=slots,
        dog_slots=dog_slots if dog else 255, dog_speed=int.from_bytes(gam['monster_types'][DOG - 1][15:17], 'little'),
        dog_height=DOG_HEIGHT, dog_reach=int.from_bytes(gam['monster_types'][DOG - 1][13:15], 'little'),
        dog_points=dog_points,
        sound_bank=sound_bank, loop_bank=loop_bank, film_bank=film_bank, head_bank=head_bank, voice_bank=voice_bank,
        foe_room=foe_banks, foe_jump=first - object_bank,
        code_bank=code_bank, arms_bank=arms_bank, foe_bank=foe_bank,
        objects=len(objects), object_bank=object_bank, cursor_bank=cursor_bank, led_bank=cursor_bank + led_bank,
        homes=[v for path in dog_paths(cryo.Kfg(kfgs[FARM]))[:2] for v in path[0]],
        cursor_first=cursor_first, cursor_count=cursor_count, steps=len(steps),
        step_frame=[t[0] for t in steps], step_banks=[t[1] for t in steps], step_pages=[t[2] for t in steps],
        step_size=[t[3] for t in steps], sets=sets, table=[(b + 1 if b + 1 < foe_banks else b + 1 + first - object_bank, page) + f[:4] for (b, page), f in zip(at, frames)]))
    if not put_program(out):
        progress.note(NO_PROGRAM)
    if os.path.exists(os.path.join(out, 'FARM.PRG')):
        progress.note('The program is LORE.PRG now: the FARM.PRG there is of an earlier version, and no longer works.')
    if HALL not in kfgs:
        progress.note('The castle was left out, and its gate stays shut. It is on the second CD: with --cd2 and where that is, it is made too.')
    detail('not there: ' + ', '.join(game.missing))
    text = missing_note(game.missing, HALL in kfgs)
    if text:
        progress.note(text)
    if os.path.exists(os.path.join(out, 'SCENE.BIN')):
        progress.note('This folder also has the files of an earlier version, which had no folders: only LORE.PRG, LOREOPTS.BIN and SAVE1.BIN to SAVE4.BIN '
                      'are still needed of what is outside the folders ' + ', '.join(sorted({*FOLDERS.values(), 'SYSTEM', 'PLACES'})) + '.')
    progress.end([f'  {size_of(out) // 10 ** 6} MB in {os.path.abspath(out)}',
                  '  Copy all that is in there to the SD card of the X16, and then:  LOAD "LORE.PRG"  and  RUN',
                  '  It is made of your copy of the game: please do not share it.'])


def run():
    """main(), and if it goes wrong what that means."""
    try:
        main()
    except concurrent.futures.process.BrokenProcessPool:
        sys.exit('\nOne of the helpers was stopped, most likely because the computer ran out of memory. Close other programs and start again.')
    except Exception as e:
        if isinstance(e, OSError) and e.errno == errno.ENOSPC:
            sys.exit('\nThe disk is full. Make room, and start again.')
        print(flush=True)
        traceback.print_exc()
        sys.exit('\nThis is a fault in convert.py, or one of the files of the game is damaged. What was made so far is not complete.\n'
                 'The lines above say where it happened: please send them along if you report it.')

if __name__ == '__main__':
    run()
