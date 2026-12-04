// Characters in a location ("monsters" in the engine): where they stand, which
// frame of their MO\*.HNM they show, and where and how large that frame is
// drawn in a view. Python reference: tools/actors.py.
#pragma once
#include "bytes.h"
#include "hnm.h"
#include "kfg.h"
#include <functional>

namespace dl {

constexpr int kFocal = 220;              // 0x1ca7e4: depth at which a frame is drawn 1:1
constexpr int kNear = 50, kFar = 2420;   // 0x14111: visible if kNear < depth <= kFar

// One point of a character path (KFG block g0).
struct PathPoint {
    int a = 0;       // u16 +0, use unknown
    int state = 0;   // u16 +2: what the character does from here (see animationForState)
    int x = 0, z = 0;  // s16 +8, +10, location units
};

// KFG block g0 (loader 0x1c5d5): u16 n, 4 x s16 bounds, 8 bytes, n x u16 sizes
// and the data they size, then 5 paths {u16 number, u16 count, count x 16 bytes},
// then u32 scale (low word; 0 = 0x4000) and u8 flag.
struct LocationPaths {
    std::vector<PathPoint> paths[5];
    int scale = 0x4000;
    int minX = -32768, maxX = 32767, minZ = -32768, maxZ = 32767;   // g0 +2..+8, engine units
    // Location units -> engine units (x 0x4000 / scale, truncated like idiv).
    int toEngine(int v) const { return int(int64_t(v) * 0x4000 / scale); }
    // KFG block g2: the location seen from above as 320 x 200 bits (40 bytes a row, high bit
    // first), loaded at 0x1197f0; a set bit is blocked. Empty if the block is missing.
    Bytes wallMap;
    // 0x22dcb: is the point (16-bit engine units) on a blocked cell? Cells are
    // (maxX - minX) / 320 wide and (maxZ - minZ) / 200 deep; rows count from the far end.
    bool blocked(int x, int z) const;
    // The same, also giving the cell (0x1ca783 column, 0x1ca785 row).
    bool blocked(int x, int z, int& col, int& row) const;
    // The bit of a cell, addressed as the game does (row * 40 + column / 8, 16-bit);
    // outside the map counts as blocked.
    bool cellBlocked(int col, int row) const;
    // The cell size: (maxX - minX) / 320 and (maxZ - minZ) / 200, at least 1.
    int cellW() const;
    int cellH() const;
    static LocationPaths read(const Location& loc);
};

// TRIG: 1024 x (s16 sin, s16 cos) in 1.14 fixed point. Computed if the file is missing.
struct Trig {
    int16_t sin[1024], cos[1024];
    explicit Trig(const Bytes* file = nullptr);
};

struct Camera {
    int x = 0, z = 0;    // engine units
    int height = 0;
    int facing = 0;      // 0..7
};
Camera cameraFor(const NavNode& n, const LocationPaths& p);

// 0x14111: lateral offset and depth of world point (x, z) seen from the camera.
void toCamera(const Trig& t, const Camera& c, int x, int z, int& lateral, int& depth);

// 0x23739: screen box of a frame drawn at (fx, fy) on its 320x200 canvas, for a
// character `height` above the floor.
struct ScreenBox { int x = 0, y = 0, w = 0, h = 0; };
ScreenBox project(int lateral, int depth, int height, int cameraHeight,
                  int fx, int fy, int fw, int fh);

// Source column / row for each output column / row (0x235c8 tables for depth >= 220,
// 16.16 stepping nearer than that).
std::vector<int> scaleColumns(int depth, int outW, int srcW);
std::vector<int> scaleRows(int depth, int outH, int srcH);

// Monster state (0x1ca63d, dispatch table 0x1c415d) -> animation number, 0 if unknown.
// States 0..7 walk towards the next path point in one of 8 directions (animation 1).
int animationForState(int state);
bool animationDirectional(int anim);   // 1, 7, 14: count frames per direction
// 0x134c7: 1-based frame number in MO\<type>.HNM and the animation's frame count.
// typeRecord is the 169-byte TMP.GAM monster type.
int frameNumber(const Bytes& typeRecord, int anim, int direction, int counter, int* count = nullptr);
int walkSpeed(const Bytes& typeRecord);   // u16 +0xf (0x14348)

// A character placed in the current location, with its animation state.
// What a character's behaviour needs from the game (see Actor::update).
struct ActorWorld {
    const Bytes* type = nullptr;          // TMP.GAM monster type record (169 bytes)
    const LocationPaths* paths = nullptr;
    const Trig* trig = nullptr;
    int camX = 0, camZ = 0, camFacing = 0;   // 0x1ca848, 0x1ca84c, 0x1ca84e
    int life = 0;                         // record +0x11 (0x1ca5f9)
    bool thief = false;                   // type +0x3d set (0x14376, flag 0x1ca438)
    std::function<int(int)> random;       // the game's dice, random(n) = 0..n
    // 0x1fa47 for a blow that reached it: true if it lands (the caller then applies the
    // damage, combat event 5).
    std::function<bool()> rollPlayerBlow;
    std::function<void(int)> blow;        // its attack animation struck: combat event 1..3
    std::function<void()> died;           // the dying animation ended (0x12dc8)
    // Dropped objects (world.h): the first in use to fetch (-1 = none) and its position.
    std::function<int()> firstDropped;
    std::function<bool(int, int&, int&)> droppedAt;
    std::function<bool()> carriesFour;    // record +0x1e == 4: can carry no more
    std::function<void(int)> pickUp;      // 0x1341a: takes dropped entry n
    std::function<int()> dropCarried;     // 0x13d4d: an object it lets go of (0 = none)
    std::function<void(int)> throwObject; // 0x16af1: throws that object ahead
};

// One of the 12-byte states on the character's stack (0x13de0 pushes, 0x13e54 pops;
// record +0x2d depth in bytes, +0x2f up to 7 entries).
struct SavedState { int mode = 0, state = 0, counter = 0, z = 0, anim = 0, facing = 0, tx = 0, tz = 0; };

// The location's character as TALES.EXE runs it (0x12854: mode logic 0x1383b, then the
// state's handler from table 0x1c415d). Coordinates are 16-bit engine units, as in the game.
struct Actor {
    int type = 0;           // TMP.GAM monster type (1-based)
    int x = 0, z = 0;       // 0x1ca623, 0x1ca621 (record +0x09, +0x0d)
    int height = 0;         // record +0xb
    int facing = 0;         // 0x1ca63e (record +4): 0..7, (walking state + 4) & 7
    int path = 0, point = 0, pointCount = 0;   // 0x1cb00a, 0x1cb00c, 0x1cb008
    int state = 21;         // 0x1ca63d (record +1)
    int counter = 0;        // 0x1ca62b: frame within the animation
    int tx = 0, tz = 0;     // 0x1ca619, 0x1ca61b: where the current walk ends (record +5, +7)
    // Behaviour mode 0x1cb01e (record +0x1a): 0 on its path, 1 fighting, 3 a step, 4 near
    // you (idle), 5 a one-off animation, 6 chasing you, 7 fetching a dropped object,
    // 8 going round an obstacle, 9 stuck.
    int mode = 0;
    std::vector<SavedState> stack;
    bool near = false;      // 0x1cafaa: within its reach (type +0xd) of the camera on both axes
    bool weaponOut = false; // 0x1cafa7: animation 9 drew its weapon, 10 put it away
    int hitFlag = 0;        // 0x1cafa9: 1 = a blow reached it, 2 = being handled
    int arrived = 0;        // 0x1cb019: a step (mode 3) is done
    int fetch = 0;          // 0x1cb018: 1 picking up, 2 done
    int dropping = 0;       // 0x1cb016: the object animation 12 throws
    int aimKind = 0, aimIndex = 0;   // 0x1cb00e: 0 the camera, 1 the detour point, 2 a dropped object
    int detourX = 0, detourZ = 0;    // 0x1ca61d, 0x1ca61f
    // Enhanced (not in the original, enemy improvements, --better-enemies): a full stack drops its oldest entry
    // instead of the new one, and a step that gets stuck beside you goes back to what the
    // character was doing (fighting) instead of leaving it idle. The original can lose a
    // fight this way: blocked side-steps fill the stack, and the fight mode is never saved.
    // A side-step into a blocked cell is given up instead of going round (see blocked()).
    bool steady = false;
    int aimX = 0, aimZ = 0;          // 0x1cb01a, 0x1cb01c
    bool dead() const { return state == 12 || state == 13; }
    bool fighting() const { return mode == 1; }
    // From the VARIABLE.MON / save record as 0x13168 + 0x13290 load it: the point on the
    // path starts again at 1; a character never placed (x = 0) goes to point 1 (0x132de).
    static Actor fromRecord(const Bytes& rec, const LocationPaths& paths);
    // 0x13065: back into the record (on leaving the location and saving).
    void store(Bytes& rec) const;
    // One step (0x12854, about 20 a second): mode logic, then the state's handler.
    // Returns true when the animation has just finished a cycle.
    bool update(const ActorWorld& w);
    // Old name kept for the `actors` report: the animation and walking along the path only.
    bool tick(const Bytes& typeRecord, const LocationPaths& paths);
    void setState(int s) { state = s; counter = 0; }
    int frame(const Bytes& typeRecord, int cameraFacing) const;
    // 0x13b2c: it starts fighting (a blow reached it, or opcode 59).
    void startFight(const ActorWorld& w);
    // 0x13895's ending: hurt (state 14) or parrying (19), as a one-off.
    void struck(bool hurt);
    // Opcode 15 (0x1568a): along path p from its first point.
    void followPath(int p, const LocationPaths& paths);

