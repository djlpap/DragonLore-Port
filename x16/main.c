/* A test of Dragon Lore on a Commander X16 with 2 MB: the farm with the cabin on
 * it, and the places round about. You turn and step from view to view as in the PC game, and
 * the farmer stands where he does there, seen from wherever you do.
 *
 * A view's picture is 1000 tiles of 16 colours, each with one of 12 palettes,
 * and takes 36 KB of VERA's memory: there is room for two, so the next view is
 * made ready out of sight. The farmer is drawn into sprites, two sets of them,
 * one shown while the other is drawn:
 *
 *   1. his frame's tiles go from banked RAM to VRAM (CopyFrame);
 *   2. VERA FX's affine helper scales them into the hidden sprites (ScaleColumn);
 *   3. FX's masked writes clear what stands behind scenery (MaskColumn);
 *   4. in the vertical blank the sprites are swapped, and the picture if you moved.
 *
 * All his frames stay in RAM. Views come from the SD card, and the RAM left over
 * holds as many as fit: the one shown, and in the time left between the farmer's
 * steps, the ones you could go to next, then those next to them.
 *
 * Through doors and from place to place there is a film, 160 x 96 at 15 pictures a
 * second, straight from the card to VRAM where the sprites were.
 *
 * Near the farmer you can talk to him, in the words and by the script of the game.
 * The view turns grey, and his head is on layer 1: two pictures of it, in the hidden
 * picture's place and in the sprites', 15 a second. His voice comes from the card.
 *
 * What lies in a view is drawn over its picture's tiles. You can take it, and look in your satchel.
 *
 * With a weapon in your hand you can fight him, and the dogs. The weapon is on layer 1 too, in the hidden picture's place.
 * The rules, and what they do in peace, are in fight.c, which runs in a RAM bank.
 *
 * What is seldom needed (the start, the satchel, the menu for saved games) is not in memory all the time: OverIn().
 *
 * All of it goes with the mouse, whose cursor shows what a click would do, or with keys.
 *
 * What is heard in a place comes from the card as it plays, and goes to VERA in the background (sound.s).
 *
 * VRAM: $00000 and $09000 the pictures' tiles, $08000 and $11000 their maps,
 * $12000 and $17000 the two sprite sets, $1C000 the frame's map, $1C400 the
 * counter's digits, $1C800 the frame's tiles (up to 198). A name and the cursor
 * are in what is left at the end of the pictures' tiles and maps, a quarter in each.
 * Colours: 0-15 the counter's, 16-63 the farmer's, 64-255 the picture's. */

#include <cbm.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>


#define POKE(a, v) (*(volatile uint8_t *)(a) = (v))
#define PEEK(a)    (*(volatile uint8_t *)(a))
#define BANK_REG   0x00
#define VERA_L     0x9F20
#define VERA_M     0x9F21
#define VERA_H     0x9F22
#define VERA_DATA0 0x9F23
#define VERA_CTRL  0x9F25
#define VERA_IEN   0x9F26
#define AFLOW      0x08          /* (there: the audio's interrupt) */
#define SCANLINE   0x9F28
#define DC_VIDEO   0x9F29
#define DC_HSCALE  0x9F2A
#define DC_VSCALE  0x9F2B
#define DC_VSTART  0x9F2B        /* DCSEL 1 */
#define DC_VSTOP   0x9F2C
#define L0_CONFIG  0x9F2D
#define L0_MAP     0x9F2E
#define L0_TILE    0x9F2F

/* ---- What convert.py's SCENE.BIN says of all the other files. scene() there has the same. */
#define VERSION     23
#define MAX_FRAMES  90
#define MAX_HEADS   45
#define MAX_SLOTS   24
#define MAX_ITEMS   32
#define MAX_CUES    5            /* of the dog's sounds */
#define MAX_THINGS  5            /* objects lying in a view */
#define MAX_OBJECTS 132
#define MAX_POINTS  10           /* of someone's round */
#define MAX_PATCHES 10           /* of the obstacles there */
#define MAX_SPOTS   11           /* ways out of a view, and what has a script */
#define CURSORS     8
#define LOOP_BANKS  12           /* 8.9 seconds of the place's sounds, */
#define VOICE_BANKS 8            /* and in FILM_BANKS a film's, or 5.9 of what he says */
#define FILM_BANKS  12
#define REST_SLOTS  restSlots    /* a longer one's goes on where views were */
#define END_REST    80           /* banks, for the ending's: all that the views have but a few */
#define REST_BANKS  (REST_SLOTS * scene.slotBanks)
#define DEATH_FILM  177
#define LOST_FILM   214          /* the trial's, */
#define END_FILM    6            /* and the end's: convert.py has them too */
#define LAST_FILM   211
#define FIRST_LOGO  39           /* what there is before the menu: this, the next, (numbers that the game has no film for) */
#define INTRO_FILM  144          /* this, */
#define TITLE_VIEW  1            /* the menu's picture, as if there were a place 0 */
#define START_FILM  111          /* and a new game's */

typedef struct {                 /* how to draw someone's frames */
    uint8_t sets[8][16];
    uint8_t frameBank[MAX_FRAMES], framePage[MAX_FRAMES], frameX[MAX_FRAMES], frameY[MAX_FRAMES];
    uint8_t frameW[MAX_FRAMES], frameH[MAX_FRAMES];
} Cast;

static struct {
    char magic[2];               /* "DL" */
    uint16_t version;
    uint8_t frames;              /* of the farmer's as he stands; then PACE for each direction */
    uint8_t speed, height;
    uint8_t startView;
    uint8_t slotBank, slotBanks, slots;
    uint8_t soundBank, loopBank;
    uint8_t filmBank, headBank, voiceBank;
    uint8_t dogSlots;            /* he takes, besides the heads' banks. 255: there is no dog */
    uint8_t dogSpeed, dogHeight;
    uint16_t dogReach;
    int16_t dogPoints[2][3][2];  /* at the kennel and on the road where he waits; goes from, goes to: x, z */
    uint8_t codeBank;            /* FIGHT.BIN: see InBank() */
    uint8_t armsBank, foeBank;   /* what is in your hand, and who may be fought here: Arms, Pack */
    uint8_t foeRoom, foeJump;    /* what he has of banks, and from there how far on his others are, in slots lent to him */
    uint8_t objects, objectBank, cursorBank;
    uint8_t ledBank;             /* the mask of the cow led along */
    uint8_t cursorFirst[CURSORS], cursorCount[CURSORS];      /* their pictures, 5 a bank */
    uint8_t steps;
    uint8_t stepFrame[4], stepBanks[4], stepPages[4], stepSize[4];
    int16_t homes[2][2];         /* where he stands before he has his bowl and after: x, z */
    Cast farmer;
} scene;

typedef struct {                 /* in HEAD*.BIN, after its colours: who talks */
    uint8_t magic, tileBank;     /* 'H' */
    uint16_t tiles;              /* in a frame of his head: in each row, from where and how many */
    uint8_t first[25], count[25];
    uint8_t banks[MAX_HEADS];    /* and where the frames are */
    uint16_t at[MAX_HEADS];
} Face;
#define face (*(Face *)0xA100)   /* (in headAt) */

typedef struct {                 /* the start of dog.bin */
    Cast cast;
    uint8_t first[6], keep[6];   /* of his animations: walking 0-4 eighths of a turn away, standing */
    uint8_t cueKind[MAX_CUES], cueFrame[MAX_CUES], cueBank[MAX_CUES], cuePage[MAX_CUES], cueSize[MAX_CUES];
} Dog;
#define dog (*(Dog *)0x0400)     /* (the 1 KB the X16 leaves programs there, which it nearly fills) */

#define ANIMS 16
#define FOE_CUES 24
typedef struct {                 /* the start of FOE*.BIN: who can be fought in a place */
    uint8_t first[ANIMS], keep[ANIMS], count[ANIMS], event[ANIMS];   /* by animation: its first frame here (255: dog.bin has */
    uint8_t walk[8];             /* it), one kept of so many, how many it has, when he strikes */
    uint8_t life, skill, damage, speed;
    uint16_t reach;
    int16_t minX, minZ;          /* where its map of the ground begins, and the size of a cell */
    uint8_t cellW, cellH;
    uint8_t cueAnim[FOE_CUES], cueFrame[FOE_CUES], cueBank[FOE_CUES], cuePage[FOE_CUES], cueSize[FOE_CUES];
    uint8_t height, points;      /* and if he goes round: his way, from point to point */
    uint8_t pointState[MAX_POINTS];
    int16_t pointX[MAX_POINTS], pointZ[MAX_POINTS];
} Pack;
#define FRAME_BANKS 0xA100u      /* and further on in that bank, for each frame */
#define FRAME_PAGES 0xA200u
#define FOE_SETS    0xA300u      /* his own sets of colours */
#define FRAME_BOX 424            /* where in a frame his x, y, width and height are */

typedef struct {                 /* the start of ARMS*.BIN: a thing to strike with */
    char magic[2];               /* "AR" */
    struct {
        uint8_t left, top, right, bottom;    /* a click here starts it (as a Thing's), */
        uint8_t hitLeft, hitTop, hitRight, hitBottom;        /* it hits here, */
        uint8_t first, count, hit;           /* its pictures; and with that one */
    } swing[4];
    uint8_t tiles, blood;        /* their banks */
    uint8_t damage;
    uint16_t reach;
    uint8_t bloody;              /* the blood's colours */
} Arms;
#define ARMS_BANKS 0xA040u       /* where each picture is */
#define ARMS_PAGES 0xA100u

#define SPELLS 9
typedef struct {                 /* the same of the Spell Book's: in place of the blood it has the runes */
    char magic[2];               /* "BK" */
    uint8_t first[SPELLS], count[SPELLS];    /* the spells' pictures, one for two steps; those that fly have FLIGHT before them, and four */
    uint8_t cost[SPELLS], script[SPELLS];    /* sets of `count` for how far off they burst */
    uint8_t hurts[3];            /* what those take of the life of who can be hurt so */
} Book;
#define book (*(Book *)&arms)
#define FLIGHT 16

/* A view is its place x 256 + its number there; a place, the number the game has for it. */
#define PLACE(v) ((uint8_t)((v) >> 8))
#define START_VIEW (FARM << 8 | scene.startView)
#define FARM   54                /* where the farmer is */
#define KENNEL 66                /* where the dog can be fed */
#define READING 121              /* the Spell Book open */
#define MAP 41                   /* and the map of the castle, */
#define TELEPORT 123             /* and that a spell takes you by */
#define IN_HAND (held && !Looking())             /* (there it doesn't show, and the cursor does) */
#define ROAD   65                /* where the other is, till you use the whistle */
#define DOGS(v) (scene.dogSlots != 255 && (PLACE(v) == KENNEL || (PLACE(v) == ROAD && dogOnRoad)))
/* In place of a view, where a click goes: what has a script (rules.c), by its number in WORLD.BIN. */
#define KIND(v) ((uint8_t)((v) >> 8))
#define BY_DOOR 0x80
#define A_BLOCK 0x81
#define A_VID   0x82
#define SCRIPT(kind) ((uint16_t)(0x80u | (kind)) << 8)
#define CLOSED  255              /* a Spot's cursor: it is not there now */
#define A_LED_ONE 255            /* a Patch's block: she whom you lead */
uint8_t headFirst[25], headCount[25];        /* (for fx.s) */

#define FOCAL 220                /* the depth a frame is drawn 1:1 at */
#define NEAREST 50               /* nearer, the game doesn't draw him */
#define NEAR  110                /* nearer, he would not fit the sprites */
#define WHOLE 134                /* the farmer is drawn no larger than he is here, where he just fits */
#define WHOLE_DOG 230            /* and the dog than here */
#define FAR   2420
#define FONT  0xC400u            /* $1C400 */
#define MAP_MID  0xC0u           /* $1C000 */
#define TILE_MID 0xC8u           /* $1C800 */
#define SETS_AT  0x2000u         /* $12000 */
#define SET_SIZE 0x5000u
#define CURSOR 1                 /* the sprites: 0 is the KERNAL's for the mouse, 1-4 its cursor or what you hold, */
#define BLOOD  5
#define BODY   6                 /* his, */
#define BODY_SPRITES 16          /* most a set needs, */
#define HUD    22
#define HUD_SPRITES  18          /* "25 FPS", "TALK", "TAKE", an arrow, a name (4) */
#define LARGE_AT   0xD000u       /* $1D000, in the satchel: what you hold */
#define BOX_AT     0xD800u       /* and the frame around a place, 64 x 64 */
#define L1_CONFIG  0x9F34
#define L1_MAP     0x9F35
#define L1_TILE    0x9F36
#define TALK_REACH 3200          /* 4 x his own, along both axes */

void Upload(void);
extern void Unpack(void);
void __fastcall__ Stamp(uint8_t tiles);
void StampTables(void);
void ScaleColumn(void);
void MaskColumn(void);
void ClearRows(void);
void FxOff(void);
void CopyFrame(void);
void CopyMap(void);
void CopyPalettes(void);
void __fastcall__ CopySprites(uint8_t bytes);
unsigned ReadChunk(void);
unsigned RamBanks(void);
void SoundOn(void);
void SoundOff(void);
void StepSound(void);
void HookIrq(void);
void UnhookIrq(void);
uint8_t StreamFrame(void);
uint8_t StreamRam(void);
uint8_t KeyWaiting(void);
void FilmMap(void);
void HeadFrame(void);
void ArmsFrame(void);
uint16_t StepLeft(void);
void MouseOn(void);
void MouseNow(void);
void __fastcall__ CursorPicture(uint8_t n);
extern uint8_t pointer, mouseY, mouseHit;
extern uint16_t mouseX;
extern uint8_t ringFrom, ringEnd, filmLayer, headMap, headMapHi, headTileBank;
extern uint16_t headTiles;
void LoopReset(void);
void __fastcall__ LoopAdd(uint8_t blocks);
uint16_t LoopFill(void);
extern uint8_t loopBank, stepBank, stepPage, tableBank, tablePage;
extern uint8_t filmEach, filmOn, filmWait, filmMaps[4], filmTiles[4];
extern volatile uint8_t filmDue, filmShown, filmLoaded;
extern uint16_t filmLeft, filmTo, stepBlocks;
extern uint8_t upBank, upPage, dstLo, dstMid, dstHi, srcBank, stride, width, setPage;
extern uint16_t stepX;
extern uint8_t *chunkTo;
extern uint8_t upTiles, groups, rows, startXHi;
extern uint16_t startX, startY, stepY;
extern uint8_t *srcPtr;
#pragma zpsym("upTiles")
#pragma zpsym("groups")
#pragma zpsym("rows")
#pragma zpsym("startXHi")
#pragma zpsym("startX")
#pragma zpsym("startY")
#pragma zpsym("stepY")
#pragma zpsym("srcPtr")

/* ---- A view, as convert.py's record has it. */
typedef struct {
    uint8_t x;                   /* / 4 */
    uint8_t y;
    uint8_t stride, rows;
    uint16_t depth;
    uint16_t at;                 /* in the RAM window */
    uint8_t bank;                /* from the view's first */
    uint8_t flight;              /* of the first: how many steps a spell flies from here till it is out of the place */
} Item;

typedef struct {                 /* a picture over the view's */
    uint8_t col, row, cols, rows;/* the tiles it is on */
    uint8_t bank;                /* from the view's first */
    uint16_t at;
} Tiles;

typedef struct {
    uint8_t object;              /* the game's number for it (0: it isn't there any more) */
    uint8_t x, y;                /* / 2, its middle (255: too far off to take); its top */
    Tiles tiles;
    uint8_t left, top, right, bottom;        /* where the mouse is on it (the first and third / 2) */
    uint8_t name;                /* its number in OBJECTS.BIN + 1 */
} Thing;

typedef struct {
    uint8_t block, frames;       /* the obstacle it is of; seen when that shows one of these (1 << it) */
    Tiles tiles;
} Patch;

typedef struct {
    uint8_t cursor;
    uint8_t left, top, right, bottom;        /* (as a Thing's) */
    uint8_t film;
    uint16_t to;
} Spot;

enum { LEFT, RIGHT, AHEAD, BEHIND };

static struct {
    int16_t x, z, height;
    uint8_t facing;
    uint16_t exits[4];
    uint8_t films[4];            /* on the way there; 0: none */
    uint8_t spots;               /* the same ways, and a few more, for the mouse */
    Spot spot[MAX_SPOTS];
    uint8_t things;
    Thing thing[MAX_THINGS];
    uint8_t patches;
    Patch patch[MAX_PATCHES];
    uint8_t items;               /* the first is the cow led along */
    Item item[MAX_ITEMS];
} view;

#define RECORD ((uint8_t *)0xA600)
#define RECORD_BANK 4            /* the bank of a view that it is in, and the map and colours */
#define RECORD_EXITS 7           /* where in it exits[] is */

/* ---- What a saved game is of: this, and rules.c's `truth`. */
typedef struct {                 /* a character */
    uint8_t type;                /* (the game's number for his kind) */
    uint8_t away;
    uint8_t path, walks;         /* the way a script sent him, 0: none; and ON_THE_WAY or THERE */
    uint8_t how;
    uint8_t life;                /* (if he is not FRESH) */
    int16_t x, z;
    uint8_t facing;
    uint8_t carries[4];
} Who;
enum { FRESH, CALM, ANGRY, DEAD };           /* CALM: he fought, and is not where he was at first */
enum { ON_THE_WAY = 1, THERE, ROUNDS };      /* (from ROUNDS on: at that point of his round) */

typedef struct {
    char magic[2];               /* "DS" */
    uint8_t version, sum;        /* SAVE_VERSION; of all that follows */
    uint16_t at;                 /* view */
    uint8_t hand[26];            /* what you hold, the satchel, what you wear: by OBJECTS.BIN's number + 1 (in a file, the game's) */
    uint8_t life, maxLife, skill, maxSkill;
    uint16_t seed;               /* of the dice */
    uint8_t led;                 /* the "weapon" that is she whom you lead, 0: none */
    Who here;                    /* who is in this place */
} Game;
#define SAVE_VERSION 3
static Game game;
#define shown    game.at
#define held     game.hand[0]
#define satchel  (game.hand + 1)
#define worn     (game.hand + 21)
enum { HAND, ARM, HEAD_ON, LEGS, BODY_ON };  /* what you wear, as the PC game has it */

static uint16_t slotView[MAX_SLOTS];  /* 0: empty */
static uint16_t slotUsed[MAX_SLOTS];
static uint16_t uses;
static uint16_t loading;         /* view being read, 0 none */
static uint8_t loadSlot, loadBank;
static uint8_t picture;          /* which of VERA's two is shown */
static uint8_t moved;            /* the other is to be */
static uint8_t settled;          /* all the views worth reading ahead are here */
static uint16_t want[MAX_SLOTS];      /* those, the ones next to this first */
static uint8_t wants;
static uint8_t lastWay = LEFT;

