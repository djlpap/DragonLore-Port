// The farm (CAB1.KFG), where the game begins, measured from its 176 views out of doors: 22 spots, eight ways to look
// from each. What stands on the ground is where the lines of sight from two or more spots cross; the trees and plants
// grow here anew, on the places where the pictures have them. The eye is 136.3 above the ground.
#include "outdoor.h"

namespace {
constexpr float GROUND = -136.3f, WATER = -141;
constexpr float WEST = -545, EAST = 1010, FRONT = -1165, REAR = -1970, RIDGE = -1560;   // the house's walls
constexpr float X0 = -3700, X1 = 4000, Z0 = -3150, Z1 = 2500;   // the ground near by
const V3 MIDDLE{200, 0, -1100};

// The pond's shore, and the posts of the fence from the gate round to it again.
const std::vector<Flat> SHORE = {{1150, -850}, {1200, -600}, {1330, -300}, {1550, -20}, {1900, 10}, {2250, -60}, {2550, -300}, {2800, -500}, {3000, -780}, {3100, -1100},
                                 {3000, -1400}, {2700, -1500}, {2600, -1400}, {2600, -1200}, {2550, -1050}, {2300, -960}, {1900, -1000}, {1650, -1130}, {1400, -1080}, {1200, -950}};
const std::vector<Flat> POSTS = {{375, 392}, {701, 403}, {1199, 392}, {1684, 400}, {2170, 280}, {2654, 182}, {2989, -199}, {3313, -562}, {3312, -1071}, {3312, -1560}, {2927, -1889},
                                 {2559, -2208}, {2075, -2430}, {1590, -2640}, {1102, -2600}, {617, -2660}, {125, -2650}, {-380, -2650}, {-850, -2640}, {-1360, -2640}, {-1845, -2420},
                                 {-2329, -2195}, {-2693, -1872}, {-3076, -1545}, {-3081, -1056}, {-3085, -545}, {-2762, -182}, {-2420, 194}, {-1955, 290}, {-1460, 400}, {-970, 400}, {-440, 400}, {-105, 392}};

bool onPath(float x, float z, float more) {
    const float t = (z + 1160) / 1580;   // 0 at the door, 1 at the gate
    return t > -0.02f && t < 1.05f && x > -75 + 40 * t - more && x < 95 + 145 * t + more;
}

// Outside the gate the way parts: to the left to the road where the cow strays, to the right to the kennel (CAB2.KFG has eight views from there).
const V3 FORK{135, 0, 814};
const std::vector<Flat> WAYS[2] = {{{120, 380}, {140, 700}, {60, 940}, {-95, 1100}, {-185, 1260}, {-310, 1472}, {-560, 1810}, {-950, 2130}, {-1850, 2480}}, {{140, 700}, {290, 880}, {480, 980}, {650, 1090}, {870, 1230}, {1350, 1520}, {2300, 1950}}};

struct Farm : Outdoor {
    int straw = 0, logEnd = 0, logSide = 0;