  private:
    void push();
    void pop();
    bool animStep(const ActorWorld& w, int anim);   // 0x13496
    void modeLogic(const ActorWorld& w);            // 0x1383b
    void walk(const ActorWorld& w);                 // 0x128de..0x12c54
    void advancePath(const LocationPaths& paths);   // 0x132de
    void aim(const ActorWorld& w);                  // 0x20142
    void chase(const ActorWorld& w);                // 0x13b8a
    bool drawWeapon(const ActorWorld& w);           // 0x13a98
    bool sheathe(const ActorWorld& w);              // 0x13a5e
    void sideStep(const ActorWorld& w, int dir);    // 0x13c8a
    void goFetch(const ActorWorld& w);              // 0x13bff
    void blocked(const ActorWorld& w, int col, int row);   // 0x1fd30..0x1fe47
    bool hasAnim(const ActorWorld& w, int anim) const;
};

// Walking direction (state 0..7) closest to the vector (dx, dz).
int directionTo(int dx, int dz);

// A frame drawn into a view, clipped to the screen.
struct ActorDraw {
    bool visible = false;
    int depth = 0;
    ScreenBox box;
    Bytes pixels;   // box.w * box.h, 0 = transparent
    bool hit(int px, int py) const {
        return visible && px >= box.x && py >= box.y && px < box.x + box.w && py < box.y + box.h &&
               pixels[size_t((py - box.y) * box.w + (px - box.x))] != 0;
    }
};
// reach: kept even this many columns past the screen's edges (the port's wide view; the game
// itself drops a frame entirely off screen).
ActorDraw drawActor(const Actor& a, const Image& frame, const Trig& t, const Camera& cam, int reach = 0);
// Any frame drawn at world point (x, z), `height` above the floor, its depth increased by
// depthBias (spells, 0x16c42).
ActorDraw drawAt(int x, int z, int height, int depthBias, const Image& frame, const Trig& t, const Camera& cam, int reach = 0);
// Puts the frame on a 320x200 screen.
void blitActor(Bytes& screen, const ActorDraw& d);
// The same with the game's edge smoothing (0x1f1cd / 0x1f372, when the view has a colour table
// for the character): each row goes through a buffer; a pixel next to a transparent one on its
// row is blended once with what is under it (table[under * 48 + pixel - 16]), one further in
// twice; the others are copied from the next position in the buffer, as the game does.
// unclipped (the port's wide view, where the character carries on past the screen's edges):
// the outline is where the character ends, not where the screen does, and each row stays
// on its own (the game's buffer runs the rows together, so at a clipped edge a pixel takes the
// colour from the start of the next row).
void blitActorSmooth(Bytes& screen, const ActorDraw& d, const Bytes& table, bool unclipped = false);
// 0x1861b: overlays nearer than the character are drawn again over it.
bool overlayInFront(const Overlay& o, const LocationPaths& p, int actorDepth);
// Clears the character's pixels that overlay o covers, so clicks there don't reach it.
void occlude(ActorDraw& d, const Overlay& o);

// ---- Objects dropped into the scene (struct DroppedObject in world.h).
struct DroppedObject;
// 0x1e9a4: the step of `speed` units along facing f: x += dx, z += dz.
void stepAlong(const Trig& t, int facing, int speed, int& dx, int& dz);
// 0x168ce: the object held at mouse (mx, my) is dropped 880 units ahead of the camera,
// moved sideways by where the mouse is; thrown (kind 1) above y 110, falling (kind 3) below.
// w, h: its OBJE0001.HNM frame size.
DroppedObject dropObject(int object, int mx, int my, int w, int h, const Camera& cam);
// One tick of its handler (table 0x1c4249): 0x15cc7 thrown (150 a tick, arcing; bounces off
// the character and the camera), 0x15c8d falling (60 a tick, 10 down), 0x15c69 resting;
// then 0x1681a: past height 140 it rests, outside the location's bounds it turns back.
// A thrown object turns off blocked cells of the collision map (LocationPaths::blocked).
// Returns true if it bounced off the character (0x15dbc: that counts as a blow, 0x1cafa9).
bool stepDropped(DroppedObject& o, const Trig& t, const LocationPaths& p, const Camera& cam,
                 bool foeHere, int foeX, int foeZ);
// 0x16af1: a character throws object `object` (OBJE frame w x h): 200 units ahead of it
// (x, z, facing as the character's), thrown, 20 above its icon's height, vertical speed -15.
DroppedObject throwFrom(int object, int x, int z, int facing, int w, int h);
// 0x167c0 / 0x16c42 / 0x236b7: drawn like a character but without the camera height:
// x = lateral * 220 / depth - w / 2 + 160, y = (height - h) * 220 / depth + 100.
ActorDraw drawDropped(const DroppedObject& o, const Image& frame, const Trig& t, const Camera& cam);

}  // namespace dl
