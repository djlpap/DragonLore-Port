// Where the way from the standing stones ends in the west (DOL3.KFG): measured from its 48 views, 6 spots, eight ways to look from each.
// A crossing with three great stones about it, and north of that three gates, each of two stones as high as three men with a third over them.
// It lies on the same ground as the way (avenue.h).
#include "avenue.h"

Room gates() {
    Stones m;
    Room& r = m.r;
    m.lay = {GROUND, {-150, MID_Z, 8000, 330}, {}};
    m.west = -6400, m.east = 1600, m.south = -6000, m.north = 1400, m.middle = {-2700, 0, -2900}, m.size = SIZE;
    r.x0 = -4500, r.x1 = -1150, r.z0 = -4900, r.z1 = -1240, r.floor = GROUND;
    r.lens = {227.8f, 265.8f, 161.98f, 96.67f, 0.002f};
    r.mist = {0.00075f, 18, {0.632f, 0.710f, 0.630f}};
    r.endless = true, r.dome = {{110, -2070, -763}, 7630}, r.sun = {0.80f, 0.42f, 0.42f};
    r.outdoors = true, r.eye = -GROUND, r.high = 380, r.flat = m.lay.house;
    r.ground = [lay = m.lay](float x, float z) { return lay.at(x, z) + std::max(0.f, mound(x, z) - 4); };
    r.grows = [](float x, float z) { return !paved(x, z); };
    r.start = {-1700, 0, -3685}, r.startYaw = 270;
    r.doors = {{-1300, -4900, -1150, -1240, {1, 0, 0}, "stones", 1e9f},
               {-4500, -1450, -2600, -1240, {0, 0, 1}, "", 0, 0, 0, "The way goes on to the north, to a place that isn't here yet."}};
    r.round = {{-1700, 0, -3685}, {-2424, 0, -3685}, {-3204, 0, -3685}, {-3204, 0, -2932}, {-3204, 0, -2056}, {-3200, 0, -1500}, {-3204, 0, -2932}, {-3204, 0, -3685}, {-3204, 0, -4100}, {-3204, 0, -3685}, {-1700, 0, -3685}};

    m.avenue();
    for (Patch& p : r.patches) {   // what lies far away needs to be no finer than one sees it from here
        if (p.name == "hill" || p.name == "sky" || p.name == "mountains" || p.name == "far rocks" || p.name == "far ground") continue;
        bool near = false;
        for (const Vertex& v : p.v) near = near || v.p.x < -700;
        if (!near) p.detail *= 0.4f;
    }
    return std::move(m.r);
}
