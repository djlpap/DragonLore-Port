/* rules.c - a part of main.c, which includes it: the PC game's own scripts (COND.*, see FORMATS.md; port/src/script.cpp
 * is the same) and the state of its whole world that they test and change: doors, obstacles, objects, characters and the
 * 42 numbers. It runs in a bank of its own, RULES.BIN, at $A000, with WORLD.BIN behind it: call it with InRules(). The
 * scripts are in the bank after that, COND.BIN, and come here a rule at a time (Fetch).
 *
 * What a script does to the world is done here. What you see of it, a film, a line that is said, another view, main.c's
 * Do() does: Step() goes on till there is such a thing, or the script is over. */
#pragma code-name(push, "RULES")
#pragma rodata-name(push, "RULES")

static uint8_t script;                       /* the number of the one that is on, in its file. 0: none */
static uint8_t ruleAt;                       /* where in `rule` its next action is */
static uint8_t noDefault, skipRule, ended;
static uint8_t op;
static uint8_t a, b, c;                      /* what follows it */

/* ---- Objects: the scripts have the game's numbers for them, `held`, `satchel` and `worn` OBJECTS.BIN's, + 1. */
static uint8_t Number(uint8_t i)             /* 0: none */
{
    return i ? world.numbers[i - 1] : 0;
}

static uint8_t Index(uint8_t n)              /* 0: none, or not one there is a picture of */
{
    static uint8_t i;

    if(n)
        for(i = 0; i < scene.objects; i++)
            if(world.numbers[i] == n)
                return i + 1;
    return 0;
}

static void ToSatchel(uint8_t n)             /* (if it's full, it is on the other page: Turn()) */
{
    static uint8_t i;

    for(i = 0; i < 20 && satchel[i]; i++)
        ;
    if(i < 20)
        satchel[i] = Index(n);
    truth.objects[n - 1] = 1;
}

static void Gone(uint8_t n, uint8_t to)      /* it isn't yours any more */
{
    static uint8_t i, k;

    k = Index(n);
    truth.objects[n - 1] = to;
    if(!k)
        return;
    if(held == k)
        held = 0;
    for(i = 0; i < 20; i++)
        if(satchel[i] == k)
            satchel[i] = 0;
}

static void ToHand(uint8_t n)
{
    Gone(n, 2);                  /* (from the satchel, if it is there) */
    held = Index(n);
}

/* ---- You are in another place: who is here is in `game.here`, and who was goes back to the others. */
static void Leave(void)
{
    if(hereIs != NOBODY)
        truth.chars[hereIs] = game.here;
}

static uint8_t entered;

static void EnterThat(void)
{
    static uint8_t n;

    n = world.whoAt[entered];
    if(n == hereIs)
        return;
    Leave();
    hereIs = n;
    if(n == NOBODY) {
        memset(&game.here, 0, sizeof game.here);
        return;
    }
    game.here = truth.chars[n];
    if(game.here.walks == ON_THE_WAY)
        game.here.walks = THERE;             /* he has arrived */
}

static void Enter(void)
{
    entered = PLACE(shown);
    EnterThat();
    entered = world.whoAt[ROAD];             /* (before who is here is looked at) */
    dogOnRoad = entered != NOBODY && !(entered == hereIs ? game.here.away : truth.chars[entered].away);
}

/* ---- A script. */
static uint8_t *Door(void)       { return truth.doors  + world.doorBase[a]  + b - 1; }
static uint8_t *Block(void)      { return truth.blocks + world.blockBase[a] + b - 1; }
static uint8_t *Vid(void)        { return truth.vids   + world.vidBase[a]   + b - 1; }

static uint8_t Next(void)                    /* the next of the rule: `op`, a, b, c. 0: there is none */
{
    static uint8_t n;

    if(ruleAt >= rule[0])
        return 0;
    op = rule[++ruleAt];
    n = op >> 6;
    op &= 63;
    a = b = c = 0;
    if(n)     a = rule[++ruleAt];
    if(n > 1) b = rule[++ruleAt];
    if(n > 2) c = rule[++ruleAt];
    return 1;
}