    // ---- the fence and its gate
    void fence() {
        dice = 99, shade = 0.56f;
        for (size_t i = 0; i < POSTS.size(); i++) {
            const Flat q = POSTS[i], n = POSTS[std::min(i + 1, POSTS.size() - 1)], b = POSTS[i ? i - 1 : 0];
            const V3 way = unit({n[0] - b[0], 0, n[1] - b[1]});
            const bool gate = !i || i + 1 == POSTS.size();
            const float g = ground(q[0], q[1]);
            if (!gate) {
                Patch& p = of(plank, "fence post", kBark);
                const V3 lean{roll(-3, 3), 0, roll(-3, 3)};
                bar(p, {q[0], g - 12, q[1]}, V3{q[0], roll(-12, -6), q[1]} + lean, way, 34, 31, 0.012f, 0.18f);
            }
            if (i + 1 == POSTS.size()) break;
            const V3 d = unit({n[0] - q[0], 0, n[1] - q[1]}), s{d.z, 0, -d.x};
            const float over0 = i ? 34.f : -8.f, over1 = i + 2 < POSTS.size() ? 34.f : -8.f, g1 = ground(n[0], n[1]);
            for (int k = 0; k < 3; k++) {   // three rails, on one side of the post and the other in turn
                Patch& p = of(plank, "fence rail", kBark);
                const float up = 103 - 37 * float(k), out = ((int(i) + k) % 2 ? 1.f : -1.f) * 6;
                bar(p, V3{q[0], g + up + roll(-3, 3), q[1]} - d * (over0 + roll(-4, 4)) + s * out, V3{n[0], g1 + up + roll(-3, 3), n[1]} + d * (over1 + roll(-4, 4)) + s * out, {0, 1, 0}, 21, 13, 0.02f, 0.3f);
            }
            line(q[0], q[1], n[0], n[1], 18);
            if (q[1] > 330 && n[1] > 330 && std::min(std::fabs(q[0] - 135), std::fabs(n[0] - 135)) < 700) {
                Patch& p = of(plank, "fence, for the views", kBark);   // what is behind it by the fork is seen from there: not through it
                p.ghost = true;
                bar(p, {q[0], g + 58, q[1]}, {n[0], g1 + 58, n[1]}, {0, 1, 0}, 116, 2);
            }
        }
        // The gate: two tall posts with a beam across, shorter ones beside them, and two wings.
        dice = 5;
        auto upright = [&](float x, float z, float top, float rad) {
            Patch& p = of(plank, "gate post", kBark);
            std::vector<V3> pts;
            std::vector<float> rs;
            for (int i = 0; i <= 14; i++) {
                const float t = float(i) / 14;
                pts.push_back({x + 2 * std::sin(t * 5 + x), GROUND - 14 + (top - GROUND + 14) * t, z}), rs.push_back(rad * (1.06f - 0.1f * t));
            }
            pole(p, pts, rs, 20, 0, 0, true);
        };
        for (float x : {-87.f, 357.f}) {
            upright(x, 389, 160, 17);
            const float in = x < 0 ? 1.f : -1.f;
            upright(x + in * 34, 398, 78, 12);
            Patch& p = of(plank, "gate brace", kBark);   // the fork at its top
            for (float s : {-1.f, 1.f}) pole(p, {{x, 118, 389}, {x + s * 14, 140, 389}, {x + s * 26, 168, 389}}, {8, 8, 7}, 10, 0, 0, true);
        }
        Patch& beam = of(plank, "gate beam", kBark);
        std::vector<V3> pts;
        std::vector<float> rs;
        for (int i = 0; i <= 24; i++) {
            const float t = float(i) / 24;
            pts.push_back({-165 + 600 * t, 176 + 3 * std::sin(t * 7), 389 + 2 * std::sin(t * 9)}), rs.push_back(14.5f - 1.5f * t);
        }
        pole(beam, pts, rs, 18, 0, 0, true);
        for (int k = 0; k < 4; k++) {   // closed, as the game's pictures have it, and open, as it stands here
            const int wing = k % 2;
            const float a = wing ? 142.f : -48.f, b = wing ? 318.f : 129.f;
            Patch& p = of(plank, "gate wing", kBark);
            p.ghost = k < 2, p.loose = k > 1;
            for (int k = 0; k < 6; k++) bar(p, {a, GROUND + 12 + 22 * float(k), 411}, {b, GROUND + 12 + 22 * float(k) + roll(-2, 2), 411}, {0, 1, 0}, 9, 6, 0.02f);
            bar(p, {wing ? 146.f : 125.f, GROUND + 3, 416}, {wing ? 146.f : 125.f, 4, 416}, {1, 0, 0}, 15, 9, 0.01f);
            bar(p, {wing ? 238.f : 28.f, GROUND + 3, 416}, {wing ? 238.f : 28.f, 44, 416}, {1, 0, 0}, 14, 9, 0.01f);
            if (k < 2) {   // (nothing between its bars either: what is behind them has other views, without bars in front)
                bar(p, {(a + b) / 2, GROUND, 411}, {(a + b) / 2, GROUND + 136, 411}, {1, 0, 0}, b - a + 12, 16);
                continue;
            }
            const float hinge = wing ? 321.f : -51.f, turn = wing ? 1.75f : -1.82f, C = std::cos(turn), S = std::sin(turn);
            for (Vertex& v : p.v) {
                const float x = v.p.x - hinge, z = v.p.z - 411;
                v.p.x = hinge + x * C + z * S, v.p.z = 411 - x * S + z * C;
                v.n = {v.n.x * C + v.n.z * S, v.n.y, -v.n.x * S + v.n.z * C};
            }
            const float far = wing ? -180.f : 180.f;
            line(hinge, 411, hinge + far * C, 411 - far * S, 14);
        }
    }

