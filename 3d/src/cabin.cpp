// The cabin on the farm, inside (CAB1.KFG), measured from its 16 views: two spots, eight ways to look from each. Its places
// are the farm's own (farm.cpp): the walls inside stand where the house's do, and its door and windows are the same.
#include "maker.h"

namespace {
constexpr float FLOOR = -136.3f, WEST = -530, EAST = 980, FRONT = -1187, REAR = -1928, RIDGE = -1560, OUTER = -1165;
constexpr float POST[] = {-516, -161, 292, 712, 967}, NEAR_FRONT = -1222, NEAR_REAR = -1893;   // five pairs of posts
float under(float z) { return 368 - 0.61f * std::fabs(z - RIDGE); }   // the thatch, from below

struct Cabin : Maker {
    int logEnd = 0, logSide = 0, horn = 0, wood = 0;

    static Patch& stone(Patch& p, float relief = 3.2f) { made(p, kDryStone, true).relief = relief, p.solid = true; return p; }

    void shell() {
        constexpr float CELL = 5;
        Patch& f = wall("floor", cut({WEST, REAR, EAST, FRONT}, {}, 9), [](float x, float z) { return V3{x, FLOOR, z}; }, {0, 1, 0}, 1.7f);
        made(f, kEarth, true).relief = 1.6f, f.solid = true;
        const Box2 wins[2] = {{-370, -35, -254, 41}, {781, -35, 906, 41}};
        stone(wall("front wall", cut({WEST, FLOOR - 2, EAST, under(FRONT) + 8}, {wins[0], wins[1]}, CELL), [](float x, float y) { return V3{x, y, FRONT}; }, {0, 0, -1}, 2.1f, true));
        stone(wall("rear wall", cut({WEST, FLOOR - 2, EAST, under(REAR) + 8}, {}, CELL), [](float x, float y) { return V3{x, y, REAR}; }, {0, 0, 1}, 2.1f));
        for (float x : {WEST, EAST})
            stone(wall("gable", cut({REAR, FLOOR - 2, FRONT, 372}, {}, CELL), [x](float z, float y) { return V3{x, std::min(y, under(z) + 4), z}; }, {x < 0 ? 1.f : -1.f, 0, 0}, 2.1f, x > 0));
        // The thatch: bundles, laid from the ridge down.
        for (float s : {1.f, -1.f}) {
            const float to = s > 0 ? FRONT : REAR, len = std::fabs(to - RIDGE);
            const V3 n = unit({0, -1, -0.61f * s});
            Patch& p = sheet("thatch", int((EAST - WEST) / 9), int(len / 9), [=](int i, int j) {
                const float x = WEST + (EAST - WEST) * float(i) / float(int((EAST - WEST) / 9)), d = len * float(j) / float(int(len / 9)), z = RIDGE + d * s;
                return V3{x, under(z), z} + n * (1.6f * std::sin(x * 0.11f + 1.3f * std::sin(d * 0.03f)) + 1.2f * std::sin(x * 0.27f + d * 0.05f));
            }, {0, 2000, RIDGE}, 1.7f);
            made(p, kReed, true, false).relief = 2.4f;
        }
        // The windows, set back in the wall, and their timbers; through them the farm, as the pictures from before the house have it.
        for (const Box2& w : wins) {
            const V3 c[4] = {{w.a0, w.b0, 0}, {w.a0, w.b1, 0}, {w.a1, w.b1, 0}, {w.a1, w.b0, 0}};
            for (size_t i = 0; i < 4; i++) {
                const V3 a = c[i], b = c[(i + 1) % 4];
                Patch& s = sheet("window reveal", std::max(1, int(length(b - a) / 6)), 4, [&](int k, int j) { V3 q = mix(a, b, float(k) / float(std::max(1, int(length(b - a) / 6)))); q.z = FRONT + (OUTER - FRONT) * float(j) / 4; return q; },
                                 {a.x * 2 - (w.a0 + w.a1) / 2 + (b.x - a.x), a.y * 2 - (w.b0 + w.b1) / 2 + (b.y - a.y), FRONT}, 2);
                made(s, kDryStone, true);
            }
            r.windows.push_back({w.a0 + 2, w.a1 - 2, w.b0 + 2, w.b1 - 2});
            const float m = (w.a0 + w.a1) / 2;
            stick("lintel", {m - 78, 55.5f, FRONT - 7}, {m + 78, 55.5f, FRONT - 7}, {0, 1, 0}, 23, 18);
            stick("sill", {m - 80, -49, FRONT - 11}, {m + 78, -49, FRONT - 11}, {0, 1, 0}, 25, 26);
        }
        const float FAR_ = 1300;
        for (int k = -2; k <= 2; k++) {
            const float a = (45 * float(k) + 0.65f) * PI / 180, h = FAR_ * std::tan(PI / 8);
            const V3 o{60, 0, -786}, d{std::sin(a), 0, std::cos(a)}, s{std::cos(a), 0, -std::sin(a)};
            Patch& p = flat("outside", {o + d * FAR_ - s * h + V3{0, 1100, 0}, o + d * FAR_ + s * h + V3{0, 1100, 0}, o + d * FAR_ + s * h + V3{0, -800, 0}, o + d * FAR_ - s * h + V3{0, -800, 0}}, 0.45f);
            for (Vertex& v : p.v) v.n = d * -1;
            p.material = kSky, p.one = p.solid = true;
        }
    }
    void frame() {
        for (float x : POST) {
            for (float z : {NEAR_FRONT, NEAR_REAR}) {
                stick("post", {x, FLOOR - 3, z}, {x, under(z) + 2, z}, {1, 0, 0}, 33, 36, 2.6f, 2.5f);
                r.blocks.push_back({x, z, 0, 0, 20});
                const float in = z == NEAR_FRONT ? -1.f : 1.f;
                stick("brace", {x, 46, z + in * 10}, {x, 142, z + in * 112}, {1, 0, 0}, 22, 25);                   // to the tie
                for (float s : {-1.f, 1.f}) {                                                                        // and along the wall
                    if ((x < -400 && s < 0) || (x > 900 && s > 0)) continue;
                    if (z == NEAR_FRONT && ((x == POST[2] && s > 0) || (x == POST[3] && s < 0))) { stick("brace", {x + s * 9, 58, z}, {x + s * 78, 140, z}, {0, 0, 1}, 20, 24); continue; }
                    stick("brace", {x + s * 9, 58, z}, {x + s * 88, 146, z}, {0, 0, 1}, 20, 25);
                }
                stick("rafter", {x, under(z) - 9, z}, {x, under(RIDGE) - 13, RIDGE}, {1, 0, 0}, 22, 24, 1.8f);
            }
            stick("tie", {x, 144.5f, NEAR_FRONT - 15}, {x, 144.5f, NEAR_REAR + 15}, {0, 1, 0}, 24, 27, 2.2f);
        }
    }
    void door() {
        Patch& p = wall("door", cut({-61, FLOOR, 95, 44}, {}, 5), [](float x, float y) { return V3{x, y, FRONT - 11}; }, {0, 0, -1}, 3.2f, true);
        made(p, kNone).relief = 1.5f, p.solid = true;
        for (float x : {-61.f, 95.f}) {
            Patch& e = flat("door edge", {{x, 44, FRONT - 11}, {x, 44, FRONT}, {x, FLOOR, FRONT}, {x, FLOOR, FRONT - 11}}, 2);
            solid(e, {17, 0, FRONT}), made(e, kTimber, true);
        }
        for (float y : {19.f, -98.f}) stick("door rail", {-66, y, FRONT - 13}, {97, y, FRONT - 13}, {0, 1, 0}, 16, 6, 3);
        stick("door rail", {-68, -46, FRONT - 13}, {3, -46, FRONT - 13}, {0, 1, 0}, 14, 6, 3);
        stick("door brace", {-22, -44, FRONT - 12}, {54, 14, FRONT - 12}, {0, 0, 1}, 5, 11, 3);
        stick("door brace", {-32, -58, FRONT - 12}, {24, -92, FRONT - 12}, {0, 0, 1}, 5, 11, 3);
        stick("door latch", {52, -45, FRONT - 16}, {146, -38, FRONT - 16}, {0, 1, 0}, 8, 5, 3, 1.5f);
        stick("latch hook", {133, -58, FRONT - 12}, {133, -33, FRONT - 12}, {1, 0, 0}, 11, 16, 3, 1.5f);
        stick("door lintel", {-85, 55, FRONT - 10}, {121, 55, FRONT - 10}, {0, 1, 0}, 27, 24, 2.8f);
        // Over it a cow's skull.
        const float K[][3] = {{106, 5, 4}, {103, 15, 9}, {97, 23, 12}, {90, 26, 13}, {84, 25, 13}, {78, 20, 13}, {71, 14.5f, 12}, {64, 11, 11}, {57, 8, 9}, {51, 4.5f, 6}, {49, 2, 3}};   // height, half its width, how far out
        const V3 c{15, 0, FRONT - 22};
        Patch& s = rings("skull", 11, 28, [&](int j, int i) {
            const float t = 2 * PI * float(i % 28) / 28, *k = K[j], brow = 1 + 0.16f * std::sin(t * 3 + PI / 2) * (j > 1 && j < 7);
            return c + V3{std::sin(t) * k[1] * (i % 28 == 14 && j > 6 ? 0.6f : 1.f), k[0], -std::cos(t) * k[2] * brow};
        }, 4);
        for (Vertex& v : s.v) if (dot(v.n, v.p - V3{c.x, 80, c.z}) < 0) v.n = v.n * -1;
        s.solid = true;
        for (float a : {-1.f, 1.f}) {
            Patch& h = of(horn, "skull horn", kBark);
            shade = 1;
            pole(h, {c + V3{a * 20, 90, 0}, c + V3{a * 32, 88, -2}, c + V3{a * 44, 82, -4}, c + V3{a * 54, 75, -6}, c + V3{a * 61, 66, -7}, c + V3{a * 62, 58, -8}, c + V3{a * 58, 51, -8}, c + V3{a * 55, 47, -8}}, {6.5f, 6.2f, 5.6f, 4.8f, 3.8f, 2.6f, 1.4f, 0.3f}, 14);
        }
        // Beside it hangs a saw.
        Patch& w = add("saw", 4);
        const float top = 26, foot = -115, x0 = 178, x1 = 195, z = FRONT - 22;
        constexpr int TEETH = 30;
        for (int i = 0; i <= TEETH * 2; i++) {
            const float t = float(i) / (TEETH * 2), y = top + (foot - top) * t, x = x0 + (i % 2 ? 0.f : 2.6f) - 2 * t;
            for (float q : {x, x1 - 2 * t}) w.v.push_back({{q, y + (q > 185 ? 6 * t : 0), z}, {0, 0, -1}, q - x0 + 4, top - y});
            const uint32_t k = uint32_t(i * 2);
            if (i) w.tri.insert(w.tri.end(), {k - 2, k - 1, k + 1, k - 2, k + 1, k});
        }
        w.w = x1 - x0 + 4, w.h = top - foot, w.solid = w.one = true;
        stick("saw handle", {157, 24, z}, {184, 23, z}, {0, 1, 0}, 6, 3, 3, 1, kNone);
    }
    // The hearth: a flue that widens downwards to a broad, round-cornered hood of stone, open in an arch.
    void hearth() {
        const float P[][4] = {{380, 432, 571, 5}, {97, 434, 569, 6}, {66, 437, 575, 8}, {42, 435, 580, 12}, {18, 418, 597, 20}, {2, 402, 607, 30}, {-14, 385, 617, 42}, {-32, 369, 628, 52}, {-50, 361, 640, 58}, {-90, 358, 648, 60}, {FLOOR - 2, 358, 654, 60}};
        const float FACE = -1292;
        std::vector<std::vector<V3>> at;
        for (const auto& q : P) {
            std::vector<V3> o = {{q[2], q[0], FRONT}};
            const float rx = q[3], rz = std::min(q[3], 56.f);
            for (int i = 0; i <= 8; i++) { const float t = PI / 2 * float(i) / 8; o.push_back({q[2] - rx * (1 - std::cos(t)), q[0], FACE + rz * (1 - std::sin(t))}); }
            for (int i = 8; i >= 0; i--) { const float t = PI / 2 * float(i) / 8; o.push_back({q[1] + rx * (1 - std::cos(t)), q[0], FACE + rz * (1 - std::sin(t))}); }
            o.push_back({q[1], q[0], FRONT});
            at.push_back(o);
        }
        Patch& p = hung("chimney", at, 4, 2.4f);
        solid(p, {500, 0, -1200});
        stone(p, 3.5f);
        // The arch: a point's way out of it, or none.
        const float mx = 507, half = 83, spring = -72, rise = 42;
        auto rim = [&](float x, float y) {   // how far out: 1 on the edge
            const float a = (x - mx) / half, b = y > spring ? (y - spring) / rise : 0;
            return std::sqrt(std::pow(std::fabs(a), 2.6f) + std::pow(b, 2.6f));
        };
        std::vector<uint32_t> keep;
        for (size_t t = 0; t + 2 < p.tri.size(); t += 3) {
            int in = 0;
            for (size_t k = 0; k < 3; k++) { const V3 q = p.v[p.tri[t + k]].p; in += q.z < -1270 && rim(q.x, q.y) < 1; }
            if (in < 3) keep.insert(keep.end(), p.tri.begin() + long(t), p.tri.begin() + long(t) + 3);
        }
        p.tri = keep;
        std::vector<uint8_t> done(p.v.size(), 0);
        for (uint32_t k : keep) {
            Vertex& q = p.v[k];
            if (done[k] || q.p.z >= -1270 || rim(q.p.x, q.p.y) >= 1) continue;
            done[k] = 1;
            float a = 1, b = 60;   // out from the arch's middle, until it is on its edge
            const float cx = q.p.y > spring ? mx : q.p.x + (q.p.x < mx ? 1.f : -1.f), cy = q.p.y > spring ? spring : q.p.y;
            for (int n = 0; n < 30; n++) { const float m = (a + b) / 2; (rim(cx + (q.p.x - cx) * m, cy + (q.p.y - cy) * m) < 1 ? a : b) = m; }
            const V3 to{cx + (q.p.x - cx) * a, cy + (q.p.y - cy) * a, q.p.z};
            q.u += q.p.x - to.x, q.v += q.p.y - to.y, q.p = to;   // (u runs the other way: from right to left)
        }
        std::vector<V3> arch = {{mx - half, FLOOR, FACE}, {mx - half, -104, FACE}};
        for (int i = 0; i <= 24; i++) {
            const float t = PI * float(i) / 24, c = std::cos(t), s = std::sin(t);
            arch.push_back({mx - half * std::copysign(std::pow(std::fabs(c), 2 / 2.6f), c), spring + rise * std::pow(std::max(s, 0.f), 2 / 2.6f), FACE});
        }
        arch.push_back({mx + half, -104, FACE}), arch.push_back({mx + half, FLOOR, FACE});
        Patch& in = sheet("hearth inside", int(arch.size()) - 1, 12, [&](int i, int j) { V3 q = arch[size_t(i)]; q.z = FACE + 0.5f + (FRONT - FACE) * float(j) / 12; return q; }, {mx, -400, -1240}, 2.2f);
        for (Vertex& v : in.v) if (dot(v.n, V3{mx, -90, v.p.z} - v.p) < 0) v.n = v.n * -1;
        made(in, kDryStone, true);
        stone(wall("hearth back", cut({mx - half - 2, FLOOR, mx + half + 2, spring + rise + 3}, {}, 5), [](float x, float y) { return V3{x, y, FRONT - 3}; }, {0, 0, -1}, 2.4f, true));
        Patch& f = wall("hearth floor", cut({mx - half, FACE + 2, mx + half, FRONT}, {}, 6), [](float x, float z) { return V3{x, FLOOR + 6, z}; }, {0, 1, 0}, 2);
        stone(f, 2);
        Patch& e = wall("hearth step", cut({mx - half, FLOOR, mx + half, FLOOR + 6}, {}), [=](float x, float y) { return V3{x, y, FACE + 2}; }, {0, 0, -1}, 2, true);
        stone(e, 0);
        r.hearth = {mx, 0, -1243}, r.hearthOut = -36;
        for (int i = 0; i < 5; i++) {   // some wood in it
            Patch& l = of(logSide, "hearth log", kBark);
            shade = 0.5f;
            const float a = -0.5f + 0.27f * float(i), y = FLOOR + 12 + (i % 2 ? 9.f : 0.f);
            const V3 c{mx - 10 + 6 * float(i), y, -1243}, d = V3{std::cos(a), 0.08f * float(i % 3 - 1), std::sin(a)} * 32;
            pole(l, {c - d, c, c + d}, {6.5f, 7, 6}, 14, 0, 0, true);
        }
        r.blocks.push_back({358, -1285, 654, FRONT, 0});
    }
    void barrel(const std::string& name, V3 c, float k, float tall) {
        turned(name, c, {{0.1f, tall * 0.55f}, {23 * k, tall * 0.55f}, {24.5f * k, tall * 0.9f}, {25 * k, tall - 0.8f}, {27 * k, tall}, {28.5f * k, tall - 0.8f}, {31.5f * k, tall * 0.75f}, {33 * k, tall * 0.5f}, {32 * k, tall * 0.25f}, {29 * k, 0}}, 80, 2.8f).around = true;
        for (float h : {0.5f, 0.06f}) turned(name + " hoop", c + V3{0, tall * h, 0}, {{(h > 0.4f ? 33.f : 30.3f) * k, 4}, {(h > 0.4f ? 34.f : 31.3f) * k, 3.4f}, {(h > 0.4f ? 34.f : 31.f) * k, 0.6f}, {(h > 0.4f ? 33.f : 29.8f) * k, 0}}, 80, 2.8f).around = true;
        r.blocks.push_back({c.x, c.z, 0, 0, 33 * k});
    }
    // A flat thing on any four corners, `thick` down from them.
    void board(const std::string& name, const std::array<V3, 4>& c, float thick, float detail, Stuff stuff) {
        const V3 mid = (c[0] + c[1] + c[2] + c[3]) * 0.25f - V3{0, thick / 2, 0}, d{0, thick, 0};
        for (int k = 0; k < 6; k++) {
            const V3 a = c[size_t(k % 4)], b = c[size_t((k + 1) % 4)];
            Patch& p = k == 4 ? flat(name + " top", {c[0], c[1], c[2], c[3]}, detail) : k == 5 ? flat(name + " under", {c[3] - d, c[2] - d, c[1] - d, c[0] - d}, detail / 2) : flat(name + " edge", {a, b, b - d, a - d}, detail);
            solid(p, mid), made(p, stuff, stuff != kNone);
        }
    }
    void things() {
        {   // the bin under the window, with a sloping lid
            const float x0 = -438, x1 = -214, z0 = -1293, z1 = -1204;
            for (int k = 0; k < 4; k++) {
                const V3 c[4] = {{x0, 0, z0}, {x1, 0, z0}, {x1, 0, z1}, {x0, 0, z1}}, a = c[k], b = c[(k + 1) % 4];
                auto top = [&](V3 q) { q.y = q.z == z0 ? -91.f : -71.f; return q; };
                auto low = [&](V3 q) { q.y = FLOOR - 1; return q; };
                solid(flat("bin side", {top(a), top(b), low(b), low(a)}, 3), {(x0 + x1) / 2, -110, (z0 + z1) / 2});
            }
            board("bin lid", {V3{x0 - 5, -88, z0 - 4}, V3{x0 - 5, -67, z1 + 6}, V3{x1 + 4, -67, z1 + 6}, V3{x1 + 4, -88, z0 - 4}}, 4.5f, 3, kNone);
            r.blocks.push_back({x0, z0, x1, FRONT, 0});
        }
        barrel("barrel", {-333, FLOOR, -1381}, 1, 53);
        barrel("tub", {582, FLOOR, -1383}, 1.5f, 75);
        {   // the chest
            const V3 a{493, FLOOR, -1811}, u = unit({124, 0, 73}), w = unit({73, 0, -124});
            const float L = 145, D = 84, H = 44, ARC = 14;
            block("chest", {a, a + u * L, a + u * L + w * D, a + w * D}, FLOOR - 1, FLOOR + H, 3.2f, kNone, 0.8f, false, false);
            r.patches.back().around = true;
            const V3 mid = a + u * (L / 2) + w * (D / 2) + V3{0, H, 0};
            auto arc = [&](float t, float far) { return a + u * far + w * (D / 2 - (D / 2 + 1) * std::cos(t)) + V3{0, H + ARC * std::sin(t), 0}; };
            sheet("chest lid", 8, 28, [&](int i, int j) { return arc(PI * float(j) / 28, -1 + (L + 2) * float(i) / 8); }, mid, 3.2f).fold = true;
            for (float e : {-1.f, L + 1}) {
                std::vector<V3> c;
                for (int j = 0; j <= 20; j++) c.push_back(arc(PI * float(j) / 20, e));
                solid(flat("chest end", c, 3.2f), mid);   // (no view shows them)
            }
            for (float t : {0.2f, 0.5f, 0.8f}) { const V3 c = a + u * (L * t) + w * (D / 2); r.blocks.push_back({c.x, c.z, 0, 0, 44}); }
        }
        {   // the bed: along from the pillow's end, across away from the room
            const V3 o{770, 0, -1466}, u = unit({-66, 0, -290}), w = unit({290, 0, -66});
            const float L = 297, W = 128;
            auto at = [&](float along, float across, float y) { return o + u * along + w * across + V3{0, y, 0}; };
            for (float l : {12.f, L - 14}) for (float c : {12.f, W - 12}) stick("bed leg", at(l, c, FLOOR - 1), at(l, c, -100), u, 14, 14, 2);
            block("bed frame", {at(4, 4, 0), at(L - 4, 4, 0), at(L - 4, W - 4, 0), at(4, W - 4, 0)}, -112, -98, 2, kTimber, 2);
            // Pillow and cover are cushions: a rounded cut, that closes at both ends.
            auto cushion = [&](const std::string& name, float l0, float l1, float c0, float c1, float low, float high, float full) {
                sheet(name, 36, 40, [&, l0, l1, c0, c1, low, high, full](int i, int j) {
                    const float s = -1 + 2 * float(i) / 36, t = PI * (-0.12f + 1.24f * float(j) / 40);
                    const float e = std::pow(std::max(0.f, 1 - std::pow(std::fabs(s), full)), 1 / full), C = std::cos(t), S = std::sin(t);
                    const float x = std::copysign(std::pow(std::fabs(C), 0.55f), C), y = std::copysign(std::pow(std::fabs(S), 0.7f), S);
                    const float k = 0.90f + 0.10f * e;
                    return at((l0 + l1) / 2 + (l1 - l0) / 2 * s, (c0 + c1) / 2 - (c1 - c0) / 2 * x * k, low + (high - low) * std::max(y, -0.35f) * (0.25f + 0.75f * e));
                }, at((l0 + l1) / 2, (c0 + c1) / 2, low), 2.2f).fold = true;
                made(r.patches.back(), kCloth, true);
            };
            cushion("pillow", -2, 80, 2, W - 2, -101, -80, 3);
            cushion("cover", 34, L + 3, -5, W + 3, -106, -75, 7);
            for (float t : {0.1f, 0.3f, 0.5f, 0.7f, 0.9f}) { const V3 c = at(L * t, W / 2, 0); r.blocks.push_back({c.x, c.z, 0, 0, W / 2}); }
        }
        {   // the stand
            const V3 c{752, 0, -1368};
            stick("stand", c + V3{0, FLOOR + 5, 0}, c + V3{0, 44, 0}, {1, 0, 0.6f}, 10, 10, 2.6f);
            stick("stand arm", {707, 14, -1346}, {801, 14, -1392}, {0, 1, 0}, 10, 8, 2.6f);
            for (int k = 0; k < 4; k++) {
                const float a = 0.35f + PI / 2 * float(k);
                stick("stand foot", c + V3{std::cos(a) * 3, -98, std::sin(a) * 3}, c + V3{std::cos(a) * 58, FLOOR + 3, std::sin(a) * 58}, {0, 1, 0}, 9, 8, 2.4f);
            }
            r.blocks.push_back({c.x, c.z, 0, 0, 30});
        }
        {   // the stool
            const V3 c{360, 0, -1371};
            turned("stool", c + V3{0, -95, 0}, {{0.1f, 11}, {24, 11}, {33, 10}, {36.5f, 6.5f}, {36, 3}, {31, 0}, {0.1f, 0}}, 56, 3);
            made(r.patches.back(), kTimber, true);
            const V3 d[4] = {{1, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 0, -1}};
            for (const V3& q : d) stick("stool leg", c + q * 19 + V3{0, -94, 0}, c + q * 30 + V3{0, FLOOR - 1, 0}, cross(q, {0, 1, 0}), 9, 9, 2.6f);
            stick("stool rung", c + V3{24, -114, 0}, c + V3{-24, -114, 0}, {0, 1, 0}, 6, 5, 2.4f), stick("stool rung", c + V3{0, -110, 24}, c + V3{0, -110, -24}, {0, 1, 0}, 6, 5, 2.4f);
            r.blocks.push_back({c.x, c.z, 0, 0, 32});
        }
        {   // the table and the bench
            const V3 c{-369, 0, -1778}, e = unit({47, 0, 68}), l = unit({123, 0, -89});
            block("table", {c - e * 71 - l * 113, c + e * 71 - l * 113, c + e * 71 + l * 113, c - e * 71 + l * 113}, -73, -65, 2.6f, kTimber, 1.5f);
            for (float a : {-1.f, 1.f}) for (float b : {-1.f, 1.f}) { const V3 q = c + e * (41 * a) + l * (77 * b); stick("table leg", q + V3{0, FLOOR - 1, 0}, q + V3{0, -72, 0}, e, 15, 13, 2.4f); }
            for (float t : {-70.f, -25.f, 25.f, 70.f}) r.blocks.push_back({(c + l * t).x, (c + l * t).z, 0, 0, 66});
            const V3 m{-421, 0, -1568}, a = unit({74, 0, 179}), b = unit({-179, 0, 74});
            block("bench", {m - a * 98 - b * 15, m + a * 98 - b * 15, m + a * 98 + b * 15, m - a * 98 + b * 15}, -99, -92, 2.6f, kTimber, 1.5f);
            for (float t : {-80.f, 80.f}) stick("bench leg", m + a * t + V3{0, FLOOR - 1, 0}, m + a * t + V3{0, -98, 0}, b, 25, 12, 2.4f);
            stick("bench rail", m - a * 86 + V3{0, -112, 0}, m + a * 90 + V3{0, -112, 0}, {0, 1, 0}, 9, 7, 2.4f);
            for (float t : {-75.f, -45.f, -15.f, 15.f, 45.f, 75.f}) r.blocks.push_back({(m + a * t).x, (m + a * t).z, 0, 0, 16});
        }
        // What hangs on the wall in the west: cloth, so not quite flat.
        Patch& t = sheet("tapestry", 40, 24, [](int i, int j) {
            const float a = float(i) / 40, b = float(j) / 24;
            return V3{WEST + 5 + 1.8f * b * std::sin(a * 19 + b), 136 - 168 * b - 1.5f * std::sin(PI * a), -1634 + 166 * a - 2 * b * (0.5f - a)};
        }, {WEST - 300, 50, -1550}, 4);
        t.stuff = kNone;
        // The wood for the winter, against the hearth.
        dice = 33, shade = 0.62f;
        auto top = [](float x) { return std::min(-34 + 5 * std::sin(x * 0.07f), FLOOR + 12 + (x - 158) * 0.86f); };
        pile(158, 364, FLOOR, top, -1238, FRONT - 2, {13, 18}, {6, 9.5f}, 0.5f, logSide, logEnd, kBark);
        r.blocks.push_back({166, -1240, 366, FRONT, 0});
    }

