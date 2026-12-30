/* fight.c - a part of main.c, which includes it: who is in a place, what he does, and how you fight him, by the PC game's
 * rules (port/src/actors.cpp and combat.cpp have them too). It runs in a bank of its own, FIGHT.BIN, at $A000: what it calls
 * may not change the bank, unless it puts it back. Call it with InBank().
 *
 * What the farmer, the dog and the skeleton never do in the PC game either is left out: they have no weapon to draw, and nothing that
 * they would throw or fetch. */
#pragma code-name(push, "FIGHT")
#pragma rodata-name(push, "FIGHT")

/* ---- The dice, and a blow's two rolls of them. */
static uint16_t Dice(uint16_t n)             /* 0 to n */
{
    static uint16_t mask, v;
    static uint32_t p;

    if(!n)
        return 0;
    mask = n;
    mask |= mask >> 1;
    mask |= mask >> 2;
    mask |= mask >> 4;
    mask |= mask >> 8;
    do {
        p = (uint32_t)game.seed * 0xCBD1u;
        game.seed = (uint16_t)p + 1;
        v = ((uint16_t)(p >> 16) << 8 | game.seed >> 8) & mask;
    } while(v > n);
    return v;
}

static uint8_t Lands(uint16_t a, uint16_t b)  /* a blow: life + skill of who strikes, and of the other */
{
    uint16_t roll = Dice(256);

    a = a > 256 ? a - roll : a + roll;
    if(a <= 256)
        return 0;
    roll = Dice(256);
    b = b > 256 ? b - roll : b + roll;
    return a >= b;
}

/* ---- What he is about. As in the PC game he can put it aside for something else. */
enum { WAITS = 0, FIGHTS = 1, STEPS = 3, NEARBY = 4, ONCE = 5, CHASES = 6, ROUND = 8, STUCK = 9 };      /* mode */
enum { STRIKES = 8, DIES = 12, LIES = 13, HURT = 14, PARRIES = 19, IDLE = 21 };     /* state; 0-7: he walks that way */
static uint8_t mode, state, counter;
static int16_t toX, toZ;         /* where he walks to, */
static int16_t roundX, roundZ;   /* and round something in his way */
static uint8_t arrived, close;
static uint8_t hit;              /* you: 1, and he does something about it: 2 */
static uint8_t deep;
static struct {
    uint8_t mode, state, counter;
    int16_t toX, toZ;
} aside[7];

static void Push(void)
{
    if(deep == 7) {
        memmove(aside, aside + 1, sizeof aside - sizeof aside[0]);
        --deep;
    }
    aside[deep].mode = mode;
    aside[deep].state = state;
    aside[deep].counter = counter;
    aside[deep].toX = toX;
    aside[deep].toZ = toZ;
    ++deep;
}

static void Pop(void)
{
    if(!deep)
        return;
    --deep;
    mode = aside[deep].mode;
    state = aside[deep].state;
    counter = aside[deep].counter;
    toX = aside[deep].toX;
    toZ = aside[deep].toZ;
}

static uint8_t Animate(uint8_t n)            /* 1: it is over, and starts again */
{
    if(++counter < pack.count[n])
        return 0;
    counter = 0;
    return 1;
}

static void WalkTo(int16_t x, int16_t z)     /* along one axis, unless both are about as far */
{
    static uint16_t a, b;
    static uint8_t right, up;

    a = Away(x, hisX);
    b = Away(z, hisZ);
    right = x - hisX >= 0;
    up = z - hisZ >= 0;
    toX = x;
    toZ = z;
    if((a > b ? a - b : b - a) <= 128) {
        state = right ? (up ? 1 : 3) : (up ? 7 : 5);
    } else if(a < b) {
        state = up ? 0 : 4;
        toX = hisX;
    } else {
        state = right ? 2 : 6;
        toZ = hisZ;
    }
}

static void Chase(void)
{
    Push();
    WalkTo(view.x, view.z);
    mode = CHASES;
    counter = 0;
}

static void StartFight(void)
{
    if(mode == FIGHTS || mode == CHASES)
        return;
    Push();
    mode = FIGHTS;
    state = STRIKES;
    counter = 0;
    if(!close)
        Chase();
}