/* ---- The farmer. */
static int16_t hisX, hisZ;       /* where he is, or the dog */
static uint8_t anim, facing;     /* the game's number for what he does: 1 walks, STANDS, and in a fight others; and which way */
#define STANDS 15
static uint8_t frame;
static uint8_t pacing, paceWay;  /* frame is of a step that way */
#define PACE 4                   /* frames that takes, or one less */

uint8_t sprites[BODY_SPRITES * 8];
static uint8_t spriteCount, spritesShown;
static uint8_t set;              /* the set being drawn */
static uint16_t setEnd;
static uint8_t top = 200, topShown = 200;    /* his first row */
static uint8_t paused, flatOut, hud = 1, sound = 1;
static struct {                  /* LOREOPTS.BIN: what you turned off in the menu, or on (NO_DAMAGE) */
    uint8_t off;
} options;
enum { NO_SOUND = 1, NO_MUSIC = 2, NO_SPEECH = 4, NO_WORDS = 8,
       NO_DAMAGE = 16,           /* nothing lowers your life: not in the original, but in the PC port. So are */
       BARS = 32, RESTART = 64 };            /* life and mana on the screen, and the logos again after the ending */
static uint8_t barsOld = 1;      /* something else has been in their place */
static uint8_t fps;
static uint8_t canTalk;          /* 1: he is near enough to talk, 2: to be given what you hold, 3: there is something here to use it on, 4: you can use it yourself, 5: he is dead, and has something */
static uint8_t isNear;           /* what it is to be */
static uint8_t whoNear;          /* and that but for a spot */
static uint8_t bodyLeft, bodyTop, bodyRight, bodyBottom;     /* where he is on the screen (/ 2, and not) */

/* ---- The mouse. */
enum { PLAIN, TALK, TAKE, ON, TURN, BACK, BAG, ROPED, TURN_RIGHT };  /* the cursors, as convert.py has them */
enum { NOTHING, SOMEONE, SOMETHING, SOMEWHERE, THE_BAG, A_RUNE };
static uint8_t pointing;         /* you use it, not the keys */
static uint8_t over, overWhich;  /* what it is on */
static uint8_t inSatchel;
static uint8_t patrols;          /* he who is here goes his round: all of him is in FOE*.BIN */
static uint8_t dogOnRoad;        /* the dog there hasn't gone */
static uint8_t look;             /* the cursor for it */

/* ---- The dog. */
static uint8_t dogFrame;         /* 0-39 */
#define DOG_FRAMES 40

/* ---- Who has the banks from headBank: the head of someone, by his number, or with some of the slots too the dog. */
#define DOG 255
#define GUEST_FILE 6             /* (4 and 5 are open already when the program starts) */
static uint8_t guest;
static uint8_t second;           /* and who is behind him, 0: nobody */
static uint8_t headAt;           /* the first bank of him who talks */
static uint8_t guestBanks;       /* so many of it are here, 255 all */
static uint8_t *guestTo;
static uint8_t firstSlot;        /* the first that is the views' */

/* ---- Objects, by their number in OBJECTS.BIN. */
static uint8_t chosen;           /* the thing of this view to take, 0xFF none */
static uint8_t pickNew;          /* to be shown */

/* ---- Measuring, in the emulator only: its cycle counter. */
#ifdef TEST
static uint32_t mark, spent[5];
static uint32_t Cycles(void)
{
    uint32_t c = PEEK(0x9FB8);
    c |= (uint32_t)PEEK(0x9FB9) << 8;
    c |= (uint32_t)PEEK(0x9FBA) << 16;
    c |= (uint32_t)PEEK(0x9FBB) << 24;
    return c;
}
#define PHASE(n) { uint32_t c = Cycles(); spent[n] += c - mark; mark = Cycles(); }
#else
#define PHASE(n)
#endif

static void Load(const char *name, uint8_t flag, uint16_t to)
{
    cbm_k_setlfs(1, 8, 2);       /* 2: no load address in the file */
    cbm_k_setnam(name);
    cbm_k_load(flag, to);
}

static void LoadOur(const char *name, uint8_t flag, uint16_t to)     /* from the folder with what there is one of */
{
    static char path[20] = "system/";

    strcpy(path + 7, name);
    Load(path, flag, to);
}

/* ---- fight.c needs no bank but its own two, and so runs in those. */
static void __fastcall__ In(void (*what)(void), uint8_t which)
{
    uint8_t bank = PEEK(BANK_REG);

    POKE(BANK_REG, scene.codeBank + which);
    what();
    POKE(BANK_REG, bank);
}
#define InBank(what)  In(what, 0)
#define InRules(what) In(what, 1)
#define InSeen(what)  In(what, 3)

/* HERE.BIN, behind SEEN.BIN in its bank: of each place, by the game's number, and of each object, by OBJECTS.BIN's. */
#define HERE_AT 0xBC00u          /* (farm.cfg) */
#define TALKER(place) Of(HERE_AT + (place))          /* who talks there, by his number in the dialogue */
#define LENT(place)   Of(HERE_AT + 125 + (place))    /* so many of the views' slots are lent to who is there */
#define SECOND(place) Of(HERE_AT + 250 + (place))    /* who else talks: his head goes on behind the other's, in slots lent to it */
#define GUARD(object) Of(HERE_AT + 375 + (object))   /* what a thing worn takes off a blow */
#define WEAR(object)  Of(HERE_AT + 517 + (object))   /* which of your places it is worn at: HAND and so on. 255: none */
static uint8_t __fastcall__ Of(uint16_t at)
{
    uint8_t bank = PEEK(BANK_REG);

    POKE(BANK_REG, scene.codeBank + 3);
    at = PEEK(at);
    POKE(BANK_REG, bank);
    return (uint8_t)at;
}
static void HudIn(void);
#define Hud() InSeen(HudIn)
static void NewFoe(void);
static void Arm(void);

/* ---- The game's scripts: rules.c, in the next bank. It has WORLD.BIN behind it, which is this. */
enum { COND_DOOR, COND_BLOCK, COND_VID, COND_THING, COND_SELF, COND_ARM, COND_SPELL, COND_CLICK, COND_HIT, COND_DEAD, COND_TAPE };
#define NOBODY 255
#define CHARACTERS 36
#define FIRE 108                 /* an object that only lasts while you hold it */
typedef struct {
    uint8_t script, film;
    uint16_t to;                 /* view */
} DoorTo;
typedef struct {                 /* all that changes in the game's world, and is not in `game` */
    uint16_t globals[42];
    uint16_t balance;            /* 0 violence, 256 wisdom */
    uint16_t keptAt;             /* a view a script goes back to */
    uint8_t lost;                /* an object it brings back */
    uint8_t doors[124];          /* 1: shut */
    uint8_t blocks[76];          /* 0: not there, or which picture of it is */
    uint8_t vids[92];            /* 1: it can't be used */
    uint8_t objects[142];        /* 0: gone, 1-2: yours, 3: where it lay, 5: someone has it */
    Who chars[CHARACTERS];
} State;
typedef struct {
    uint8_t doorBase[125], blockBase[125], vidBase[125];     /* the first of a place's */
    uint8_t whoAt[125];          /* who is in it, NOBODY */
    struct {
        uint8_t at, script;
    } selfScript[6];             /* what using a thing on yourself does in a place (0: anywhere) */
    DoorTo doors[124];
    uint8_t blockScript[76], vidScript[92], objectScript[142];
    uint8_t clickScript[CHARACTERS], hitScript[CHARACTERS], deadScript[CHARACTERS], tapeScript[CHARACTERS];
    uint8_t numbers[MAX_OBJECTS];            /* the game's, of what is in OBJECTS.BIN */
    struct {
        uint16_t at;             /* (the KERNAL puts it there) */
        Game game;
    } file;                      /* from here on, a file of a saved game */
    State state;
} World;
#define WORLD_AT 0xB560u         /* (farm.cfg) */
#define world (*(World *)WORLD_AT)
typedef char worldFits[WORLD_AT + sizeof(World) <= 0xC000u ? 1 : -1];
#define truth world.state
#define saved world.file
#define RULES_BANK (scene.codeBank + 1)
#define SCRIPT_BANK (scene.codeBank + 2)

typedef struct {                 /* a saved game of before that */
    char magic[2];
    uint8_t version, objects;
    uint16_t at;
    uint8_t talked, cow, dogFed, whistled;
    uint8_t taken[16];
    uint8_t hadSatchel[20], had, hadWorn[5];
    uint8_t life, maxLife, skill, maxSkill;
    uint16_t seed;
    uint8_t robbed;
    struct {
        uint8_t life, how;
        int16_t x, z;
        uint8_t facing;
    } foes[3];
} OldGame;

static uint8_t rule[92];         /* what Fetch() gets */
static uint8_t *fetchAt;
static uint8_t scriptKind, scriptOf;         /* COND_* and the entry whose script it is */
static uint8_t hereIs = NOBODY;  /* who `game.here` is */
enum { ACT_NONE, ACT_FILM, ACT_SAY, ACT_GO, ACT_OTHER };     /* (the last: what is seldom, in magic.c's Other()) */
static uint8_t act, actN;
static uint16_t actTo;
static uint8_t matched;          /* there was something to do */
enum { WAYS = 1, PICTURE = 2, SOMEONE_ELSE = 4, ATTACKS = 8 };
static uint8_t changed;          /* what is to be done again now */
static uint8_t running;          /* a script is, and `rule` not to be touched */
static uint8_t toHand;           /* a thing you take goes there, if that is empty */
static uint8_t speaker, talker;  /* (who talks in this place, 0: nobody) */
static uint8_t putAt;
static uint8_t bag;              /* the one that is open, by the game's number, 0: none */
static uint8_t inBag[4];         /* and what is in it */
static uint8_t *carries;         /* that, or what he has beneath him whom you search */
static uint16_t leadTo, ahead;   /* a door, and where that goes; and where you get to straight on */
static uint8_t useSpot, canSelf, canWho, useFilm, wouldFilm;     /* see Useful() */
static uint8_t event;            /* COND_HIT and so on: that has just been */

static void FetchFrom(uint8_t bank)
{
    uint8_t was = PEEK(BANK_REG);

    POKE(BANK_REG, bank);
    memcpy(rule, fetchAt, sizeof rule);
    POKE(BANK_REG, was);
}

static void Fetch(void)
{
    FetchFrom(SCRIPT_BANK);
}
static uint8_t Looking(void)     /* at the book or a map: places without anything to walk to */
{
    uint8_t p = PLACE(shown);

    return p == READING || p == MAP || p == TELEPORT;
}
static uint8_t FromRules(void *at)
{
    uint8_t was = PEEK(BANK_REG);
    uint8_t n;

    POKE(BANK_REG, RULES_BANK);
    n = *(uint8_t *)at;
    POKE(BANK_REG, was);
    return n;
}
static void ToRules(void *at, uint8_t n)     /* (from SEEN's bank) */
{
    uint8_t was = PEEK(BANK_REG);

    POKE(BANK_REG, RULES_BANK);
    *(uint8_t *)at = n;
    POKE(BANK_REG, was);
}
static uint8_t trialAt;          /* how far the trial is, 0: there is none */
static uint8_t theEnd;           /* 1: it is lost, 2: you are cleared */
static void Other(void);
static void Trial(void);
static void Settle(void);
static void Lead(void);
static void Useful(void);
static void Put(void);
static void PutBody(void);
static void OpenBag(void);
static void Begin(void);
static void Step(void);
static void Enter(void);
static void Pack3(void);
static void Unpack3(void);
static void Whole(void);
static void Convert(void);
static void Rouse(void);

/* ---- Fighting. */
static Who *foe;          /* who can be fought here, 0: nobody */
static Pack pack;
/* What the ferryman turns into, and the mage: the file is by his place's number + 128. */
#define MAGE 46
#define TURNED (game.here.type == 11 || (game.here.type == 25 && PLACE(shown) == MAGE))
#define PACK_OF ((uint8_t)(PLACE(shown) | (TURNED ? 128 : 0)))
static uint8_t packPlace = 255;  /* whose it is, */
static uint8_t foeOpen;          /* and is it here? 0: no, 1: being read, 2: yes, 3: there is none */
static uint8_t foeBanks, *foeTo;
static uint8_t paces;            /* still to go of the farmer's step to one side */
static Arms arms;
static uint8_t inHand;           /* object + 1, of which arms is, */
static uint8_t canStrike;        /* and it can */
#define ARMED (canStrike && !game.led)
/* The "weapons" that are led along (a part of the views) and carried before you (things/arms99.bin): the cow, and an egg. */
#define COW 32
#define EGG 33
#define EGG_IN_HAND 100
/* ---- Or the Spell Book is: the runes to choose from (Magic). */
static uint8_t hasBook, mana;
static uint8_t runes[4], runesIn;        /* those chosen, 1-4 */
static uint8_t barAt;            /* the picture of the bar: BAR_SET x the set of runes it is at, and on as it turns over */
static uint8_t casting;          /* the spell that is on its way, 0: none */
static uint8_t burst, castAt;    /* it isn't flying (any more); its step */
static uint8_t castBase;         /* and first picture then */
static uint8_t bookPicture;      /* to be shown */
static uint8_t castHit;          /* the spell that has reached him who is here */
static uint8_t spellDone;        /* its script, when it is over */
#define BAR_SET 5
#define BAR_LAST (2 * BAR_SET)
#define NO_PICTURE 13            /* (nothing on it) */
#define RUNE_COST 5
#define MOST_MANA 64
#define RUNE_SPRITES 72          /* (behind the satchel's) */
#define RUNES_AT 0x6000u         /* in the hidden picture's place, as the blood */
#define BAR_SHOWN (hasBook && !casting && barAt <= BAR_LAST + 2 && !Looking())
static uint8_t RuneAt(void);
static void Magic(void);
static void CastSpell(void);
static void PickRune(void);
static uint8_t swing, swingAt;   /* the one that is on, + 1, and its picture */
static uint8_t bloodStep, bloodX, bloodY;    /* (x / 2) */
static uint8_t jolt;             /* he hit you */
static uint8_t lifeShown;        /* 0: it is not */
#define FOE_FILE 7

static uint8_t FoeWanted(void)
{
    return foe && foeOpen < 2 && (canStrike || hasBook || patrols || foe->how >= ANGRY || PLACE(shown) == FARM);
}

static uint8_t lateHead;         /* he can't talk yet */
static uint8_t late;             /* someone would be on the screen, if he were here */

static uint8_t HeadWanted(void)              /* (you see him before he talks, and he talks before he fights; a dog is all there) */
{
    return guestBanks != 255 && (guest == DOG || (lateHead && !late) || !FoeWanted());
}

static void VramAt(uint8_t bank, uint16_t addr)
{
    POKE(VERA_CTRL, 0);
    POKE(VERA_L, (uint8_t)addr);
    POKE(VERA_M, (uint8_t)(addr >> 8));
    POKE(VERA_H, 0x10 | bank);
}

/* ---- Views: which are in memory, and reading more. */
static uint8_t SlotOf(uint16_t v)
{
    uint8_t i;
    for(i = 0; i < scene.slots; i++)
        if(slotView[i] == v)
            return i;
    return 0xFF;
}

static uint8_t Wanted(uint16_t v)
{
    uint8_t i;
    for(i = 0; i < wants; i++)
        if(want[i] == v)
            return 1;
    return 0;
}

static void Want(uint16_t v)
{
    if(v & 0x8000u) {
        leadTo = v;
        InRules(Lead);
        v = leadTo;
    }
    if(v && wants < scene.slots - firstSlot - 1 && !Wanted(v))     /* (one is always free to replace) */
        want[wants++] = v;
}

/* The views to have in memory: this one, those next to it with the way you last
 * went first, and as far as they are here already, those next to them. */
static void MakeWants(void)
{
    static const uint8_t order[4] = {AHEAD, LEFT, RIGHT, BEHIND};
    static uint16_t exits[4];
    uint8_t i, k, slot, close;

    wants = 0;
    Want(shown);
    Want(view.exits[lastWay]);
    for(i = 0; i < 4; i++)
        Want(view.exits[order[i]]);
    close = wants;
    for(i = 1; i < close; i++) {
        slot = SlotOf(want[i]);
        if(slot == 0xFF)
            continue;
        POKE(BANK_REG, scene.slotBank + slot * scene.slotBanks + RECORD_BANK);
        for(k = 0; k < 4; k++)
            exits[k] = ((uint16_t *)(RECORD + RECORD_EXITS))[k];
        for(k = 0; k < 4; k++)
            Want(exits[k]);
    }
}

#define BLOCK(bank, at) ((uint16_t)(((bank) ? 0x800 : 0) + ((at) >> 5)))
static void Sprite(uint8_t n, uint16_t at, uint16_t x, uint8_t y, uint8_t size, uint8_t on);

/* LOADING, at the bottom: what you see, or are to see, isn't here yet. */
#define WAIT_AT 0xF9C0u          /* $1F9C0, the 64 bytes behind the frame's tiles: D and N, which the counter's font lacks */
#define WAIT_SPRITE 80
static uint8_t waiting;

static void Waiting(uint8_t on)
{
    static const uint16_t at[7] = {FONT + 15 * 32, FONT, FONT + 14 * 32, WAIT_AT, FONT + 20 * 32, WAIT_AT + 32, FONT + 19 * 32};
    uint8_t i;

    if(on != waiting) {
        waiting = on;
        for(i = 0; i < 7; i++)
            Sprite(WAIT_SPRITE + i, BLOCK(1, at[i]), 132 + i * 8, 184, 0, on);
    }
}

static void Digits(char *to, uint8_t n)
{
    to[0] = '0' + n / 100;
    to[1] = '0' + n / 10 % 10;
    to[2] = '0' + n % 10;
}

/* The first slot that a view there may have. */
static uint8_t LentAt(uint16_t v)
{
    uint8_t n = DOGS(v) ? scene.dogSlots : LENT(PLACE(v));

    return n > firstSlot ? n : firstSlot;
}

/* Open view `v`'s file, for the slot least lately shown that isn't wanted. */
static void StartLoad(uint16_t v)
{
    static char name[] = "places/000/v000.bin";
    uint8_t n = (uint8_t)v;
    uint8_t i, any;
    uint8_t best = 0xFF;

    for(any = 0; best == 0xFF; any = 1)
        for(i = LentAt(v); i < scene.slots; i++) {
            if(slotView[i] && (any ? slotView[i] == shown : Wanted(slotView[i])))
                continue;
            if(best == 0xFF || !slotView[i] || (slotView[best] && slotUsed[i] < slotUsed[best]))
                best = i;
        }
    slotView[best] = 0;
    loadSlot = best;
    loadBank = scene.slotBank + best * scene.slotBanks;
    chunkTo = (uint8_t *)0xA000;
    Digits(name + 7, PLACE(v));
    Digits(name + 12, n);
    cbm_k_setlfs(2, 8, 2);
    cbm_k_setnam(name);
    cbm_k_open();
    loading = v;
}

/* ---- What is heard in the films, a file each, in FILM_BANKS from voiceBank. */
static uint8_t filmReading, filmHeard;       /* the film whose sound is being read, or is there */
static uint16_t filmBlocks;                  /* 128s of it */
static uint8_t filmFrom;                     /* the first of its banks */
static uint8_t restSlots;                    /* that it takes */
static uint8_t filmRest;                     /* or of those with the rest of a long one, which is being read */