static uint8_t Test(void)
{
    static uint16_t *g;
    static uint8_t h, i;

    g = truth.globals + a - 1;
    h = Number(held);
    switch(op) {
    case 1:  return a ? h == a : h;
    case 2:  return !truth.objects[a - 1];
    case 3:  return *Door();
    case 4:  return !*Door();
    case 6:  return *g == b;
    case 7:  return !(*g >> b & 1);
    case 8:  return *g >> b & 1;
    case 9:  return *g > b;
    case 10: return *g < b;
    case 11: return PLACE(shown) == a && (!b || (uint8_t)shown == b);
    case 12: return over == SOMEONE && a == 2;
    case 13: return *Block() == c;
    case 14: return !*Block();
    case 16: return a ? game.led == a : !(game.led || canStrike || hasBook);
    case 17: return *Vid();
    case 18: return !*Vid();
    case 19: return 1;
    case 24: return hereIs == NOBODY || game.here.away;
    case 25: return truth.objects[a - 1] == 3;
    case 27: return game.here.type == a;
    case 32:
        h = Index(a);
        for(i = 0; h && i < 20; i++)
            if(satchel[i] == h)
                return 1;
        return 0;
    case 39: return h;
    case 45: return h == a && game.here.type == b;
    case 47: return h && *g < b;
    case 48: return h && WEAR(held - 1) == HAND;
    case 52: return truth.balance < a;
    case 53: return truth.balance > a;
    case 56: return truth.objects[a - 1] != 3;
    case 60: return PLACE(shown) != a && (!b || (uint8_t)shown != b);
    }
    return 0;                    /* (0 and 23 never are) */
}

/* The next rule of `script` that holds, into `rule`, ready for its first action. 0: there is none. */
static uint8_t Rule(void)
{
    for(;;) {
        Fetch();
        if(!rule[0])
            return 0;
        fetchAt += rule[0] + 1;
        ruleAt = 0;
        Next();
        if(Test())
            return 1;
    }
}

/* The script of scriptOf, and its first rule that holds. */
static uint8_t Script(void)
{
    static uint8_t i;

    i = scriptOf;
    switch(scriptKind) {
    case COND_DOOR:  script = world.doors[i].script; break;
    case COND_BLOCK: script = world.blockScript[i]; break;
    case COND_VID:   script = world.vidScript[i]; break;
    case COND_THING: script = world.objectScript[i - 1]; break;
    case COND_SELF:
        script = 0;
        for(op = 0; op < 5; op++)
            if(world.selfScript[op].at == i)
                script = world.selfScript[op].script;
        break;
    case COND_CLICK: script = hereIs == NOBODY ? 0 : world.clickScript[hereIs]; break;
    case COND_HIT:   script = world.hitScript[hereIs]; break;
    case COND_DEAD:  script = world.deadScript[hereIs]; break;
    case COND_TAPE:  script = world.tapeScript[hereIs]; break;
    default:         script = i;
    }
    if(!script)
        return 0;
    fetchAt = (uint8_t *)0xA000 + scriptKind * 2;        /* where its kind's table is, and in that it */
    Fetch();
    fetchAt = *(uint8_t **)rule + (script - 1) * 2;
    Fetch();
    fetchAt = *(uint8_t **)rule;
    return Rule();
}

/* Do() begins with `scriptKind` and `scriptOf`. */
static void Begin(void)
{
    noDefault = skipRule = ended = 0;
    if(scriptKind == COND_SELF) {            /* what works anywhere, or else what does here */
        scriptOf = 0;
        matched = Script();
        if(matched)
            return;
        scriptOf = PLACE(shown);
    }
    matched = Script();
}