static void Off(int16_t *at, int8_t way, uint8_t by)         /* (the game's sums round down) */
{
    if(way > 0)
        *at += by;
    else if(way)
        *at -= by == 106 || by == 7 ? by + 1 : by;
}

static void SideStep(uint8_t way)            /* if it leaves him not too near, and near enough to strike */
{
    static uint8_t by;
    static uint16_t a, b;

    Push();
    state = way;
    by = way & 1 ? 106 : 150;
    toX = hisX;
    toZ = hisZ;
    Off(&toX, stepsX[way], by);
    Off(&toZ, stepsZ[way], by);
    a = Away(toX, view.x);
    b = Away(toZ, view.z);
    if(a > 220 && a < pack.reach && b > 220 && b < pack.reach) {
        mode = STEPS;
        arrived = 0;
    } else {
        Pop();
    }
}

static void Stuck(void)
{
    mode = STUCK;
    state = IDLE;
    if(!close)
        return;
    while(deep && (mode == STUCK || mode == STEPS || mode == ROUND))
        Pop();
    counter = 0;
}

/* ---- The ground: 320 x 200 cells. */
static uint16_t col, row;

static void Cell(int16_t x, int16_t z)
{
    /* (the map can be wider than an int16_t goes: no Away) */
    col = (uint16_t)(x >= pack.minX ? x - pack.minX : pack.minX - x) / pack.cellW;
    row = 200 - (uint16_t)(z >= pack.minZ ? z - pack.minZ : pack.minZ - z) / pack.cellH;
}

/* The nearest place along the row (or the column) where he can go past what is in his way. 0: none. */
static uint8_t Past(uint8_t along)
{
    static uint16_t more, less, end, a, b;
    static int16_t p, q, me, you;

    end = along ? 320 : 200;
    for(more = (along ? col : row) + 1; more < end; more++)
        if(!Wall(along ? more : col, along ? row : more))
            break;
    for(less = (along ? col : row) - 1; less < end; less--)
        if(!Wall(along ? less : col, along ? row : less))
            break;
    if(more >= end && less >= end)
        return 0;
    if(along) {
        me = hisX;
        you = view.x;
        p = me + (more - col + 1) * pack.cellW;
        q = me - (col - less + 1) * pack.cellW;
    } else {
        me = hisZ;
        you = view.z;
        p = me - (more - row) * pack.cellH;
        q = me + (row - less) * pack.cellH;
    }
    if(more >= end) {
        p = q;
    } else if(less < end) {
        a = Away(p, you);
        b = Away(q, you);
        if(Away(q, a) < 220) {   /* (the PC game's own idea of which is better) */
            if(Away(p, me) >= Away(q, me))
                p = q;
            else if(!along)
                return 0;
        } else if(b <= a) {
            p = q;
        }
    }
    roundX = along ? p : hisX;
    roundZ = along ? hisZ : p;
    return 1;
}

static void Blocked(void)
{
    uint8_t along;

    if(mode == STEPS) {
        Pop();
        counter = 0;
        return;
    }
    if(mode == ROUND) {
        Stuck();
        return;
    }
    if(state & 1)
        along = !Wall(col, state == 3 || state == 5 ? row - 1 : row + 1);
    else
        along = !(state & 2);
    if(!Past(along)) {
        Stuck();
        return;
    }
    Push();
    WalkTo(roundX, roundZ);
    mode = ROUND;
    counter = 0;
}

/* He who has a round to go: on from the point of it where he is (foe->walks, from ROUNDS) towards the next. */
static void Onward(void)
{
    static uint8_t i;

    i = foe->walks - ROUNDS;
    state = pack.pointState[i];
    if(++i == pack.points)
        i = 0;
    toX = pack.pointX[i];
    toZ = pack.pointZ[i];
}

static void ToStart(void)
{
    foe->walks = ROUNDS;
    hisX = pack.pointX[0];
    hisZ = pack.pointZ[0];
    facing = (pack.pointState[0] + 4) & 7;   /* (if that is no way to walk, he stays) */
}