static void StopLoad(void)
{
    if(loading || filmReading) {
        cbm_k_close(2);
        loading = filmReading = 0;
    }
}

static void StartFilmSound(uint8_t n)
{
    static char name[] = "films/film000.snd";

    StopLoad();
    name[16] = filmRest ? '2' : 'd';
    Digits(name + 10, n);
    cbm_k_setlfs(2, 8, 2);
    cbm_k_setnam(name);
    cbm_k_open();
    filmReading = n;
    filmFrom = filmRest ? filmRest : scene.voiceBank;
    filmHeard = 0;
    filmBlocks = 0;
}

static void MoreFilmSound(void)
{
    uint16_t n;
    uint8_t end;

    cbm_k_chkin(2);
    end = cbm_k_readst();
    n = 0;
    if(!end) {
        POKE(BANK_REG, filmFrom + (uint8_t)(filmBlocks >> 6));
        chunkTo = (uint8_t *)(0xA000 + ((filmBlocks & 63) << 7));
        n = ReadChunk();
        end = cbm_k_readst();
    }
    cbm_k_clrch();
    filmBlocks += n >> 7;
    if(end || !n || filmBlocks >= (filmRest ? REST_BANKS : FILM_BANKS) * 64) {
        filmHeard = filmReading;             /* (if there was no file: silence) */
        cbm_k_close(2);
        filmReading = 0;
    }
}

/* ---- What is heard in a place: a loop of about a minute, a little ahead of what plays. */
#define LOOP_FULL (LOOP_BANKS * 64 - 5)

static uint8_t loopOpen;         /* 0: not, 1: just opened, 2: read from, 3: there is no file */
static uint8_t loopTo;           /* where the next goes: a 512th of */
static uint8_t loopToBank;       /* this bank */

static uint8_t noBare;           /* it has no music: no BARE*.BIN, which is LOOP*.BIN without */

static void OpenLoop(void)
{
    static char name[] = "sounds/loop000.bin";

    if(options.off & NO_SOUND) {
        loopOpen = 3;
        return;
    }
    memcpy(name + 7, options.off & NO_MUSIC && !noBare ? "bare" : "loop", 4);
    Digits(name + 11, PLACE(shown));
    cbm_k_setlfs(3, 8, 3);
    cbm_k_setnam(name);
    cbm_k_open();
    loopOpen = 1;
}

/* So many more 128s of it are there. */
static void Looped(uint8_t n)
{
    loopTo += n;
    if(loopTo >= 64) {
        loopTo = 0;
        if(++loopToBank == LOOP_BANKS)
            loopToBank = 0;
    }
    LoopAdd(n);
}

/* Read 512 bytes more of it, if there is room. */
static void MoreLoop(void)
{
    uint8_t *keep = chunkTo;
    uint16_t n;
    uint8_t end;

    if(LoopFill() > LOOP_FULL)
        return;
    if(!loopOpen)
        OpenLoop();
    POKE(BANK_REG, scene.loopBank + loopToBank);
    chunkTo = (uint8_t *)(0xA000 + ((uint16_t)loopTo << 7));
    if(loopOpen == 3) {
        for(n = 0; n < 128; n++)
            chunkTo[n] = 0;
    } else {
        cbm_k_chkin(3);
        end = cbm_k_readst();
        n = end ? 0 : ReadChunk();
        if(!end)
            end = cbm_k_readst();
        cbm_k_clrch();
        if(end || !n) {
            cbm_k_close(3);
            if(!n && loopOpen == 1 && options.off & NO_MUSIC && !noBare)
                noBare = loopOpen = 2;       /* (the other, then) */
            loopOpen = n || loopOpen == 2 ? 0 : 3;
        } else {
            loopOpen = 2;
        }
    }
    chunkTo = keep;
    Looped(n >> 7);
}

static void NoLoop(void)
{
    if(loopOpen == 1 || loopOpen == 2)
        cbm_k_close(3);
    loopOpen = 3;
    loopTo = loopToBank = 0;
    LoopReset();
}

/* You are in another place: another loop. */
static void NewLoop(void)
{
    uint8_t i;

    NoLoop();
    loopOpen = noBare = 0;
    for(i = 0; i < 24; i++)      /* a second */
        MoreLoop();
}

/* Read a little more of the view being loaded: 512 bytes at most. */
static void LoadMore(void)
{
    uint16_t n;
    uint8_t end;

    cbm_k_chkin(2);
    POKE(BANK_REG, loadBank);
    n = ReadChunk();
    end = cbm_k_readst();
    cbm_k_clrch();               /* the keyboard reads this channel too */
    chunkTo += n;
    if((uint16_t)chunkTo >= 0xC000) {
        chunkTo -= 0x2000;
        ++loadBank;
    }
    if(end || !n) {
        if(loadBank >= scene.slotBank + loadSlot * scene.slotBanks + RECORD_BANK) {
            slotView[loadSlot] = loading;    /* (else the file is not there) */
            slotUsed[loadSlot] = uses;
        }
        StopLoad();
    }
}

static void Tables(void);

static void CloseFoe(void)
{
    if(foeOpen == 1)
        cbm_k_close(FOE_FILE);
    foeOpen = foeBanks = 0;
}

static void CloseGuest(void)
{
    if(guest && guestBanks != 255)
        cbm_k_close(GUEST_FILE);
}

/* The banks from headBank are for `who` now: it is read as there is time. 0: for nobody. */
static void Guest(uint8_t who)
{
    static char name[] = "people/head000.bin";

    if(who == guest)
        return;
    CloseGuest();
    guest = who;
    guestBanks = 0;
    guestTo = (uint8_t *)0xA000;
    if(who != DOG) {
        Tables();
        if(!who) {
            guestBanks = 255;
            return;
        }
        Digits(name + 11, second && who == talker ? who + 100 : who);
        POKE(BANK_REG, scene.headBank);
        face.magic = 0;
    }
    cbm_k_setlfs(GUEST_FILE, 8, GUEST_FILE);
    cbm_k_setnam(who == DOG ? "people/dog.bin" : name);
    cbm_k_open();
}

/* You are in another place: who needs those banks, and are some of the views' slots lent to the dog or to who can be fought? */
static void NewGuest(void)
{
    uint8_t i = PLACE(shown);
    uint8_t who = TALKER(i);
    uint8_t lent = LENT(i);

    NewFoe();
    talker = who;
    if(!who && !second && (!lent || guest != DOG))
        who = guest;
    if(second != SECOND(i)) {                /* (another file: with him who is behind, or without) */
        CloseGuest();
        guest = 0;
        guestBanks = 255;
        second = SECOND(i);
    }
    if(DOGS(shown))
        who = DOG;
    if(who == DOG)
        lent = scene.dogSlots;
    if(firstSlot && guest != DOG && packPlace != PACK_OF) {
        CloseFoe();                          /* he had them, and isn't here any more */
        packPlace = 255;
    }
    if(lent > firstSlot) {                   /* (the view shown is in none of those: StartLoad) */
        if(loading && loadSlot < lent)
            StopLoad();
        for(i = 0; i < lent; i++)
            slotView[i] = 0;
        settled = 0;
    }
    firstSlot = lent;
    Guest(who);
}

/* 512 bytes more of a file, to *to in `bank`. 1: it has come to the next bank, 2: that is all. */
static uint8_t MoreOf(uint8_t name, uint8_t bank, uint8_t **to)
{
    uint8_t *keep = chunkTo;
    uint16_t n;
    uint8_t r = 0;

    cbm_k_chkin(name);
    POKE(BANK_REG, bank);
    chunkTo = *to;
    n = ReadChunk();
    if(cbm_k_readst() || !n)
        r = 2;
    cbm_k_clrch();
    chunkTo += n;
    if((uint16_t)chunkTo >= 0xC000) {
        chunkTo -= 0x2000;
        r |= 1;
    }
    *to = chunkTo;
    chunkTo = keep;
    if(r & 2)
        cbm_k_close(name);
    return r;
}

static void MoreGuest(void)
{
    uint8_t r = MoreOf(GUEST_FILE, scene.headBank + guestBanks, &guestTo);

    if(r & 1 && ++guestBanks == 1 && guest == DOG) {
        POKE(BANK_REG, scene.headBank);
        memcpy(&dog, (void *)0xA000, sizeof dog);
        Tables();
    }
    if(r & 2)
        guestBanks = 255;
}

/* And of him who can be fought here. */
static void MoreFoe(void)
{
    static char name[] = "people/foe000.bin";
    uint8_t r;

    if(!foeOpen) {
        Digits(name + 10, packPlace);
        cbm_k_setlfs(FOE_FILE, 8, FOE_FILE);
        cbm_k_setnam(name);
        cbm_k_open();
        foeOpen = 1;
        foeBanks = 0;
        foeTo = (uint8_t *)0xA000;
        return;
    }
    r = MoreOf(FOE_FILE, scene.foeBank + foeBanks, &foeTo);
    if(r & 1 && ++foeBanks == scene.foeRoom)
        foeBanks += scene.foeJump;
    if(r & 1 && foeBanks == 1) {
        POKE(BANK_REG, scene.foeBank);
        memcpy(&pack, (void *)0xA000, sizeof pack);
        if(patrols)
            Tables();
    }
    if(r & 2)
        foeOpen = foeBanks ? 2 : 3;
}

static uint8_t FoeHas(uint8_t bank)          /* it and the next are here? */
{
    return foeOpen == 2 || (foeOpen == 1 && bank + 1 < foeBanks);
}

/* Between the farmer's steps: get on with the views round about. */
static void Prefetch(void)
{
    static uint8_t turn;
    uint8_t i;
    uint8_t film;

    if(LoopFill() <= LOOP_FULL) {
        MoreLoop();
        return;
    }
    if((guestBanks != 255 || FoeWanted()) && (late || (turn ^= 1))) {   /* (the two take turns) */
        if(HeadWanted())
            MoreGuest();
        else
            MoreFoe();
        return;
    }
    if(loading) {
        LoadMore();
        return;
    }
    if(filmReading) {
        MoreFilmSound();
        return;
    }
    film = view.films[AHEAD];
    if(film && SlotOf(ahead) == 0xFF)
        film = 0;
    if(canTalk > 1 && canTalk < 5 && useFilm)
        film = useFilm;
    if(film && filmHeard != film) {
        StartFilmSound(film);
        return;
    }
    if(settled)
        return;
    MakeWants();
    for(i = 1; i < wants; i++)
        if(SlotOf(want[i]) == 0xFF) {
            StartLoad(want[i]);
            return;
        }
    settled = 1;
}

/* Such a picture into the hidden one. `first`: the view's bank. */
static void Over(uint8_t first, Tiles *t)
{
    static uint8_t k;
    static uint16_t at;

    srcBank = first + t->bank;
    srcPtr = (uint8_t *)t->at;
    at = (t->row * 40 + t->col) * 32u + (picture ? 0 : 0x9000);
    for(k = t->rows; k; --k) {
        first = !picture && at < 0x9000;
        VramAt(first, at);
        POKE(VERA_CTRL, 1);
        POKE(VERA_L, (uint8_t)at);
        POKE(VERA_M, (uint8_t)(at >> 8));
        POKE(VERA_H, 0x10 | first);
        POKE(VERA_CTRL, 0);
        Stamp(t->cols);
        at += 40 * 32;
    }
}

static void Things(uint8_t first)    /* those in the view, and its obstacles */
{
    static uint8_t i;
    static Thing *t;

    chosen = 0xFF;
    pickNew = 1;
    for(i = 0; i < view.things; i++) {
        t = &view.thing[i];
        if(!t->object)
            continue;
        if(chosen == 0xFF && t->x != 255)
            chosen = i;
        Over(first, &t->tiles);
    }
    for(i = 0; i < view.patches; i++)
        if(view.patch[i].tiles.rows)
            Over(first, &view.patch[i].tiles);
}

/* ---- What you strike with is on layer 1, two pictures of it by turns, in the place of the hidden picture: when that is
 * needed for something else, it has to go. */
#define ARMS_TWO   0x2800u       /* the second's tiles, after 319 and an empty one */
#define ARMS_MAP   0x5000u       /* and its map: the first has the picture's */
#define BLOOD_AT   0x6000u       /* (two, by turns too) */
#define HIDDEN (picture ? 0 : 0x9000u)
static uint8_t armsOn, armsNew;  /* it is to be seen; there is a new picture for the next Swap */
static uint8_t armsTwo, armsMap, armsTile;

static void HideSprites(uint8_t first, uint8_t end)
{
    for(; first < end; first++) {
        VramAt(1, 0xFC00 + first * 8 + 6);
        POKE(VERA_DATA0, 0);
    }
}

static void ArmsOff(void)
{
    if(armsOn)
        POKE(DC_VIDEO, PEEK(DC_VIDEO) & ~0x20);
    armsOn = armsNew = swing = bloodStep = 0;
    HideSprites(BLOOD, BLOOD + 1);
    if(hasBook)
        HideSprites(RUNE_SPRITES, RUNE_SPRITES + 3);
}

static void ArmsPicture(uint8_t i)           /* 0: at rest */
{
    uint16_t at = HIDDEN;
    uint8_t k;
    uint8_t *p;

    if(!armsOn) {                /* what is around them, and the map's edge, which shows */
        VramAt(at + ARMS_MAP + 25 * 128 < at, at + ARMS_MAP + 25 * 128);
        for(k = 0; k < 64; k++) {
            POKE(VERA_DATA0, 319 & 0xFF);
            POKE(VERA_DATA0, 319 >> 8);
        }
        for(p = (uint8_t *)at; ; p += ARMS_TWO) {
            VramAt(0, (uint16_t)p + 319 * 32u);
            for(k = 0; k < 32; k++)
                POKE(VERA_DATA0, 0);
            if((uint16_t)p != at)
                break;
        }
    }
    POKE(BANK_REG, scene.armsBank);
    srcBank = scene.armsBank + PEEK(ARMS_BANKS + i);
    p = (uint8_t *)((uint16_t)PEEK(ARMS_PAGES + i) << 8);
    POKE(BANK_REG, srcBank);
    for(k = 0; k < 25; k++) {
        headFirst[k] = p[k];
        headCount[k] = p[k + 25];
    }
    headTiles = *(uint16_t *)(p + 50);
    srcPtr = p + 52;
    headTileBank = scene.armsBank + arms.tiles;
    armsTwo ^= 1;
    headMapHi = 0;
    if(armsTwo) {
        headMap = (at + ARMS_MAP) >> 8;
        at += ARMS_TWO;
    } else {
        headMap = picture ? 0x80 : 0x10;
        headMapHi = !picture;
    }
    armsMap = headMap >> 1 | headMapHi << 7;
    armsTile = at >> 11 << 2;
    VramAt(0, at);
    ArmsFrame();
    armsNew = 1;
}

/* The record of the view shown, as things are now. */
static void Record(void)
{
    uint8_t i;
    uint8_t first = scene.slotBank + SlotOf(shown) * scene.slotBanks;

    POKE(BANK_REG, first + RECORD_BANK);
    memcpy(&view, RECORD, sizeof view);
    for(i = 0; i < view.items; i++)
        view.item[i].bank += first;
    view.item[0].bank = scene.ledBank;
    if(game.led != COW)
        view.item[0].stride = 0;             /* (hides nothing) */
    InRules(Settle);
    InRules(Useful);
}

/* The picture in that slot goes to VERA, where it isn't seen yet: ShowPicture() does that. */
static void ToScreen(uint8_t slot)
{
    uint8_t first = scene.slotBank + slot * scene.slotBanks;

    ArmsOff();
    VramAt(0, picture ? 0 : 0x9000);
    upBank = first;              /* 500 x 64 bytes */
    upPage = 0;
    upTiles = 0;
    Upload();
    upBank += 2;
    upTiles = 244;
    Upload();
    srcBank = first + RECORD_BANK;
    srcPtr = (uint8_t *)0xA000;
    VramAt(!picture, picture ? 0x8000 : 0x1000);
    CopyMap();
    moved = first + RECORD_BANK;
}

/* Make view `v` ready in VERA's other picture. The next Swap shows it. */
static void GoTo(uint16_t v)
{
    uint8_t slot = SlotOf(v);
    clock_t since;

    if(slot == 0xFF) {
        if(loading != v) {
            StopLoad();
            StartLoad(v);
        }
        since = clock();
        while(loading) {
            LoadMore();
            if(LoopFill() < 128)
                MoreLoop();
            if(clock() - since > 20)
                Waiting(1);
        }
        slot = SlotOf(v);
        if(slot == 0xFF)
            return;
    }
    shown = v;
    slotUsed[slot] = ++uses;

    ToScreen(slot);
    Record();
    Things(moved - RECORD_BANK);
    settled = 0;
    MakeWants();
    if((loading && !Wanted(loading)) || (filmReading && filmReading != view.films[AHEAD]))
        StopLoad();
}

/* A sprite's size for `n` pixels (8, 16, 32 or 64), as VERA's 0-3. */
static uint8_t SizeFor(uint8_t n)
{
    return n <= 8 ? 0 : n <= 16 ? 1 : n <= 32 ? 2 : 3;
}

/* Clear what the scenery in front of `depth` hides of a column of sprites `width`
 * (set by Column) pixels wide and `tall` rows high, at `x`, `y` on the screen and `at` in VRAM. */
static void Hide(uint16_t at, uint16_t x, uint8_t y, uint8_t tall, uint16_t depth)
{
    static uint8_t left, right, end, i;
    static uint8_t from, to, top, bottom;
    static uint16_t put;
    static Item *o;

    left = x >> 2;
    right = left + (width >> 2);
    end = y + tall;
    o = view.item;
    for(i = view.items; i; --i, ++o) {
        if(o->depth > depth)     /* they are in order */
            break;
        if(o->x >= right || o->y >= end)
            continue;
        to = o->x + o->stride;
        bottom = o->y + o->rows;
        if(to <= left || bottom <= y)
            continue;
        from = o->x < left ? left : o->x;
        if(to > right)
            to = right;
        top = o->y < y ? y : o->y;
        if(bottom > end)
            bottom = end;
        groups = to - from;
        rows = bottom - top;
        stride = o->stride;
        srcBank = o->bank;
        srcPtr = (uint8_t *)(o->at + (uint16_t)(uint8_t)(top - o->y) * stride + (from - o->x));
        put = at + (uint16_t)(uint8_t)(top - y) * width + ((from - left) << 2);
        dstLo = (uint8_t)put;
        dstMid = put >> 8;
        MaskColumn();
    }
}

/* One column of sprites: `code` (its width, as SizeFor has it) by `tall` rows drawn, and rows up
 * to a whole number of sprites cleared. Returns its end in VRAM. */