/* On with it, to what main.c has to do: `act`, and with what. */
static void Step(void)
{
    static uint16_t *g;
    static uint8_t i;
    static DoorTo *d;

    act = ACT_NONE;
    if(matched && !ended) {
        for(;;) {
            if(!Next()) {
                if(!skipRule)
                    break;
                skipRule = 0;    /* one more is left out, and then it goes on */
                Fetch();
                fetchAt += rule[0] ? rule[0] + 1 : 0;
                if(!Rule()) {
                    matched = 0;     /* (then it's as if none had been) */
                    break;
                }
                continue;
            }
            g = truth.globals + a - 1;
            switch(op) {
            case 1:  ToHand(a); break;
            case 2:  Gone(a, 0); break;
            case 3:  *Door() = 1; changed |= WAYS; break;
            case 4:  *Door() = 0; changed |= WAYS; break;
            case 5:  act = ACT_FILM; actN = a; return;
            case 6:  *g = b; break;
            case 7:  *g &= ~(1u << b); break;
            case 8:  *g |= 1u << b; break;
            case 11:             /* (what follows is of those who are there) */
                entered = a;
                EnterThat();
                act = ACT_GO;
                actTo = (uint16_t)a << 8 | (b ? b : (uint8_t)shown);
                return;
            case 13: *Block() = c; changed |= PICTURE; break;
            case 14: *Block() = 0; changed |= PICTURE; break;
            case 15:
                game.here.path = a;
                game.here.walks = ON_THE_WAY;
                if(game.here.how != DEAD)
                    game.here.how = FRESH;
                changed |= SOMEONE_ELSE;
                break;
            case 16:             /* (31 and up are not for striking: she whom you lead) */
                if(!a || a > 30) {
                    game.led = a;
                    changed |= PICTURE;
                }
                break;
            case 17: *Vid() = 0; changed |= WAYS; break;
            case 18: *Vid() = 1; changed |= WAYS; break;
            case 20: speaker = a; break;
            case 21: act = ACT_SAY; actN = a; return;
            case 23: game.here.away = 0; changed |= SOMEONE_ELSE; break;
            case 24: game.here.away = 1; changed |= SOMEONE_ELSE; break;
            case 25: Gone(a, 3); changed |= PICTURE; break;
            case 26:
                for(i = 0; i < 4; i++)
                    if(game.here.carries[i] == a) {
                        game.here.carries[i] = 0;
                        break;
                    }
                ToSatchel(a);
                break;
            case 27: game.here.type = a; changed |= SOMEONE_ELSE; break;
            case 28:
                game.life = game.life > 50 ? game.life - 50 : 0;
                truth.balance = truth.balance > 10 ? truth.balance - 10 : 0;
                act = ACT_FILM;
                actN = a + (uint8_t)(rand() >> 4) % 5;
                return;
            case 30: noDefault = 1; break;
            case 31: noDefault = 0; break;
            case 32: ToSatchel(a); break;
            case 33: truth.keptAt = shown; break;
            case 36: case 42: case 43: case 51: case 54: case 55: act = ACT_OTHER; actN = op; return;
            case 34: act = ACT_GO; actTo = truth.keptAt; return;
            case 37: act = ACT_GO; actTo = (shown & 0xFF00) | b; return;
            case 40: truth.lost = Number(held); if(held) Gone(truth.lost, 0); break;
            case 41: if(truth.lost) ToHand(truth.lost); break;
            case 45:
                Gone(a, 5);
                for(i = 0; i < 4; i++)
                    if(!game.here.carries[i]) {
                        game.here.carries[i] = a;
                        break;
                    }
                break;
            case 46: game.here.life = 0; game.here.how = DEAD; changed |= SOMEONE_ELSE; break;
            case 49: truth.balance = truth.balance > a ? truth.balance - a : 0; break;
            case 50: truth.balance += a; if(truth.balance > 256) truth.balance = 256; break;
            case 57: i = game.maxLife - game.life; game.life += a < i ? a : i; break;
            case 58: game.life = 0; break;
            case 61: game.here.life = a;     /* and */
            case 59: changed |= ATTACKS; break;
            case 62: skipRule = 1; break;
            }
        }
    }
    /* And then what happens by itself. */
    i = ended++;
    if(noDefault)
        return;
    if(scriptKind == COND_DOOR) {
        d = &world.doors[scriptOf];
        if(truth.doors[scriptOf])
            return;
        if(!i && d->film) {
            act = ACT_FILM;
            actN = d->film;
        } else if(i < 2) {
            ended = 2;
            act = ACT_GO;
            actTo = d->to;
        }
    } else if(scriptKind == COND_THING && !i && (!matched || (!held && truth.objects[scriptOf - 1] == 3))) {     /* (you take it all the same) */
        if(toHand && !held)
            ToHand(scriptOf);
        else
            ToSatchel(scriptOf);
        changed |= PICTURE;
    }
}