static void Walk(void)
{
    static int16_t x, z;
    static int8_t dx, dz;

    Animate(1);
    dx = stepsX[state];
    dz = stepsZ[state];
    x = hisX;
    z = hisZ;
    Off(&x, dx, pack.speed);
    Off(&z, dz, pack.speed);
    Cell(x, z);
    if(Wall(col, row)) {
        Blocked();
        return;
    }
    hisX = x;
    hisZ = z;
    if((dx > 0 && x < toX) || (dx < 0 && x > toX) || (dz > 0 && z < toZ) || (dz < 0 && z > toZ))
        return;
    if(mode == STEPS) {
        arrived = 1;
    } else if(mode == ROUND) {
        do {
            Pop();
            if(!deep)
                return;
        } while(mode == ROUND);
        if(!close)
            Chase();
    } else if(mode == WAITS) {
        if(++foe->walks == ROUNDS + pack.points)
            ToStart();
        Onward();
    }
}

static void Struck(void)         /* he strikes you, if it lands */
{
    int16_t n;

    if(!Lands(foe->life + pack.skill, game.life + game.skill))
        return;
    n = pack.damage + Dice(pack.skill / 5);
    if(worn[ARM])
        n -= GUARD(worn[ARM] - 1);
    if(worn[BODY_ON])
        n -= GUARD(worn[BODY_ON] - 1);
    jolt = 4;
    if(n > 0 && !(options.off & NO_DAMAGE))
        game.life = n >= game.life ? 0 : game.life - n;
    event = COND_TAPE;
}

/* A spell hurts two of all there are (it is their record's +0x15): the mage, and who is at the seats. What it does also goes by
 * how good you are at magic, which hardly changes. */
#define SPELLS_HURT(view) (PLACE(view) == 46 || PLACE(view) == 99)
#define MAGIC 64

static void Think(void)
{
    static uint8_t r;
    static uint16_t n;

    if(!foe->life && state != DIES && state != LIES) {
        deep = counter = 0;
        mode = ONCE;
        state = DIES;
    }
    if(hit == 1 && mode != ONCE) {
        StartFight();
        hit = 2;
        r = hasBook ? SPELLS_HURT(shown) : Lands(game.life + game.skill, foe->life + pack.skill);
        Push();
        mode = ONCE;
        state = PARRIES;
        counter = 0;
        if(r) {
            state = HURT;
            n = arms.damage + Dice((hasBook ? MAGIC : game.skill) / 5);
            if(!hasBook) {
                if(game.maxLife < 255)  ++game.maxLife;
                if(game.maxSkill < 255) ++game.maxSkill;
            }
            foe->life = n >= foe->life ? 0 : foe->life - n;
            bloodStep = !hasBook;            /* (its bank has the runes instead) */
        }
    }
    switch(mode) {
    case WAITS:                  /* (on his round) */
        if(close && patrols) {
            Push();
            mode = NEARBY;
            state = IDLE;
            counter = 0;
        }
        break;
    case NEARBY:
        if(!close) {
            Pop();
        } else if(!counter) {
            r = Dice(11);
            if(r > 3)
                SideStep(r - 4);
        }
        break;
    case FIGHTS:
        if(!close) {
            if(foe->life > 50) {
                counter = 0;
                Chase();
            } else {
                Pop();           /* he has had enough */
            }
        } else if(!counter) {
            r = Dice(20);
            if(r < 4)
                state = STRIKES + r;
            else if(r < 11)
                SideStep(r - 4);
        }
        break;
    case STEPS:
        if(arrived) {
            arrived = 0;
            Pop();
        }
        break;
    case CHASES:
        WalkTo(view.x, view.z);
        if(close)
            Pop();
        break;
    case ROUND:
        if(close)
            Pop();
        break;
    case STUCK:
        Stuck();
        break;
    }
}