static uint16_t Column(uint16_t at, uint8_t code, uint16_t x, uint8_t y, uint8_t tall, uint16_t depth)
{
    uint8_t left = tall;
    uint8_t size, high;
    uint8_t shift = code + 3;
    uint16_t put = at;
    uint16_t a;
    uint8_t *s = sprites + spriteCount * 8;
    uint8_t sy = y;

    dstLo = (uint8_t)at;
    dstMid = at >> 8;
    dstHi = 1;
    groups = 2 << code;
    rows = tall;
    startY = 0;
    ScaleColumn();
    PHASE(2)

    do {                         /* the sprites that show it */
        size = SizeFor(left > 64 ? 64 : left);
        high = 8 << size;
        s[0] = put >> 5;
        s[1] = 0x88 | (put >> 13);          /* 8 bpp, $1xxxx */
        s[2] = (uint8_t)x;
        s[3] = x >> 8;
        s[4] = sy;
        s[5] = 0;
        s[6] = 0x08;             /* (behind layer 1) */
        s[7] = size << 6 | code << 4;
        s += 8;
        ++spriteCount;
        put += (uint16_t)high << shift;
        sy += high;
        if(left <= high) {
            if(left < high) {
                rows = high - left;
                a = at + ((uint16_t)tall << shift);
                dstLo = (uint8_t)a;
                dstMid = a >> 8;
                ClearRows();
            }
            left = 0;
        } else {
            left -= high;
        }
    } while(left);
    width = 8 << code;
    Hide(at, x, y, tall, depth);
    PHASE(3)
    return put;
}

/* v x scale, rounded towards zero as the PC game's division is. */
static int16_t Project(int16_t v, uint32_t scale)
{
    if(v < 0)
        return -(int16_t)(((uint32_t)(uint16_t)-v * scale) >> 16);
    return (int16_t)(((uint32_t)(uint16_t)v * scale) >> 16);
}

/* Whose frames, how high he is, and are they half his size, and to be mirrored? */
static struct {
    uint8_t bank, page, x, y, w, h;
} pose;
static uint8_t dogs, castHeight, half, mirror;

static void Pose(const Cast *cast, uint8_t f, uint8_t first)
{
    pose.bank = first + cast->frameBank[f];
    pose.page = cast->framePage[f];
    pose.x = cast->frameX[f];
    pose.y = cast->frameY[f];
    pose.w = cast->frameW[f];
    pose.h = cast->frameH[f];
}

/* Draw that into the hidden set, `depth` ahead and `lateral` to
 * the side of the view: no sprites if he is out of it. */
static uint16_t actorDepth;
static int16_t actorAside, actorX, actorY, actorW, actorH;       /* (no width: he isn't seen) */

#pragma code-name(push, "SEEN")
static void Measure(void)        /* those of the picture on the screen, and how CopyFrame and ScaleColumn are to make it */
{
    static uint16_t fw, fh, least, end, depth;
    static uint32_t scale;
    static int16_t x, y, w, h;
    static uint8_t skip, part;

    fw = pose.w;
    fh = pose.h;
    end = (fw << 8) - 1;         /* where a mirrored one starts */
    skip = 0;
    depth = actorDepth;
    actorW = 0;
    spriteCount = 0;
    top = 200;
    if(depth < NEAR || depth > FAR)
        return;
    if(half) {
        fw <<= 1;
        fh <<= 1;
    }
    if(depth < (dogs ? WHOLE_DOG : WHOLE))
        depth = dogs ? WHOLE_DOG : WHOLE;
    if(fw > 128) {               /* most a set has room for: 192 x 96, or 128 x 160 */
        least = fw * (FOCAL / 4) / (192 / 4);
        if(least < fh * (FOCAL / 4) / (96 / 4))
            least = fh * (FOCAL / 4) / (96 / 4);
        if(least > fw * (FOCAL / 4) / (128 / 4))
            least = fw * (FOCAL / 4) / (128 / 4);
        if(depth < least)
            depth = least;
    } else if(half && !dogs) {   /* 160 high at most, too, or no wider than a column and a half */
        least = fh * (FOCAL / 4) / (160 / 4);
        end = fw * (FOCAL / 4) / (92 / 4);
        if(least > end)
            least = end;
        end = (pose.w << 8) - 1;
        if(depth < least)
            depth = least;
    }
    scale = ((uint32_t)FOCAL << 16) / depth + 1;
    x = pose.x;
    if(mirror)
        x = 320 - x - fw;
    x = 160 + Project(actorAside - (160 - x), scale);
    y = 100 + Project(castHeight - 200 + view.height + (int16_t)pose.y, scale);
    w = (fw * scale) >> 16;
    h = (fh * scale) >> 16;
    if(x >= 320 || x + w <= 0 || y >= 200 || y < 0)
        return;
    if(y + h > 200)
        h = 200 - y;
    top = (uint8_t)y;
    if(x + w > 320)
        w = 320 - x;
    bodyLeft = x < 0 ? 0 : x >> 1;
    bodyRight = (x + w - 1) >> 1;
    bodyTop = top;
    bodyBottom = top + h - 1;

    stepX = depth * 2 + depth * 18 / 55;         /* depth * 512 / FOCAL, in 16 bits */
    if(half)
        stepX >>= 1;
    stepY = stepX >> 1;
    startXHi = 0;
    if(x < 0) {                  /* he starts off the screen */
        startX = (uint16_t)(-x) * stepY;
        w += x;
        x = 0;
    } else {
        /* The sprites start on a multiple of 4 pixels, as the masks' bytes and
         * VERA's cache do; he starts up to 3 pixels in. */
        skip = (uint8_t)x & 3;
        x &= ~3;
        w += skip;
        startX = -(skip * stepY);
        if(skip)
            startXHi = 7;
    }
    if(!dogs && h > 96 && w > 128) {     /* a step, arms swinging: their ends don't fit */
        part = (uint8_t)(w - 128) >> 1 & ~3;
        x += part;
        startX += part * stepY;
        if(part)
            startXHi = 0;
        w = 128;
    }
    if(mirror) {
        startX = end - startX;
        startXHi = 0;
        stepX = -stepX & 0x7FFF;
    }
    actorDepth = depth;
    actorX = x;
    actorY = y;
    actorW = w;
    actorH = h;
}
#pragma code-name(pop)

static void DrawActor(uint16_t depth, int16_t lateral)
{
    int16_t x, w;
    uint8_t y, h, part, tall;
    uint16_t at = set ? SETS_AT + SET_SIZE : SETS_AT;

    actorDepth = depth;
    actorAside = lateral;
    InSeen(Measure);
    if(!actorW)
        return;
    depth = actorDepth;
    x = actorX;
    y = (uint8_t)actorY;
    w = actorW;
    h = (uint8_t)actorH;

    PHASE(0)
    upBank = pose.bank;
    upPage = pose.page;
    CopyFrame();
    PHASE(1)

    setEnd = at + SET_SIZE;
    tall = h & 63;               /* a column's sprites */
    if(tall)
        tall = 8 << SizeFor(tall);
    tall += h & 0xC0;
    while(w > 0) {
        part = w > 64 ? 3 : SizeFor((uint8_t)w);
        if(setEnd - at < (uint16_t)tall << (part + 3)) {
            if(dogs)             /* (half a dog is worse than none) */
                spriteCount = 0;
            break;
        }
        at = Column(at, part, x, y, h, depth);
        x += 64;
        w -= 64;
        if(mirror)
            startX -= stepY * 64;
        else
            startX += stepY * 64;            /* (16 bits: 256 columns, and he has 131) */
        startXHi = 0;
    }
    FxOff();
}

/* ---- The farmer stands where he is. But if you are near, now and then he takes a step, if that leaves him not too
 * near and not too far, as in the PC game (which would let him come nearer still, where he would not fit the sprites). */
static const int8_t stepsX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
static const int8_t stepsZ[8] = {1, 1, 0, -1, -1, -1, 0, 1};

/* May he not go to that cell of the ground? */
static uint8_t Wall(uint16_t col, uint16_t row)
{
    static uint8_t bank, here;
    static uint16_t at;

    at = row * 40 + (col >> 3);
    if(at >= 8000)
        return 1;
    bank = PEEK(BANK_REG);
    POKE(BANK_REG, scene.foeBank + 1);
    here = PEEK(0xA000 + at);
    POKE(BANK_REG, bank);
    return here & 0x80 >> (col & 7);
}

static uint16_t Away(int16_t a, int16_t b)
{
    a -= b;
    return a < 0 ? -a : a;
}


static uint8_t GuestHas(uint8_t bank)        /* his bank and the next are here? */
{
    return guest == DOG && (guestBanks == 255 || bank + 1 < guestBanks);
}

/* A sound at (x, z), as loud as that is near, by the game's sum. */
static void SoundAt(int16_t x, int16_t z, uint8_t bank, uint8_t page, uint8_t blocks)
{
    int16_t dx = x - view.x;
    int16_t dz = z - view.z;
    uint16_t away = (uint16_t)(dx < 0 ? -dx : dx) + (uint16_t)(dz < 0 ? -dz : dz);

    if(away >= 0x2000)
        return;
    tablePage = 0xA0 + (uint8_t)((uint16_t)~(away << 3) >> 11);         /* 32 volumes */
    stepBank = bank;
    stepPage = page;
    stepBlocks = blocks;
    StepSound();
}

/* The farmer's work is heard, or the dog, or how he fights. */
static void Steps(void)
{
    uint8_t i;

    if(!foe || foe->how == DEAD)
        return;
    if(patrols || foe->how == ANGRY)
        for(i = 0; i < FOE_CUES; i++)
            if(pack.cueAnim[i] == anim && pack.cueFrame[i] == frame && FoeHas(pack.cueBank[i]))
                SoundAt(hisX, hisZ, scene.foeBank + pack.cueBank[i], pack.cuePage[i], pack.cueSize[i]);
    if(DOGS(shown)) {
        for(i = 0; i < MAX_CUES; i++)
            if(dog.cueFrame[i] == dogFrame && (dog.cueKind[i] ? anim == STANDS || anim == 5 : anim == 1) && GuestHas(dog.cueBank[i]))
                SoundAt(hisX, hisZ, scene.headBank + dog.cueBank[i], dog.cuePage[i], dog.cueSize[i]);
    } else if(anim == STANDS && !patrols) {
        for(i = 0; i < scene.steps; i++)
            if(scene.stepFrame[i] == (pacing ? frame | 128 : frame))
                SoundAt(hisX, hisZ, scene.soundBank + scene.stepBanks[i], scene.stepPages[i], scene.stepSize[i]);
    }
}

static int16_t High(int16_t a, int16_t b)    /* the PC game's imul: the high word */
{
    if(!b)
        return 0;
    if(b == 16384)               /* (looking along an axis: much the quickest) */
        return a >> 2;
    if(b == -16384)
        return -a >> 2;
    return (int16_t)(((int32_t)a * b) >> 16);
}

static void Draw(void)
{
    static const int16_t sines[10] = {0, 11585, 16384, 11585, 0, -11585, -16384, -11585, 0, 11585};
    int16_t sine = sines[view.facing];
    int16_t cosine = sines[view.facing + 2];
    int16_t dx = hisX - view.x;
    int16_t dz = hisZ - view.z;
    int16_t depth = High(dx, sine) + High(dz, cosine);
    uint8_t way = (facing - view.facing) & 7;
    uint8_t f;
    uint8_t *p;

    dogs = DOGS(shown);
    dx = High(dx, cosine) - High(dz, sine);
    if(depth <= NEAREST || !foe)
        depth = 0;
    else if(depth < NEAR)        /* (smaller than he should be, but he can be seen, and struck) */
        depth = NEAR;
    late = depth >= NEAR && depth < FAR && dx < depth && -dx < depth;
    mirror = 0;
    half = 1;
    if(!dogs && !patrols && (anim == STANDS || pacing)) {
        half = 0;
        f = frame;
        if(pacing)
            f += scene.frames + ((paceWay - view.facing + 4) & 7) * PACE;
        if(!FoeHas(scene.farmer.frameBank[f]))       /* (it is being read: he stands still) */
            f = 0;
        if(!FoeHas(scene.farmer.frameBank[f]))
            depth = 0;
        Pose(&scene.farmer, f, scene.foeBank);
    } else if(dogs && (anim == 1 || anim == STANDS || anim == 5)) {
        if(anim != 1) {
            half = 0;
            way = 5;
        } else if(way > 4) {
            way = 8 - way;
            mirror = 1;
        }
        f = 0;
        if(guest != DOG || !guestBanks)
            depth = 0;
        else
            f = dog.first[way] + dogFrame / dog.keep[way];
        if(!GuestHas(dog.cast.frameBank[f]))
            depth = 0;
        Pose(&dog.cast, f, scene.headBank);
    } else if(!FoeHas(1)) {
        depth = 0;
    } else {                     /* he fights, or lies there */
        f = anim == 7 ? pack.first[7] + way : (anim == 1 ? pack.walk[way] : pack.first[anim]) + frame / pack.keep[anim];
        POKE(BANK_REG, scene.foeBank);
        pose.bank = PEEK(FRAME_BANKS + f);
        if(!FoeHas(pose.bank)) {             /* (it is being read: the first there is, he stands) */
            f = 0;
            pose.bank = PEEK(FRAME_BANKS);
        }
        pose.page = PEEK(FRAME_PAGES + f);
        if(FoeHas(pose.bank)) {
            pose.bank += scene.foeBank;
            POKE(BANK_REG, pose.bank);
            p = (uint8_t *)(((uint16_t)(0xA0 + pose.page) << 8) + FRAME_BOX);
            pose.x = p[0];
            pose.y = p[1];
            pose.w = p[2];
            pose.h = p[3];
        } else {
            depth = 0;
        }
    }
    castHeight = patrols ? pack.height : dogs ? scene.dogHeight : scene.height;
    if(depth || foeOpen == 3)
        late = 0;
    DrawActor(depth, dx);
}

static uint16_t Line(void)       /* the one VERA is drawing: 0-524, the blank from 480 */
{
    uint8_t low = PEEK(SCANLINE);
    return PEEK(VERA_IEN) & 0x40 ? low | 0x100 : low;
}

/* When a step is ready after its frame began (he is near): it can still be shown
 * if VERA has not come to him yet, and else once it has gone past the picture. */
static void WaitForBeam(void)
{
    uint8_t first = top < topShown ? top : topShown;
    uint16_t line = Line();

    if(moved || armsNew) {
        if(line < 480)
            waitvsync();
        return;
    }
    if(line >= 440 || line + 12 < 40 + first * 2)
        return;
    while(Line() < 440)
        ;
}

static void ShowPicture(void)
{
    srcBank = moved;
    VramAt(1, 0xFA00 + 64 * 2);
    CopyPalettes();
    picture ^= 1;
    POKE(L0_MAP, picture ? 0x11000 >> 9 : 0x08000 >> 9);
    POKE(L0_TILE, picture ? 0x9000 >> 11 << 2 : 0);
    moved = 0;
}

/* Show the set just drawn. The caller waited for a time to. */
static void Swap(void)
{
    uint8_t i;
    uint8_t n = spriteCount * 8;

    if(moved)                    /* the new picture first: it has to be in time */
        ShowPicture();
    if(armsNew) {
        POKE(L1_CONFIG, 0x12);
        POKE(L1_MAP, armsMap);
        POKE(L1_TILE, armsTile);
        POKE(DC_VIDEO, PEEK(DC_VIDEO) | 0x20);
        armsOn = 1;
        armsNew = 0;
    }
    VramAt(1, 0xFC00 + BODY * 8);
    CopySprites(n);
    for(i = spriteCount; i < spritesShown; i++) {
        POKE(VERA_L, (BODY + i) * 8 + 6);
        POKE(VERA_DATA0, 0);
    }
    spritesShown = spriteCount;
    topShown = top;
    set ^= 1;
}

static void HudSprite(uint8_t n, uint8_t glyph, uint16_t x, uint8_t y, uint8_t on)
{
    VramAt(1, 0xFC00 + (HUD + n) * 8);
    POKE(VERA_DATA0, (uint8_t)((FONT >> 5) + glyph));
    POKE(VERA_DATA0, 0x08 | (FONT + glyph * 32u) >> 13);
    POKE(VERA_DATA0, (uint8_t)x);
    POKE(VERA_DATA0, x >> 8);
    POKE(VERA_DATA0, y);
    POKE(VERA_DATA0, 0);
    POKE(VERA_DATA0, on ? 0x0C : 0);
    POKE(VERA_DATA0, 0);
}

/* A sprite in VRAM's block `at` (of 32 bytes; | 0x8000: 8 bits a pixel) of `size`, as its last byte has it. */
#define EIGHT 0x8000u
#define WIDE  0xB0               /* 64 x 32 */
static void Sprite(uint8_t n, uint16_t at, uint16_t x, uint8_t y, uint8_t size, uint8_t on)
{
    VramAt(1, 0xFC00 + n * 8);
    POKE(VERA_DATA0, (uint8_t)at);
    POKE(VERA_DATA0, at >> 8);
    POKE(VERA_DATA0, (uint8_t)x);
    POKE(VERA_DATA0, x >> 8);
    POKE(VERA_DATA0, y);
    POKE(VERA_DATA0, 0);
    POKE(VERA_DATA0, on ? 0x0C : 0);
    POKE(VERA_DATA0, size);
}

/* `tiles` x 64 bytes of an object, from page `page` of its 12, to VRAM. They are packed: OBJECTS.BIN begins with each
 * one's bank and address, and there each page has how long it is before it. */
#define NAME_PAGE 8              /* (from here on it is its name) */
static void ObjectTo(uint8_t bank, uint16_t at, uint8_t object, uint8_t page, uint8_t tiles)
{
    VramAt(bank, at);
    POKE(BANK_REG, scene.objectBank);
    srcPtr = (uint8_t *)(PEEK(0xA000 + MAX_OBJECTS + object) | (uint16_t)PEEK(0xA000 + 2 * MAX_OBJECTS + object) << 8);
    POKE(BANK_REG, scene.objectBank + PEEK(0xA000 + object));
    for(tiles = page + (tiles >> 2); page; --page, --tiles)
        srcPtr += *(uint16_t *)srcPtr;
    for(; tiles; --tiles)
        Unpack();
}

/* A name, 4 sprites of 64 x 8 where there is room: behind the pictures' maps, in the frame's (which has rows to spare)
 * and behind the counter's digits. */
static void Name(uint8_t n, uint16_t x, uint8_t y, uint8_t object)   /* object + 1, 0 for none */
{
    static const uint8_t banks[4] = {0, 1, 1, 1};
    static const uint16_t at[4] = {0x8D00, 0x1D00, 0xC300, 0xC700};
    uint8_t i;

    for(i = 0; i < 4; i++) {
        if(object)
            ObjectTo(banks[i], at[i], object - 1, NAME_PAGE + i, 4);
        Sprite(n + i, BLOCK(banks[i], at[i]), x + (i >> 1) * 64, y + (i & 1) * 8, 0x30, object);
    }
}

/* What you hold, or the mouse's cursor: 4 sprites of 64 x 8, for which there is room behind the pictures' tiles and
 * maps. As in the PC game what you hold is the cursor, but if you use the keys it is in the corner. */
