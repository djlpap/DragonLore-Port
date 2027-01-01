// A room as a 3D model: patches of surface, each with a flat place of its own in one large texture.
//
// Units are the game's. y is up from the eye. The tavern has its own axes: x to the right when one faces the door (the
// views' facing 0), z towards the door, from the middle one of the three spots that the views were taken from.
// The farm's are those the game gives its spots: z towards the gate, x to the right of that.
#pragma once
#include "math3.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// What a thing is made of: what no view shows of it is made of pieces of the same stuff.
enum Stuff : uint8_t { kNone, kWood, kEdge, kTimber, kBoard, kPlaster, kRubble, kPaving, kClay, kIron, kStone, kThatch, kGrass, kDryStone, kEarth, kReed, kCloth, kLime, kLimeWood, kStraw, kMenhir, kFlag, kCrag, kMarble, STUFFS };
enum Material : uint8_t { kPainted, kGlass, kWax, kFlame, kSky,
    // out of doors:
    kGround, kWater, kBark, kBlade, kLeaf, kFar, kDome, kBody,
    // indoors again: a floor that mirrors
    kPolish };

struct Vertex { V3 p, n; float u = 0, v = 0, sway = 0, shade = 1; };   // u, v: in units on the patch; in the texture once packed. sway: how much the wind moves it, to 1;
// shade: darker (out of doors)
struct Patch {
    std::string name;
    std::vector<Vertex> v;
    std::vector<uint32_t> tri;
    float w = 0, h = 0;          // its size in u and v
    float detail = 2;            // texture pixels a unit
    Material material = kPainted;
    bool solid = false;          // painted only from views its normals look towards
    V3 plain{0.1f, 0.07f, 0.05f};   // its colour if no view shows it, nor anything else of the same thing
    V3 dark;                     // and where they have no more than black (0 to 255; 0: as its stuff has it)
    Stuff stuff = kNone;
    bool strict = false;         // a view's colour that this stuff never has isn't its own, but of something before or behind it
    bool along = true;           // the grain runs along u, not v
    bool front = false;          // painted only where it looks towards the door, not to the sides
    float relief = 0;            // how far its dark joints and cracks lie under the rest
    bool robust = false;         // where the views differ, what most of them show: the others have something before it
    bool around = false;         // it goes once round something (along u), alike on all sides: what no view shows is as what one shows, mirrored
    bool fold = false;           // its lower half (along v) is as its upper one, mirrored, where no view shows it
    bool one = false;            // all from one view, that which has it best: small and far off, it would only blur
    bool loose = false;          // it isn't just where the views have it (a tree): it hides nothing from them
    bool ghost = false;          // only the views have it (a gate, closed): it hides from them what is behind it, and isn't drawn
    int object = 0;              // of a piece: the game's object that lies in the view there; 1000 and more: the obstacle of that number less 1000
    int part = 0;                // it goes with that one of the room's moving parts (Gpu::part)
    int from = 0;                // a piece cut out of this view (from 1), for others to be made of: it has no surface of its own
    float quad[8] = {};          // its corners there, from the top left round to the right (320 x 200)
    int like = -1;               // made of that piece: its u and v are on it, and it has no place of its own
    int x = 0, y = 0, pw = 0, ph = 0;   // its place in the texture, in pixels
};

// The moving parts of the catacombs, and their numbers (Patch::part).
enum Moving { STILL, GATE_IN, GATE_CELL, STONE_BALL, SHARDS, PLATE, LID, PARTS };
// Where they are, as the game counts there; its room is made larger by K.
namespace deep {
constexpr float K = 1.562f;
constexpr float DOWN = -84.4f, SOUTH = -126.4f, IN = -700;        // the floor, the corridor's southern wall, the way in
constexpr float GATE = -155.5f, HINGE = -757, GATE2 = -158, HINGE2 = 535;      // the two gates, and where they are hung
constexpr float BALL = 840, BALL_Z = -33, BIG = 68, BREAKS = -688;             // the ball: where it lies in wait, how big it is, where it breaks
constexpr float PRESSED = 103, TRAP_X = 601, TRAP_Z = -437;       // the plate that lets it go; the trapdoor
}

// The hall under them, larger by K: the hatch over its landing, how high that and the ceiling are.
namespace hall { constexpr float K = 2.02f, MID = 105.75f, HATCH = 268, LANDING = 22.5f, UP = 157.5f; }

// The tomb behind its oak door, larger by K: its floor; the coffin's middle, and the ruby on it.
namespace vault { constexpr float K = 1.3266f, DOWN = -99.5f, MID = 103.7f, COFFIN = -1221, RUBY_X = 76.5f, RUBY_Y = -10.3f, RUBY_Z = -1224; }

struct Candle { V3 flame; float size; V3 out{}; };          // where the flame is; more than 1: a torch's, so many times as large, and its light comes from so far beside it (it isn't to burn a hole into its wall)
struct Lamp { V3 at, colour; float reach; };      // a light that nobody sees where it comes from: it stands quite still
struct Veil { V3 at; float wide, high; bool tree = false; };   // a plant the views have before things: an egg-shaped space
struct Block { float x0, z0, x1, z1; float r; };  // one cannot walk there: r 0: a box; else round, about x0 z0

// How the views of a place were taken: in a view's pixels; turn: how much further to the right all look, in radians.
struct Lens { float fx = 218.5f, fy = 242.5f, cx = 159.1f, cy = 101.1f, turn = 0; };