/* A 25th of a second of his fight. */
static void FoeStep(void)
{
    static uint8_t by;
    static int16_t x, z;

    close = Away(hisX, view.x) <= pack.reach && Away(hisZ, view.z) <= pack.reach;
    if(mode == WAITS && foe->how == ANGRY)
        StartFight();
    Think();
    if(mode == WAITS && foe->life && hit != 1) {
        if(foe->how == ANGRY)
            foe->how = CALM;
        if(!patrols) {
            anim = STANDS;
            frame = dogFrame = 0;
            goto end;
        }
        if(state == IDLE)
            Onward();
    }
    if(state < 8) {
        Walk();
    } else if(state < STRIKES + 3) {
        Animate(state - 6);
        if(counter == pack.event[state - 6])
            Struck();
    } else if(state == STRIKES + 3) {
        Animate(5);
    } else if(state == DIES) {
        if(Animate(6)) {
            state = LIES;
            facing = view.facing;
            foe->how = DEAD;
            event = COND_DEAD;
        }
    } else if(state == IDLE) {
        Animate(STANDS);
    } else {
        if(state == HURT) {      /* it throws him back */
            by = view.facing & 1 ? 7 : 10;
            x = hisX;
            z = hisZ;
            Off(&x, stepsX[view.facing], by);
            Off(&z, stepsZ[view.facing], by);
            Cell(x, z);
            if(!Wall(col, row)) {
                hisX = x;
                hisZ = z;
            }
        }
        if(Animate(state == HURT ? 8 : 13)) {
            Pop();
            counter = hit = 0;
        }
    }
    if(state < 8) {
        anim = 1;
        facing = (state + 4) & 7;
    } else {
        anim = state == HURT ? 8 : state == PARRIES ? 13 : state == IDLE ? STANDS : state - 6;
    }
    frame = dogFrame = counter;
end:
    foe->x = hisX;
    foe->z = hisZ;
    foe->facing = facing;
}

/* ---- You strike. */
static uint8_t Middle(uint8_t r0, uint8_t r1, uint8_t b0, uint8_t b1)       /* of where they meet */
{
    if(r0 < b0)
        r0 = b0;
    if(r1 > b1)
        r1 = b1;
    return r0 + ((uint8_t)(r1 - r0) >> 1);
}

static uint8_t Meets(uint8_t k)  /* does it reach where he is on the screen? */
{
    return arms.swing[k].hit != 255 && bodyRight > arms.swing[k].hitLeft && bodyLeft < arms.swing[k].hitRight &&
           bodyBottom > arms.swing[k].hitTop && bodyTop < arms.swing[k].hitBottom;
}

static void Rouse(void)          /* now he fights */
{
    if(foe->how != ANGRY) {
        if(foe->how == FRESH && foeBanks)    /* (else his file isn't read yet, and he has what WORLD.BIN gives him) */
            foe->life = pack.life;
        foe->how = ANGRY;
        mode = WAITS;
        state = IDLE;
        deep = counter = pacing = paces = 0;
        if(foe->walks && !patrols)
            foe->walks = THERE;  /* (he goes no further) */
        canTalk = 0;
    }
}

static void Hit(void)            /* the picture is there where it hits what it meets */
{
    uint8_t k = swing - 1;

    if(!spriteCount || foe->how == DEAD || !Meets(k) || Away(hisX, view.x) > arms.reach || Away(hisZ, view.z) > arms.reach)
        return;
    bloodX = Middle(arms.swing[k].hitLeft, arms.swing[k].hitRight, bodyLeft, bodyRight);
    bloodY = Middle(arms.swing[k].hitTop, arms.swing[k].hitBottom, bodyTop, bodyBottom);
    Rouse();
    hit = 1;
    event = COND_HIT;
}

/* Which swing is it? Into `swing`, + 1: the one that belongs to where you click, or with the keys one that meets him. */
static void Choose(void)
{
    static uint8_t last;
    uint8_t i, x;

    x = mouseX >> 1;
    for(i = 0; i < 4; i++) {
        if(byKey) {
            last = (last + 1) & 3;
            if(!spriteCount || Meets(last)) {
                swing = last + 1;
                return;
            }
        } else if(x >= arms.swing[i].left && x <= arms.swing[i].right && mouseY >= arms.swing[i].top && mouseY <= arms.swing[i].bottom) {
            swing = i + 1;
            return;
        }
    }
    if(byKey)
        swing = last + 1;
}