    // ---- the house
    static float roofAt(float z) { return 385 - std::fabs(z - RIDGE) * 0.61f; }   // its upper side
    void house() {
        const V3 mid{(WEST + EAST) / 2, 0, RIDGE};
        auto stone = [&](Patch& p) -> Patch& { solid(p, mid); made(p, kStone, true); p.robust = true, p.relief = 5; return p; };
        const Box2 door{-52, GROUND - 6, 91, 37}, wins[2] = {{-370, -34, -255, 41}, {780, -34, 906, 41}};
        const float cell = 7;
        stone(wall("house front", cut({WEST, GROUND - 6, EAST, roofAt(FRONT) - 12}, {door, wins[0], wins[1]}, cell), [](float x, float y) { return V3{x, y, FRONT}; }, {0, 0, 1}, 1.5f));
        stone(wall("house rear", cut({WEST, GROUND - 6, EAST, roofAt(REAR) - 12}, {}, 10), [](float x, float y) { return V3{x, y, REAR}; }, {0, 0, -1}, 1.1f));
        for (float x : {WEST, EAST})   // the gables go up under the roof (what of them is over it, it hides: they are cut off there)
            stone(wall("house gable", cut({REAR, GROUND - 6, FRONT, 372}, {}, cell), [x](float z, float y) { return V3{x, std::min(y, roofAt(z) - 9), z}; }, {x < 0 ? -1.f : 1.f, 0, 0}, 1.25f));
        // Door and windows, set back in the wall, and their timbers.
        auto hole = [&](const std::string& name, Box2 b, float deep) {
            const float z = FRONT - deep;
            Patch& back = flat(name, {{b.a1, b.b1, z}, {b.a0, b.b1, z}, {b.a0, b.b0, z}, {b.a1, b.b0, z}}, 2);
            for (Vertex& v : back.v) v.n = {0, 0, 1};
            back.solid = true, back.robust = true;
            const V3 c[4] = {{b.a0, b.b0, 0}, {b.a0, b.b1, 0}, {b.a1, b.b1, 0}, {b.a1, b.b0, 0}};
            for (int i = 0; i < 4; i++) {
                V3 p = c[i], q = c[(i + 1) % 4];
                Patch& s = flat(name + " reveal", {{p.x, p.y, FRONT + 1}, {q.x, q.y, FRONT + 1}, {q.x, q.y, z}, {p.x, p.y, z}}, 1.2f);
                solid(s, {p.x * 2 - (b.a0 + b.a1) / 2, p.y * 2 - (b.b0 + b.b1) / 2, z}), made(s, kStone, true);
            }
        };
        hole("door", door, 13), hole("window", wins[0], 18), hole("window", wins[1], 18);
        const V3 n{0, 0, 1};
        auto beam = [&](V3 a, V3 b, float wide, float out) { timber("house beam", a, b, wide, n, out, 2, 1.6f); r.patches.back().robust = true; };
        beam({122, 56, FRONT}, {-92, 56, FRONT}, 30, 11);
        beam({99, GROUND - 4, FRONT}, {99, 41, FRONT}, 16, 9), beam({-64, GROUND - 4, FRONT}, {-64, 41, FRONT}, 16, 9);
        for (const Box2& w : wins) beam({w.a1 + 15, 52, FRONT}, {w.a0 - 14, 52, FRONT}, 20, 10), beam({w.a1 + 15, -44, FRONT}, {w.a0 - 14, -44, FRONT}, 21, 13);
        for (float x : {WEST + 14, EAST - 14}) beam({x, GROUND - 4, FRONT}, {x, roofAt(FRONT) - 14, FRONT}, 29, 8);
        for (float x : {WEST, EAST}) {
            const V3 o{x < 0 ? -1.f : 1.f, 0, 0};
            timber("house beam", {x, 142, RIDGE + 352}, {x, 142, RIDGE - 352}, 26, o, 9, 2, 1.4f), r.patches.back().robust = true;
        }
        roof();
        chimney();
        shed();
        r.blocks.push_back({WEST, REAR, EAST, FRONT, 0});
    }
    // Old thatch, with moss: a thick hide over the rafters, uneven, and boards along its gable edges.
    void roof() {
        shade = 0.30f;
        const float a0 = WEST - 27, a1 = EAST + 30, reach = 458, thick = 17;
        auto rough = [](float x, float d) { return 1.8f * std::sin(x * 0.043f + d * 0.02f) * std::sin(d * 0.057f + 1) + 1.3f * std::sin(x * 0.11f + 2 * std::sin(d * 0.05f)); };
        for (float side : {1.f, -1.f}) {
            const float CELL = side > 0 ? 9.f : 13.f;
            const int nx = int((a1 - a0) / CELL), nd = int(reach / CELL);
            Patch& p = add("roof", side > 0 ? 1.15f : 1.f);
            const V3 n = unit({0, 1, 0.61f * side});
            for (int j = 0; j <= nd; j++)
                for (int i = 0; i <= nx; i++) {
                    const float x = a0 + (a1 - a0) * float(i) / float(nx), d = reach * float(j) / float(nd);
                    const float edge = std::min(1.f, float(std::min({i, nx - i, nd - j})) / 3), sag = 5 * std::sin(PI * float(i) / float(nx)) * (j ? 1.f : 0.6f);
                    p.v.push_back({V3{x, roofAt(RIDGE + d * side) - sag - 6 * (1 - edge) * (1 - edge), RIDGE + d * side} + n * (rough(x, d * side) * edge * (j ? 1.f : 0.f)), n, x - a0, d * 1.171f});
                    if (i && j) { const uint32_t k = uint32_t(j * (nx + 1) + i); p.tri.insert(p.tri.end(), {k - uint32_t(nx) - 2, k - uint32_t(nx) - 1, k, k - uint32_t(nx) - 2, k, k - 1}); }
                }
            p.w = a1 - a0, p.h = reach * 1.171f, p.solid = true, p.relief = 3;
            made(p, kThatch, true, false), p.robust = true;
            // Its under side, and the lower edge.
            const float ze = RIDGE + reach * side, ye = roofAt(ze);
            Patch& low = flat("roof under", {{a0, ye - thick, ze}, {a1, ye - thick, ze}, {a1, 385 - thick, RIDGE}, {a0, 385 - thick, RIDGE}}, 0.6f);
            for (Vertex& v : low.v) v.n = n * -1;
            low.solid = true, low.plain = {0.09f, 0.075f, 0.045f};
            shade = 0.55f;
            Patch& edge = of(straw, "eaves", kBark);
            bar(edge, {a0 + 2, ye - 9, ze - 6 * side}, {a1 - 2, ye - 9, ze - 6 * side}, {0, 1, 0}, 18, 14, 0.03f, 0.45f);
            for (float x : {a0 + 4, a1 - 4}) {   // the hide's rim over the gables, a dark rail against the wall, and the boards between
                const float in = x < a0 + 9 ? 1.f : -1.f;
                shade = 0.5f;
                Patch& b = of(straw, "gable rim", kBark);
                bar(b, {x, 385 - 8, RIDGE - 3 * side}, {x, ye - 9, ze}, {0, 1, 0}, 19, 9, 0.03f, 0.4f);
                shade = 0.22f;
                Patch& c = of(plank, "gable rail", kBark);
                bar(c, {x + in * 24, 385 - 30, RIDGE}, {x + in * 24, ye - 31, ze - 4 * side}, {0, 1, 0}, 16, 6, 0.01f);
                Patch& d = of(logSide, "gable boards", kBark);
                for (float t = 6; t < reach - 8; t += 13.5f) {
                    shade = roll(0.35f, 1.0f);
                    const float z = RIDGE + t * side, y = roofAt(z) - thick - 4;
                    bar(d, {x, y, z}, {x + in * 24, y, z}, {0, -0.61f * side, 1}, 14.5f, 3, 0, 0.15f);
                }
            }
        }
        shade = 0.30f;
        Patch& ridge = of(plank, "ridge pole", kBark);
        std::vector<V3> pts;
        std::vector<float> rs;
        for (int i = 0; i <= 40; i++) {
            const float t = float(i) / 40;
            pts.push_back({a0 - 22 + (a1 - a0 + 44) * t, 383 - 3 * std::sin(PI * t), RIDGE + 2 * std::sin(t * 9)}), rs.push_back(8);
        }
        pole(ridge, pts, rs, 14, 0, 0, true);
        for (float x : {a0 - 6, a1 + 6}) {   // where the boards cross
            Patch& b = of(plank, "finial", kBark);
            for (float s : {-1.f, 1.f}) bar(b, {x, 360, RIDGE - 22 * s}, {x, 412, RIDGE + 17 * s}, {0, 1, 0.6f * s}, 13, 5, 0.01f);
        }
    }
    void chimney() {
        const float x0 = 408, x1 = 584, z0 = -1292, z1 = -1202, top = 338;
        const V3 mid{(x0 + x1) / 2, 200, (z0 + z1) / 2};
        auto stone = [&](Patch& p) { solid(p, mid); made(p, kStone, true); p.one = true, p.relief = 4; for (Vertex& v : p.v) v.shade = 0.7f; };
        stone(wall("chimney", cut({x0, 120, x1, top}, {}, 6), [&](float x, float y) { return V3{x, y, z1}; }, {0, 0, 1}, 1.6f));
        stone(wall("chimney", cut({x0, 160, x1, top}, {}, 8), [&](float x, float y) { return V3{x, y, z0}; }, {0, 0, -1}, 1.3f));
        for (float x : {x0, x1}) stone(wall("chimney", cut({z0, 120, z1, top}, {}, 6), [x](float z, float y) { return V3{x, y, z}; }, {x < mid.x ? -1.f : 1.f, 0, 0}, 1.6f));
        // Its open top: a rim, and the dark inside.
        Patch& rim = wall("chimney top", cut({x0, z0, x1, z1}, {{x0 + 22, z0 + 22, x1 - 22, z1 - 22}}), [&](float x, float z) { return V3{x, top, z}; }, {0, 1, 0}, 1);
        made(rim, kStone);
        const V3 c[4] = {{x0 + 22, 0, z0 + 22}, {x0 + 22, 0, z1 - 22}, {x1 - 22, 0, z1 - 22}, {x1 - 22, 0, z0 + 22}};
        for (int i = 0; i < 4; i++) {
            const V3 a = c[i], b = c[(i + 1) % 4];
            flat("flue", {{a.x, top, a.z}, {b.x, top, b.z}, {b.x, top - 90, b.z}, {a.x, top - 90, a.z}}, 0.3f).plain = {0.02f, 0.018f, 0.015f};
        }
        flat("flue", {{c[0].x, top - 90, c[0].z}, {c[1].x, top - 90, c[1].z}, {c[2].x, top - 90, c[2].z}, {c[3].x, top - 90, c[3].z}}, 0.3f).plain = {0.005f, 0.005f, 0.005f};
    }
    // The lean-to: a roof of planks on two posts, and the wood for the winter under it.
    void shed() {
        dice = 77, shade = 0.15f;
        const V3 back{0, 172, -1206}, front{0, 60, -886};
        for (float x = 334; x < 766; x += 19.6f) {
            Patch& p = of(plank, "shed plank", kBark);
            const float a = roll(-3, 3), b = roll(-7, 7);
            bar(p, {x + 9.8f, back.y + roll(-1.5f, 1.5f), back.z}, {x + 9.8f + a, front.y + roll(-1.5f, 1.5f), front.z + b}, {1, 0, 0}, 18.8f, 5, 0.008f, 0.3f);
        }
        shade = 0.2f;
        for (float x : {355.f, 744.f}) {
            Patch& p = of(plank, "shed post", kBark);
            bar(p, {x, GROUND - 10, -908}, {x, 50, -908}, {1, 0, 0}, 25, 25, 0.01f, 0.3f);
            bar(p, {x, 44, -900}, {x, 146, FRONT - 10}, {0, 1, 0}, 16, 13, 0.01f);
            bar(p, {x, 30, -900}, {x, 34, FRONT}, {0, 1, 0}, 15, 13, 0.01f);
            r.blocks.push_back({x, -908, 0, 0, 14});
            r.veils.push_back({{x, -40, -908}, 30, 190});   // (close before a spot: a little beside its place it hides much)
        }
        Patch& along = of(plank, "shed beam", kBark);
        bar(along, {338, 38, -908}, {762, 38, -908}, {0, 1, 0}, 17, 15, 0.01f);
        dice = 21, shade = 0.75f;
        const float mid = 514, half = 205;
        auto top = [&](float x) { return GROUND + 104 * std::pow(std::max(0.f, 1 - std::pow(std::fabs(x - mid) / half, 2.2f)), 0.62f); };
        pile(mid - half, mid + half, GROUND, top, -1066, FRONT + 2, {9.5f, 13}, {4.2f, 7.5f}, 0.42f, logSide, logEnd, kBark);
        for (const V3& c : {V3{470, 0, -1112}, V3{560, 0, -1118}}) {   // two that lie across, on top
            const float y = top(c.x) + 6;
            Patch& p = of(logSide, "log across", kBark);
            pole(p, {{c.x - 46, y, c.z}, {c.x, y + 1, c.z + 2}, {c.x + 44, y, c.z + 3}}, {9.5f, 10, 9.5f}, 14, 0, 0, true);
        }
        r.blocks.push_back({306, FRONT, 722, -1062, 0});
    }