static uint8_t cursor;           /* the one shown, 0xFF none yet */
static void Held(void)
{
    static const uint8_t banks[4] = {0, 0, 1, 1};
    static const uint16_t at[4] = {0x7E00, 0x8E00, 0x0E00, 0x1E00};
    uint8_t i;

    InRules(Useful);
    pointer = pointing;          /* (from here sound.s has them where the mouse is) */
    cursor = 0xFF;
    for(i = 0; i < 4; i++) {
        if(IN_HAND)
            ObjectTo(banks[i], at[i], held - 1, i * 2, 8);
        Sprite(CURSOR + i, EIGHT | BLOCK(banks[i], at[i]), pointing ? (mouseX - 32) & 0x3FF : 252,
               pointing ? mouseY - 16 + i * 8 : 164 + i * 8, 0x30, IN_HAND && (pointing || !inSatchel));
    }
}

/* The mouse's cursor is `n`, which moves; if you hold something, that. */
static void Cursor(uint8_t n)
{
    static uint8_t step, back;
    static clock_t since;
    uint8_t i, count, new;

    if(!pointing || IN_HAND)
        return;
    new = cursor;
    if(n != cursor) {
        cursor = n;
        step = back = 0;
        count = 0;
    } else {
        if(clock() - since < 5)
            return;
        count = 1;
    }
    since = clock();
    i = n == TURN_RIGHT ? TURN : n;
    if(count && scene.cursorCount[i] > 1) {  /* the next: there and back */
        if(step == scene.cursorCount[i] - 1)
            back = 1;
        if(!step)
            back = 0;
        if(back)
            --step;
        else
            ++step;
    }
    i = scene.cursorFirst[i] + step;
    srcBank = scene.cursorBank + i / 5;
    CursorPicture(i % 5 | (n == TURN_RIGHT ? 0x80 : 0));
    if(new == 0xFF)              /* there was nothing to see */
        for(i = CURSOR; i < CURSOR + 4; i++) {
            VramAt(1, 0xFC00 + i * 8 + 6);
            POKE(VERA_DATA0, 0x0C);
        }
}

/* Where is the mouse, and has a button gone down (mouseHit)? It is there from when it first moves till you use a key. */
static void Mouse(void)
{
    static uint16_t x;
    static uint8_t y, known;

    MouseNow();
    if(!known) {
        known = 1;
        x = mouseX;
        y = mouseY;
    }
    if(!pointing && (mouseHit || mouseX != x || mouseY != y)) {
        pointing = 1;
        pickNew = 1;
        Held();
    }
    x = mouseX;
    y = mouseY;
}

static void KeysNow(void)
{
    if(!pointing)
        return;
    pointing = 0;
    pickNew = 1;
    Held();
}

#define ON_BAG (mouseX < 48 && mouseY < 32)

/* The dog has his bone, but is not out of the way yet. */
#define IN_WAY (PLACE(shown) == KENNEL && foe && game.here.walks == ON_THE_WAY && game.here.how == FRESH && hisZ <= scene.dogPoints[0][1][1] + 1000)

/* What there is to take. */
static void NewPick(void)
{
    static const uint8_t take[4] = {13, 14, 16, 17};
    uint8_t which = !pointing ? chosen : over == SOMETHING ? overWhich : 0xFF;
    Thing *t = &view.thing[which];
    uint8_t on = which != 0xFF;
    uint8_t i;
    uint16_t x = 0;
    uint8_t y = 0;

    pickNew = 0;
    if(on) {
        x = t->x * 2u;
        x = x > 4 ? x - 4 : 0;
        y = t->y > 28 ? t->y - 9 : 20;
    }
    for(i = 0; i < 4; i++)
        HudSprite(9 + i, take[i], 4 + i * 7, 14, on);
    Name(HUD + 14, 36, 11, on ? t->name : 0);
    HudSprite(13, 18, x, y, on && !pointing);
}

static void AllHud(void)         /* after they were all hidden */
{
    Hud();
    NewPick();
    Held();
}

/* ---- The films, in place of the picture. GoTo has made ready what comes after. */
#define FILM_AT   0x2000u        /* $12000: 4 frames, 8 KB apart */
#define FILM_MAPS 0xA000u        /* $1A000: their maps, 1 KB apart */
#define FRAME     7808u
#define FRAME_TILES 7680u

/* The first 512 bytes of the file on channel 2, to `to` in FILM_BANK. 0: there is none. */
static uint8_t FirstSector(uint16_t to)
{
    uint16_t n;
    uint16_t end = to + 512;

    cbm_k_chkin(2);
    POKE(BANK_REG, scene.filmBank);
    chunkTo = (uint8_t *)to;
    do {                         /* (a card gives 512 bytes at once, the emulator's folder 256) */
        n = cbm_k_readst() ? 0 : ReadChunk();
        chunkTo += n;
    } while(n && (uint16_t)chunkTo < end);
    return (uint16_t)chunkTo == end;
}

static void NoFarmer(void)       /* his sprites make way */
{
    waitvsync();
    HideSprites(BODY, BODY + spritesShown);
    spriteCount = spritesShown = 0;
    top = topShown = 200;
}

static uint8_t Skip(void)        /* the space bar or the mouse's button, while channel 2 is being read */
{
    uint8_t k;

    MouseNow();
    if(mouseHit)
        return 1;
    if(!KeyWaiting())
        return 0;
    cbm_k_clrch();
    k = cbm_k_getin();
    cbm_k_chkin(2);
    return k == ' ' || k == 0x0D;
}

/* The four pictures' maps, and where they and their tiles are. */
#pragma code-name(push, "SEEN")
static void FilmMaps(void)
{
    static uint8_t i, r, k;
    static uint16_t at;

    for(i = 0; i < 4; i++) {
        at = FILM_MAPS + i * 0x400u;
        filmMaps[i] = (0x10000 + at) >> 9;
        filmTiles[i] = (0x10000 + FILM_AT + i * 0x2000u) >> 11 << 2;
        for(r = 0; r < 13; r++) {
            VramAt(1, at + r * 64);
            for(k = 0; k < 20; k++) {
                POKE(VERA_DATA0, (r < 12 ? r : 11) * 20 + k);
                POKE(VERA_DATA0, 0);
            }
        }
    }
}
#pragma code-name(pop)

static uint8_t films[4], filmsIn;            /* those to be shown */
static uint8_t under;            /* the Spell Book's page beneath the one that turns, or 0 */

/* What is heard with the intro is in its file, between the pictures, as the card has no time for two so long: n x 512 bytes. */
static void WithIt(uint8_t n)
{
    for(; n; --n) {
        POKE(BANK_REG, scene.loopBank + loopToBank);
        chunkTo = (uint8_t *)(0xA000 + ((uint16_t)loopTo << 7));
        filmLeft = 512;
        StreamRam();
        Looped(4);
    }
}

static void Film(void)           /* the first, and what follows it. Space ends one */
{
    static char name[] = "films/film000.bin";
    uint8_t k, r;
    uint16_t count, i;
    uint8_t n;
    uint8_t second = 0;
    uint16_t at;
    uint8_t beat = 0;
    uint16_t *next;              /* the scene after this one: its colours are before its first picture */

again:
    if(!filmsIn) {
        if(second)
            goto end;
        return;
    }
    n = films[0];
    --filmsIn;
    memmove(films, films + 1, 3);
    if(filmHeard != n) {
        if(filmReading != n)
            StartFilmSound(n);
        Waiting(1);
        while(filmReading) {
            MoreFilmSound();
            if(LoopFill() < 128)
                MoreLoop();
        }
        if(filmBlocks == FILM_BANKS * 64) {
            restSlots = n == END_FILM ? END_REST / scene.slotBanks + 1 : n == START_FILM ? 4 : 3;
            for(k = scene.slots - REST_SLOTS; (uint8_t)(SlotOf(shown) - k) < REST_SLOTS; --k)
                ;
            for(r = 0; r < REST_SLOTS; r++)
                slotView[k + r] = 0;
            settled = 0;
            filmRest = scene.slotBank + k * scene.slotBanks;
            StartFilmSound(n);
            while(filmReading) {
                MoreFilmSound();
                if(LoopFill() < 128)
                    MoreLoop();
            }
            ringFrom = filmRest;
            ringEnd = scene.voiceBank + FILM_BANKS;
            filmFrom = scene.voiceBank;
            filmBlocks += FILM_BANKS * 64;
            filmRest = 0;
        }
    }
    StopLoad();
    while(LoopFill() <= LOOP_FULL)           /* there is no time to while it runs */
        MoreLoop();
    name[9] = under ? under + '0' : 'm';
    Digits(name + 10, n);
    cbm_k_setlfs(2, 8, 2);
    cbm_k_setnam(name);
    cbm_k_open();
    if(!FirstSector(0xA400)) {               /* where CopyPalettes finds them */
        cbm_k_clrch();                       /* (no film) */
        cbm_k_close(2);
        goto again;
    }
    count = *(uint16_t *)(0xA400 + 384);

    NoFarmer();
    InSeen(FilmMaps);

    filmShown = filmLoaded = 0;
    next = (uint16_t *)(0xA400 + 386);
    if(n == INTRO_FILM) {
        filmEach = 5;
        NoLoop();
        WithIt(48);              /* 2.2 seconds */
    }
    for(i = 0; i < count; i++) {
        while(filmOn && (uint8_t)((uint8_t)i - filmShown) > 2)  /* 3 ahead of the one on the screen */
            if(LoopFill() < 128) {               /* (a long one: the loop would run out) */
                r = PEEK(BANK_REG);
                cbm_k_clrch();
                MoreLoop();
                cbm_k_chkin(2);
                POKE(BANK_REG, r);
            }
        POKE(BANK_REG, scene.filmBank);
        if(i && i == *next) {    /* (the one still shown has the other six) */
            VramAt(1, (uint16_t)next & 2 ? 0xFA00 + 160 * 2 : 0xFA00 + 64 * 2);
            filmLeft = 192;
            StreamFrame();
            ++next;
        }
        at = FILM_AT + ((uint8_t)i & 3) * 0x2000u;
        VramAt(1, at);
        filmLeft = FRAME;
        if(!StreamFrame())
            break;
        VramAt(1, at + FRAME_TILES);
        filmTo = FILM_MAPS + ((uint8_t)i & 3) * 0x400u;
        FilmMap();
        filmLoaded = i + 1;
        if(n == INTRO_FILM) {
            if(++beat == 11)
                beat = 0;
            WithIt(beat == 5 || !beat ? 1 : 2);
        }
        if(i == 2) {             /* enough in hand: begin */
            waitvsync();
            srcBank = scene.filmBank;
            VramAt(1, 0xFA00 + 64 * 2);
            CopyPalettes();
            POKE(L0_CONFIG, 0x02);           /* 32 x 32 tiles of 4 bpp */
            POKE(L0_MAP, filmMaps[0]);
            POKE(L0_TILE, filmTiles[0]);
            POKE(DC_VIDEO, PEEK(DC_VIDEO) | 0x10);
            POKE(DC_HSCALE, 32);
            POKE(DC_VSCALE, 31);
            HideSprites(CURSOR, HUD + HUD_SPRITES);
            Waiting(0);
            filmLayer = 0;
            filmShown = filmDue = 1;
            filmWait = filmEach;
            filmOn = 1;
            if(n == INTRO_FILM && sound && !(options.off & NO_SOUND))
                SoundOn();
            if(sound && filmBlocks && !(options.off & NO_SOUND)) {
                tablePage = 0xBF;
                stepBank = filmFrom;
                stepPage = 0xA0;
                stepBlocks = filmBlocks;
                StepSound();
            }
        }
        if(Skip() && i > 9)      /* (it wasn't there yet when you clicked) */
            break;
    }
    while(filmOn && i == count && (uint8_t)((uint8_t)count - filmDue) < 128)
        ;
    cbm_k_clrch();
    cbm_k_close(2);
    waitvsync();
    filmOn = 0;
    filmEach = 4;
    stepBlocks = 0;
    StepSound();
    if(ringEnd)
        ringEnd = filmHeard = 0;             /* (views come where the rest of it was) */
    if(filmsIn) {
        second = 1;
        POKE(DC_VIDEO, PEEK(DC_VIDEO) & ~0x10);
        goto again;
    }
end:
    ShowPicture();
    POKE(L0_CONFIG, 0x12);
    POKE(DC_HSCALE, 64);
    POKE(DC_VSCALE, 64);
    POKE(DC_VIDEO, PEEK(DC_VIDEO) | 0x10);
    if(shown != TITLE_VIEW)
        AllHud();
}

/* ---- Talking to him. */
#define TEXT_AT   0xD000u        /* $1D000: 5 sprites of 2 KB with the words */
#define HEAD_AT   0x2000u        /* $12000, one of the two heads' tiles, */
#define HEAD_MAP  0xA000u        /* and its map */

static uint16_t voiceRead, voiceSize;        /* of the line's 128s */

/* Read some more of his voice if there is room for it among what is still to be heard. */
static void MoreVoice(void)
{
    uint16_t n;

    if(LoopFill() < LOOP_FULL / 2) {         /* (the two take turns) */
        cbm_k_clrch();
        MoreLoop();
        cbm_k_chkin(2);
    }
    if(voiceRead >= voiceSize || voiceRead + StepLeft() > voiceSize + VOICE_BANKS * 64 - 6)
        return;
    POKE(BANK_REG, scene.voiceBank + (uint8_t)((voiceRead >> 6) & (VOICE_BANKS - 1)));
    chunkTo = (uint8_t *)(0xA000 + ((voiceRead & 63) << 7));
    n = ReadChunk();
    if(n)
        voiceRead += n >> 7;
    else
        voiceRead = voiceSize;   /* (the file is short) */
}

/* Colours 0-63, from `from` in the head's first bank. */
static void LowColours(uint16_t from)
{
    uint8_t i;
    const uint8_t *p = (const uint8_t *)from;

    POKE(BANK_REG, headAt);
    VramAt(1, 0xFA00);
    for(i = 0; i < 128; i++)
        POKE(VERA_DATA0, p[i]);
}

/* The view's colours in grey, to where CopyPalettes takes them from FILM_BANK. */
static void MakeGrey(void)
{
    static const uint8_t third[46] = {0,0,1,1,1,2,2,2,3,3,3,4,4,4,5,5,5,6,6,6,7,7,7,8,8,8,9,9,9,
                                      10,10,10,11,11,11,12,12,12,13,13,13,14,14,14,15,15};
    uint8_t *p = (uint8_t *)0xA400;
    uint8_t bank = scene.slotBank + SlotOf(shown) * scene.slotBanks + RECORD_BANK;
    uint8_t i, a, g;

    for(i = 192; i; --i) {
        POKE(BANK_REG, bank);
        a = p[0];
        g = third[(uint8_t)((a >> 4) + (a & 15) + p[1])];
        POKE(BANK_REG, scene.filmBank);
        p[0] = g << 4 | g;
        p[1] = g;
        p += 2;
    }
}

/* What is on the screen makes way, but for the picture, which turns grey; and it all comes back. */
static void Grey(void)
{
    StopLoad();
    ArmsOff();
    MakeGrey();
    NoFarmer();
    srcBank = scene.filmBank;
    VramAt(1, 0xFA00 + 64 * 2);
    CopyPalettes();
    HideSprites(CURSOR, HUD + HUD_SPRITES);
    Waiting(0);
    canTalk = 0;
}

static void UnGrey(void)
{
    srcBank = scene.slotBank + SlotOf(shown) * scene.slotBanks + RECORD_BANK;
    VramAt(1, 0xFA00 + 64 * 2);
    CopyPalettes();
}

/* The two heads' maps: the tiles' numbers, and the empty one around. */
#pragma code-name(push, "SEEN")
static void HeadMaps(void)
{
    static uint8_t b, r, c, in;
    static uint16_t n, tile;

    for(b = 0; b < 2; b++) {
        VramAt(filmMaps[b] >> 7, (uint16_t)filmMaps[b] << 9);
        n = 0;
        for(r = 0; r < 25; r++)
            for(c = 0; c < 64; c++) {
                in = c >= headFirst[r] && c < headFirst[r] + headCount[r];
                tile = in ? n++ : headTiles;
                POKE(VERA_DATA0, (uint8_t)tile);
                POKE(VERA_DATA0, tile >> 8);
            }
        for(c = 0; c < 64; c++) {            /* (its edge shows) */
            POKE(VERA_DATA0, (uint8_t)headTiles);
            POKE(VERA_DATA0, headTiles >> 8);
        }
        n = headTiles * 32u;
        tile = ((uint16_t)(filmTiles[b] >> 2) << 11) + n;
        VramAt(filmTiles[b] >> 7 | tile < n, tile);          /* (a large head's is in the next 64 KB) */
        for(c = 0; c < 32; c++)
            POKE(VERA_DATA0, 0);
    }
}
#pragma code-name(pop)

static void Words(uint8_t on)
{
    uint8_t i;

    for(i = 0; i < 5; i++) {
        VramAt(1, 0xFC00 + (BODY + i) * 8);
        POKE(VERA_DATA0, (uint8_t)((0x10000 + TEXT_AT + i * 2048u) >> 5));
        POKE(VERA_DATA0, (0x10000 + TEXT_AT + i * 2048u) >> 13);     /* 4 bpp */
        POKE(VERA_DATA0, (uint8_t)(i * 64));
        POKE(VERA_DATA0, i >> 2);
        POKE(VERA_DATA0, 0);
        POKE(VERA_DATA0, 0);
        POKE(VERA_DATA0, on ? 0x0C : 0);
        POKE(VERA_DATA0, 0xF0);              /* 64 x 64, colours 0-15 */
    }
}

static void Hush(void)
{
    stepBlocks = 0;
    StepSound();
    ringEnd = 0;
}

/* Number talkBy in the dialogue says line `line`; `first`: his head isn't there yet. Space goes on to the next. */
static uint8_t talkBy;

static void NewHead(void)        /* (till now there may be someone else's) */
{
    waitvsync();
    POKE(DC_VIDEO, PEEK(DC_VIDEO) & ~0x20);
    filmMaps[0] = filmMaps[2] = picture ? 0x08000 >> 9 : 0x11000 >> 9;       /* the hidden picture's */
    filmTiles[0] = filmTiles[2] = picture ? 0 : 0x9000 >> 11 << 2;
    filmMaps[1] = filmMaps[3] = (0x10000 + HEAD_MAP) >> 9;
    filmTiles[1] = filmTiles[3] = (0x10000 + HEAD_AT) >> 11 << 2;
    POKE(BANK_REG, headAt);
    memcpy(headFirst, face.first, 25);
    memcpy(headCount, face.count, 25);
    headTiles = face.tiles;
    headTileBank = headAt + face.tileBank;
    InSeen(HeadMaps);
}

