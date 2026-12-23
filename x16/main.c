/* A test of Dragon Lore on a Commander X16 with 2 MB: the farm and the cabin on
 * it. You turn and step from view to view as in the PC game, and
 * the farmer walks a round of the middle of it, seen from wherever you stand.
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
 * holds SLOTS of them: the one shown, and in the time left between the farmer's
 * steps, the ones you could go to next, then those next to them.
 *
 * Through the cabin's door there is a film, 160 x 96 at 15 pictures a second,
 * straight from the card to VRAM where the sprites were.
 *
 * The sound is in RAM too, and goes to VERA in the background (sound.s).
 *
 * VRAM: $00000 and $09000 the pictures' tiles, $08000 and $11000 their maps,
 * $12000 and $17000 the two sprite sets, $1C000 the frame's map, $1C400 the
 * counter's digits, $1C800 the frame's tiles (up to 199).
 * Colours: 0-15 the counter's, 16-63 the farmer's, 64-255 the picture's. */

#include <cbm.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

#include "scene.h"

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

#define FOCAL 220                /* the depth a frame is drawn 1:1 at */
#define NEAR  110                /* nearer, he would not fit the sprites */
#define FAR   2420
#define FONT  0xC400u            /* $1C400 */
#define MAP_MID  0xC0u           /* $1C000 */
#define TILE_MID 0xC8u           /* $1C800 */
#define SETS_AT  0x2000u         /* $12000 */
#define SET_SIZE 0x5000u
#define BODY_SPRITES 16          /* most a set needs */
#define HUD_SPRITES  5

void Upload(void);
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
uint8_t KeyWaiting(void);
void FilmMap(void);
extern uint8_t loopBank, loopEnd[3], stepBank, stepPage, tableBank, tablePage;
extern uint8_t filmOn, filmWait, filmMaps[4], filmTiles[4];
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
    uint8_t unused;
} Item;

enum { LEFT, RIGHT, AHEAD, BEHIND };

static struct {
    int16_t x, z, height;
    uint8_t facing;
    uint8_t exits[4];
    uint8_t items;
    Item item[MAX_ITEMS];
} view;

#define RECORD ((uint8_t *)0xA600)
#define RECORD_BANK 4            /* the bank of a view that it is in, and the map and colours */
#define RECORD_EXITS 7           /* where in it exits[] is */

static uint8_t slotView[SLOTS];  /* 0: empty */
static uint16_t slotUsed[SLOTS];
static uint16_t uses;
static uint8_t shown;            /* view */
static uint8_t loading;          /* view being read, 0 none */
static uint8_t loadSlot, loadBank;
static uint8_t picture;          /* which of VERA's two is shown */
static uint8_t moved;            /* the other is to be */
static uint8_t settled;          /* all the views worth reading ahead are here */
static uint8_t want[SLOTS];      /* those, the ones next to this first */
static uint8_t wants;
static uint8_t lastWay = LEFT;

/* ---- The farmer. */
static int16_t actorX = START_X, actorZ = START_Z;
static uint8_t leg, frame;

uint8_t sprites[BODY_SPRITES * 8];
static uint8_t spriteCount, spritesShown;
static uint8_t set;              /* the set being drawn */
static uint16_t setEnd;
static uint8_t top = 200, topShown = 200;    /* his first row */
static uint8_t paused, flatOut, hud = 1, sound = 1;
static uint8_t fps;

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

static void VramAt(uint8_t bank, uint16_t addr)
{
    POKE(VERA_CTRL, 0);
    POKE(VERA_L, (uint8_t)addr);
    POKE(VERA_M, (uint8_t)(addr >> 8));
    POKE(VERA_H, 0x10 | bank);
}

/* ---- Views: which are in memory, and reading more. */
static uint8_t SlotOf(uint8_t v)
{
    uint8_t i;
    for(i = 0; i < SLOTS; i++)
        if(slotView[i] == v)
            return i;
    return 0xFF;
}

static uint8_t Wanted(uint8_t v)
{
    uint8_t i;
    for(i = 0; i < wants; i++)
        if(want[i] == v)
            return 1;
    return 0;
}

static void Want(uint8_t v)
{
    if(v && wants < SLOTS - 1 && !Wanted(v))     /* (one is always free to replace) */
        want[wants++] = v;
}

