#include "combat.h"
#include <cstdlib>

namespace dl {

int Rng::next(int n) {
    if (n <= 0) return 0;
    uint16_t cx = 0xFFFF, ax = uint16_t(n);
    do { cx = uint16_t(cx << 1); ax = uint16_t(ax >> 1); } while (ax);
    uint16_t mask = uint16_t(~cx);
    for (;;) {
        uint32_t prod = uint32_t(seed) * 0xCBD1u;
        seed = uint16_t(prod + 1);
        int v = int(((prod >> 16) & 0xFF) << 8 | (seed >> 8)) & mask;
        if (v <= n) return v;
    }
}

Foe Foe::of(const World& w, int l) {
    Foe f;
    if (l >= 1 && size_t(l) <= w.monsters.size()) {
        f.life = w.monsters[size_t(l - 1)][0x11];
        f.skill = w.monsters[size_t(l - 1)][0x13];
    }
    return f;
}

void Foe::store(World& w, int l) const {
    if (l >= 1 && size_t(l) <= w.monsters.size())
        w.monsters[size_t(l - 1)][0x11] = uint8_t(life < 0 ? 0 : life > 255 ? 255 : life);
}

// The shared shape of 0x1fa47 / 0x1f9d5: the attacker's life + skill must pass 256
// after one roll, then beat the defender's life + skill after another.
static bool contest(Rng& r, int attacker, int defender) {
    int a = attacker, roll = r.next(256);
    if (a > 256) { a -= roll; if (a <= 256) return false; }
    else { a += roll; if (a <= 256) return false; }
    int d = defender;
    roll = r.next(256);
    d = d > 256 ? d - roll : d + roll;
    return a - d >= 0;
}

bool playerHits(Rng& r, const World& w, const Foe& f) {
    return contest(r, w.life + w.skill, f.life + f.skill);
}

bool foeHits(Rng& r, const World& w, const Foe& f) {
    return contest(r, f.life + f.skill, w.life + w.skill);
}

static int weaponDamage(const World& w, int cls) {
    return cls >= 1 && size_t(cls) <= w.weapons.size() ? w.weapons[size_t(cls - 1)][1] : 0;
}

int playerDamage(Rng& r, World& w) {
    int base = weaponDamage(w, w.weaponClass);
    if (base == 0) return 0;   // no weapon in hand: the blow does nothing (0x1fcdb)
    int d = base + r.next(w.skill / 5);
    if (w.maxLife < 255) w.maxLife++;
    if (w.maxSkill < 255) w.maxSkill++;
    return d < 0 ? 0 : d;
}

static const Bytes* details(const World& w, int obj) {
    return obj >= 1 && size_t(obj) <= w.objectDetails.size() ? &w.objectDetails[size_t(obj - 1)] : nullptr;
}

int foeDamage(Rng& r, const World& w, const Foe& f, int location) {
    int base = location == 46 ? 255 : 20;
    if (location >= 1 && size_t(location) <= w.monsters.size()) {
        int carried = w.monsters[size_t(location - 1)][0x1f];
        if (const Bytes* d = details(w, carried); d && (*d)[0x1c] != 0) base = weaponDamage(w, rd16(&(*d)[0x1f]));
    }
    int armour = 0;
    if (const Bytes* d = details(w, w.equipObject[4]); d && (*d)[0x12] != 0) armour += rd16(&(*d)[0x15]);
    if (const Bytes* d = details(w, w.equipObject[1]); d && (*d)[0x17] != 0) armour += rd16(&(*d)[0x1a]);
    int dmg = base + r.next(f.skill / 5) - armour;
    return dmg < 0 ? 0 : dmg;
}

int attackFrame(const Bytes& rec, int anim) {
    size_t o = 0x5f + 4 * size_t(anim - 1);
    return anim >= 1 && rec.size() >= o + 2 ? rd16(&rec[o]) : 0;
}

bool Swing::start(const World& w, int x, int y, Swing& out) {
    int c = w.weaponClass;
    if (c < 1 || size_t(c) > w.weaponRecords.size()) return false;
    const Bytes& rec = w.weaponRecords[size_t(c - 1)];
    for (int k = 0; k < 4; k++) {
        Span z = Span(rec).sub(0xd + 12 * size_t(k), 12);
        if (z.u16(2) == 0) continue;
        int zx = int16_t(z.u16(4)), zy = int16_t(z.u16(6)), zw = int16_t(z.u16(8)), zh = int16_t(z.u16(10));
        if (x < zx || x > zx + zw || y < zy || y > zy + zh) continue;
        Span h = Span(rec).sub(0x3d + 10 * size_t(k), 10);
        out = Swing();
        out.zone = k + 1;
        out.first = z.u16(0);
        out.frames = z.u16(2);
        out.hitFrame = h.u16(0);
        out.hx = int16_t(h.u16(2)); out.hy = int16_t(h.u16(4));
        out.hw = int16_t(h.u16(6)); out.hh = int16_t(h.u16(8));
        return true;
    }
    return false;
}

bool Swing::step() {
    if (!active()) return false;
    if (counter >= frames) { *this = Swing(); return false; }
    counter++;
    return true;
}

static int hitAxis(int r, int len, int b0, int b1) {
    if (r - b0 >= 0) {
        if (r + len - b1 < 0) return (len >> 1) + r;
        return int(uint16_t(b1 - r) >> 1) + r;
    }
    if (r + len - b1 < 0) return (len >> 1) + r;
    return int(uint16_t(r + len - b0) >> 1) + b0;
}

void hitPoint(const Swing& s, int x0, int x1, int y0, int y1, int& hx, int& hy) {
    hx = hitAxis(s.hx, s.hw, x0, x1);
    hy = hitAxis(s.hy, s.hh, y0, y1);
}

Splash Splash::start(const World& w, int x, int y) {
    Splash sp;
    int c = w.weaponClass;
    if (c < 1 || size_t(c) > w.weaponRecords.size()) return sp;
    Span e = Span(w.weaponRecords[size_t(c - 1)]).sub(0x3d + 40, 4);
    if (e.u16(0) == 0 || e.u16(2) == 0) return sp;
    sp.first = e.u16(0);
    sp.frames = e.u16(2);
    sp.x = x;
    sp.y = y;
    return sp;
}

// 0x177b3..0x17923: spell n needs bit kBits[n] of global 15 and these runes.
static const int kSpellBits[10] = {0, 0x20, 0x02, 0x08, 0x80, 0x04, 0x01, 0x10, 0x01, 0x40};
static const int kSpellRunes[10][3] = {{0, 0, 0}, {2, 1, 1}, {1, 2, 1}, {1, 4, 3}, {1, 3, 4}, {2, 3, 0},
                                       {3, 3, 1}, {2, 1, 3}, {4, 3, 3}, {1, 3, 2}};

std::array<int, 3> spellRunes(int n) {
    if (n < 1 || n > 9) return {0, 0, 0};
    return {kSpellRunes[n][0], kSpellRunes[n][1], kSpellRunes[n][2]};
}
int spellKnownBit(int n) { return n >= 1 && n <= 9 ? kSpellBits[n] : 0; }

int recogniseSpell(const World& w, int s1, int s2, int s3) {
    int known = w.globals.size() > 14 ? w.globals[14] : 0;
    for (int n = 1; n <= 9; n++)
        if ((known & kSpellBits[n]) && s1 == kSpellRunes[n][0] && s2 == kSpellRunes[n][1] && s3 == kSpellRunes[n][2])
            return n;
    return 0;
}

static const std::array<int, 4>* spellRecord(const World& w, int n) {
    return n >= 1 && size_t(n) <= w.spellTable.size() ? &w.spellTable[size_t(n - 1)] : nullptr;
}

bool paySpell(Rng& r, World& w, int n) {
    r.next(0x80);
    auto rec = spellRecord(w, n);
    w.mana -= rec ? (*rec)[0] : 0;
    if (w.mana < 0) { w.mana = 0; return false; }
    return true;
}

bool spellHits(Rng& r, const World& w, int l) {
    // 0x1fac5: random(128) is drawn, but the game then compares the bound left in bx (128), not
    // the number, with the record's +0x15: only a character with more than 128 is ever hurt.
    r.next(0x80);
    int res = l >= 1 && size_t(l) <= w.monsters.size() ? w.monsters[size_t(l - 1)][0x15] : 0;
    return 0x80 < res;
}

int spellDamage(Rng& r, World& w, int n) {
    auto rec = spellRecord(w, n);
    int d = (rec ? (*rec)[1] : 0) + r.next(w.magicSkill / 5);
    if (w.maxMana < 255) w.maxMana++;
    if (w.maxMagicSkill < 255) w.maxMagicSkill++;
    return d < 0 ? 0 : d;
}

int SpellCast::frame(const World& w) const {
    if (spell < 1 || size_t(spell) > w.spells.size()) return 0;
    const Spell& sp = w.spells[size_t(spell - 1)];
    return (phase == 1 ? sp.first1 : sp.first2) + counter;
}

SpellCast SpellCast::launch(const World& w, int n, int camX, int camZ, int facing, int& biasCounter) {
    SpellCast c;
    if (n < 1 || size_t(n) > w.spells.size()) return c;
    c.spell = n;
    c.facing = facing & 7;
    c.flies = w.spells[size_t(n - 1)].count2 != 0;
    // 0x1e945: an offset of `dist` on each axis along the facing.
    static const int kDx[8] = {0, 1, 1, 1, 0, -1, -1, -1}, kDz[8] = {1, 1, 0, -1, -1, -1, 0, 1};
    int dist = c.flies ? 220 : 880;
    c.x = camX + kDx[c.facing] * dist;
    c.z = camZ + kDz[c.facing] * dist;
    if (c.flies) { c.depthBias = biasCounter; biasCounter -= 2; }
    return c;
}

bool SpellCast::step(const World& w, const Trig& t, bool foeActive, int foeX, int foeZ,
                     int minX, int maxX, int minZ, int maxZ) {
    if (!active()) return true;
    const Spell& sp = w.spells[size_t(spell - 1)];
    int count = phase == 1 ? sp.count1 : sp.count2;
    bool ended = counter >= count - 1;   // 0x17b67
    counter = ended ? 0 : counter + 1;
    if (ended && (!flies || phase == 2)) { *this = SpellCast(); return true; }
    if (flies && phase == 1) {           // 0x17a55: fly on
        x += (128 * t.sin[facing * 128] >> 16) << 2;
        z += (128 * t.cos[facing * 128] >> 16) << 2;
        if (foeActive && std::abs(int(int16_t(uint16_t(foeX - x)))) <= 800 && std::abs(int(int16_t(uint16_t(foeZ - z)))) <= 800) {
            phase = 2; counter = 0; hitPending = true;
        } else if (z >= maxZ || z <= minZ || x >= maxX || x <= minX) {   // 0x17a8e
            phase = 2; counter = 0;
        }
    }
    return false;
}

int weaponReach(const World& w) {
    int c = w.weaponClass;
    return c >= 1 && size_t(c) <= w.weapons.size() ? w.weapons[size_t(c - 1)][3] : 0;
}

}  // namespace dl
