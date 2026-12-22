/* A test of Dragon Lore on the Commander X16: one view of the farm, with the
 * farmer walking from the far fence up to you and back. He is scaled by his
 * distance as the PC game does, and hidden by the plant and the cart.
 *
 * The picture is a 320x200 bitmap, which takes half of VERA's memory, so
 * there is no second screen to draw on. The farmer is drawn into sprites
 * instead, two sets of them, one shown while the other is drawn:
 *
 *   1. his frame's tiles go from banked RAM to VRAM (Upload);
 *   2. VERA FX's affine helper scales them into the hidden sprites (ScaleColumn);
 *   3. FX's masked writes clear what stands behind scenery (MaskColumn);
 *   4. in the vertical blank the sprites are swapped.
 *
 * VRAM: $00000 picture, $0FB40 the counter's digits, $10000 and $15000 the two
 * sprite sets, $1A000 the frame's map, $1A800 its tiles (up to 240). */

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
#define DC_VIDEO   0x9F29
#define DC_HSCALE  0x9F2A
#define DC_VSCALE  0x9F2B
#define DC_VSTART  0x9F2B        /* DCSEL 1 */
#define DC_VSTOP   0x9F2C
#define L0_CONFIG  0x9F2D
#define L0_TILE    0x9F2F

#define FOCAL 220                /* the depth a frame is drawn 1:1 at */
#define FONT  0xFB40u           /* after an empty line: VERA shows the edge of it */
#define MAP_MID  0xA0u           /* $1A000 */
#define TILE_MID 0xA8u           /* $1A800 */
#define BODY_SPRITES 8           /* most a set needs */
#define HUD_SPRITES  5

void Upload(void);
void ScaleColumn(void);
void MaskColumn(void);
void ClearRows(void);
void FxOff(void);
extern uint8_t upBank, upPage, dstLo, dstMid, dstHi, srcBank;
extern uint16_t stepX;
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

static uint8_t sprites[BODY_SPRITES * 8];
static uint8_t spriteCount, spritesShown;
static uint8_t set;              /* the set being drawn */
static uint16_t depth88;         /* depth, 12.4 (up to 1200) */
static uint8_t away, frame, paused, flatOut, hud = 1;
static int16_t steer;           /* the arrow keys: how far to the side */
static uint8_t fps;

/* ---- Measuring, in the emulator only: its cycle counter. */
#ifdef TEST
static uint32_t mark, spent[5], worst;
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

/* A sprite's size for `n` pixels (8, 16, 32 or 64), as VERA's 0-3. */
static uint8_t SizeFor(uint8_t n)
{
    return n <= 8 ? 0 : n <= 16 ? 1 : n <= 32 ? 2 : 3;
}

/* One column of sprites: `width` (its size code) by `tall` rows drawn and
 * rows up to a whole number of sprites cleared. Returns its end in VRAM. */
static uint16_t Column(uint16_t at, uint8_t width, int16_t x, int16_t y, uint8_t tall, uint8_t zone)
{
    uint8_t left = tall;
    uint8_t size, high, from, to, n;
    uint8_t shift = width + 3;
    uint16_t put = at;
    uint8_t *s = sprites + spriteCount * 8;
    int16_t sy = y;
    int16_t a;

    dstLo = (uint8_t)at;
    dstMid = at >> 8;
    dstHi = 1;
    groups = 2 << width;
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
        s[3] = (x >> 8) & 3;
        s[4] = (uint8_t)sy;
        s[5] = (sy >> 8) & 3;
        s[6] = 0x0C;
        s[7] = size << 6 | width << 4;
        s += 8;
        ++spriteCount;
        put += (uint16_t)high << shift;
        sy += high;
        if(left <= high) {
            if(left < high) {
                rows = high - left;
                a = at + ((uint16_t)tall << shift);
                dstLo = (uint8_t)a;
                dstMid = (uint16_t)a >> 8;
                ClearRows();
            }
            left = 0;
        } else {
            left -= high;
        }
    } while(left);

    if(zone) {
        --zone;
        a = y < zoneTop[zone] ? zoneTop[zone] : y;
        from = (uint8_t)a;
        a = y + tall;
        if(a > zoneEnd[zone])
            a = zoneEnd[zone];
        to = a < 0 ? 0 : (uint8_t)a;
        while(from < to) {       /* a bank holds 100 rows of the mask */
            n = to;
            srcBank = MASK_BANK + zone * 2;
            a = from;
            if(from >= 100) {
                ++srcBank;
                a -= 100;
            } else if(n > 100) {
                n = 100;
            }
            srcPtr = (uint8_t *)(0xA000 + a * 80 + (x >> 2));
            rows = n - from;
            put = at + ((uint16_t)(from - y) << shift);
            dstLo = (uint8_t)put;
            dstMid = put >> 8;
            MaskColumn();
            from = n;
        }
    }
    PHASE(3)
    return at + ((uint16_t)(sy - y) << shift);
}