/* ---- What of a view's record is so now. */
static void Settle(void)
{
    static uint8_t i, n;
    static Spot *s;

    for(i = 0; i < view.things; i++)
        if(truth.objects[view.thing[i].object - 1] != 3)
            view.thing[i].object = 0;
        else
            view.thing[i].name = Index(view.thing[i].object);
    for(i = 0; i < view.patches; i++) {
        n = truth.blocks[view.patch[i].block];
        if(view.patch[i].block == A_LED_ONE)
            n = game.led == COW;
        if(!n || !(view.patch[i].frames >> n & 1))
            view.patch[i].tiles.rows = 0;
    }
    for(i = 0; i < 4; i++)
        if(KIND(view.exits[i]) == BY_DOOR && truth.doors[(uint8_t)view.exits[i]])
            view.exits[i] = 0;
    for(i = 0, s = view.spot; i < view.spots; i++, s++) {
        n = (uint8_t)s->to;
        if(KIND(s->to) == BY_DOOR && truth.doors[n])
            s->cursor = PLAIN;               /* (nothing shows it, but it has its script) */
        if((KIND(s->to) == A_VID && truth.vids[n]) || (KIND(s->to) == A_BLOCK && !truth.blocks[n]))
            s->cursor = CLOSED;
    }
    leadTo = view.exits[AHEAD];
    if(KIND(leadTo) == BY_DOOR)
        leadTo = world.doors[(uint8_t)leadTo].to;
    ahead = leadTo;
}

static void Lead(void)                       /* where the door leadTo is one of goes, 0: it is shut */
{
    static uint8_t n;

    n = (uint8_t)leadTo;
    leadTo = truth.doors[n] ? 0 : world.doors[n].to;
}

/* ---- Is there something to be done with what you hold: here, with him, to yourself? And with which film? */
static uint8_t Would(uint8_t kind, uint8_t of)
{
    static uint8_t first;

    wouldFilm = 0;
    scriptKind = kind;
    scriptOf = of;
    if(!Script())
        return 0;
    first = op == 1 || op == 39 || op == 45 || op == 47 || op == 48 ? 2 : 1;
    while(Next())
        if(op == 5) {
            wouldFilm = a;
            break;
        }
    return first;
}

static void Useful(void)
{
    static uint8_t i;

    if(running)
        return;
    useSpot = NOBODY;
    canSelf = canWho = 0;
    if(foe && game.here.how != DEAD) {
        canWho = Would(COND_CLICK, 0);
        useFilm = wouldFilm;
    }
    if(held && (Would(COND_SELF, 0) || Would(COND_SELF, PLACE(shown)))) {
        canSelf = 1;
        useFilm = wouldFilm;
    }
    for(i = 0; i < view.spots; i++)          /* (of a door: only if it is shut, and for what you hold) */
        if(view.spot[i].cursor != CLOSED && view.spot[i].to & 0x8000u && (KIND(view.spot[i].to) != BY_DOOR || !view.spot[i].cursor) &&
           Would(KIND(view.spot[i].to) & 0x7F, (uint8_t)view.spot[i].to) > (KIND(view.spot[i].to) == BY_DOOR)) {
            useSpot = i;
            useFilm = wouldFilm;
            return;
        }
}