static void Say(uint8_t line, uint8_t first)
{
    static char name[] = "speech/t000s000.bin";
    static uint8_t holds[2];     /* the frame each of the two is */
    static uint8_t turn;         /* the hidden one */
    uint8_t count, wait, i, k, b, f;

    Digits(name + 8, talkBy);
    Digits(name + 12, line);
    cbm_k_setlfs(2, 8, 2);
    cbm_k_setnam(name);
    cbm_k_open();
    if(!FirstSector(0xA000))
        goto end;
    count = PEEK(0xA000);
    wait = PEEK(0xA001);
    voiceSize = PEEK(0xA002) | (uint16_t)PEEK(0xA003) << 8;
    VramAt(1, TEXT_AT);
    filmLeft = 5 * 2048;
    if(!StreamFrame())
        goto end;
    voiceRead = 0;
    if(!sound || options.off & NO_SPEECH)
        voiceSize = 0;
    stepBlocks = 0;
    StepSound();
    filmHeard = 0;               /* (its place is taken) */
    for(i = 0; i < 16; i++)      /* the first 8 KB of what he says */
        MoreVoice();

    if(first) {
        NewHead();
        turn = 0;
        holds[0] = holds[1] = 0xFF;
    }
    for(i = 0; i < count; i++) {
        k = turn + i;            /* filmShown and the others count from `turn` */
        while(filmOn && filmShown < k)       /* till the last one shows, the other is needed */
            MoreVoice();
        b = k & 1;
        POKE(BANK_REG, scene.filmBank);
        f = PEEK(0xA004 + i);
        if(holds[b] != f) {
            holds[b] = f;
            POKE(BANK_REG, headAt);
            srcBank = headAt + face.banks[f];
            srcPtr = (uint8_t *)face.at[f];
            headMap = filmMaps[b] << 1;
            headMapHi = filmMaps[b] >> 7;
            VramAt(filmTiles[b] >> 7, (uint16_t)(filmTiles[b] >> 2) << 11);
            HeadFrame();
        }
        filmLoaded = k + 1;
        if(!i) {
            waitvsync();
            if(first) {
                LowColours(0xA000);
                POKE(L1_CONFIG, 0x12);
            }
            POKE(L1_MAP, filmMaps[b]);
            POKE(L1_TILE, filmTiles[b]);
            Words(!(options.off & NO_WORDS));
            POKE(DC_VIDEO, PEEK(DC_VIDEO) | 0x20);
            filmLayer = 7;
            filmShown = filmDue = k + 1;
            filmWait = wait;
            filmOn = 1;
            if(voiceSize) {
                tablePage = 0xBF;
                stepBank = ringFrom = scene.voiceBank;
                ringEnd = scene.voiceBank + VOICE_BANKS;
                stepPage = 0xA0;
                stepBlocks = voiceSize;
                StepSound();
            }
        }
        MoreVoice();
        if(Skip())
            break;
    }
    while(i == count && filmDue <= (uint8_t)(turn + count) && !Skip())
        MoreVoice();
    filmOn = 0;
    turn = filmShown & 1;
    Hush();
    Words(0);
end:
    cbm_k_clrch();
    cbm_k_close(2);
}

/* VERA shows the edge of the row after picture `n`'s last: it is tile 1000, which is empty. */
static void LastRow(uint8_t n)
{
    uint8_t k;

    VramAt(n, (n ? 0x1000 : 0x8000) + 25 * 128);
    for(k = 0; k < 64; k++) {
        POKE(VERA_DATA0, 1000 & 0xFF);
        POKE(VERA_DATA0, 1000 >> 8);
    }
}

/* He says those lines. */
static uint8_t lines[6], linesIn;
static uint8_t goesOn;           /* someone else answers: it stays grey */

static void Talk(void)
{
    static uint8_t grey;
    uint8_t i = talkBy;

    headAt = scene.headBank;
    if(i == second) {
        i = talker;
        headAt = scene.slotBank;
    }
    Guest(i);
    while(guestBanks != 255) {
        Waiting(1);
        MoreGuest();
        if(LoopFill() < 128)
            MoreLoop();
    }
    POKE(BANK_REG, headAt);
    i = face.magic == 0x48;      /* (else not all the files are there) */
    if(!grey) {
        if(!i) {
            linesIn = 0;
            return;
        }
        Grey();
        grey = 1;
    }
    if(i)
        for(i = 0; i < linesIn; i++)
            Say(lines[i], !i);
    linesIn = 0;
    if(goesOn)
        return;

    waitvsync();
    POKE(DC_VIDEO, PEEK(DC_VIDEO) & ~0x20);
    grey = 0;
    UnGrey();
    LowColours(0xA080);
    LastRow(!picture);           /* (his head was there) */
    AllHud();
}

/* ---- What is seldom needed is kept behind what is in FILM_BANK, and copied to where it runs when it is: OVER, which
 * otherwise has CopyFrame's tables. (It can't run in its bank, as it needs others.) farm.cfg puts it there. */
#define OVER      ((uint8_t *)0x0900)
#define OVER_SIZE 4096
#define OVER_AT   0xB000u

static void OverIn(void)         /* Tables() after it */
{
    POKE(BANK_REG, scene.filmBank);
    memcpy(OVER, (void *)OVER_AT, OVER_SIZE);
}

/* For CopyFrame: the colours of a byte's two pixels, for each of the 8 sets of whoever is drawn. */
static void Tables(void)
{
    const uint8_t *from = guest == DOG && guestBanks ? dog.cast.sets[0] : scene.farmer.sets[0];
    uint8_t *to = OVER;
    uint8_t n;
    uint8_t i;

    if(patrols && foeBanks) {
        POKE(BANK_REG, scene.foeBank);
        from = (uint8_t *)FOE_SETS;
    }
    setPage = (uint16_t)OVER >> 8;
    for(n = 0; n < 8; n++) {
        i = 0;
        do {
            to[i] = from[i >> 4];
            to[i + 256] = from[i & 15];
        } while(++i);
        to += 512;
        from += 16;
    }
}

/* ---- The satchel: the view in grey, you, and 20 places. As in the PC game you take a thing in your hand from
 * its place, or put what you hold there, or on you: then you wear it. */
#define SATCHEL_SPRITES 40       /* what you hold, the frame, the name (4), the places, you (6) */
#define YOU 20                   /* `at`, from here on: a place of yours */

static void Turn(void);          /* the satchel's other page; InRules' to call */

#pragma code-name(push, "OVER")
#pragma rodata-name(push, "OVER")

static const uint8_t yours[5][5] = {         /* x, y, w, h, which */
    {52, 12, 30, 31, HEAD_ON}, {48, 44, 40, 44, BODY_ON}, {48, 90, 42, 53, LEGS}, {89, 43, 28, 50, HAND}, {12, 43, 35, 54, ARM}};

static void Place(uint8_t i)
{
    if(satchel[i])
        ObjectTo(1, SETS_AT + i * 2048u, satchel[i] - 1, 0, 32);
    Sprite(SATCHEL_SPRITES + 6 + i, EIGHT | (BLOCK(1, SETS_AT) + i * 64), 108 + (i & 3) * 50,
           4 + (i >> 2) * 40, WIDE, satchel[i]);
}

/* Him you search, in your place, and what he has beneath him; or a bag of yours, and what is in that. */
#define BODY_THINGS 76           /* the sprites */
static uint8_t searching;

static uint8_t Carried(uint8_t j)            /* its number + 1 */
{
    uint8_t n;
    uint8_t k = carries[j];

    for(n = k ? scene.objects : 0; n && FromRules(&world.numbers[n - 1]) != k; --n)
        ;
    return n;
}

static void ShowCarried(uint8_t j)
{
    uint8_t n = Carried(j);
    uint16_t at = j == 3 ? HIDDEN + 0x6000 : 0xE000 + j * 2048u;

    if(n)
        ObjectTo(j != 3, at, n - 1, 0, 32);
    Sprite(BODY_THINGS + j, EIGHT | BLOCK(j != 3, at), 18, 44 + j * 40, WIDE, n);
}

static void Body(void)
{
    static char name[] = "people/body000.bin";
    uint8_t j;

    Digits(name + 11, bag ? bag + 128 : game.here.type);
    Load(name, 2, HIDDEN);
    for(j = 0; j < 4; j++)
        ShowCarried(j);
}

static void Frame(uint8_t i)     /* place i is the one chosen */
{
    uint16_t x;
    uint8_t y, there;

    if(i < YOU) {
        x = 108 + (i & 3) * 50;
        y = (i >> 2) * 40;
        there = satchel[i];
    } else if(searching) {
        i -= YOU;
        x = 18;
        y = 40 + i * 40;
        there = Carried(i);
    } else {
        i -= YOU;
        x = (yours[i][0] + yours[i][2] / 2 - 32) & 0x3FF;
        y = yours[i][1] + yours[i][3] / 2 - 20;
        there = worn[yours[i][4]];
    }
    if(held)
        ObjectTo(1, LARGE_AT, held - 1, 0, 32);
    Sprite(SATCHEL_SPRITES, EIGHT | BLOCK(1, LARGE_AT), (x + 6) & 0x3FF, y + 10, WIDE, held && !pointing);
    Sprite(SATCHEL_SPRITES + 1, BLOCK(1, BOX_AT), x, y, 0xF0, 1);
    Name(SATCHEL_SPRITES + 2, 4, 184, held ? held : there);
}

/* You, in the hidden picture's place, with what you wear, in the PC game's order. */
static void Dress(void)
{
    static const uint8_t order[5] = {LEGS, BODY_ON, HAND, HEAD_ON, ARM};
    static char name[] = "things/worn000.bin";
    static uint8_t i, n, r, c, x, y, left, skipped;
    static uint16_t to;
    static uint8_t *p;

    LoadOur("figure.bin", 2, picture ? 0 : 0x9000);
    filmHeard = 0;               /* (its place is used for them) */
    for(i = 0; i < 5; i++) {
        n = worn[order[i]];
        if(n)
            --n;
        else if(order[i] == HAND)
            n = scene.objects;   /* a bare one */
        else
            continue;
        Digits(name + 11, n);
        POKE(BANK_REG, scene.voiceBank);
        p = (uint8_t *)0xA000;
        p[3] = 0;
        Load(name, 0, 0xA000);
        POKE(BANK_REG, scene.voiceBank);
        left = p[0];
        n = p[2];
        r = p[3];
        y = p[1];
        for(p += 4; r; --r, ++y) {
            x = left;
            for(c = n; c; --c, ++x) {
                if(c == n || !(x & 63)) {    /* the next sprite */
                    to = picture ? 0 : 0x9000;
                    to += (uint16_t)((y >> 6) * 2 + (x >> 6)) << 12;
                    to += (uint16_t)(y & 63) << 6 | (x & 63);
                    VramAt(0, to);
                }
                if(*p)
                    POKE(VERA_DATA0, *p);
                else             /* only on to the next (cc65 leaves a PEEK out that is for nothing) */
                    skipped = PEEK(VERA_DATA0);
                if((uint8_t)((uint16_t)++p >> 8) == 0xC0) {
                    p = (uint8_t *)0xA000;
                    ++*(uint8_t *)BANK_REG;
                }
            }
        }
    }
}

/* What you hold goes to place `k` of yours, or what is there comes to your hand. 0: it can't. */
static uint8_t Wear(uint8_t k)
{
    uint8_t was = worn[k];

    if(held ? WEAR(held - 1) != k || (was && k != HAND) : !was)
        return 0;
    worn[k] = held;
    held = was;
    Dress();
    return 1;
}

static void Figure(void)         /* him or that, or you */
{
    uint8_t i;

    carries = bag ? inBag : game.here.carries;
    if(searching)
        Body();
    else
        Dress();
    for(i = 0; i < 6; i++)
        Sprite(SATCHEL_SPRITES + 26 + i, EIGHT | (BLOCK(0, picture ? 0 : 0x9000) + i * 128),
               (searching ? 0 : 14) + (i & 1) * 64, 4 + (i >> 1) * 64, 0xF0, 1);
}

/* Your life and mana, and how you are between violence and wisdom, in place of the satchel's things, till a click or a key: the
 * PC game's (0x2290b), pixel for pixel. */
#define STATS 13                 /* sprites: STATS.BIN's words and frames, then what fills those */
#define FILLS_AT 0x1040u
static void Fill(uint8_t bytes, uint8_t from, uint8_t end, uint8_t wide)     /* 512 bytes: white in these rows, so many pixels */
{
    uint8_t row, k;

    for(row = 0; row < 512 / bytes; row++)
        for(k = 0; k < bytes * 2; k += 2)
            POKE(VERA_DATA0, row < from || row >= end || k >= wide ? 0 : k + 1 == wide ? 0x10 : 0x11);
}

static void Stats(void)
{
    static const uint8_t block[STATS] = {0, 16, 32, 48, 64, 80, 64, 80, 82, 98, 114, 130, 146},
                         y[STATS] = {88, 88, 158, 158, 15, 79, 15, 79, 140, 140, 140, 16, 16},
                         size[STATS] = {0x70, 0x70, 0x70, 0x70, 0xD0, 0x10, 0xD0, 0x10, 0x70, 0x70, 0x70, 0xD0, 0xD0};
    static const uint16_t x[STATS] = {135, 253, 243, 130, 145, 145, 260, 260, 144, 208, 272, 146, 261};
    static uint8_t i, n, key;

    HideSprites(SATCHEL_SPRITES, SATCHEL_SPRITES + 26);
    VramAt(1, SETS_AT);          /* (nothing, if it isn't there) */
    for(i = 0; i < FILLS_AT / 512 + 1; i++)
        Fill(8, 0, 0, 0);
    LoadOur("stats.bin", 3, SETS_AT);
    VramAt(1, SETS_AT + FILLS_AT);
    i = game.maxLife > 64 ? game.life / (game.maxLife >> 6) : game.life;
    Fill(8, i > 64 ? 0 : 64 - i, 64, 12);
    Fill(8, 64 - mana, 64, 12);
    POKE(BANK_REG, RULES_BANK);
    n = (truth.balance > 128 ? truth.balance - 128 : 128 - truth.balance) >> 1;
    if(!n)
        n = 1;
    i = truth.balance > 128 ? 209 : 209 - n;
    Fill(32, 0, 12, n);
    Sprite(SATCHEL_SPRITES + 6 + STATS, BLOCK(1, SETS_AT + FILLS_AT + 1024), i, 141, 0x70, 1);
    for(i = 0; i < STATS; i++)
        Sprite(SATCHEL_SPRITES + 6 + i, BLOCK(1, SETS_AT) + block[i], x[i], y[i], size[i], 1);
    do {
        waitvsync();
        MoreLoop();
        key = cbm_k_getin();
        if(key)
            KeysNow();
        Mouse();
        Cursor(PLAIN);
    } while(!key && !mouseHit);
    HideSprites(SATCHEL_SPRITES + 6, SATCHEL_SPRITES + 26);
    for(i = 0; i < 20; i++)
        Place(i);
}

static uint8_t Satchel(void)     /* (its corner, or the right button, closes it too.) 1: you use what you hold on yourself */
{
    static uint8_t at;
    uint8_t i, k, key, was;
    uint8_t use = 0;

    Grey();
    if(searching)
        at = YOU;
    VramAt(1, BOX_AT);           /* 48 x 38 of it */
    for(i = 0; i < 64; i++)
        for(k = 0; k < 32; k++)
            POKE(VERA_DATA0, i < 1 || i > 38 || k < 4 || k > 27 ? 0 : i == 1 || i == 38 ? 0x33 :
                 k == 4 ? 0x30 : k == 27 ? 0x03 : 0);
    for(i = 0; i < 20; i++)
        Place(i);
    Figure();
    inSatchel = 1;
    Held();
    Frame(at);
    for(;;) {
        waitvsync();
        MoreLoop();
        was = pointing;
        key = cbm_k_getin();
        if(key)
            KeysNow();
        Mouse();
        Cursor(ON_BAG ? BAG : PLAIN);
        if(was != pointing)
            Frame(at);
        k = mouseHit == 2 && !ON_BAG && mouseX >= 120;
        if(mouseHit == 2 || (mouseHit && ON_BAG) || key == 'i' || key == 'q' || key == 0x1B || key == 0x03 || key == 'o') {
            if(bag) {            /* (first that is closed) */
                bag = searching = 0;
                HideSprites(BODY_THINGS, 4);
            } else {
                if((k || key == 'o') && !held && !searching && at < YOU) {
                    putAt = at;
                    InRules(OpenBag);
                }
                if(!bag) {
                    if(key == 'o')
                        continue;
                    break;
                }
                searching = 1;
                at = YOU;
            }
            Figure();
            Frame(at);
            continue;
        }
        i = at;
        if(at >= YOU) {          /* the arrow keys */
            if(key == 0x1D)              at = 0;
            if(key == 0x91 && at > YOU)  --at;
            if(key == 0x11 && at < YOU + 4 - searching) ++at;
        } else {
            if(key == 0x9D)              at = at & 3 ? at - 1 : YOU;
            if(key == 0x1D && (at & 3) != 3) ++at;
            if(key == 0x91 && at > 3)    at -= 4;
            if(key == 0x11 && at < 16)   at += 4;
        }
        if(pointing) {
            k = 0xFF;
            if(mouseX >= 120) {
                k = (mouseX - 120) / 50;
                if(k > 3)
                    k = 3;
                k += mouseY / 40 * 4;
                if(k > 19)
                    k = 19;
            } else if(searching) {
                if(mouseY >= 40)
                    k = YOU + (mouseY - 40) / 40;
            } else {
                for(was = 0; was < 5; was++)
                    if((uint8_t)(mouseX - yours[was][0]) <= yours[was][2] && (uint8_t)(mouseY - yours[was][1]) <= yours[was][3]) {
                        k = YOU + was;
                        break;
                    }
                if(mouseHit && k == 0xFF)        /* (beside you) */
                    key = 'p';
            }
            if(k != 0xFF) {
                at = k;
                if(mouseHit)
                    key = 'g';
            }
        }
        k = 0;
        if(key == 'e' && held && !searching && WEAR(held - 1) != 255)
            k = Wear(WEAR(held - 1));
        if(key == 'g' || key == 0x0D || key == ' ') {
            if(at >= YOU && searching) {
                putAt = at - YOU;
                InRules(PutBody);
                ShowCarried(putAt);
                k = 1;
            } else if(at == YOU && canSelf) {  /* as you use any thing on yourself */
                use = 1;
                break;
            } else if(at == YOU && !held && !worn[HEAD_ON]) {
                Stats();
                Frame(at);
                continue;
            } else if(at >= YOU) {
                k = Wear(yours[at - YOU][4]);
            } else {
                matched = 0;
                putAt = at;
                InRules(Put);
                Place(at);
                if(matched)      /* the two made something */
                    for(k = 0; k < 20; k++)
                        Place(k);
                k = 1;
            }
        }
        if(key == 'p') {
            InRules(Turn);
            for(k = 0; k < 20; k++)
                Place(k);
        }
        if(k)
            Held();
        if(k || i != at)
            Frame(at);
    }
    inSatchel = 0;
    waitvsync();
    HideSprites(SATCHEL_SPRITES, BODY_THINGS + 4);
    searching = 0;
    UnGrey();
    return use;
}

#pragma rodata-name(pop)
#pragma code-name(pop)

/* ---- Saved games: SAVE1.BIN to SAVE4.BIN on the card, each what `game` was and WORLD.BIN's `truth`, and the menu for them. */
#define SAVES_AT 0xA600u         /* in FILM_BANK: one, to look at */
static char saveName[] = "@:save1.bin";      /* (@: in place of the one before) */

