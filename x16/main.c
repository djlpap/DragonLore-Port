/* A test of Dragon Lore on a Commander X16 with 2 MB: the farm, all of it that
 * is out of doors. You turn and step from view to view as in the PC game, and
 * the farmer walks a round of the middle of it, seen from wherever you stand.
 *
 * A view's picture is a 320x200 bitmap, which takes half of VERA's memory, so
 * there is no second screen to draw on. The farmer is drawn into sprites
 * instead, two sets of them, one shown while the other is drawn:
 *
 *   1. his frame's tiles go from banked RAM to VRAM (Upload);
 *   2. VERA FX's affine helper scales them into the hidden sprites (ScaleColumn);
 *   3. FX's masked writes clear what stands behind scenery (MaskColumn);
 *   4. in the vertical blank the sprites are swapped.
 *
 * All his frames stay in RAM. Views come from the SD card, and the RAM left over
 * holds SLOTS of them: the one shown, and in the time left between the farmer's
 * steps, the ones you could go to next.
 *
 * VRAM: $00000 picture, $0FB40 the counter's digits, $10000 and $16000 the two
 * sprite sets, $1C000 the frame's map, $1C800 its tiles (up to 199). */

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
#define SCANLINE   0x9F28
#define DC_VIDEO   0x9F29
#define DC_HSCALE  0x9F2A
#define DC_VSCALE  0x9F2B
#define DC_VSTART  0x9F2B        /* DCSEL 1 */
#define DC_VSTOP   0x9F2C
#define L0_CONFIG  0x9F2D
#define L0_TILE    0x9F2F

#define FOCAL 220                /* the depth a frame is drawn 1:1 at */
#define NEAR  110                /* nearer, he would not fit the sprites */
#define FAR   2420
#define FONT  0xFB40u            /* after an empty line: VERA shows the edge of it */
#define MAP_MID  0xC0u           /* $1C000 */
#define TILE_MID 0xC8u           /* $1C800 */
#define SET_SIZE 0x6000u
#define BODY_SPRITES 16          /* most a set needs */
#define HUD_SPRITES  5

void Upload(void);
void ScaleColumn(void);
void MaskColumn(void);
void ClearRows(void);
void FxOff(void);
unsigned ReadChunk(void);
unsigned RamBanks(void);
extern uint8_t upBank, upPage, dstLo, dstMid, dstHi, srcBank, stride, width;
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

#define RECORD ((uint8_t *)0xBB40)
#define COLOURS ((uint8_t *)0xBA00)
#define PICTURE_BANK 7           /* the bank of a view that these are in */

static uint8_t slotView[SLOTS];  /* 0: empty */
static uint16_t slotUsed[SLOTS];
static uint16_t uses;
static uint8_t current;          /* slot */
static uint8_t shown;            /* view */
static uint8_t loading;          /* view being read, 0 none */
static uint8_t loadSlot, loadBank;
static uint8_t blanked;
static uint8_t lastWay = LEFT;

/* ---- The farmer. */
static int16_t actorX = START_X, actorZ = START_Z;
static uint8_t leg, frame;

static uint8_t sprites[BODY_SPRITES * 8];
static uint8_t spriteCount, spritesShown;
static uint8_t set;              /* the set being drawn */
static uint16_t setEnd;
static uint8_t paused, flatOut, hud = 1;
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

static uint8_t IsExit(uint8_t v)
{
    uint8_t i;
    for(i = 0; i < 4; i++)
        if(view.exits[i] == v)
            return 1;
    return 0;
}

/* Open view `v`'s file, for the slot least lately shown that isn't wanted. */
static void StartLoad(uint8_t v)
{
    static char name[] = "views/v000.bin";
    uint8_t i;
    uint8_t best = 0xFF;

    for(i = 0; i < SLOTS; i++) {
        if(slotView[i] && (i == current || IsExit(slotView[i])))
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
        if(loadBank >= SLOT_BANK + loadSlot * SLOT_BANKS + PICTURE_BANK) {
            slotView[loadSlot] = loading;    /* (else the file is not there) */
            slotUsed[loadSlot] = uses;
        }
        StopLoad();
    }
}

/* Between the farmer's steps: get on with the views next to this one. */
static void Prefetch(void)
{
    uint8_t i, v;
    static const uint8_t order[4] = {AHEAD, LEFT, RIGHT, BEHIND};

    if(loading) {
        LoadMore();
        return;
    }
    for(i = 0; i < 5; i++) {     /* first, on the way you last went */
        v = view.exits[i ? order[i - 1] : lastWay];
        if(v && SlotOf(v) == 0xFF) {
            StartLoad(v);
            return;
        }
    }
}

