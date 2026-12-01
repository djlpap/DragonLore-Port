#include "combat.h"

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
    if (w.experience < 255) w.experience++;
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
    if (const Bytes* d = details(w, w.armourObject); d && (*d)[0x12] != 0) armour += rd16(&(*d)[0x15]);
    if (const Bytes* d = details(w, w.shieldObject); d && (*d)[0x17] != 0) armour += rd16(&(*d)[0x1a]);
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

int weaponReach(const World& w) {
    int c = w.weaponClass;
    return c >= 1 && size_t(c) <= w.weapons.size() ? w.weapons[size_t(c - 1)][3] : 0;
}

}  // namespace dl