/* The views to have in memory: this one, those next to it with the way you last
 * went first, and as far as they are here already, those next to them. */
static void MakeWants(void)
{
    static const uint8_t order[4] = {AHEAD, LEFT, RIGHT, BEHIND};
    static uint8_t exits[4];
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
        POKE(BANK_REG, SLOT_BANK + slot * SLOT_BANKS + RECORD_BANK);
        for(k = 0; k < 4; k++)
            exits[k] = RECORD[RECORD_EXITS + k];
        for(k = 0; k < 4; k++)
            Want(exits[k]);
    }
}

/* Open view `v`'s file, for the slot least lately shown that isn't wanted. */
static void StartLoad(uint8_t v)
{
    static char name[] = "views/v000.bin";
    uint8_t i;
    uint8_t best = 0xFF;

    for(i = 0; i < SLOTS; i++) {
        if(slotView[i] && Wanted(slotView[i]))
            continue;
        if(best == 0xFF || !slotView[i] || (slotView[best] && slotUsed[i] < slotUsed[best]))
            best = i;
    }
    slotView[best] = 0;
    loadSlot = best;
    loadBank = SLOT_BANK + best * SLOT_BANKS;
    chunkTo = (uint8_t *)0xA000;
    name[7] = '0' + v / 100;
    name[8] = '0' + v / 10 % 10;
    name[9] = '0' + v % 10;
    cbm_k_setlfs(2, 8, 2);
    cbm_k_setnam(name);
    cbm_k_open();
    loading = v;
}

static void StopLoad(void)
{
    if(loading) {
        cbm_k_close(2);
        loading = 0;
    }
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
        if(loadBank >= SLOT_BANK + loadSlot * SLOT_BANKS + RECORD_BANK) {
            slotView[loadSlot] = loading;    /* (else the file is not there) */
            slotUsed[loadSlot] = uses;
        }
        StopLoad();
    }
}

