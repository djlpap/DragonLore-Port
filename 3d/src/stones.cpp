// The standing stones, west along the road from the farm (DOL1.KFG and DOL2.KFG, which lie on the same ground): measured from
// their 96 views, 12 spots, eight ways to look from each. A paved way through the mist between two rows of stones, from one
// round place to another, each with a great stone in its middle; north of the western one a hill with a circle of stones, and
// at its corners two mounds with doors, under the skulls of giants.
#include "avenue.h"

Room stones() {
    Stones m;
    Room& r = m.r;
    m.lay = {GROUND, {-150, MID_Z, 8000, 330}, {}};
    m.west = -4400, m.east = 5400, m.south = -5000, m.north = -700, m.middle = {1000, 0, -3200}, m.size = SIZE;
    r.x0 = -3100, r.x1 = 4760, r.z0 = -4900, r.z1 = -1000, r.floor = GROUND;
    r.lens = {227.8f, 265.8f, 161.98f, 96.67f, 0.002f};
    r.also = "DOL2", r.alsoAll = true;
    r.mist = {0.00075f, 18, {0.632f, 0.710f, 0.630f}};
    r.endless = true, r.sun = {0.80f, 0.42f, 0.42f};
    r.outdoors = true, r.eye = -GROUND, r.high = 380, r.flat = m.lay.house;
    r.ground = [lay = m.lay](float x, float z) { return lay.at(x, z) + std::max(0.f, mound(x, z) - 4); };
    r.grows = [](float x, float z) { return !paved(x, z) || (x - WEST_X) * (x - WEST_X) + (z - MID_Z) * (z - MID_Z) < 160 * 160; };
    // The skulls stand before the circle's stones: those are never as dark as their eyes, nor as white as bone.
    r.wrong = [](V3, V3 p, V3 c) {
        const float d = std::hypot(p.x - CIRCLE_X, p.z - CIRCLE_Z);
        return d > 700 && d < 930 && p.y > GROUND + mound(p.x, p.z) + 100 && (c.x < 58 || c.x > 185);
    };
    r.start = {4380, 0, -3685}, r.startYaw = 270;
    r.doors = {{4640, -3900, 4760, -3470, {1, 0, 0}, "road", -3555, -2560, 90},
               {DOORS[0] - DOOR_WIDE, -2110, DOORS[0] + DOOR_WIDE, -1900, {0, 0, 1}, "chamber", -1000, -1.6f, 0},
               {DOORS[1] - DOOR_WIDE, -2110, DOORS[1] + DOOR_WIDE, -1900, {0, 0, 1}, "catacombs", -781, -1093, 0},
               {-330, -2110, 30, -1960, {0, 0, 1}, "circle", -1745, -150, 0},
               {-3100, -3900, -2950, -3470, {-1, 0, 0}, "", 0, 0, 0, "The way goes on to the west, to a place that isn't here yet."}};
    r.round = {{4380, 0, -3685}, {4100, 0, -3400}, {3700, 0, -3300}, {3171, 0, -3685}, {2382, 0, -3685}, {1656, 0, -3685}, {876, 0, -3685}, {165, 0, -3696}, {-140, 0, -3399}, {-150, 0, -2829}, {-149, 0, -2295}, {603, 0, -2295}, {-149, 0, -2350},
               {-1034, 0, -2295}, {-1010, 0, -2130}, {-1034, 0, -2350}, {-149, 0, -2350}, {-150, 0, -3150}, {-456, 0, -3661}, {-1500, 0, -3685}, {-2800, 0, -3685}, {-1500, 0, -3685}, {-456, 0, -3800}, {-149, 0, -4029}, {150, 0, -3900}, {900, 0, -3700}, {3000, 0, -3685}, {3700, 0, -4060}, {4100, 0, -3950}, {4500, 0, -3685}};

    m.avenue();

    // One can't walk up the hills, nor through the doors.
    for (float x = -1110; x < 720; x += 40)
        for (float z = -2040; z < -900; z += 40) {
            bool door = false;
            for (float d : DOORS) door = door || (std::fabs(x - d) < DOOR_WIDE + 25 && z < DOOR_Z + 40);
            if (!door && mound(x, z) > 26 && (mound(x - 40, z) < 60 || mound(x + 40, z) < 60 || mound(x, z - 40) < 60)) r.blocks.push_back({x, z, 0, 0, 30});
        }
    return std::move(m.r);
}