/* v x scale, rounded towards zero as the PC game's division is. */
static int16_t Project(int16_t v, uint32_t scale)
{
    if(v < 0)
        return -(int16_t)(((uint32_t)(uint16_t)-v * scale) >> 16);
    return (int16_t)(((uint32_t)(uint16_t)v * scale) >> 16);
}

/* Draw the farmer at `depth`, `lateral` to the side, into the hidden set. */
static void DrawActor(uint16_t depth, int16_t lateral, uint8_t f)
{
    uint32_t scale = ((uint32_t)FOCAL << 16) / depth + 1;
    int16_t x = 160 + Project(lateral - (160 - (int16_t)frameX[f]), scale);
    int16_t y = 100 + Project(FEET + (int16_t)frameY[f], scale);
    uint8_t w = (frameW[f] * scale) >> 16;
    uint8_t h = (frameH[f] * scale) >> 16;
    uint8_t zone = 0;
    uint8_t skip;
    uint16_t at = set ? 0x5000 : 0;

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

    while(zone < ZONES && zoneDepth[zone] <= depth)
        ++zone;

    /* The sprites start on a multiple of 4 pixels, as the mask's bytes and
     * VERA's cache do; he starts up to 3 pixels in. */
    skip = (uint8_t)x & 3;
    x &= ~3;
    w += skip;
    stepX = (uint16_t)(((uint32_t)depth * 512) / FOCAL);
    stepY = stepX >> 1;
    startX = -(skip * stepY);
    startXHi = skip ? 7 : 0;
    spriteCount = 0;
    if(w <= 64) {
        Column(at, SizeFor(w), x, y, h, zone);
    } else {
        at = Column(at, 3, x, y, h, zone);
        startX += stepY * 64;
        startXHi = 0;
        Column(at, SizeFor(w - 64), x + 64, y, h, zone);
    }
    FxOff();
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

static void Walk(void)
{
    if(++frame >= FRAMES)
        frame = 0;
    if(away) {
        depth88 += SPEED / 16;
        if(depth88 >= FAR_DEPTH * 16u) {
            depth88 = FAR_DEPTH * 16u;
            away = 0;
        }
    } else {
        depth88 -= SPEED / 16;
        if(depth88 <= NEAR_DEPTH * 16u) {
            depth88 = NEAR_DEPTH * 16u;
            away = 1;
        }
    }
}

static void Draw(void)
{
    uint16_t depth = depth88 >> 4;
    /* from the gate to the middle */
    int16_t lateral = steer - 10 - (int16_t)((depth - NEAR_DEPTH) / 13);

    DrawActor(depth, lateral, away ? frame + FRAMES : frame);
}

static uint8_t SetUp(void)
{
    uint8_t v[4];
    uint8_t i;

    POKE(VERA_CTRL, 63 << 1);    /* FX came with VERA firmware 0.3.1 */
    for(i = 0; i < 4; i++)
        v[i] = PEEK(0x9F29 + i);
    POKE(VERA_CTRL, 0);
    if(v[0] != 'v' && v[0] != 0x56) {
        printf("this needs vera firmware 0.3.1 or later\n");
        return 0;
    }
    if(v[1] == 0 && (v[2] < 3 || (v[2] == 3 && v[3] < 1))) {
        printf("vera firmware %u.%u.%u: this needs 0.3.1\n", v[1], v[2], v[3]);
        return 0;
    }
    printf("\nloading the farm...\n");
    POKE(BANK_REG, 1);
    Load("anim.bin", 0, 0xA000);
    POKE(BANK_REG, MASK_BANK);
    Load("mask.bin", 0, 0xA000);

    POKE(DC_VIDEO, PEEK(DC_VIDEO) & 0x0F);   /* dark while it changes */
    VramAt(1, 0xFC00);
    for(i = 0; i < 128; i++) {
        uint8_t k;
        for(k = 0; k < 8; k++)
            POKE(VERA_DATA0, 0);
    }
    VramAt(1, MAP_MID << 8);
    for(i = 0; i < 255; i++) {   /* the map's last rows stay empty */
        POKE(VERA_DATA0, 0); POKE(VERA_DATA0, 0); POKE(VERA_DATA0, 0); POKE(VERA_DATA0, 0);
    }
    for(i = 0; i < 4; i++)
        POKE(VERA_DATA0, 0);
    Load("bg.bin", 2, 0);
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
    POKE(DC_VIDEO, (PEEK(DC_VIDEO) & 0x0F) | 0x50);
    return 1;
}

#ifdef TEST
/* Draw TEST steps as fast as they go, report the cycles, and stop. */
static void Out(const char *s) { while(*s) { uint8_t c = *s++; POKE(0x9FBB, c >= 0xC1 && c <= 0xDA ? c - 0x80 : c); } }
static void Test(void)
{
    static const char *names[5] = {"SUMS", "UPLOAD", "SCALE", "MASK", "SHOW"};
    static char line[40];
    static uint16_t n;
    uint32_t c, total = 0;
    uint8_t i;

    for(n = 0; n < TEST; n++) {
        mark = Cycles();
        if(n)
            Walk();
        Draw();
        PHASE(3)
        waitvsync();
        mark = Cycles();
        Swap();
        PHASE(4)
        c = 0;
        for(i = 0; i < 5; i++)
            c += spent[i];
        if(c - total > worst)
            worst = c - total;
        total = c;
    }
    for(i = 0; i < 5; i++) {
        sprintf(line, "%s %lu\n", names[i], spent[i] / TEST);
        Out(line);
    }
    sprintf(line, "WORST %lu\nDEPTH %u\n", worst, depth88 >> 4);
    Out(line);
    waitvsync();
    waitvsync();
    POKE(0x9FB4, 1);
    __asm__("jmp $FFFF");
}
#endif

int main(void)
{
    clock_t next, now, second;
    uint8_t shown = 0;
    uint8_t part = 0;
    uint8_t key;

    depth88 = FAR_DEPTH * 16u;
    if(!SetUp())
        return 1;
#ifdef TEST
#ifdef STEER
    steer = STEER;
#endif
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
        if(key == 't')  away ^= 1;
        if(key == 0x9D && steer > -90) steer -= 6;   /* left, right */
        if(key == 0x1D && steer < 210)  steer += 6;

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
            now = clock();
            if((int32_t)(now - next) > 3)
                next = now;      /* too slow: don't try to catch up */
            while((int32_t)(clock() - next) < 0)
                ;
        } else {
            waitvsync();
            next = clock();
        }
        Swap();
        ++shown;
        now = clock();
        if(now - second >= 60) {
            fps = shown > 99 ? 99 : shown;
            shown = 0;
            second = now;
            Hud();
        }
    }
    cbm_k_chrout(0x8E);
    POKE(VERA_CTRL, 0x80);       /* VERA as at power-on, then the machine */
    __asm__("jmp ($FFFC)");
    return 0;
}