/* Between the farmer's steps: get on with the views round about. */
static void Prefetch(void)
{
    uint8_t i;

    if(loading) {
        LoadMore();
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

/* Make view `v` ready in VERA's other picture. The next Swap shows it. */
static void GoTo(uint8_t v)
{
    uint8_t i, first;
    uint8_t *to = (uint8_t *)&view;
    uint8_t slot = SlotOf(v);
    uint16_t k;

    if(slot == 0xFF) {
        if(loading != v) {
            StopLoad();
            StartLoad(v);
        }
        while(loading)
            LoadMore();
        slot = SlotOf(v);
        if(slot == 0xFF)
            return;
    }
    shown = v;
    slotUsed[slot] = ++uses;

    first = SLOT_BANK + slot * SLOT_BANKS;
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
    for(k = 0; k < sizeof view; k++)
        to[k] = RECORD[k];
    for(i = 0; i < view.items; i++)
        view.item[i].bank += first;
    moved = srcBank;
    settled = 0;
    MakeWants();
    if(loading && !Wanted(loading))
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
        s[6] = 0x0C;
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

/* Draw frame `f` of the farmer into the hidden set, `depth` ahead and `lateral` to
 * the side of the view: no sprites if he is out of it. */
static void DrawActor(uint16_t depth, int16_t lateral, uint8_t f)
{
    uint32_t scale;
    int16_t x, y, w, h;
    uint8_t skip = 0;
    uint8_t part;
    uint16_t at = set ? SETS_AT + SET_SIZE : SETS_AT;

    spriteCount = 0;
    top = 200;
    if(depth < NEAR || depth > FAR)
        return;
    scale = ((uint32_t)FOCAL << 16) / depth + 1;
    x = 160 + Project(lateral - (160 - (int16_t)frameX[f]), scale);
    y = 100 + Project(ACTOR_HEIGHT - 200 + view.height + (int16_t)frameY[f], scale);
    w = (frameW[f] * scale) >> 16;
    h = (frameH[f] * scale) >> 16;
    if(x >= 320 || x + w <= 0 || y >= 200 || y < 0)
        return;
    if(y + h > 200)
        h = 200 - y;
    top = (uint8_t)y;
    if(x + w > 320)
        w = 320 - x;

    stepX = depth * 2 + depth * 18 / 55;         /* depth * 512 / FOCAL, in 16 bits */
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

    PHASE(0)
    upBank = frameBank[f];
    upPage = framePage[f];
    CopyFrame();
    PHASE(1)

    setEnd = at + SET_SIZE;
    while(w > 0) {
        part = w > 64 ? 3 : SizeFor((uint8_t)w);
        /* (at most: a column's last sprite may be mostly empty) */
        if(setEnd - at < (uint16_t)(((h + 7) & ~7) + 24) << (part + 3))
            break;
        at = Column(at, part, x, (uint8_t)y, (uint8_t)h, depth);
        x += 64;
        w -= 64;
        startX += stepY * 64;    /* (16 bits: 256 columns, and he has 131) */
        startXHi = 0;
    }
    FxOff();
}

/* ---- Where he is. */
static const int8_t stepsX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
static const int8_t stepsZ[8] = {1, 1, 0, -1, -1, -1, 0, 1};

static void Walk(void)
{
    uint8_t s = legState[leg];
    int8_t dx = stepsX[s];
    int8_t dz = stepsZ[s];
    int16_t tx = legX[leg];
    int16_t tz = legZ[leg];

    if(++frame >= FRAMES)
        frame = 0;
    if(dx > 0) actorX += SPEED; else if(dx) actorX -= SPEED;
    if(dz > 0) actorZ += SPEED; else if(dz) actorZ -= SPEED;
    if((!dx || (dx > 0 ? actorX >= tx : actorX <= tx)) && (!dz || (dz > 0 ? actorZ >= tz : actorZ <= tz)))
        if(++leg >= LEGS)
            leg = 0;
}

/* His foot comes down: a sound as loud as he is near, by the game's sum. */
static void Steps(void)
{
    uint8_t i;
    int16_t dx, dz;
    uint16_t away;

    for(i = 0; i < STEPS; i++) {
        if(stepFrame[i] != frame)
            continue;
        dx = actorX - view.x;
        dz = actorZ - view.z;
        away = (uint16_t)(dx < 0 ? -dx : dx) + (uint16_t)(dz < 0 ? -dz : dz);
        if(away >= 0x2000)
            return;
        tablePage = 0xA0 + (uint8_t)((uint16_t)~(away << 3) >> 11);     /* 32 volumes */
        stepBank = SOUND_BANK + stepBanks[i];
        stepPage = stepPages[i];
        stepBlocks = stepSize[i];
        StepSound();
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
    int16_t dx = actorX - view.x;
    int16_t dz = actorZ - view.z;
    int16_t depth = High(dx, sine) + High(dz, cosine);
    uint8_t way = (legState[leg] + 4 - view.facing) & 7;

    if(depth < 0 || INDOORS(shown))      /* (the time is better spent reading views) */
        depth = 0;
    DrawActor(depth, High(dx, cosine) - High(dz, sine), way * FRAMES + frame);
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

    if(moved) {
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
    VramAt(1, 0xFC00);
    CopySprites(n);
    for(i = spriteCount; i < spritesShown; i++) {
        POKE(VERA_L, i * 8 + 6);
        POKE(VERA_DATA0, 0);
    }
    spritesShown = spriteCount;
    topShown = top;
    set ^= 1;
}

static void HudSprite(uint8_t n, uint8_t glyph, uint8_t x)
{
    VramAt(1, 0xFC00 + (BODY_SPRITES + n) * 8);
    POKE(VERA_DATA0, (uint8_t)((FONT >> 5) + glyph));
    POKE(VERA_DATA0, 0x08 | (FONT + glyph * 32u) >> 13);
    POKE(VERA_DATA0, x);
    POKE(VERA_DATA0, 0);
    POKE(VERA_DATA0, 4);
    POKE(VERA_DATA0, 0);
    POKE(VERA_DATA0, hud ? 0x0C : 0);
    POKE(VERA_DATA0, 0);
}

static void Hud(void)
{
    HudSprite(0, fps / 10, 4);
    HudSprite(1, fps % 10, 11);
    HudSprite(2, 10, 22);
    HudSprite(3, 11, 29);
    HudSprite(4, 12, 36);
}

/* ---- The door's films, in place of the picture. GoTo has made ready what is behind the door. */
#define FILM_AT   0x2000u        /* $12000: 4 frames, 8 KB apart */
#define FILM_MAPS 0xA000u        /* $1A000: their maps, 1 KB apart */
#define FRAME     7808u
#define FRAME_TILES 7680u

static void Film(uint8_t n)      /* 0 in, 1 out. Space ends it */
{
    static char *const names[2] = {"doorin.bin", "doorout.bin"};
    uint8_t count, i, k, r;
    uint16_t at;

    StopLoad();
    cbm_k_setlfs(2, 8, 2);
    cbm_k_setnam(names[n]);
    cbm_k_open();
    cbm_k_chkin(2);
    POKE(BANK_REG, FILM_BANK);
    chunkTo = (uint8_t *)0xA400;             /* where CopyPalettes finds them */
    do {                         /* (a card gives 512 bytes at once, the emulator's folder 256) */
        at = cbm_k_readst() ? 0 : ReadChunk();
        chunkTo += at;
    } while(at && (uint16_t)chunkTo < 0xA600);
    if((uint16_t)chunkTo != 0xA600) {
        cbm_k_clrch();                       /* (no film) */
        cbm_k_close(2);
        return;
    }
    count = PEEK(0xA400 + 384);

    waitvsync();                 /* the farmer's sprites make way */
    for(i = 0; i < spritesShown; i++) {
        VramAt(1, 0xFC00 + i * 8 + 6);
        POKE(VERA_DATA0, 0);
    }
    spriteCount = spritesShown = 0;
    top = topShown = 200;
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

    filmShown = filmLoaded = 0;
    for(i = 0; i < count; i++) {
        while(filmOn && i > filmShown + 2)   /* 3 ahead of the one on the screen */
            ;
        at = FILM_AT + (i & 3) * 0x2000u;
        VramAt(1, at);
        filmLeft = FRAME;
        if(!StreamFrame())
            break;
        VramAt(1, at + FRAME_TILES);
        filmTo = FILM_MAPS + (i & 3) * 0x400u;
        FilmMap();
        filmLoaded = i + 1;
        if(i == 2) {             /* enough in hand: begin */
            waitvsync();
            srcBank = FILM_BANK;
            VramAt(1, 0xFA00 + 64 * 2);
            CopyPalettes();
            POKE(L0_CONFIG, 0x02);           /* 32 x 32 tiles of 4 bpp */
            POKE(L0_MAP, filmMaps[0]);
            POKE(L0_TILE, filmTiles[0]);
            POKE(DC_HSCALE, 32);
            POKE(DC_VSCALE, 31);
            for(k = 0; k < HUD_SPRITES; k++) {
                VramAt(1, 0xFC00 + (BODY_SPRITES + k) * 8 + 6);
                POKE(VERA_DATA0, 0);
            }
            filmShown = filmDue = 1;
            filmWait = 4;
            filmOn = 1;
            if(sound && filmSize[n]) {
                tablePage = 0xBF;
                stepBank = SOUND_BANK + filmBanks[n];
                stepPage = filmPages[n];
                stepBlocks = filmSize[n];
                StepSound();
            }
        }
        if(KeyWaiting()) {
            cbm_k_clrch();
            k = cbm_k_getin();
            if(k == ' ')
                break;
            cbm_k_chkin(2);
        }
    }
    while(filmOn && i == count && filmDue <= count)
        ;
    cbm_k_clrch();
    cbm_k_close(2);
    waitvsync();
    filmOn = 0;
    ShowPicture();
    POKE(L0_CONFIG, 0x12);
    POKE(DC_HSCALE, 64);
    POKE(DC_VSCALE, 64);
    Hud();
    stepBlocks = 0;
    StepSound();
}

/* For CopyFrame: the colours of a byte's two pixels, for each of the 8 sets. */
static void MakeTables(void)
{
    static uint8_t space[4096 + 255];
    uint8_t *to = (uint8_t *)(((uint16_t)space + 255) & 0xFF00);
    const uint8_t *from = sets[0];
    uint8_t n;
    uint8_t i;

    setPage = (uint16_t)to >> 8;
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

static uint8_t SetUp(void)
{
    uint8_t v[4];
    uint8_t i, k;

    POKE(VERA_CTRL, 63 << 1);    /* FX came with VERA firmware 0.3.1 */
    for(i = 0; i < 4; i++)
        v[i] = PEEK(0x9F29 + i);
    POKE(VERA_CTRL, 0);
    if(v[0] != 0x56 || (v[1] == 0 && (v[2] < 3 || (v[2] == 3 && v[3] < 1)))) {
        printf("this needs vera firmware 0.3.1 or later\n");
        return 0;
    }
    i = (uint8_t)RamBanks();     /* 0: 256 */
    if(i) {
        printf("this needs 2 mb of ram: this machine has %u kb\n", i * 8);
        return 0;
    }
    printf("\nloading the farmer...\n");
    POKE(BANK_REG, 1);
    Load("anim.bin", 0, 0xA000);
    POKE(BANK_REG, SOUND_BANK);
    Load("sound.bin", 0, 0xA000);
    tableBank = SOUND_BANK;
    loopBank = LOOP_BANK;
    loopEnd[0] = LOOP_END_BANK;
    loopEnd[1] = LOOP_END & 0xFF;
    loopEnd[2] = LOOP_END >> 8;
    printf("and the farm...\n");
    StartLoad(START_VIEW);
    while(loading)
        LoadMore();
    if(PEEK(BANK_REG) == 0 || SlotOf(START_VIEW) == 0xFF) {
        printf("can't read the files\n");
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
    /* VERA shows the edge of the row after the last: tile 1000, empty */
    for(i = 0; i < 2; i++) {
        VramAt(i, i ? 0x0D00 : 0x7D00);
        for(k = 0; k < 32; k++)
            POKE(VERA_DATA0, 0);
        VramAt(i, (i ? 0x1000 : 0x8000) + 25 * 128);
        for(k = 0; k < 64; k++) {
            POKE(VERA_DATA0, 1000 & 0xFF);
            POKE(VERA_DATA0, 1000 >> 8);
        }
    }
    Load("font.bin", 3, FONT);
    Load("pal.bin", 3, 0xFA00);
    MakeTables();
    POKE(VERA_CTRL, 0);
    POKE(DC_HSCALE, 64);
    POKE(DC_VSCALE, 64);
    POKE(L0_CONFIG, 0x12);       /* 64 x 32 tiles of 4 bpp */
    POKE(VERA_CTRL, 2);          /* 200 of the 240 lines, in the middle */
    POKE(DC_VSTART, 40 / 2);
    POKE(DC_VSTOP, 440 / 2);
    POKE(VERA_CTRL, 0);
    GoTo(START_VIEW);
    Draw();
    waitvsync();
    Swap();
    POKE(DC_VIDEO, (PEEK(DC_VIDEO) & 0x0F) | 0x50);
    return 1;
}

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
    clock_t next, now, second;
    uint8_t drawn = 0;
    uint8_t part = 0;
    uint8_t key, way;

    if(!SetUp())
        return 1;
#ifdef TEST
    Test();
#endif
    HookIrq();
    SoundOn();
    next = second = clock();
    for(;;) {
        key = cbm_k_getin();
        if(key == 'q' || key == 0x1B || key == 0x03)
            break;
        if(key == ' ')  paused ^= 1;
        if(key == 'f')  flatOut ^= 1;
        if(key == 's')  { sound ^= 1; if(sound) SoundOn(); else SoundOff(); }
        if(key == 'h')  { hud ^= 1; Hud(); }
        way = 0xFF;
        if(key == 0x9D) way = LEFT;                  /* the arrow keys */
        if(key == 0x1D) way = RIGHT;
        if(key == 0x91) way = AHEAD;
        if(key == 0x11) way = BEHIND;
        if(way != 0xFF && view.exits[way]) {
            lastWay = way;
            key = INDOORS(shown);
            GoTo(view.exits[way]);
            if(moved && way == AHEAD && key != INDOORS(shown)) {
                Film(key);
                next = second = clock();
                drawn = 0;
            }
        }

        if(!paused) {
            Walk();
            if(sound)
                Steps();
        }
        Draw();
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
        ++drawn;
        now = clock();
        if(now - second >= 60) {
            fps = drawn > 99 ? 99 : drawn;
            drawn = 0;
            second = now;
            Hud();
        }
    }
    StopLoad();
    if(sound)
        SoundOff();
    UnhookIrq();
    POKE(VERA_CTRL, 0x80);       /* VERA as at power-on, then the machine */
    __asm__("jmp ($FFFC)");
    return 0;
}