/* Put view `v` on the screen. The picture is dark while it is copied (4 frames):
 * every view has its own 160 colours. Draw and Swap light it again. */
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
    current = slot;
    shown = v;
    slotUsed[slot] = ++uses;

    waitvsync();
    POKE(VERA_CTRL, 0);
    POKE(DC_VIDEO, PEEK(DC_VIDEO) & 0x8F);
    blanked = 1;
    first = SLOT_BANK + slot * SLOT_BANKS;
    VramAt(0, 0);
    for(i = 0; i < 4; i++) {     /* 1000 x 64 bytes */
        upBank = first + i * 2;
        upPage = 0;
        upTiles = i < 3 ? 0 : 232;
        Upload();
    }
    POKE(BANK_REG, first + PICTURE_BANK);
    VramAt(1, 0xFA00 + 96 * 2);
    for(k = 0; k < 320; k++)
        POKE(VERA_DATA0, COLOURS[k]);
    for(k = 0; k < sizeof view; k++)
        to[k] = RECORD[k];
    for(i = 0; i < view.items; i++)
        view.item[i].bank += first;
    if(loading && !IsExit(loading))
        StopLoad();              /* it is not next to this one */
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
    uint16_t at = set ? SET_SIZE : 0;

    spriteCount = 0;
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
    if(x + w > 320)
        w = 320 - x;

    stepX = (uint16_t)(((uint32_t)depth * 512) / FOCAL);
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
    upBank = frameBank[f];       /* the frame's map, then its tiles */
    upPage = framePage[f];
    VramAt(1, MAP_MID << 8);
    upTiles = 12;                /* 32 x 24 bytes */
    Upload();
    upPage += 3;
    if(upPage >= 32) {
        upPage -= 32;
        ++upBank;
    }
    VramAt(1, TILE_MID << 8);
    upTiles = frameTiles[f];
    Upload();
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

static int16_t High(int16_t a, int16_t b)    /* the PC game's imul: the high word */
{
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

    if(depth < 0)
        depth = 0;
    DrawActor(depth, High(dx, cosine) - High(dz, sine), way * FRAMES + frame);
}

/* Show the set just drawn. The caller waited for the vertical blank. */
static void Swap(void)
{
    uint8_t i;
    uint8_t n = spriteCount * 8;

    VramAt(1, 0xFC00);
    for(i = 0; i < n; i++)
        POKE(VERA_DATA0, sprites[i]);
    for(i = spriteCount; i < spritesShown; i++) {
        POKE(VERA_L, i * 8 + 6);
        POKE(VERA_DATA0, 0);
    }
    spritesShown = spriteCount;
    set ^= 1;
    if(blanked) {
        blanked = 0;
        POKE(DC_VIDEO, (PEEK(DC_VIDEO) & 0x0F) | 0x50);
    }
}

static void HudSprite(uint8_t n, uint8_t glyph, uint8_t x)
{
    VramAt(1, 0xFC00 + (BODY_SPRITES + n) * 8);
    POKE(VERA_DATA0, (uint8_t)((FONT >> 5) + glyph));
    POKE(VERA_DATA0, (FONT + glyph * 32u) >> 13);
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
    VramAt(1, MAP_MID << 8);
    for(i = 0; i < 128; i++)     /* the map's last rows stay empty */
        for(k = 0; k < 8; k++)
            POKE(VERA_DATA0, 0);
    Load("font.bin", 2, FONT - 320);
    Load("pal.bin", 3, 0xFA00);
    POKE(VERA_CTRL, 0);
    POKE(DC_HSCALE, 64);
    POKE(DC_VSCALE, 64);
    POKE(L0_CONFIG, 0x07);       /* 320-wide bitmap, 8 bpp */
    POKE(L0_TILE, 0);
    POKE(VERA_CTRL, 2);          /* 200 of the 240 lines, in the middle */
    POKE(DC_VSTART, 40 / 2);
    POKE(DC_VSTOP, 440 / 2);
    POKE(VERA_CTRL, 0);
    GoTo(START_VIEW);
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
    line = PEEK(SCANLINE);
    if(PEEK(VERA_IEN) & 0x40)
        line |= 0x100;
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
    next = second = clock();
    for(;;) {
        key = cbm_k_getin();
        if(key == 'q' || key == 0x1B || key == 0x03)
            break;
        if(key == ' ')  paused ^= 1;
        if(key == 'f')  flatOut ^= 1;
        if(key == 'h')  { hud ^= 1; Hud(); }
        way = 0xFF;
        if(key == 0x9D) way = LEFT;                  /* the arrow keys */
        if(key == 0x1D) way = RIGHT;
        if(key == 0x91) way = AHEAD;
        if(key == 0x11) way = BEHIND;
        if(way != 0xFF && view.exits[way]) {
            lastWay = way;
            GoTo(view.exits[way]);
        }

        if(!paused)
            Walk();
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
        } else {
            waitvsync();
            next = clock();
        }
        Swap();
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
    POKE(VERA_CTRL, 0x80);       /* VERA as at power-on, then the machine */
    __asm__("jmp ($FFFC)");
    return 0;
}