/* What you hold goes to place `putAt` of the satchel, and what is there to your hand; unless the two make something. */
/* What is in a bag has this for its state, + 4 x which bag + the place in it. (To the scripts that's as if someone had it.) */
#define IN_BAG 16
static const uint8_t bags[3] = {44, 36, 127};
static const uint8_t atFirst[5][2] = {{102, IN_BAG}, {103, IN_BAG + 1}, {12, IN_BAG + 4}, {132, IN_BAG + 5}, {128, IN_BAG + 8}};

static uint8_t BagState(void)                /* of the first place in `bag`. 0: it is none */
{
    static uint8_t i;

    for(i = 0; i < 3; i++)
        if(bags[i] == bag)
            return IN_BAG + i * 4;
    return 0;
}

static void OpenBag(void)                    /* `bag` is what is in place putAt of the satchel, if it is one */
{
    static uint8_t i, k, n;

    bag = Number(satchel[putAt]);
    n = BagState();
    if(!n) {
        bag = 0;
        return;
    }
    for(i = 0; i < 5; i++) {     /* (till then these say that you have them, and you haven't) */
        a = atFirst[i][0];
        b = Index(a);
        for(k = 0; k < 26 && game.hand[k] != b; k++)
            ;
        if(k == 26 && !((uint8_t)(truth.objects[a - 1] - 2) & ~2))      /* (2, or 4) */
            truth.objects[a - 1] = atFirst[i][1];
    }
    memset(inBag, 0, 4);
    for(i = 0; i < 142; i++) {
        k = truth.objects[i] - n;
        if(k < 4)
            inBag[k] = i + 1;
    }
}

/* You search him who is dead, or look into a bag: what you hold goes there, and what he had is in your hand. */
static void PutBody(void)
{
    a = carries[putAt];
    b = Number(held);
    if(b) {
        if(b == bag)
            return;
        Gone(b, bag ? BagState() + putAt : 5);
    }
    carries[putAt] = b;
    if(a)
        ToHand(a);
}

static void Put(void)
{
    static uint8_t h, there;

    h = held;
    there = satchel[putAt];
    if(h && there) {
        scriptKind = COND_THING;
        scriptOf = Number(there);
        noDefault = skipRule = ended = 0;
        toHand = 0;
        matched = Script();
        if(matched) {
            do
                Step();
            while(act);
            return;
        }
    }
    if(Number(h) == FIRE) {                  /* it can't be kept */
        if(!there)
            Gone(FIRE, 0);
        return;
    }
    satchel[putAt] = h;
    held = there;
}

/* ---- Saved games: `saved` is as the file has it. */
static uint8_t Sum(void)
{
    static uint8_t *p;
    static uint8_t n;

    n = 0x5A;
    for(p = (uint8_t *)&saved.game + 4; p < (uint8_t *)&truth + sizeof truth; p++)
        n = (n << 1 | n >> 7) ^ *p;
    return n;
}

static void Whole(void)
{
    act = Sum() == saved.game.sum;
}

static void Pack3(void)                      /* this game into it, */
{
    static uint8_t i;

    Leave();
    saved.game = game;
    saved.game.magic[0] = 'd';
    saved.game.magic[1] = 's';
    for(i = 0; i < 26; i++)
        saved.game.hand[i] = Number(game.hand[i]);
    saved.game.sum = Sum();
}

static void Unpack3(void)                    /* and from it */
{
    static uint8_t i;

    game = saved.game;
    for(i = 0; i < 26; i++)
        game.hand[i] = Index(saved.game.hand[i]);
    hereIs = NOBODY;
}

#pragma rodata-name(pop)
#pragma code-name(pop)

/* The satchel's other page (in memory, but InRules' to call): what is yours by its state (1) and in none of the places or your hand
 * comes to the places, and what was there is what isn't in them. (In the PC game what is too much falls on the ground.) */
static void Turn(void)
{
    static uint8_t i, n, k, from;

    n = 0;
    for(i = 142; i && n < 20; --i) {         /* (on from where the last page ended: there may be a third) */
        if(++from >= 142)
            from = 0;
        if(truth.objects[from] == 1 && (k = Index(from + 1)) && !memchr(game.hand, k, sizeof game.hand))
            rule[n++] = k;       /* (it's free now) */
    }
    if(!n && memchr(satchel, 0, 20))         /* one is enough */
        return;
    for(i = 0; i < 20; i++) {
        if(satchel[i])
            truth.objects[Number(satchel[i]) - 1] = 1;
        satchel[i] = i < n ? rule[i] : 0;
    }
}

