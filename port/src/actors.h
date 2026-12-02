// Characters in a location ("monsters" in the engine): where they stand, which
// frame of their MO\*.HNM they show, and where and how large that frame is
// drawn in a view. Python reference: tools/actors.py.
#pragma once
#include "bytes.h"
#include "hnm.h"
#include "kfg.h"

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
struct Actor {
    int type = 0;           // TMP.GAM monster type (1-based)
    int x = 0, z = 0;       // engine units
    int height = 0;         // record +0xb
    int facing = 0;         // 0..7
    int path = 0, point = 0;  // 1-based
    int state = 21;
    int counter = 0;        // frame within the animation
    int stance = 21;        // state to return to after an attack, a blow or a step
    int freeWalk = 0;       // > 0: walking off the path (a step in a fight) for this distance
    bool engaged = false;   // fighting the player (0x1cb01e = 1)
    bool blowDone = false;  // the current attack animation has struck
    bool dead() const { return state == 12 || state == 13; }
    // Start position from the VARIABLE.MON / save record (0x13168, 0x132de).
    // A character whose life (+0x11) is 0 lies dead (state 13).
    static Actor fromRecord(const Bytes& rec, const LocationPaths& paths);
    // One engine tick: advance the animation, walk towards the next point.
    // Returns true when the animation has just finished a cycle.
    bool tick(const Bytes& typeRecord, const LocationPaths& paths);
    // Starts a state's animation from its first frame.
    void setState(int s) { state = s; counter = 0; blowDone = false; }
    int frame(const Bytes& typeRecord, int cameraFacing) const;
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
ActorDraw drawActor(const Actor& a, const Image& frame, const Trig& t, const Camera& cam);
// Any frame drawn at world point (x, z), `height` above the floor, its depth increased by
// depthBias (spells, 0x16c42).
ActorDraw drawAt(int x, int z, int height, int depthBias, const Image& frame, const Trig& t, const Camera& cam);
// Puts the frame on a 320x200 screen.
void blitActor(Bytes& screen, const ActorDraw& d);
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
void stepDropped(DroppedObject& o, const Trig& t, const LocationPaths& p, const Camera& cam,
                 bool foeHere, int foeX, int foeZ);
// 0x167c0 / 0x16c42 / 0x236b7: drawn like a character but without the camera height:
// x = lateral * 220 / depth - w / 2 + 160, y = (height - h) * 220 / depth + 100.
ActorDraw drawDropped(const DroppedObject& o, const Image& frame, const Trig& t, const Camera& cam);

}  // namespace dl