// Whoever walks into this box the way it says is let through, to where it leads: the same x there, and z (1e9: the same too); or that x, looking so (degrees).
struct Door { float x0, z0, x1, z1; V3 way; const char* to; float z; float x = 1e9f, yaw = 0; const char* shut = nullptr; };   // shut: nobody comes through, and this is why
// Something to take along, by its number in the game: the patches named so are it.
struct Thing { int number = 0; const char* name = ""; V3 at; };

// Mist that lies over the ground, as thick everywhere up to the height of the eye (or to `top`), and soon less over it. The pictures have it:
// it is taken off what is painted from them, and the shaders put it back.
struct Mist {
    float thick = 0;             // a unit; 0: none
    float over = 1;              // so far over the eye's height it is a third as thick
    V3 colour;                   // as the pictures have it, 0 to 1
    float top = 0;               // so high it reaches: lower than the eye, if one stands on a hill
    // How much of a thing one sees through it.
    float clear(V3 eye, V3 at) const {
        auto under = [&](float y) { return y < top ? y - top : over * (1 - std::exp((top - y) / over)); };   // how much of it is up to there
        const float a = std::fabs(at.y - eye.y) < 0.05f ? eye.y - 0.05f : at.y;
        return std::exp(-thick * length(at - eye) * (under(eye.y) - under(a)) / (eye.y - a));
    }
};

struct Room {
    Lens lens;
    std::vector<V3> spots;                        // the views' spots, eight views each; none: as the game has them
    std::string also;                             // a second file with one spot of this place, just next to it (without its .KFG)
    V3 alsoAt;                                    // where that is
    bool alsoAll = false;                         // or: all of its spots are, on the same ground
    Mist mist;
    bool endless = false;                         // the sky and the mountains are so far off that they are alike from everywhere
    struct { V3 mid; float r = 0; } dome;   // or the clouds are on a dome this far off, seen nearer and further from the spots of a wide place
    V3 sun{-0.62f, 0.38f, 0.69f};                 // out of doors: towards it
    std::function<bool(V3, V3, V3)> wrong;        // whether what the views have, seen from there, at that point isn't its own, by its colour (0 to 255)
    std::function<int(V3, int)> uses;             // a view from there, facing so: 0: of somewhere else; 1: of this place; 2: only to paint from
    V3 start;
    float startYaw = 0, startPitch = 0;           // in degrees
    std::vector<V3> round;                        // a walk, for tests
    float eye = 100;                              // how high the eye is: one walks as much faster
    bool outdoors = false;
    float high = 100;                             // nothing that casts shadows is higher
    float water = -1e9f;
    std::array<float, 4> flat{};                  // out of doors the ground is flat there: about x z, so far to each side
    std::function<float(float, float)> mountains; // how far off they are from the middle of their ring, by angle and height; none: a ring far away
    std::function<float(float)> skyline;          // how high they are, by angle
    std::function<bool(float, float)> grows;      // whether grass does, at x z
    std::function<float(float, float)> ground;    // how high the ground is there
    std::function<float(float, float)> climb;     // how much higher one stands there than where one's eye is at 0 (stairs); none: everywhere the same
    bool polished = false;                        // its floor mirrors
    std::vector<Patch> patches;
    std::vector<Candle> candles;
    std::vector<Lamp> lamps;                      // with the candles, eleven at the most
    std::vector<Block> blocks;
    std::vector<Veil> veils;
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;         // the walls
    float floor = 0;
    std::vector<std::array<float, 4>> windows;    // those the sun comes in at, in the left wall: z from and to, y from and to
    bool windowsAhead = false;                    // they are in the wall at z1 instead: x from and to, y from and to
    bool windowsBehind = false;                   // or in that at z0: light from a grey day
    float aside = 0;                              // how little of that comes round corners: 0: as much as straight ahead
    bool fire = true;                             // there is a hearth; else: the light is at `hearth` itself, over the floor
    V3 hearth;                                    // where a fire would be
    float hearthOut = 30;                         // its light: so much further on z
    std::vector<Door> doors;
    std::vector<Thing> things;
};

// The camera of one of the game's views.
struct Camera {
    V3 eye;
    int facing = 0;   // eighths of a turn to the right, from the door
    Lens lens;
    float yaw() const { return float(facing) * 0.78539816f + lens.turn; }
    // Pixel (0 to 320, 0 to 200) and how far off.
    bool see(V3 p, float& x, float& y, float& z) const;
};

// Lets the joints and cracks of the patches with `relief` sink in, by their painted texture.
void relieve(Room& room, const struct Atlas& atlas);

Room tavern();   // OBRG.KFG
Room farm();     // CAB1.KFG
Room cabin();    // the house on the farm, inside: CAB1.KFG too
Room kennel();   // the shed south of the farm, with its bowl: NICH.KFG
Room road();     // the one west of it, where the cow strays: RDOG.KFG
Room pasture();  // the meadow east of it, where the bone lies: PAT1.KFG
Room chamber();  // the burial chamber under one of the mounds there: CAT1.KFG
Room catacombs();   // under the other: CAT2.KFG
Room passage();  // the hall under their trapdoor: TRAP.KFG
Room dragontomb();   // the Dragon Knight's tomb, behind that hall's oak door: TOMB.KFG
Room gates();    // where the way ends in the west, with its stone gates: DOL3.KFG
Room circle();   // the circle of thrones on the hill there: DOL4.KFG
Room stones();   // the standing stones, west along the road: DOL1.KFG and DOL2.KFG