    // ---- the cart by the gate: two wheels, a floor of boards, two sides that lean out, and shafts tied together at their end
    void cart() {
        dice = 31, shade = 0.92f;
        const V3 f0{1063, -97, -79}, f1{1156, -96, -192}, b0{1172, -34, 14}, b1{1262, -36, -96};   // the floor: front and back, on the two sides
        const V3 t0{1003, -28, -83}, t1{1116, -31, -224}, u0{1159, 34, 53}, u1{1265, 32, -81};      // the sides' upper edges
        const V3 out = unit(f1 - f0), up{0, 1, 0};
        for (int i = 0; i < 11; i++) {
            const float t = (float(i) + 0.5f) / 11;
            Patch& p = of(plank, "cart floor", kBark);
            bar(p, mix(f0, b0, t) - out * 4, mix(f1, b1, t) + out * 4, b0 - f0, length(b0 - f0) / 11.6f, 5, 0.01f);
        }
        for (int s = 0; s < 2; s++) {
            const V3 a = s ? f1 : f0, b = s ? b1 : b0, c = s ? t1 : t0, d = s ? u1 : u0;
            for (int i = 0; i < 13; i++) {
                const float t = (float(i) + 0.5f) / 13;
                Patch& p = of(plank, "cart side", kBark);
                bar(p, mix(a, b, t), mix(c, d, t) + unit(mix(c, d, t) - mix(a, b, t)) * roll(-4, 6), d - c, length(d - c) / 13.8f, 5, 0.01f);
            }
            for (float t : {0.25f, 0.8f}) {
                Patch& p = of(plank, "cart rail", kBark);
                bar(p, mix(a, c, t) + out * (s ? 5.f : -5.f), mix(b, d, t) + out * (s ? 5.f : -5.f), c - a, 11, 6, 0.01f);
            }
            wheel(s ? V3{1214, -80, -146} : V3{1082, -80, 9}, out * (s ? 1.f : -1.f), 56);
            Patch& p = of(plank, "cart shaft", kBark);   // down, then along to where they meet
            const V3 tip = V3{960, -122, -212} + out * (s ? 7.f : -7.f);
            std::vector<V3> pts;
            std::vector<float> rs;
            for (int i = 0; i <= 16; i++) {
                const float t = float(i) / 16;
                const V3 q = mix(mix(a, a + V3{-34, -14, -30}, t), mix(a + V3{-34, -14, -30} + out * (s ? 6.f : -6.f), tip, t), t);
                pts.push_back(q), rs.push_back(7.5f - 2.6f * t);
            }
            pole(p, pts, rs, 10, 0, 0, true);
        }
        Patch& axle = of(plank, "cart axle", kBark);
        pole(axle, {{1068, -80, 26}, {1148, -80, -69}, {1228, -80, -163}}, {6, 7, 6}, 10, 0, 0, true);
        Patch& rope = of(blade, "cart rope", kBark);
        for (int i = 0; i < 5; i++) {
            std::vector<V3> pts;
            const V3 c = V3{972, -120, -202} + V3{-0.65f, 0, -0.62f} * (float(i) * 4.5f - 9);
            for (int k = 0; k <= 12; k++) { const float a = 2 * PI * float(k) / 12; pts.push_back(c + out * (std::cos(a) * 14) + up * (std::sin(a) * 8)); }
            pole(rope, pts, std::vector<float>(13, 2.3f), 6);
        }
        line(1000, -150, 1090, -10, 45), line(1090, -10, 1215, 0, 45), line(1000, -150, 1215, -140, 45), line(1215, -140, 1215, 0, 45), line(960, -212, 1010, -160, 14);
    }
    void wheel(V3 c, V3 axis, float rad) {
        axis = unit(axis);
        const V3 a = unit(cross(axis, {0, 1, 0})), b = cross(a, axis);
        Patch& p = of(plank, "cart wheel", kBark);
        constexpr int N = 40;
        std::vector<V3> pts;
        for (int k = 0; k < N; k++) {   // its rim, of bars end to end
            const float t0 = 2 * PI * float(k) / N, t1 = 2 * PI * float(k + 1) / N, m = rad - 6;
            const V3 q0 = c + a * (std::cos(t0) * m) + b * (std::sin(t0) * m), q1 = c + a * (std::cos(t1) * m) + b * (std::sin(t1) * m);
            bar(p, q0, q1, axis, 13, 12.5f);
        }
        for (int k = 0; k < 10; k++) {
            const float t = 2 * PI * float(k) / 10;
            const V3 d = a * std::cos(t) + b * std::sin(t);
            bar(p, c + d * 8, c + d * (rad - 8), axis, 7, 8);
        }
        pole(p, {c - axis * 10, c, c + axis * 14}, {13, 14, 9}, 16, 0, 0, true);
    }

};
}  // namespace