/* ---- You are in another place: who is here? */
static void WhoIsHere(void)
{
    const int16_t *home;

    patrols = hereIs != NOBODY && !game.here.away && PLACE(shown) != FARM && PLACE(shown) != KENNEL && PLACE(shown) != ROAD;
    foe = hereIs != NOBODY && (PLACE(shown) == FARM || DOGS(shown) || patrols) ? &game.here : 0;
    anim = STANDS;
    facing = 4;
    frame = dogFrame = pacing = paces = hit = mode = deep = counter = bloodStep = 0;
    state = IDLE;
    if(!foe)
        return;
    if(foe->how != FRESH || patrols) {       /* (on his round he starts when his file is here) */
        hisX = foe->x;
        hisZ = foe->z;
        facing = foe->facing;
        if(foe->how == DEAD)
            anim = 7;
    } else {
        home = PLACE(shown) == FARM ? scene.homes[foe->path == 2] : scene.dogPoints[0][1];     /* (and see WalkDog) */
        hisX = home[0];
        hisZ = home[1];
    }
}

/* ---- What they do in peace. */
static void Idle(void)
{
    int8_t dx, dz;
    int16_t x, z;
    uint16_t off;

    if(paces) {
        if(pacing)
            ++frame;
        else
            frame = 0;
        pacing = 1;
        --paces;
        dx = stepsX[paceWay];
        dz = stepsZ[paceWay];
        if(dx > 0) hisX += scene.speed; else if(dx) hisX -= scene.speed;
        if(dz > 0) hisZ += scene.speed; else if(dz) hisZ -= scene.speed;
        return;
    }
    if(pacing) {
        pacing = frame = 0;
        return;
    }
    if(++frame < scene.frames)
        return;
    frame = 0;
    paceWay = (uint8_t)(rand() >> 3) % 11;
    if(paceWay > 6)
        return;
    dx = stepsX[paceWay];
    dz = stepsZ[paceWay];
    off = dx && dz ? 126 : 168;
    x = hisX;
    z = hisZ;
    if(dx > 0) x += off; else if(dx) x -= off;
    if(dz > 0) z += off; else if(dz) z -= off;
    off = Away(x, view.x);
    if(off < 440 || off >= 800)
        return;
    off = Away(z, view.z);
    if(off > 220 && off < 800)
        paces = dx && dz ? PACE - 1 : PACE;
}

/* The dog stands snarling at the gate till he has his bone, and then goes off to the barn. (In the PC game he also
 * paces up and down a little while you are near. From the side he is too long for the sprites.) */
static void WalkDog(void)
{
    int16_t *to = scene.dogPoints[PLACE(shown) == ROAD][0];

    if(++dogFrame == DOG_FRAMES)
        dogFrame = 0;
    anim = STANDS;
    if(foe->how != FRESH)
        return;
    if(!foe->walks) {
        hisX = to[0];
        hisZ = to[1];
    } else if(foe->walks == THERE) {
        hisX = to[4];
        hisZ = to[5];
    } else {
        anim = 1;
        facing = 4;
        hisZ += scene.dogSpeed;
        if(hisZ >= to[5]) {
            foe->walks = THERE;
            dogFrame = 0;
        }
    }
}

static void Live(void)           /* a 25th of a second for whoever is here */
{
    if(!foe || foe->how == DEAD)
        return;
    if(patrols) {
        if(!FoeHas(1))
            return;
        if(foe->walks < ROUNDS)
            ToStart();
        FoeStep();
    } else if(foe->how == ANGRY)
        FoeStep();
    else if(DOGS(shown))
        WalkDog();
    else
        Idle();
}

/* The option's bars: yours at the left (with the Spell Book your mana is below), at the right his whom you fight. They are where the
 * counter is without them, in what is left behind the pictures' empty tiles: three sprites each, of 32, 16 and 8 x 8. */
#define BAR 54                   /* so long, in a frame */
#define NO_BAR 255
static uint8_t Nearest(uint8_t red, uint8_t green, uint8_t blue)     /* of the first 15 colours, but the two for words */
{
    static uint8_t i, v, best, of;
    static uint8_t d;

    best = 255;
    VramAt(1, 0xFA00 + 2 * 3);
    for(i = 3; i < 16; i++) {
        v = PEEK(VERA_DATA0);
        d = abs((int)(v >> 4) - green) + abs((int)(v & 15) - blue);
        v = PEEK(VERA_DATA0);
        d += abs((int)(v & 15) - red);
        if(d < best) {
            best = d;
            of = i;
        }
    }
    return of * 0x11;
}

static uint8_t BarOf(uint8_t is, uint8_t most)
{
    return is >= most ? BAR : (uint16_t)is * BAR / most;
}