    // A surface as the view shows it that the piece was cut from: at_ gives the place, and where that is on the piece.
    void shown(int like, const std::string& name, int n, int m, const std::function<V3(float, float, Flat&)>& at_, V3 mid) {
        Flat on;
        sheet(name, n, m, [&](int i, int j) { return at_(float(i) / float(n), float(j) / float(m), on); }, mid, 1);
        Patch& p = r.patches.back();
        const Patch& q = r.patches[size_t(like)];
        p.like = like, p.material = kBark, p.w = p.h = 0, p.loose = true;       // (the views were taken without it)
        for (int j = 0; j <= m; j++)
            for (int i = 0; i <= n; i++) {
                at_(float(i) / float(n), float(j) / float(m), on);
                Vertex& v = p.v[size_t(j * (n + 1) + i)];
                v.u = std::clamp(on[0], 0.f, q.w), v.v = std::clamp(on[1], 0.f, q.h);
            }
    }
    // The shield over the hearth, bent a little; its left and right edge at each of these rows of view 122.
    void shield() {
        const float ROWS[][3] = {{3, 154.5f, 232}, {12, 153.2f, 233.2f}, {22, 152.8f, 233.4f}, {34, 153.4f, 232.8f}, {42, 154.8f, 232}, {50, 156.8f, 230.4f}, {58, 159.6f, 227.4f}, {66, 163.4f, 223.2f}, {74, 168.4f, 218}, {82, 176.4f, 210}, {90, 186.6f, 200.6f}, {96, 193, 195}};
        const int like = piece("shield piece", 122, {152, 2, 234, 2, 234, 97, 152, 97}, 99, 96, 7);
        r.patches[size_t(like)].object = 1;
        shown(like, "shield", 48, 64, [&](float a, float b, Flat& on) {
            const float y = 3 + 93 * b;
            size_t k = 0;
            while (k + 2 < std::size(ROWS) && y > ROWS[k + 1][0]) k++;
            const float t = (y - ROWS[k][0]) / (ROWS[k + 1][0] - ROWS[k][0]), l = ROWS[k][1] + (ROWS[k + 1][1] - ROWS[k][1]) * t, h = ROWS[k][2] + (ROWS[k + 1][2] - ROWS[k][2]) * t;
            const float x = l + (h - l) * a, s = 2 * a - 1, top = 7 * s * s * (1 - b) * (1 - b), edge = std::min({a, 1 - a, b, 1 - b}) * 30;
            on = {(x - 152) / 82 * 99, (y + top - 2) / 95 * 96};
            return V3{457.6f + (x - 152) * 1.214f, 92 - (y + top - 2) * 1.011f, -1290.5f - (edge < 1 ? 2.4f * std::sqrt(edge * (2 - edge)) : 2.4f) - 9 * (1 - s * s) * std::sin(PI * (0.12f + 0.80f * b))};
        }, {507, 45, -1200});
    }
    // The armour on the stand: leather for chest and shoulders, as view 123 has its left and right edge; behind as before.
    void armour() {
        const float ROWS[][3] = {{75.5f, 178, 211}, {77, 166, 218}, {80, 160, 222}, {85, 158.5f, 224}, {93, 160, 224.3f}, {101, 162, 223}, {105, 165.5f, 221.5f}, {109, 169.5f, 218}, {113, 172.6f, 213}, {121, 176.6f, 209.4f}, {129, 180.6f, 205.6f}, {137, 184, 203}, {140.5f, 186.5f, 200.5f}};
        const int like = piece("armour piece", 123, {158, 74, 225, 74, 225, 141, 158, 141}, 100, 83, 7);
        r.patches[size_t(like)].object = 4;
        const V3 c{752, 0, -1368}, to = unit(V3{464, 0, -1580} - c), side{to.z, 0, -to.x};        // (side: to the right, as one looks at it from there)
        shown(like, "leather armour", 96, 72, [&](float a, float b, Flat& on) {
            const float y = 75.5f + 65 * b, t0 = 2 * PI * a;
            size_t k = 0;
            while (k + 2 < std::size(ROWS) && y > ROWS[k + 1][0]) k++;
            float t = (y - ROWS[k][0]) / (ROWS[k + 1][0] - ROWS[k][0]);
            t = std::clamp(t, 0.f, 1.f);
            const float l = ROWS[k][1] + (ROWS[k + 1][1] - ROWS[k][1]) * t, h = ROWS[k][2] + (ROWS[k + 1][2] - ROWS[k][2]) * t;
            const float mid = (l + h) / 2, half = (h - l) / 2, x = mid + half * std::cos(t0) * 0.985f, in = b < 0.06f ? std::sqrt(b / 0.06f * (2 - b / 0.06f)) : 1;
            const float deep = half * 1.47f * (0.44f + 0.26f * b) * (0.35f + 0.65f * in) * (1 + 0.10f * std::sin(PI * b) * std::fabs(std::cos(t0 * 2)));       // (its chest is fuller on both sides)
            const float d = std::sin(t0) * deep;
            on = {(x - 158) / 67 * 100, (y - 74) / 67 * 83 + 0.5f};
            const V3 s = side * ((x - 192) * -1.47f);
            return c + s + to * (d + 2) + V3{0, 25 - (y - 73) * 1.25f, 0};
        }, {752, 0, -1368});
    }
};
}  // namespace