#pragma code-name(push, "OLD")
#pragma rodata-name(push, "OLD")
/* One of before there were scripts here, in `rule`: what has been done in it, in a new world. */
static void Convert(void)
{
    static const uint8_t places[6] = {54, 55, 66, 65, 51, 47};
    static const uint8_t numbers3[8] = {0, 1, 2, 2, 2, 3, 4, 5};
    static const uint8_t spoils[3] = {48, 31, 41};
    static uint8_t i, k, n;
    static Who *w;
    static OldGame *old;

    #define OLD_DOOR(l, n)  truth.doors[world.doorBase[l] + (n) - 1]
    #define OLD_BLOCK(l)    truth.blocks[world.blockBase[l]]
    #define OLD_VID(l)      truth.vids[world.vidBase[l]]

    old = (OldGame *)rule;
    shown = (uint16_t)places[PLACE(old->at)] << 8 | (uint8_t)old->at;
    memcpy(satchel, old->hadSatchel, 20);
    held = old->had;
    memcpy(worn, old->hadWorn, 5);
    for(i = 0; i < old->objects && i < 16; i++)
        if(old->taken[i])
            truth.objects[world.numbers[i] - 1] = 0;
    for(i = 0; i < 26; i++)
        if(game.hand[i])
            truth.objects[Number(game.hand[i]) - 1] = 1;
    if(old->version == 2) {
        game.life = old->life;
        game.maxLife = old->maxLife;
        game.skill = old->skill;
        game.maxSkill = old->maxSkill;
        game.seed = old->seed;
    } else {
        old->robbed = 0;
        memset(old->foes, 0, sizeof old->foes);
    }

    for(i = 0; i < 3; i++) {
        w = truth.chars + world.whoAt[places[i ? i + 1 : 0]];
        w->how = old->foes[i].how;
        w->life = old->foes[i].life;
        w->x = old->foes[i].x;
        w->z = old->foes[i].z;
        w->facing = old->foes[i].facing;
    }
    w = truth.chars + world.whoAt[54];
    n = old->talked;
    truth.globals[4] = numbers3[n];
    if(n > 2) {                  /* he has his bowl */
        w->path = 2;
        w->walks = THERE;
        w->carries[3] = 21;
        truth.objects[20] = 5;
        truth.balance += 10;
    }
    if(n > 2 || w->how == DEAD)
        OLD_DOOR(54, 2) = 0;
    for(i = 0; i < 3; i++)
        if(old->robbed >> i & 1 || (i && n > 3))
            for(k = 0; k < 4; k++)
                if(w->carries[k] == spoils[i])
                    w->carries[k] = 0;
    w = truth.chars + world.whoAt[66];
    if(old->dogFed) {
        w->path = 2;
        w->walks = THERE;
        w->carries[0] = 20;
        truth.objects[19] = 5;
    }
    if(old->dogFed || w->how == DEAD)
        OLD_DOOR(66, 3) = 0;
    w = truth.chars + world.whoAt[65];
    if(old->whistled)
        w->away = 1;
    if(old->whistled || w->how == DEAD)
        OLD_DOOR(65, 1) = 0;
    n = old->cow;                /* and where she is */
    truth.globals[1] = n == 3 && old->talked > 3 ? 4 : n;
    if(n) {
        OLD_BLOCK(65) = 0;
        OLD_VID(65) = 1;
        if(n == 1) {
            game.led = 32;
        } else {
            OLD_BLOCK(51) = n - 1;
            OLD_VID(51) = n == 3;
        }
        if(n == 3)
            truth.balance += 10;
    }
    hereIs = NOBODY;
}

#pragma rodata-name(pop)
#pragma code-name(pop)