Room farm() {
    Farm m;
    Room& r = m.r;
    m.lay = {GROUND, {232, -1500, 900, 480}, smooth(SHORE, 8)};
    m.west = X0, m.east = X1, m.south = Z0, m.north = Z1, m.middle = MIDDLE;
    r.x0 = -3000, r.x1 = 3250, r.z0 = -2600, r.z1 = 1420, r.floor = GROUND;
    r.lens = {235.75f, 282.9f, 160, 93, 0.65f * PI / 180};
    r.uses = [](V3 p, int) { return p.x > -100 && p.x < 600 && p.z < -1300 && p.z > -1800 ? 0 : 1; };   // (not those in the house: cabin.cpp)
    r.doors = {{-46, FRONT, 86, FRONT + 60, {0, 0, -1}, "cabin", FRONT - 95}, {-1400, 1330, 340, 1420, {0, 0, 1}, "road", -3350, 3180, 276}, {-1400, 420, -1300, 1420, {-1, 0, 0}, "road", -3350, 3180, 276},
               {340, 1330, 1900, 1420, {0, 0, 1}, "kennel", -4900, -930, -2}, {1800, 420, 1900, 1420, {1, 0, 0}, "kennel", -4900, -930, -2}};
    m.line(-1420, 400, -1420, 1440, 30), m.line(1920, 400, 1920, 1440, 30);
    r.also = "CAB2", r.alsoAt = FORK;
    r.outdoors = true, r.eye = 136.3f, r.high = 640;
    r.water = WATER, r.flat = m.lay.house;
    r.ground = [lay = m.lay](float x, float z) { return lay.at(x, z); };
    // (they are of no patch: arms.h)
    r.things = {{5, "curved sword", {1174, 0, -95}}, {16, "war hammer", {410, 0, -2090}}};
    r.start = {110, 0, 215}, r.startYaw = 181, r.startPitch = 2;
    r.round = {{110, 0, 215}, {30, 0, -1100}, {-300, 0, -1080}, {-700, 0, -1300}, {-700, 0, -2100}, {300, 0, -2150}, {1300, 0, -2100}, {2350, 0, -1900}, {2300, 0, -1300}, {1500, 0, -1500},
               {1120, 0, -1150}, {1080, 0, -700}, {700, 0, -700}, {700, 0, 300}, {135, 0, 200}, {135, 0, 800}, {1000, 0, 1290}, {600, 0, 700}, {135, 0, 800}, {-200, 0, 1290}, {-1000, 0, 900}, {135, 0, 800}, {135, 0, 200}, {-900, 0, 250}, {-2000, 0, 0}, {-2200, 0, -900}, {-1200, 0, -900}, {110, 0, -100}};
    r.grows = [shore = m.lay.shore](float x, float z) {
        if (x > WEST - 6 && x < EAST + 6 && z > REAR - 6 && z < FRONT + 6) return false;
        if (x > 320 && x < 730 && z > -1170 && z < -1050) return false;
        if (z > 380 && std::min(away(WAYS[0], x, z), away(WAYS[1], x, z)) < 106) return false;
        return !onPath(x, z, 4) && inside(shore, x, z) < -34;
    };

    // Bark, planks and leaves out of the pictures that have them largest.
    m.bark = m.piece("bark", 45, {76, 62, 67, 145, 115, 145, 117, 62}, 160, 92, 2.2f);     // (its grain along u: from top to foot)
    m.fine = m.piece("fine bark", 63, {85, 100, 84, 180, 68, 180, 67, 100}, 120, 26, 2.6f);
    m.plank = m.piece("plank", 175, {1, 125.5f, 206, 122.8f, 206, 132.6f, 1, 136.8f}, 365, 21, 2.3f);
    m.blade = m.piece("blade", 133, {112, 94, 192, 142, 192, 166, 112, 118}, 150, 34, 2);

    m.straw = m.piece("straw", 24, {200, 34, 248, 20, 248, 40, 205, 54}, 190, 74, 1.4f);
    m.rock = m.piece("rock", 45, {132, 66, 206, 66, 206, 95, 132, 95}, 420, 165, 0.8f);
    m.logEnd = m.piece("log end", 78, {106, 137, 129, 137, 129, 163, 106, 163}, 24, 24, 4);
    m.logSide = m.piece("log side", 72, {129, 116, 156, 112, 160, 119, 133, 125}, 100, 24, 2);

    m.land();
    m.pond();
    m.house();
    m.fence();
    m.cart();
    m.hill(3150, 930, 420, 300, 210, 0.75f);

    // Trees: where they stand, how thick, how high.
    const float trees[][4] = {{2608, -116, 46, 720}, {3089, -609, 24, 560}, {-2510, -1712, 50, 760}, {-1577, -2052, 17, 560}, {-841, -977, 21, 600}, {-562, 14, 17, 580}, {-784, -2266, 13, 480},
                              {-680, -3230, 14, 520}, {1303, -3625, 17, 600}, {1690, -2760, 48, 740}, {-1060, 1515, 26, 640}, {540, 1525, 34, 700}, {1553, 640, 20, 600}, {-3174, 609, 24, 620},
                              {-4286, -1466, 26, 640}, {-2026, -4628, 22, 640}, {-126, -4340, 24, 660}, {2528, -5179, 28, 700}, {4584, -54, 26, 660}, {4775, -2475, 26, 660}, {-2296, 2723, 28, 700},
                              {-923, 2995, 26, 660}, {1070, 2553, 28, 700}, {-5936, 917, 30, 740}};
    uint32_t n = 1;
    for (const auto& t : trees) m.tree(t[0], t[1], t[2], t[3], n++);
    for (const auto& t : {std::array<float, 3>{1575, 150, 0.85f}, {1236, -524, 1.05f}, {1356, -1123, 1}, {1801, -1753, 1.7f}, {2676, -1640, 1}, {1051, 765, 1.1f}, {-2080, 712, 1.1f}, {3700, -1300, 1}, {-3600, -800, 1}})
        m.agave(t[0], t[1], t[2], n++);
    for (const auto& t : {std::array<float, 3>{-426, -962, 220}, {1800, 212, 250}, {-2310, 98, 225}, {-1248, 570, 230}, {-450, 572, 230}}) m.bamboo(t[0], t[1], t[2], n++);
    m.dice = 808;
    Patch& ferns = m.of(m.blade, "ferns", kBlade);
    ferns.loose = true;
    for (float x : {-2840.f, -2400.f, -2110.f, -1710.f})
        for (float z = -1240; z < -200; z += 245) {
            if (x < -2700 && z > -400) continue;
            m.fern(ferns, x + m.roll(-25, 25), z + m.roll(-25, 25), m.roll(0.9f, 1.2f));
        }
    return std::move(m.r);
}
