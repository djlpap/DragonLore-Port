// A room as a 3D model: patches of surface, each with a flat place of its own in one large texture.
//
// Units are the game's. The room has its own axes: x to the right when one faces the door (the
// views' facing 0), y up from the eye, z towards the door, from the middle one of the three spots
// that the views were taken from.
#pragma once
#include "math3.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

// What a thing is made of: what no view shows of it is made of pieces of the same stuff.
enum Stuff : uint8_t { kNone, kWood, kEdge, kTimber, kBoard, kPlaster, kRubble, kPaving, kClay, kIron, STUFFS };
enum Material : uint8_t { kPainted, kGlass, kWax, kFlame, kSky };

struct Vertex { V3 p, n; float u = 0, v = 0; };   // u, v: in units on the patch; in the texture once packed
struct Patch {
    std::string name;
    std::vector<Vertex> v;
    std::vector<uint32_t> tri;
    float w = 0, h = 0;          // its size in u and v
    float detail = 2;            // texture pixels a unit
    Material material = kPainted;
    bool solid = false;          // painted only from views its normals look towards
    V3 plain{0.1f, 0.07f, 0.05f};   // its colour if no view shows it, nor anything else of the same thing
    Stuff stuff = kNone;
    bool strict = false;         // a view's colour that this stuff never has isn't its own, but of something before or behind it
    bool along = true;           // the grain runs along u, not v
    bool front = false;          // painted only where it looks towards the door, not to the sides
    float relief = 0;            // how far its dark joints and cracks lie under the rest
    int x = 0, y = 0, pw = 0, ph = 0;   // its place in the texture, in pixels
};

struct Candle { V3 flame; float size; };          // where the flame is
struct Block { float x0, z0, x1, z1; float r; };  // one cannot walk there: r 0: a box; else round, about x0 z0

struct Room {
    std::vector<Patch> patches;
    std::vector<Candle> candles;
    std::vector<Block> blocks;
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;         // the walls
    float floor = 0;
    std::vector<std::array<float, 4>> windows;    // those the sun comes in at, in the left wall: z from and to, y from and to
    V3 hearth;                                    // where a fire would be
};

// The camera of one of the game's views.
struct Camera {
    static constexpr float FX = 218.5f, FY = 242.5f, CX = 159.1f, CY = 101.1f;   // in the view's pixels
    V3 eye;
    int facing = 0;   // eighths of a turn to the right, from the door
    // Pixel (0 to 320, 0 to 200) and how far off.
    bool see(V3 p, float& x, float& y, float& z) const;
};

// Lets the joints and cracks of the patches with `relief` sink in, by their painted texture.
void relieve(Room& room, const struct Atlas& atlas);

Room tavern();