static void Fresh(void)          /* you, as you begin, and the world */
{
    POKE(BANK_REG, RULES_BANK);
    LoadOur("world.bin", 0, WORLD_AT);
    hereIs = NOBODY;
    memset(&game, 0, sizeof game);
    game.version = SAVE_VERSION;
    game.life = game.maxLife = game.skill = game.maxSkill = 64;
    game.seed = 25656;
}

static void NewGame(void)
{
    casting = 0;
    Fresh();
    shown = START_VIEW;
}

/* ---- The menu, as the PC game has it, and what there is to see before it. This is in TITLE.BIN, which is read to where OVER is when it
 * is needed. The menu's picture is a view's file, PLACES/000/V001.BIN, with two of VERA's palettes left for the buttons: BTN*.BIN,
 * by MENU0001.HNM's number, 3 sprites of 64 x 32 that aren't chosen and 3 that are. */
#pragma code-name(push, "TITLE")
#pragma rodata-name(push, "TITLE")
enum { AT_START, IN_GAME, AT_DEATH, BY_F1 }; /* where you come from */
enum { MAIN_PAGE, LOAD_PAGE, SAVE_PAGE, GAME_PAGE, OPTIONS_PAGE, EXTRA_PAGE };
enum { GO_ON, STOP, LOADED, BEGIN };         /* what you choose */
#define ROWS 6
#define ROW_SIZE 6144u
#define NAME_AT 0xB000u          /* $1B000: a game's place's name */
#define NAME_SPRITE (SATCHEL_SPRITES + 3 * ROWS)

static uint8_t buttons[ROWS];                /* that are there */
static const uint8_t rowY[ROWS] = {44, 69, 93, 118, 142, 166};

static void Button(uint8_t row, uint8_t bright)
{
    uint8_t k;
    uint16_t at = SETS_AT + row * ROW_SIZE;

    if(bright)
        at += ROW_SIZE / 2;
    for(k = 0; k < 3; k++) {
        Sprite(SATCHEL_SPRITES + row * 3 + k, BLOCK(1, at), 64 + k * 64, rowY[row], bright ? 0xBF : 0xBE, buttons[row]);
        at += 1024;
    }
}

#define CREDIT 121                           /* this only says something */

static uint8_t Choice(uint8_t row)
{
    return buttons[row] != CREDIT ? buttons[row] : 0;
}

static void PlaceName(uint8_t place)              /* 0: none, 255: it could not be saved */
{
    static char name[] = "places/000/name.bin";
    uint8_t k;

    if(place == 255) {
        LoadOur("menu.bin", 3, NAME_AT);
    } else if(place) {
        Digits(name + 7, place);
        Load(name, 3, NAME_AT);
    }
    for(k = 0; k < 2; k++)
        Sprite(NAME_SPRITE + k, BLOCK(1, NAME_AT) + k * 16, 4 + k * 64, 183, 0x70, place);
}

static void Title(void)          /* its picture, for ShowPicture() */
{
    StopLoad();
    if(SlotOf(TITLE_VIEW) == 0xFF) {
        StartLoad(TITLE_VIEW);
        while(loading) {
            LoadMore();
            if(LoopFill() < 128)
                MoreLoop();
        }
    }
    ToScreen(SlotOf(TITLE_VIEW));
}

static void Clear(void)
{
    NoFarmer();
    HideSprites(CURSOR, HUD + HUD_SPRITES);
    HideSprites(SATCHEL_SPRITES, NAME_SPRITE + 2);
    Waiting(0);
}

static void Intro(uint8_t from)
{
    Clear();
    shown = TITLE_VIEW;
    SoundOff();                  /* (till its first picture is there) */
    filmsIn = 0;
    if(from == FIRST_LOGO) {
        films[0] = FIRST_LOGO;
        films[1] = FIRST_LOGO + 1;
        filmsIn = 2;
    }
    films[filmsIn++] = INTRO_FILM;
    Film();
    NoLoop();
    if(sound)
        SoundOn();
    shown = START_VIEW;
}

/* Where game i was saved, its first part in `rule`. 0: there is none. */
static uint8_t ReadGame(uint8_t i)
{
    static const uint8_t places[6] = {54, 55, 66, 65, 51, 47};
    OldGame *old = (OldGame *)rule;

    saveName[6] = '1' + i;
    POKE(BANK_REG, scene.filmBank);
    POKE(SAVES_AT + 2, 0);
    cbm_k_setlfs(1, 8, 2);       /* (no more than that: another program's could be of any size) */
    cbm_k_setnam(saveName + 2);
    cbm_k_open();
    cbm_k_chkin(1);
    chunkTo = (uint8_t *)SAVES_AT;
    ReadChunk();
    cbm_k_clrch();
    cbm_k_close(1);
    fetchAt = (uint8_t *)SAVES_AT + 2;       /* (after the address the KERNAL puts there) */
    FetchFrom(scene.filmBank);
    if(rule[0] != 'd' || rule[1] != 's')
        return 0;
    return old->version == SAVE_VERSION ? PLACE(old->at) : old->version < SAVE_VERSION ? places[PLACE(old->at)] : 0;
}

static uint8_t WriteGame(uint8_t i)          /* 0: it isn't there when read again */
{
    saveName[6] = '1' + i;
    InRules(Pack3);
    cbm_k_setlfs(1, 8, 1);
    cbm_k_setnam(saveName);
    POKE(BANK_REG, RULES_BANK);
    cbm_k_save((uint16_t)&saved.game, (uint16_t)(&truth + 1));
    POKE(BANK_REG, RULES_BANK);
    saved.game.sum = 0;
    Load(saveName + 2, 0, (uint16_t)&saved);
    act = 0;
    InRules(Whole);
    return act;
}

static uint8_t Menu(uint8_t from)
{
    static const uint8_t pages[6][ROWS] = {{0, 1, 5, 9, 13, 17}, {0, 41, 45, 49, 53, 37}, {0, 41, 45, 49, 53, 37},
                                           {57, 61, 65, 69, 73, 17}, {0, 77, 81, 85, 89, 37}, {CREDIT, 129, 133, 137, 0, 37}};
    static char name[] = "menu/btn000.bin";
    static uint8_t places[4];
    uint8_t home = from == IN_GAME || from == BY_F1 ? GAME_PAGE : MAIN_PAGE;
    uint8_t page = from == BY_F1 ? EXTRA_PAGE : home;
    uint8_t last = page;
    uint8_t hand = held;
    uint8_t at = 0;
    uint8_t i, k, key;

    if(home == MAIN_PAGE) {
        NoLoop();                /* (nothing of the place is heard with it) */
        if(theEnd == 2)          /* (its music needs nearly all of the views' room) */
            for(firstSlot = scene.slots; firstSlot; )
                slotView[--firstSlot] = 0;
        shown = TITLE_VIEW;      /* (this one a long film leaves alone) */
    }
    Title();
    if(from == AT_START) {
        Intro(FIRST_LOGO);
    } else if(from == AT_DEATH) {
        films[0] = theEnd == 2 ? END_FILM : theEnd ? LOST_FILM : DEATH_FILM;
        films[1] = LAST_FILM;
        filmsIn = theEnd == 2 ? 2 : 1;
        Film();
        if(theEnd == 2 && options.off & RESTART) {
            waitvsync();
            POKE(DC_VIDEO, (PEEK(DC_VIDEO) & 0x0F) | 0x40);  /* dark, as at the start */
            Title();             /* (the film's end has shown it) */
            Intro(FIRST_LOGO);
        }
        filmHeard = theEnd = 0;
        NewGame();
        hand = 0;
    }
again:
    Clear();
    memset(buttons, 0, ROWS);    /* (a film has been there) */
    if(moved) {
        ShowPicture();
        POKE(DC_VIDEO, PEEK(DC_VIDEO) | 0x10);
    }
    canTalk = held = 0;          /* (what you hold would be in the way) */
    Held();
same:
    if(last != page)
        at = 0;                  /* (its first row) */
    last = page;
    for(i = 0; i < ROWS; i++) {
        k = pages[page][i];
        if(i && i < 5) {
            if(page == OPTIONS_PAGE && options.off & 1 << (i - 1))
                k += 16;
            if(page == EXTRA_PAGE && i < 4 && options.off & NO_DAMAGE / 2 << i)
                k += 16;
            if(page == LOAD_PAGE || page == SAVE_PAGE) {
                places[i - 1] = ReadGame(i - 1);
                if(!places[i - 1])
                    k -= 20;
            }
        }
        if(k && k != buttons[i]) {
            buttons[i] = 0;
            Button(i, 0);
            Digits(name + 8, k);
            Load(name, 3, SETS_AT + i * ROW_SIZE);
        }
        buttons[i] = k;
        Button(i, k && !Choice(i));
    }
    if(!Choice(at))
        at = 1;
    k = 0xFF;
    for(;;) {
        if(k != at) {
            if(k != 0xFF)
                Button(k, 0);
            Button(at, 1);
            k = at;
            PlaceName((page == LOAD_PAGE || page == SAVE_PAGE) && at < 5 ? places[at - 1] : 0);
        }
        waitvsync();
        MoreLoop();
        key = cbm_k_getin();
        if(key)
            KeysNow();
        Mouse();
        Cursor(PLAIN);
        if(key == 0x85 && page != EXTRA_PAGE) {          /* F1, as on the PC */
            page = EXTRA_PAGE;
            goto same;
        }
        if(mouseHit == 2 || key == 0x1B || key == 0x85 || key == 'm') {
back:
            if(page == GAME_PAGE || (page == EXTRA_PAGE && from == BY_F1))
                break;
            if(page == MAIN_PAGE)
                continue;
            page = home;
            goto same;
        }
        i = at;
        if(key == 0x91)
            while(i--)
                if(Choice(i)) {
                    at = i;
                    break;
                }
        if(key == 0x11)
            while(++i < ROWS)
                if(Choice(i)) {
                    at = i;
                    break;
                }
        if(pointing && mouseX >= 76 && mouseX < 244)
            for(i = 0; i < ROWS; i++)
                if(Choice(i) && (uint8_t)(mouseY - rowY[i]) < 24) {
                    at = i;
                    if(mouseHit)
                        key = 0x0D;
                }
        if(key != 0x0D && key != ' ')
            continue;
        i = buttons[at];
        if(i == 37) {
            goto back;
        } else if(i == 13 || i == 69) {
            page = OPTIONS_PAGE;
        } else if(i == 9 || i == 61) {
            page = LOAD_PAGE;
        } else if(i == 65) {
            page = SAVE_PAGE;
        } else if(i == 1) {
            Title();
            Intro(INTRO_FILM);
            goto again;
        } else if(page == OPTIONS_PAGE || page == EXTRA_PAGE) {
            options.off ^= page == EXTRA_PAGE ? NO_DAMAGE / 2 << at : 1 << (at - 1);
            cbm_k_setlfs(1, 8, 1);
            cbm_k_setnam("@:loreopts.bin");
            cbm_k_save((uint16_t)&options.off, (uint16_t)(&options.off + 1));
            if(home == GAME_PAGE && page == OPTIONS_PAGE && at < 3)
                NewLoop();
        } else if(page == LOAD_PAGE) {
            if(!ReadGame(at - 1))
                continue;
            key = LOADED;
            goto end;
        } else if(page == SAVE_PAGE) {
            held = hand;
            i = WriteGame(at - 1);
            held = 0;
            if(!i) {
                PlaceName(255);
                continue;
            }
            page = home;
        } else {
            key = i == 17 ? STOP : i == 57 ? GO_ON : BEGIN;
            goto end;
        }
        goto same;
    }
    key = GO_ON;
end:
    held = hand;
    waitvsync();
    HideSprites(SATCHEL_SPRITES, NAME_SPRITE + 2);
    memset(buttons, 0, ROWS);
    return key;
}
#pragma rodata-name(pop)
#pragma code-name(pop)

/* The menu. 1: you want to stop. */
static uint8_t Saved(uint8_t from)
{
    uint8_t i, n;

    StopLoad();                  /* (the card has 4 files open at most: a view, the loop, a head, who can be fought) */
    LoadOur("title.bin", 0, (uint16_t)OVER);
    i = Menu(from);
    Tables();
    if(i == GO_ON) {
        GoTo(shown);
    } else if(i != STOP) {
        if(i == BEGIN) {
            NewGame();
        } else {
            Fresh();
            if(rule[2] == SAVE_VERSION) {
                POKE(BANK_REG, RULES_BANK);
                Load(saveName + 2, 0, (uint16_t)&saved);
                InRules(Unpack3);
            } else {             /* (seldom needed: it runs in OVER's place too) */
                LoadOur("old.bin", 0, (uint16_t)OVER);
                InRules(Convert);
                Tables();
            }
        }
        for(n = 0; n < scene.slots; n++)  /* (a view may be where a dog has to be) */
            slotView[n] = 0;
        InRules(Enter);
        GoTo(shown);
        if(!moved) {             /* its view isn't there */
            NewGame();
            GoTo(shown);
        }
        lastWay = LEFT;
        Arm();
        if(i == BEGIN) {
            NoLoop();
            films[0] = START_FILM;
            filmsIn = 1;
            Film();
            filmHeard = 0;
        }
        NewLoop();
        NewGuest();
    }
    if(moved) {
        waitvsync();
        ShowPicture();
    }
    AllHud();
    return i == STOP;
}

static void NextThing(void)
{
    uint8_t i = chosen;

    do {
        if(++i >= view.things)
            i = 0;
    } while(!view.thing[i].object || view.thing[i].x == 255);
    chosen = i;
    pickNew = 1;
}

/* To view `v`, with the films there are to be shown first. */
static void Go(uint16_t v)
{
    uint16_t from = shown;
    uint8_t place = PLACE(from);

    GoTo(v);
    under = place == PLACE(v) && Looking() ? (uint8_t)(v > from ? v : from) : 0;
    if(moved)
        Film();
    under = 0;
    filmsIn = 0;
    if(place != PLACE(shown)) {
        NewLoop();
        NewGuest();
        Held();
    } else {
        InRules(Enter);          /* (a place that isn't there) */
    }
}

/* What a click on `what` does by the game's scripts, or an event: KIND's, or 0x80 + one of COND_*, x 256 + which. The
 * films wait till all that has been done, so that what you see then is as it is after them. */
static void Do(uint16_t what)
{
    uint8_t hand = held;
    uint8_t life = game.life;
    uint16_t to = 0;

    scriptKind = KIND(what) & 0x7F;
    scriptOf = (uint8_t)what;
    changed = filmsIn = 0;
    canTalk = 0;
    running = 1;                 /* (what is said, and shown again after that, comes in between) */
    InRules(Begin);
    for(;;) {
        if(trialAt)
            InSeen(Trial);
        else
            InRules(Step);
        if(linesIn && (act != ACT_SAY || linesIn == sizeof lines || speaker != talkBy)) {
            goesOn = act == ACT_SAY && !to && !filmsIn;
            Talk();
        }
        if(!act)
            break;
        if(act == ACT_SAY) {
            if(to || filmsIn) {              /* that is where he says it */
                if(changed & SOMEONE_ELSE)
                    NewFoe();
                Go(to ? to : shown);
                if(moved) {                  /* (no film has shown it) */
                    spriteCount = 0;
                    waitvsync();
                    Swap();
                }
                to = 0;
            }
            talkBy = speaker;
            lines[linesIn++] = actN;
        } else if(act == ACT_GO)
            to = actTo;
        else if(act == ACT_OTHER) {
            InSeen(Other);
            if(actTo)
                to = actTo;
        } else if(filmsIn < sizeof films)
            films[filmsIn++] = actN;
    }
    running = 0;
    if(options.off & NO_DAMAGE && game.life < life)
        game.life = life;
    Arm();                       /* (the egg may be yours now) */
    if(talker)
        Guest(talker);
    if(changed & SOMEONE_ELSE && (!to || PLACE(to) == PLACE(shown)))
        NewFoe();
    if(to || filmsIn || changed & (PICTURE | SOMEONE_ELSE))
        Go(to ? to : shown);
    else
        Record();
    if(changed & ATTACKS)
        InBank(Rouse);
    if(hand != held)
        Held();
}

/* The key or the button there was: what is to be done, or the way to go. */
static uint8_t key, way, film, hand;
static uint16_t to;
static uint8_t byKey;            /* you strike, by the keys */
static uint8_t thenBag;          /* the book was shut: back in the satchel, with it in your hand */

#pragma code-name(push, "SEEN")
#pragma rodata-name(push, "SEEN")
static void Press(void)
{
    static const uint8_t ways[9] = {0, 0, 0, AHEAD, LEFT, BEHIND, 0, 0, RIGHT};     /* the cursors' */

    if(casting) {            /* (a second or so: till then all waits) */
        if(key != 'q' && key != 0x03)
            key = 0;
        mouseHit = 0;
    }
    to = hand = 0;
    byKey = key == 'a';
    if(thenBag && !Looking()) {
        thenBag = 0;
        key = 'i';
    }
    if(mouseHit == 2 && Looking()) {
        key = 'i';
    } else if(mouseHit == 2 && ON_BAG) {
        key = 'm';
    } else if(hasBook && runesIn && (mouseHit == 2 || (mouseHit && !over && foe && foe->how == ANGRY))) {
        key = 'a';
    } else if(mouseHit && over == A_RUNE) {
        key = '1' + overWhich;
    } else if(ARMED && (mouseHit == 2 || (mouseHit && foe && foe->how == ANGRY && !over))) {
        key = 'a';           /* (while you fight either button will do) */
    } else if(mouseHit == 2 || (mouseHit && over == THE_BAG)) {
        key = 'i';
    } else if(mouseHit) {
        if(over == SOMEONE)
            key = canTalk == 2 || canTalk == 5 ? 'g' : 't';
        if(over == SOMETHING) {
            chosen = overWhich;
            hand = key = 'g';
        }
        if(over == SOMEWHERE && (KIND(view.spot[overWhich].to) == A_VID || KIND(view.spot[overWhich].to) == A_BLOCK)) {
            if(canTalk == 3) {
                useSpot = overWhich;
                key = 'g';
            }
        } else if(over == SOMEWHERE) {
            to = view.spot[overWhich].to;
            film = view.spot[overWhich].film;
            way = ways[view.spot[overWhich].cursor];
        }
    }
    mouseHit = 0;
    if(!to) {
        way = 0xFF;
        if(key == 0x9D) way = LEFT;              /* the arrow keys */
        if(key == 0x1D) way = RIGHT;
        if(key == 0x91) way = AHEAD;
        if(key == 0x11) way = BEHIND;
        if(way != 0xFF) {
            to = view.exits[way];
            film = view.films[way];
        }
    }
}
#pragma rodata-name(pop)
#pragma code-name(pop)

#include "fight.c"
#include "rules.c"
#include "magic.c"