static void Bar(uint8_t which, uint8_t n, uint8_t colour)    /* 4 rows of 28 bytes, in three pieces */
{
    static uint8_t p, row, i, k, v;
    static uint16_t at;
    static const uint8_t wide[3] = {16, 8, 4};
    static uint8_t frame;

    if(!frame)
        frame = Nearest(11, 11, 11);
    at = (which & 2 ? 0x0D20 : 0x7D20) + (which & 1) * (4 * 16);
    k = 0;
    for(p = 0; p < 3; p++) {
        for(row = 0; row < 4; row++) {
            VramAt(which >> 1, at + row * wide[p]);
            for(i = 0; i < wide[p]; i++) {
                v = (k + i) * 2;             /* (its pixel, of 56: 0 and 55 are the frame's) */
                if(n == NO_BAR)
                    v = 0;
                else if(row == 0 || row == 3)
                    v = frame;
                else if(!v)
                    v = (frame & 0xF0) | (n ? colour & 15 : 2);
                else
                    v = ((v <= n ? colour : 0x22) & 0xF0) | (v == 54 ? frame & 15 : v < n ? colour & 15 : 2);
                POKE(VERA_DATA0, v);
            }
        }
        k += wide[p];
        at += wide[p] * 8;
        if(which & 1)                        /* (the lower half of the next) */
            at -= wide[p] * 2;
    }
}

static void Bars(void)
{
    static uint8_t was[3] = {NO_BAR, NO_BAR, NO_BAR};
    static uint8_t now[3], colours[3];
    static uint8_t i, k;
    static const uint8_t size[3] = {0x20, 0x10, 0x00}, at[3] = {0, 4, 6}, right[3] = {0, 32, 48};

    if(!colours[0]) {
        colours[0] = Nearest(12, 1, 1);
        colours[1] = Nearest(2, 4, 14);
        colours[2] = 0x33;
    }
    now[0] = now[1] = now[2] = NO_BAR;
    if(!Looking()) {
        now[0] = BarOf(game.life, game.maxLife);
        if(hasBook)
            now[1] = BarOf(mana, MOST_MANA);
        if(foe && foe->how == ANGRY)
            now[2] = BarOf(foe->life, pack.life);
    }
    k = barsOld;
    for(i = 0; i < 3; i++)
        if(k || now[i] != was[i]) {
            Bar(i, was[i] = now[i], colours[i]);
            barsOld = 1;
        }
    if(!barsOld)
        return;
    barsOld = 0;
    Bar(3, NO_BAR, 0);           /* (nothing is below his) */
    for(i = 0; i < 3; i++) {
        Sprite(HUD + i, BLOCK(0, 0x7D20) + at[i], 4 + right[i], 3, size[i], now[0] != NO_BAR);
        if(i < 2 || now[2] != NO_BAR)        /* (the last is a word's too) */
            Sprite(HUD + 3 + i, BLOCK(1, 0x0D20) + at[i], 260 + right[i], 3, size[i], now[2] != NO_BAR);
    }
}
#pragma rodata-name(pop)
#pragma code-name(pop)

/* ---- And in another bank, SEEN.BIN: what the mouse is on, and what is said on the screen. Call it with InSeen(). */
#pragma code-name(push, "SEEN")
#pragma rodata-name(push, "SEEN")

