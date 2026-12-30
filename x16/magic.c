/* magic.c - a part of main.c, which includes it: the Spell Book, as port/src/main.cpp and combat.cpp have it. While it is in your
 * hand there are four runes below, and each that you choose costs mana and brings the next set of them; after three they are gone. A click
 * elsewhere casts the spell they are, if it is in the book. ARMS*.BIN has the pictures of all that, and this, in SEEN.BIN's bank, which. */
#pragma code-name(push, "SEEN")
#pragma rodata-name(push, "SEEN")

static uint8_t Known(void)                   /* the pages in the book */
{
    return FromRules(&truth.globals[14]);
}

static uint8_t RuneAt(void)                  /* the one the mouse is on, else 255 */
{
    static uint8_t x;

    x = mouseX - 5;
    if(mouseY < 170 || mouseX < 5 || mouseX > 5 + 4 * 38 || x % 38 > 30)
        return 255;
    return x / 38;
}

static void PickRune(void)                   /* overWhich */
{
    static uint8_t n;

    if(mana < RUNE_COST)
        return;
    mana -= RUNE_COST;
    n = barAt % BAR_SET;
    if(n) {                      /* it was still turning over: then it is there at once, and this one is for nothing */
        barAt = barAt < BAR_LAST ? barAt + BAR_SET - n : NO_PICTURE;
        return;
    }
    runes[runesIn++] = overWhich + 1;
    ++barAt;
    castAt = 0;
}

/* Those that fly are 2 to 4, by the game's numbers from 1. */
#define FLIES (casting >= 2 && casting <= 4)
static void CastSpell(void)
{
    static const uint8_t bits[SPELLS] = {0x20, 0x02, 0x08, 0x80, 0x04, 0x01, 0x10, 0x01, 0x40};
    static const uint8_t spelt[SPELLS][3] = {{2, 1, 1}, {1, 2, 1}, {1, 4, 3}, {1, 3, 4}, {2, 3, 0}, {3, 3, 1}, {2, 1, 3}, {4, 3, 3}, {1, 3, 2}};
    static uint8_t i, known;

    for(i = runesIn; i < 3; i++)
        runes[i] = 0;
    runesIn = barAt = 0;
    known = Known();
    for(i = 0; i < SPELLS; i++)
        if(known & bits[i] && runes[0] == spelt[i][0] && runes[1] == spelt[i][1] && runes[2] == spelt[i][2])
            break;
    if(i == SPELLS)
        return;
    if(mana < book.cost[i]) {
        mana = 0;
        return;
    }
    mana -= book.cost[i];
    casting = i + 1;
    castAt = 0;
    burst = !FLIES;
    castBase = book.first[i];
}

static uint8_t Reaches(void)                 /* is it within 800 of him, along both axes? */
{
    static const int8_t to[10] = {0, 1, 1, 1, 0, -1, -1, -1, 0, 1};
    static int16_t x, z;
    static int8_t k;
    static uint16_t away;

    if(!foe || foe->how == DEAD)
        return 0;
    away = 220 + castAt * (view.facing & 1 ? 92u : 128u);     /* (askew it goes as fast, but on both) */
    x = view.x - hisX;
    z = view.z - hisZ;
    k = to[view.facing];
    if(k)
        x += k < 0 ? -away : away;
    k = to[view.facing + 2];
    if(k)
        z += k < 0 ? -away : away;
    return x <= 800 && x >= -800 && z <= 800 && z >= -800;
}

static void Magic(void)                      /* a 25th of a second of it, to bookPicture */
{
    static uint8_t n;

    if(!casting) {
        if(barAt % BAR_SET && barAt < NO_PICTURE && ++castAt > 2) {
            castAt = 1;
            ++barAt;
        }
        bookPicture = barAt;
        return;
    }
    n = casting - 1;
    if(!burst) {
        bookPicture = castAt < FLIGHT ? castBase + castAt : NO_PICTURE;
        ++castAt;
        if(Reaches())
            castHit = casting;
        else if(castAt < view.item[0].flight)
            return;
        burst = 1;
        castBase = castAt >= FLIGHT ? NO_PICTURE : book.first[n] + FLIGHT + (castAt < 2 ? 0 : castAt < 5 ? 1 : castAt < 9 ? 2 : 3) * book.count[n];
        castAt = 0;
        return;
    }
    bookPicture = castBase == NO_PICTURE ? castBase : castBase + (castAt >> 1);
    if((++castAt >> 1) >= book.count[n]) {
        casting = 0;
        spellDone = book.script[n];
    }
}

/* ---- What a script seldom does: its instruction `actN`, to actTo if you are to go somewhere. */
#define TWO 40                   /* trialAt, while those two answer */
static uint16_t WordAt(uint16_t *at)             /* one of the world's numbers */
{
    return FromRules(at) | FromRules((uint8_t *)at + 1) << 8;
}

/* The trial: the judge calls one for each of these who has not been wronged (number 39), and who speaks for you or against
 * you (the next line). It goes by what you have done for them (35), and by how wise or violent you are. */
