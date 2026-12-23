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
            castHit = 1;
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

#pragma rodata-name(pop)
#pragma code-name(pop)
