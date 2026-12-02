// Combat: the dice, hit chances and damage of TALES.EXE, and weapon swings.
// Python reference: tools/combat.py (`dlview fight` and `combat.py` print the same rolls).
#pragma once
#include "bytes.h"
#include "world.h"
#include "actors.h"
#include <array>

namespace dl {

// 0x137dd: random(n) returns 0..n inclusive. 16-bit LCG seed = seed * 0xCBD1 + 1
// (seed 25656 at start, never reseeded); the value is (high byte of the low word of
// the 32-bit product's high half : high byte of the new seed), masked to n's bit
// width and redrawn while > n.
struct Rng {
    uint16_t seed = 25656;
    int next(int n);
};

// The character of the current location as a fighter: record +0x11 life (also
// its strength in the rolls), +0x13 skill. Both are bytes; life is written back.
struct Foe {
    int life = 0, skill = 0;
    static Foe of(const World& w, int location);
    void store(World& w, int location) const;
};

// 0x1fa47: does the player's blow land? (skill + life against the foe's, with two rolls)
bool playerHits(Rng& r, const World& w, const Foe& f);
// 0x1f9d5: does the character's blow land?
bool foeHits(Rng& r, const World& w, const Foe& f);
// 0x1fb68: damage of the player's blow: weapon damage (VARIABLE.ARM +2 for the
// weapon class) + random(skill / 5). Raises maximum life and the skill ceiling (+0x2d) by 1 (up to 255).
int playerDamage(Rng& r, World& w);
// 0x1fb1d: damage of the character's blow: the damage of the weapon it carries
// (first carried object, record +0x1f; 20 if none, 255 in location 46) + random(skill / 5),
// less the player's armour (+0x5d object, details +0x12 flag / +0x15 value) and shield
// (+0x54 object, details +0x17 flag / +0x1a value). Never negative.
int foeDamage(Rng& r, const World& w, const Foe& f, int location);

// Frame (counter value) at which each of the character's attack animations 2..4
// lands its blow: u16 at TMP.GAM monster type +0x5f + 4 * (anim - 1) (0x12d25).
int attackFrame(const Bytes& typeRecord, int anim);
constexpr int kFoeReach = 800;   // monster type +0xd in every type seen (0x15d84)

// A weapon swing (0x18385, 0x17d25, 0x1843a). TMP.GAM weapon record (by class):
// char name[13] (AR\\ animation), then at +0xd four zones {u16 first frame, u16 frames,
// s16 x, y, w, h}: where on screen the click was picks the swing; then at +0x3d four
// {u16 hit frame, s16 x, y, w, h}: the swing hits whatever overlaps that rectangle
// when the frame number + 2 equals the hit frame.
struct Swing {
    int zone = 0;          // 1..4, 0 = no swing
    int first = 0, frames = 0, counter = 0;
    int hitFrame = 0, hx = 0, hy = 0, hw = 0, hh = 0;
    bool active() const { return zone != 0; }
    int frame() const { return first + counter; }   // frame of the AR\\ animation
    bool atHit() const { return hitFrame != 0 && frame() + 2 == hitFrame; }
    // Starts the swing for a click at (x, y); false if the weapon has no swing there.
    static bool start(const World& w, int x, int y, Swing& out);
    // Next frame; false when the swing is over.
    bool step();
};
// 0x18521: where a swing struck a character whose (clipped) box spans x0..x1, y0..y1:
// on each axis, a point between the hit rectangle and the box, as the game computes it.
void hitPoint(const Swing& s, int x0, int x1, int y0, int y1, int& hx, int& hy);
// The weapon's hit effect (blood), from the 5th entry at weapon record +0x3d:
// {u16 first frame, u16 frames}, 1-based (DAGE: 121, 8). Played, centred on the hit point
// (0x17f12), when a blow does damage (0x13901 / 0x18422).
struct Splash {
    int first = 0, frames = 0, counter = 0, x = 0, y = 0;
    bool active() const { return frames != 0; }
    int frame() const { return first + counter; }   // 1-based
    static Splash start(const World& w, int x, int y);
    void step() { if (++counter >= frames) *this = Splash(); }
};
// ---- Magic. With the Spell Book in hand (weapon class 255) a rune bar replaces the
// weapon: three rune clicks (5 mana each, 0x175fa) choose a spell, a click elsewhere casts it.
constexpr int kMagicClass = 255;
// 0x17706: the spell (1..9, TMP.GAM order) for a rune sequence, if the spell is known
// (bit in script global 15, 0x1c3dab); 0 if none.
int recogniseSpell(const World& w, int s1, int s2, int s3);
// The three runes of spell n (for reference and tests): {s1, s2, s3}, 0 = none.
std::array<int, 3> spellRunes(int spell);
int spellKnownBit(int spell);
// 0x1fadb: one roll (unused), then the spell's mana cost; false (and mana 0) if short.
bool paySpell(Rng& r, World& w, int spell);
// 0x1fac5: does a spell hurt the character? random(128) < its record +0x15.
bool spellHits(Rng& r, const World& w, int location);
// 0x1fb68 / 0x1fbcb: spell damage + random(magic skill / 5); raises +0x29 and +0x31.
int spellDamage(Rng& r, World& w, int spell);

// A spell on its way (0x16a38, 0x179df): spells with impact frames fly from 220 units
// ahead of the camera, 128 units a tick, until they come within 800 of the character
// (0x15d4e) or leave the location; then the impact frames play. Others play once,
// 880 units ahead. Then the spell's COND.MAN script runs (0x14668).
struct SpellCast {
    int spell = 0;          // 0 = none
    int phase = 1, counter = 0;
    bool flies = false;
    int x = 0, z = 0, height = 100, facing = 0, depthBias = 0;
    bool hitPending = false;   // reached the character: roll on the next tick
    bool active() const { return spell != 0; }
    int frame(const World& w) const;   // 1-based frame of MN\<spell>.HNM
    // Starts spell n from the camera (x, z, facing); depth bias from the counter at 0x1ca66f.
    static SpellCast launch(const World& w, int spell, int camX, int camZ, int facing, int& biasCounter);
    // One tick. Returns true when the spell is over.
    bool step(const World& w, const Trig& t, bool foeActive, int foeX, int foeZ,
              int minX, int maxX, int minZ, int maxZ);
};

// The weapon's reach (VARIABLE.ARM +6, engine units) for the hit test, 0 if none.
int weaponReach(const World& w);

}  // namespace dl