Room cabin() {
    Cabin m;
    Room& r = m.r;
    r.x0 = WEST, r.x1 = EAST, r.z0 = REAR, r.z1 = FRONT, r.floor = FLOOR, r.high = 372, r.eye = 136.3f;
    r.lens = {235.75f, 282.9f, 160, 93, 0.65f * PI / 180};
    r.uses = [](V3 p, int facing) {
        if (p.x > -100 && p.x < 600 && p.z < -1300 && p.z > -1800) return 1;
        return std::fabs(p.x - 60) < 2 && std::fabs(p.z + 786) < 2 && (facing <= 2 || facing >= 6) ? 2 : 0;   // (what is before the windows)
    };
    r.windowsAhead = true;
    r.start = {100, 0, -1420}, r.startYaw = 250, r.startPitch = -3;
    r.round = {{20, 0, -1260}, {-60, 0, -1450}, {-180, 0, -1350}, {-200, 0, -1650}, {-120, 0, -1840}, {380, 0, -1840}, {620, 0, -1600}, {660, 0, -1420}, {480, 0, -1500}, {250, 0, -1300}, {20, 0, -1260}};
    r.doors = {{-46, FRONT - 60, 86, FRONT, {0, 0, 1}, "farm", OUTER + 70}};

    m.horn = m.piece("horn", 114, {124, 36, 143, 22.5f, 145, 29.5f, 130, 37}, 44, 11, 4);
    m.logEnd = m.piece("log end", 122, {46, 146, 71, 146, 71, 171, 46, 171}, 24, 24, 4);
    m.logSide = m.piece("log side", 114, {282, 161, 303, 173.5f, 300, 184, 278, 167}, 60, 24, 3);
    // Where the views show the thatch well, for the rest of it.
    for (int k = 0; k < 2; k++) {
        const int n = k ? m.piece("thatch piece", 120, {73.1f, 7.5f, 60.2f, 14.6f, 76.3f, 30.2f, 90, 24.8f}, 80, 56, 1.7f)
                        : m.piece("thatch piece", 120, {96.2f, 7.3f, 82.2f, 14.1f, 96.2f, 28.5f, 110.6f, 23.3f}, 70, 48, 1.7f);
        Maker::made(r.patches[size_t(n)], kReed, false, false);
    }
    m.shell();
    m.frame();
    m.door();
    m.hearth();
    m.things();
    {   // The rope: three loops of it over a peg in the post by the door, and its end hanging down before them.
        const int cord = m.piece("rope", 113, {239.2f, 71, 241.6f, 117, 242.6f, 117, 240.2f, 71}, 46, 4, 5);
        r.patches[size_t(cord)].object = 3;
        Patch& p = m.of(cord, "rope", kBark);
        std::vector<V3> pts;
        const float low[3] = {-20, -33.5f, -25}, wide[3] = {19.5f, 23.5f, 21.5f}, front = NEAR_FRONT - 18;
        const V3 peg{-165, 31, front};
        for (int i = 0; i <= 108; i++) {
            const int n = std::min(2, i / 36);
            const float a = 2 * PI * float(i) / 36, h = (peg.y - low[n]) / 2, s = std::sin(a), c = std::cos(a);
            pts.push_back({peg.x + 2 * float(n - 1) * c - s * wide[n] * (0.9f - 0.1f * c), peg.y - h + h * c, front - 2.2f - 1.7f * float(n) - 1.2f * std::max(0.f, c)});
        }
        for (int i = 1; i <= 16; i++) { const float t = float(i) / 16; pts.push_back({peg.x + 2 + 13 * t * (1.4f - 0.4f * t), peg.y - 69 * t, front - 6.8f}); }
        m.pole(p, pts, std::vector<float>(pts.size(), 1.35f), 8);
        m.stick("peg", peg + V3{0, -3.4f, 4}, peg + V3{0, -2.2f, -12}, {1, 0, 0}, 3.6f, 3.6f, 3, 1.4f);
        r.things = {{3, "rope", {-163, 0, front}}};
    }
    m.shield();
    m.armour();
    r.things.push_back({1, "shield", {507, 0, -1292}}), r.things.push_back({4, "leather armour", {752, 0, -1368}});
    for (Patch& p : r.patches) if (p.from == 0) p.solid = true;
    return std::move(m.r);
}