/* What the mouse is on, in the order of the PC game: `over`, and which; and its cursor. */
static void Look(void)           /* (the cursor: `look`) */
{
    uint8_t x = mouseX >> 1;
    uint8_t y = mouseY;
    uint8_t i;
    uint8_t was = over == SOMETHING ? overWhich : 0xFF;
    uint8_t n = PLAIN;

    over = NOTHING;
    look = PLAIN;
    if(!pointing)
        return;
    if(ON_BAG && scene.objects && !Looking()) {
        over = THE_BAG;
        n = BAG;
    } else if(BAR_SHOWN && (overWhich = RuneAt()) < 4) {
        over = A_RUNE;
        n = TAKE;
    } else if(whoNear && spriteCount && x >= bodyLeft && x <= bodyRight && y >= bodyTop && y <= bodyBottom && x >= 16 && x < 144) {
        /* (at the sides you turn, whoever is there) */
        over = SOMEONE;
        n = whoNear == 5 ? TAKE : TALK;
    } else {
        for(i = 0; i < view.things; i++) {
            Thing *t = &view.thing[i];
            if(t->object && x >= t->left && x <= t->right && y >= t->top && y <= t->bottom) {
                over = SOMETHING;
                n = TAKE;
                break;
            }
        }
        if(!over)
            for(i = 0; i < view.spots; i++) {
                Spot *s = &view.spot[i];
                if(x >= s->left && x <= s->right && y >= s->top && y <= s->bottom &&
                   s->cursor != CLOSED && !(s->to & 0x8000u && IN_WAY) && (IN_HAND || KIND(s->to) != A_BLOCK)) {
                    over = SOMEWHERE;
                    n = s->cursor;
                    break;
                }
            }
        overWhich = i;
    }
    if(was != (over == SOMETHING ? overWhich : 0xFF))
        pickNew = 1;
    look = n;
}

static void HudIn(void)
{
    static const uint8_t words[20] = {13, 14, 15, 16, 13, 14, 15, 16, 19, 20, 21, 17, 22, 12, 17, 9, 13, 14, 16, 17};
    static const uint8_t life[4] = {15, 20, 10, 17};
    uint8_t i;
    uint8_t word = canTalk > 3 ? canTalk - 1 : canTalk;
    uint8_t n = fps;
    uint8_t on = hud && !(hasBook && runesIn);       /* (they are there) */
    uint8_t bars = options.off & BARS ? 12 : 0;

    lifeShown = 0;
    barsOld = 1;
    if(foe && foe->how == ANGRY) {           /* what is left of yours, in place of the counter */
        n = lifeShown = game.life;
        if(bars) {
            for(i = 6; i < 9; i++)
                HudSprite(i, 0, 0, 0, 0);
            return;
        }
        HudSprite(0, n / 100, 4, 4, n > 99);
        HudSprite(1, n / 10 % 10, 11, 4, n > 9);
        HudSprite(2, n % 10, 18, 4, 1);
        HudSprite(3, 0, 0, 0, 0);
        HudSprite(4, 0, 0, 0, 0);
        for(i = 0; i < 4; i++)
            HudSprite(5 + i, life[i], 30 + i * 7, 4, 1);
        return;
    }
    if(!bars) {
        HudSprite(0, n / 10, 4, 4, on);
        HudSprite(1, n % 10, 11, 4, on);
        HudSprite(2, 10, 22, 4, on);
        HudSprite(3, 11, 29, 4, on);
        HudSprite(4, 12, 36, 4, on);
    }
    for(i = 0; i < 4; i++)
        HudSprite(5 + i, words[word * 4 + i], 54 + bars + i * 7, 4, word && (word != 3 || i != 3));
}

/* Someone on the screen, and near enough: 1 to talk to, 2 to be given what you hold. 3: here is something for that, 4: it is
 * for yourself. 5: he is dead, and has something. */
static void NearWho(void)
{
    int16_t dx, dz;
    uint8_t n;

    whoNear = lateHead = 0;
    if(canSelf && !Looking()) {
        whoNear = 4;
        return;
    }
    if(!spriteCount || foe->how == ANGRY)
        return;
    if(foe->how == DEAD) {
        for(n = 0; n < 4 && !foe->carries[n]; n++)
            ;
        n = n < 4 ? 5 : 0;
    } else {
        n = canWho;
        if(talker ? guest != talker || guestBanks != 255 : PLACE(shown) == FARM) {
            if(!talker)
                return;
            lateHead = n;
        }
    }
    dx = hisX - view.x;
    dz = hisZ - view.z;
    if((IN_HAND && foe->how != DEAD) ||      /* (what you hold you can give him from wherever you see him) */
       (dx < TALK_REACH && dx > -TALK_REACH && dz < TALK_REACH && dz > -TALK_REACH))
        whoNear = lateHead ? 0 : n;
    else
        lateHead = 0;
}

static void Near(void)           /* (into isNear) */
{
    NearWho();
    isNear = useSpot != NOBODY && over != SOMEONE ? 3 : whoNear;     /* (with both here, him you have to point at) */
}

#pragma rodata-name(pop)
#pragma code-name(pop)