static const struct {
    uint16_t gone;
    uint8_t call, who, line;
    uint8_t block;               /* he, in the stone circle */
} heard[11] = {
    {0x10, 13, 7, 10, 9}, {0x02, 14, 17, 5, 2}, {0x20, 15, 14, 11, 4}, {0x01, 17, 13, 10, 8}, {0x80, 18, 23, 7, 10}, {0x80, 19, 24, 7, 10},
    {0x40, 20, 16, 18, 5}, {0x08, 25, 2, 8, 7}, {0x100, 26, 5, 6, 1}, {0x04, 27, 6, 5, 6}, {0x200, 28, 4, 6, 3}
};

#define CIRCLE 50
static uint8_t Favour(uint8_t i)
{
    static uint16_t b;
    static uint8_t owes, n;

    b = WordAt(&truth.balance);
    owes = FromRules(&truth.globals[34]);
    n = FromRules(&truth.globals[11]);
    switch(i) {
    case 0:  return b > 156;
    case 1:  return b < 100;
    case 2:  return owes & 4;
    case 3:  return owes & 2 || n == 1 || (n != 2 && b >= 156);
    case 4:  return owes & 8;
    case 5:  return owes & 16;
    case 6:  return owes & 1 || b >= 100;
    case 7:  return b >= 100;
    case 8:  return b < 100;
    case 9:  return b < 156;
    }
    return b > 100;
}

static void Other(void)
{
    /* The places that are on each of the maps' sheets, from the first; else you see that. */
    static const uint8_t sheets[] = {
        100, 0, 53, 0, 122, 46, 0, 37, 36, 0, 31, 32, 40, 42, 33, 34, 35, 43, 38, 39, 45, 0, 5, 4, 9, 7, 8, 13, 15, 3, 2, 1, 0,
        6, 10, 16, 12, 11, 19, 18, 17, 23, 20, 21, 22, 24, 0, 39, 26, 112, 29, 27, 28, 30, 113, 114, 118, 119, 0};
    static uint8_t n, i, known;

    actTo = 0;
    n = 1;
    switch(actN) {
    case 36:                     /* the book opens at the first spell you know: a page for each */
        known = FromRules(&truth.globals[14]);
        if(known) {
            for(; !(known & 1); known >>= 1)
                ++n;
            actTo = READING << 8 | n;
        }
        break;
    case 42:
    case 43:
        for(i = 0; i < sizeof sheets && sheets[i] != PLACE(shown); i++)
            if(!sheets[i])
                ++n;
        if(i == sizeof sheets)
            n = 1;
        actTo = (actN == 42 ? MAP << 8 : TELEPORT << 8) | n;
        break;
    case 51:
        trialAt = 1;
        break;
    case 55:                     /* the stone circle: who will speak for you is there */
        for(i = 0; i < 11; i++) {
            n = !(WordAt(&truth.globals[38]) & heard[i].gone) && Favour(i);
            if(i == 3 && WordAt(&truth.balance) < 156 && (!FromRules(&truth.globals[11]) || !(FromRules(&truth.globals[34]) & 2)))
                n = 0;           /* (he speaks for you all the same) */
            ToRules(&truth.blocks[FromRules(&world.blockBase[CIRCLE]) + heard[i].block - 1], n != 0);
        }
        changed |= PICTURE;
        break;
    case 54:                     /* two who both answer, either first: he will speak for you */
        i = FromRules(&truth.globals[34]) & ~0x18;
        trialAt = rand() & 0x40 ? TWO : TWO + 2;
        ToRules(&truth.globals[34], i | (trialAt == TWO ? 0x08 : 0x10));
    }
}

static void Trial(void)                      /* the next that is said, or it is over */
{
    static uint8_t called, good, i;
    static uint16_t gone;

    act = ACT_SAY;
    speaker = 8;
    if(trialAt >= TWO) {
        speaker = trialAt == TWO || trialAt == TWO + 3 ? 24 : 23;
        actN = trialAt < TWO + 2 ? 5 : 6;
        trialAt = trialAt & 1 ? 0 : trialAt + 1;
        return;
    }
    if(trialAt == 1) {
        called = good = 0;
        actN = 11;
        ++trialAt;
        return;
    }
    gone = WordAt(&truth.globals[38]);
    if(trialAt == 2) {
        ++trialAt;
        if(FromRules(&truth.globals[2]) & 0x20) {
            ++good;
            actN = 12;
            return;
        }
    }
    while(trialAt < 3 + 22) {
        i = (trialAt - 3) >> 1;
        if(gone & heard[i].gone) {
            trialAt += 2;
            continue;
        }
        actN = heard[i].call;
        if(!(trialAt++ & 1)) {               /* (the second of the two) */
            ++called;
            speaker = heard[i].who;
            actN = heard[i].line + 1;
            if(Favour(i)) {
                ++good;
                --actN;
            }
        }
        return;
    }
    switch(trialAt++) {
    case 25:
        theEnd = good < ((called + 2) >> 1) + 1 ? 1 : 2;
        if(theEnd == 1 || gone & 0x40)
            trialAt = 0;
        actN = 20 + theEnd;
        return;
    case 26:
        speaker = 16;
        actN = 16;
        return;
    }
    speaker = 16;
    actN = 17;
    trialAt = 0;
}

#pragma rodata-name(pop)
#pragma code-name(pop)