static void NewFoe(void)         /* you are in another place */
{
    InRules(Enter);
    InBank(WhoIsHere);
    InRules(Useful);
    if(foe) {
        if(packPlace != PACK_OF) {
            CloseFoe();
            packPlace = PACK_OF;
        }
        Tables();                /* (his may be here still, but where nobody was the menu left the farmer's) */
    }
}

/* What is in your hand now: can it strike? Then read how it does. */
static void Arm(void)
{
    static char name[] = "things/arms00.bin";
    uint8_t n = game.led == EGG ? EGG_IN_HAND : worn[HAND];

    if(n == inHand)
        return;
    inHand = n;
    canStrike = hasBook = 0;
    barAt = runesIn = casting = 0;
    if(!n)
        return;
    StopLoad();
    --n;
    name[11] = '0' + n / 10;
    name[12] = '0' + n % 10;
    POKE(BANK_REG, scene.armsBank);
    POKE(0xA000, 0);
    Load(name, 0, 0xA000);
    POKE(BANK_REG, scene.armsBank);
    memcpy(&arms, (void *)0xA000, sizeof arms);
    canStrike = arms.magic[0] == 0x41 && arms.magic[1] == 0x52;
    hasBook = arms.magic[0] == 0x42 && arms.magic[1] == 0x4B;
}

/* A step of the runes' and the spell's, and the runes chosen, a sprite each. */
static void Spells(void)
{
    static uint8_t was, up;
    uint16_t at;

    if(Looking())
        return;
    if(!moved) {
        if(!armsOn && !armsNew) {
            was = 255;
            up = 0;
        }
        InSeen(Magic);
        if(bookPicture != was) {
            was = bookPicture;
            ArmsPicture(was);
        }
    }
    if(up > runesIn) {
        HideSprites(RUNE_SPRITES, RUNE_SPRITES + 3);
        up = 0;
        Hud();
    }
    if(up < runesIn && armsOn) {
        at = HIDDEN + RUNES_AT + up * 1024u;
        VramAt(0, at);
        upBank = up * 4 + runes[up] - 1;     /* 1 KB each */
        upPage = (upBank & 7) * 4;
        upBank = scene.armsBank + arms.blood + (upBank >> 3);
        upTiles = 32;
        Upload();
        Sprite(RUNE_SPRITES + up, BLOCK(0, at), 5 + up * 38, 5, WIDE | arms.bloody, 1);
        if(!up)
            Hud();
        ++up;
    }
    if(castHit) {
        while(foeOpen < 2)
            MoreFoe();
        if(foeOpen == 2) {
            arms.damage = book.hurts[castHit - 2];
            InBank(Rouse);
            hit = 1;
        }
        castHit = 0;
    }
}

/* A step of the swing, 15 pictures in nine tenths of a second, and of the blood. */
static void Strike(void)
{
    static uint8_t part;
    uint16_t at;

    if(hasBook) {
        Spells();
        return;
    }
    if(swing) {
        if(swingAt == 255)
            part = 1;
        part += 2;
        if(part >= 3) {
            part -= 3;
            if(++swingAt == arms.swing[swing - 1].count) {
                swing = 0;
                ArmsPicture(0);
            } else {
                ArmsPicture(arms.swing[swing - 1].first + swingAt);
                if(swingAt == arms.swing[swing - 1].hit && foe) {
                    while(foeOpen < 2)       /* (it is nearly always here by now) */
                        MoreFoe();
                    if(foeOpen == 2)
                        InBank(Hit);
                }
            }
        }
    } else if(!armsOn && !armsNew && !moved && (ARMED || inHand == EGG_IN_HAND)) {
        ArmsPicture(0);
    }
    if(bloodStep) {
        if(bloodStep & 1 && bloodStep < 9) {
            at = HIDDEN + BLOOD_AT + (bloodStep & 2) * 1024;
            VramAt(0, at);
            upBank = scene.armsBank + arms.blood;
            upPage = (bloodStep >> 1) * 8;
            upTiles = 32;
            Upload();
            Sprite(BLOOD, BLOCK(0, at), (bloodX * 2 - 32) & 0x3FF, bloodY - 32, 0xF0 | arms.bloody, 1);
            VramAt(1, 0xFC00 + BLOOD * 8 + 6);
            POKE(VERA_DATA0, 0x08);          /* (you see it behind the weapon) */
        }
        if(++bloodStep == 10) {
            bloodStep = 0;
            VramAt(1, 0xFC00 + BLOOD * 8 + 6);
            POKE(VERA_DATA0, 0);
        }
    }
}

/* (This is only needed once: it is where OVER goes after it.) */
#pragma code-name(push, "BOOT")
#pragma rodata-name(push, "BOOT")
/* A file there is no game without, with its name on the screen: the last one there is where it stops, if it does. `size`: how long it
 * has to be, 0 if it isn't known here. What cannot be read is said, as the program would only hang later. */
/* (Arrays, as they are in BOOT then: what stands in quotes elsewhere stays in memory.) */
static const char NAME_IT[] = "%s ";
static const char CANT_READ[] = "\n\ncan't read this one, or it is not this version's.\nconvert again, and copy all of it to the card.\n";
static const char OLD_VERA[] = "this needs vera firmware 0.3.1 or later\n";
static const char NEEDS_RAM[] = "this needs 2 mb of ram: this machine has %u kb\n";
static const char SCENE_BIN[] = "scene.bin";
static const char OPTIONS_BIN[] = "loreopts.bin";
static const char NO_SCENE[] = "scene.bin is missing or not this version's: run convert.py\n";
static const char LOADING[] = "\nloading...\n";
static const char TITLE_BIN[] = "system/title.bin";
static const char OLD_BIN[] = "system/old.bin";
static const char OVER_BIN[] = "system/over.bin";
static const char HERE_BIN[] = "system/here.bin";
static const char SOUND_BIN[] = "system/sound.bin";
static const char HEAD001_BIN[] = "people/head001.bin";
static const char OBJECTS_BIN[] = "system/objects.bin";
static const char CURSORS_BIN[] = "system/cursors.bin";
static const char FIGHT_BIN[] = "system/fight.bin";
static const char RULES_BIN[] = "system/rules.bin";
static const char COND_BIN[] = "system/cond.bin";
static const char SEEN_BIN[] = "system/seen.bin";
static const char VIEWS[] = "places\n";
static const char NO_VIEW[] = "can't read the files\n";
static const char FONT_BIN[] = "font.bin";
static const char WAIT_BIN[] = "wait.bin";
static const char PAL_BIN[] = "pal.bin";
static uint8_t bad;
static void Need(const char *name, uint16_t to, uint16_t size)
{
    uint16_t end;

    if(bad)
        return;
    printf(NAME_IT, name);
    _oserror = 0;
    cbm_k_setlfs(1, 8, 2);
    cbm_k_setnam(name);
    end = cbm_k_load(0, to);
    if(_oserror || end == to || (size && end != to + size)) {
        printf(CANT_READ);
        bad = 1;
    }
}
extern uint8_t _FIGHT_SIZE__[], _RULES_SIZE__[], _SEEN_SIZE__[], _OVER_SIZE__[], _OLD_SIZE__[], _TITLE_SIZE__[];     /* (the linker's) */
#define SIZE(what) ((uint16_t)_##what##_SIZE__)

static uint8_t SetUp(void)
{
    uint8_t v[4];
    uint8_t i, k;

    POKE(VERA_CTRL, 63 << 1);    /* FX came with VERA firmware 0.3.1 */
    for(i = 0; i < 4; i++)
        v[i] = PEEK(0x9F29 + i);
    POKE(VERA_CTRL, 0);
    if(v[0] != 0x56 || (v[1] == 0 && (v[2] < 3 || (v[2] == 3 && v[3] < 1)))) {
        printf(OLD_VERA);
        return 0;
    }
    i = (uint8_t)RamBanks();     /* 0: 256 */
    if(i) {
        printf(NEEDS_RAM, i * 8);
        return 0;
    }
    LoadOur(SCENE_BIN, 0, (uint16_t)&scene);
    if(scene.magic[0] != 0x44 || scene.magic[1] != 0x4C || scene.version != VERSION) {
        printf(NO_SCENE);
        return 0;
    }
    printf(LOADING);
    POKE(BANK_REG, scene.filmBank);          /* (not to where it belongs: who knows what has that name) */
    _oserror = 0;
    cbm_k_setlfs(1, 8, 2);
    cbm_k_setnam(OPTIONS_BIN);
    if(cbm_k_load(0, 0xA000) == 0xA003 && !_oserror) {
        POKE(BANK_REG, scene.filmBank);
        options.off = PEEK(0xA002);          /* (after the address the KERNAL puts there) */
    }
    POKE(BANK_REG, scene.filmBank);          /* (only to see that they are there) */
    Need(TITLE_BIN, 0xA000, SIZE(TITLE));
    Need(OLD_BIN, 0xA000, SIZE(OLD));
    POKE(BANK_REG, scene.filmBank);          /* for OverIn() */
    Need(OVER_BIN, OVER_AT, SIZE(OVER));
    POKE(BANK_REG, scene.codeBank + 3);
    Need(HERE_BIN, HERE_AT, 659);
    POKE(BANK_REG, scene.soundBank);
    Need(SOUND_BIN, 0xA000, 0);
    if(bad)
        return 0;
    guest = talker = TALKER(FARM);
    if(guest) {
        POKE(BANK_REG, scene.headBank);
        Need(HEAD001_BIN, 0xA000, 0);
    }
    if(scene.objects) {
        POKE(BANK_REG, scene.objectBank);
        Need(OBJECTS_BIN, 0xA000, 0);
    }
    POKE(BANK_REG, scene.cursorBank);
    Need(CURSORS_BIN, 0xA000, 0);
    POKE(BANK_REG, scene.codeBank);
    Need(FIGHT_BIN, 0xA000, SIZE(FIGHT));
    POKE(BANK_REG, RULES_BANK);
    Need(RULES_BIN, 0xA000, SIZE(RULES));
    POKE(BANK_REG, SCRIPT_BANK);
    Need(COND_BIN, 0xA000, 0);
    POKE(BANK_REG, scene.codeBank + 3);
    Need(SEEN_BIN, 0xA000, SIZE(SEEN));
    if(bad)
        return 0;
    printf(VIEWS);
    StampTables();
    tableBank = scene.soundBank;
    loopBank = scene.loopBank;
    StartLoad(START_VIEW);
    while(loading)
        LoadMore();
    if(PEEK(BANK_REG) == 0 || SlotOf(START_VIEW) == 0xFF) {
        printf(NO_VIEW);
        return 0;
    }

    POKE(DC_VIDEO, PEEK(DC_VIDEO) & 0x0F);   /* dark while it changes */
    VramAt(1, 0xFC00);
    for(i = 0; i < 128; i++)
        for(k = 0; k < 8; k++)
            POKE(VERA_DATA0, 0);
    VramAt(1, MAP_MID << 8);     /* the frame's map, and at $1C800 its empty tile */
    for(i = 0; i < 136; i++) {
        for(k = 0; k < 16; k++)
            POKE(VERA_DATA0, 0);
    }
    for(i = 0; i < 2; i++) {
        VramAt(i, i ? 0x0D00 : 0x7D00);
        for(k = 0; k < 32; k++)
            POKE(VERA_DATA0, 0);
        LastRow(i);
    }
    LoadOur(FONT_BIN, 3, FONT);
    LoadOur(WAIT_BIN, 3, WAIT_AT);
    LoadOur(PAL_BIN, 3, 0xFA00);
    guestBanks = 255;
    POKE(VERA_CTRL, 0);
    POKE(DC_HSCALE, 64);
    POKE(DC_VSCALE, 64);
    POKE(L0_CONFIG, 0x12);       /* 64 x 32 tiles of 4 bpp */
    POKE(VERA_CTRL, 2);          /* 200 of the 240 lines, in the middle */
    POKE(DC_VSTART, 40 / 2);
    POKE(DC_VSTOP, 440 / 2);
    POKE(VERA_CTRL, 0);
    Sprite(0, BLOCK(0, 0x7D00), 0, 0, 0, 0);
    VramAt(1, 0xFC06);           /* the KERNAL's: empty, behind all, and on, or it puts it in front */
    POKE(VERA_DATA0, 0x04);
    MouseOn();
    return 1;
}
#pragma rodata-name(pop)
#pragma code-name(pop)

#ifdef TEST
#include "test.h"
#endif

/* Is there time to read 512 bytes before the frame `next` starts? */
static uint8_t TimeLeft(clock_t next)
{
    int32_t frames = (int32_t)(next - clock());
    uint16_t line;

    if(frames <= 0)
        return 0;
    if(frames > 1)
        return 1;
    line = Line();
    return line >= 480 || line < 330;
}

int main(void)
{
    clock_t next, now, second, rested = 0;
    uint8_t drawn = 0;
    uint8_t part = 0;

    if(!SetUp())
        return 1;
    Tables();
    NewGame();
#ifdef TEST
    GoTo(shown);
    NewFoe();
    Draw();
    waitvsync();
    Swap();
    POKE(DC_VIDEO, (PEEK(DC_VIDEO) & 0x0F) | 0x50);
    Test();
#endif
    POKE(DC_VIDEO, (PEEK(DC_VIDEO) & 0x0F) | 0x40);
    HookIrq();
    if(Saved(AT_START))
        goto stop;
    next = second = clock();
    for(;;) {
        key = cbm_k_getin();
        if(key)
            KeysNow();
        InSeen(Press);
        if(key == 'a' && ARMED && !swing) {
            InBank(Choose);
            swingAt = 255;
        }
        if(hasBook && key == 'a' && !casting && !Looking())
            InSeen(CastSpell);
        if(BAR_SHOWN) {
            if((uint8_t)(key - '1') < 4) {
                overWhich = key - '1';
                InSeen(PickRune);
            }
        }
        if(key == 'q' || key == 0x03)
            break;
        if(key == 'i' && Looking()) {    /* (the book is in your hand again) */
            POKE(BANK_REG, RULES_BANK);
            to = truth.keptAt;
            film = 0;
            way = BEHIND;
            key = 0;
            thenBag = PLACE(shown) != TELEPORT;
        }
        if(key == ' ')  paused ^= 1;
        if(key == 'f')  flatOut ^= 1;
        if(key == 's')  { sound ^= 1; if(sound) SoundOn(); else SoundOff(); }
        if(key == 'h')  { hud ^= 1; Hud(); }
        if(canTalk == 5 && (key == 'g' || key == 0x0D)) {
            searching = 1;
            key = 'i';
        } else if(canTalk && ((canTalk > 1 && !hand && key == 'g') || key == 0x0D || key == 't')) {
            toHand = pointing;
            Do(canTalk == 3 ? view.spot[useSpot].to : canTalk == 4 ? SCRIPT(COND_SELF) : SCRIPT(COND_CLICK));
            key = 0;
            next = second = clock();
            drawn = 0;
        }
        if(chosen != 0xFF) {
            if(key == 'g' || (key == 0x0D && !canTalk)) {
                toHand = hand;
                Do(SCRIPT(COND_THING) | view.thing[chosen].object);
            } else if(key == 0x09) {
                NextThing();
            }
        }
        if((key == 'm' || key == 0x1B || key == 0x85) && scene.objects) {
            if(Saved(key == 0x85 ? BY_F1 : IN_GAME))
                break;
            next = second = clock();
            drawn = 0;
        }
        if(key == 'i' && scene.objects) {
            OverIn();
            hand = Satchel();
            Tables();
            Arm();
            AllHud();
            if(hand)
                Do(SCRIPT(COND_SELF));
            next = second = clock();
            drawn = 0;
        }
        if(to && !(to & 0x8000u && IN_WAY)) {
            lastWay = way;
            hand = PLACE(shown);
            if(to & 0x8000u) {
                Do(to);
            } else {
                films[0] = film;
                filmsIn = film != 0;
                Go(to);
            }
            if(film || hand != PLACE(shown)) {
                next = second = clock();
                drawn = 0;
            }
        }

        for(way = late || lateHead ? 20 : 5; way && HeadWanted(); --way)       /* near the farmer Prefetch gets little time, and he can't */
            MoreGuest();         /* talk till his head is here */
        for(way = 3; way && LoopFill() < 192; --way)         /* two seconds: there was no time to spare */
            MoreLoop();
        for(way = late ? 20 : 2; way && FoeWanted() && !HeadWanted(); --way)
            MoreFoe();
        Strike();
        if(!paused) {
            InBank(Live);
            if(sound && !(options.off & NO_SOUND))
                Steps();
        }
        if(spellDone) {
            Do(SCRIPT(COND_SPELL) | spellDone);
            spellDone = 0;
            next = second = clock();
            drawn = 0;
        }
        if(event) {              /* he hit you, or you him */
            Do(SCRIPT(event));
            event = 0;
        }
        if(!game.life || theEnd) {           /* (a script can take it too) */
            if(Saved(AT_DEATH))
                break;
            next = second = clock();
            drawn = 0;
        } else if(foe && foe->how == ANGRY) {
            if(lifeShown != game.life)
                Hud();
        } else if(lifeShown) {
            Hud();
        }
        if(options.off & BARS)
            InBank(Bars);
        Draw();
        Waiting(late || lateHead);
        if(!flatOut) {           /* the PC game's 25 steps a second: 2 or 3 frames each */
            next += 2;
            part += 2;
            if(part >= 5) {
                part -= 5;
                ++next;
            }
            if((int32_t)(clock() - next) > 3)
                next = clock();  /* too slow: don't try to catch up */
            while(TimeLeft(next))
                Prefetch();
            while((int32_t)(clock() - next) < 0)
                ;
            POKE(VERA_IEN, PEEK(VERA_IEN) & ~AFLOW);     /* no sound's interrupt till it is shown */
            WaitForBeam();
        } else {
            waitvsync();
            next = clock();
        }
        Swap();
        if(sound)
            POKE(VERA_IEN, PEEK(VERA_IEN) | AFLOW);
        if(jolt) {               /* (the PC game draws the picture a little smaller, for as many) */
            --jolt;
            way = !jolt ? 64 : jolt == 2 ? 59 : 62;
            POKE(DC_HSCALE, way);
            POKE(DC_VSCALE, way);
        }
        Mouse();
        InSeen(Look);
        Cursor(look);
        if(pickNew)
            NewPick();
        InSeen(Near);
        if(canTalk != isNear) {
            canTalk = isNear;
            Hud();
        }
        ++drawn;
        now = clock();
        if((game.skill < game.maxSkill || mana < MOST_MANA) && now - rested >= 45) {
            if(game.skill < game.maxSkill)
                ++game.skill;
            mana = mana < MOST_MANA - 5 ? mana + 5 : MOST_MANA;
            rested = now;
        }
        if(now - second >= 60) {
            fps = drawn > 99 ? 99 : drawn;
            drawn = 0;
            second = now;
            Hud();
        }
    }
stop:
    StopLoad();
    CloseGuest();
    if(foeOpen == 1)
        cbm_k_close(FOE_FILE);
    cbm_k_close(3);
    if(sound)
        SoundOff();
    UnhookIrq();
    POKE(VERA_CTRL, 0x80);       /* VERA as at power-on, then the machine */
    __asm__("jmp ($FFFC)");
    return 0;
}
