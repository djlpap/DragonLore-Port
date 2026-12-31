// The Dragon Knight's tomb (TOMB.KFG), behind the great oak door, measured from its 112 views: fourteen spots, eight ways to look from
// each. It is one wide room under a dome, of stones without mortar. The knight's coffin stands in the middle with a ruby on its roof and
// a place for another; about it three chairs, a cart and a chariot; four of his men lie in niches in the wall, and ten torches burn.
//
// It is made larger by K, so that the eye is as high as everywhere. z is towards the door, x to the right of that; the height of the eye is 0.
#include "tomb.h"

namespace {
constexpr float K = vault::K, DOWN = vault::DOWN;
constexpr float X0 = 100.5f, Z0 = -1194.3f, WIDE = 853.9f, DEEP = 1005, Y0 = -58.7f, HIGH = 716.5f, FLAT = -213;     // the dome: half an egg, cut off straight at the door
constexpr float LEAF = -231, SILL = 101.5f;          // the door's plane, and where its leaves meet
constexpr float SILLS = -28, LINTELS = 54;           // the niches, from where to where they are open
const V3 DARK{15, 12.5f, 8.5f};

V3 at(float x, float y, float z) { return V3{x, y, z} * K; }
V3 at(V3 p) { return p * K; }
float slim(float y) { return std::sqrt(std::max(0.f, 1 - (y - Y0) * (y - Y0) / (HIGH * HIGH))); }
// The wall at an angle (0: north, to the right from there) and a height, so far before it.
V3 dome(float t, float y, float in = 0) {
    const float s = slim(y);
    return {X0 + (WIDE * s - in) * std::sin(t), y, std::min(Z0 + (DEEP * s - in) * std::cos(t), FLAT - in)};
}
float angle(float x, float z) { return std::atan2((x - X0) / WIDE, (z - Z0) / DEEP); }

struct Niche { float x0, z0, x1, z1, deep; bool first; };     // its corners from the left to the right as one looks into it; first: his head is at the first
constexpr Niche NICHES[] = {{784.8f, -604.6f, 895.3f, -845.5f, 98, true}, {878.7f, -1591.4f, 757.4f, -1826, 84, false}, {-555.9f, -1826.6f, -678.6f, -1588.7f, 94, true}, {-702.1f, -870.6f, -598.5f, -629.1f, 84, false}};
constexpr Flat TORCHES[] = {{764, -582}, {914, -938}, {899, -1509}, {721, -1866}, {-714, -941}, {-561, -579}, {-524, -1860}, {-697, -1511}, {-62, -224}, {268.5f, -229}};

// The chariot: along it, across it (to its left), and up from the eye, from the middle between its wheels.
const V3 AHEAD{-0.613f, 0, -0.79f}, ACROSS{0.79f, 0, -0.613f}, WHEELS{624.5f, 0, -1393};
V3 chariot(float along, float across, float y) { return WHEELS + AHEAD * along + ACROSS * across + V3{0, y, 0}; }
constexpr float BODY = 4, HALF = 81;                // its middle, and how wide it is
// The cart: its middle, its ends and axles.
constexpr float CART = -457, CART_N = -1177, CART_S = -1515, AXLE_N = -1275, AXLE_S = -1459;
struct Chair { Flat back0, back1, front0, front1; };     // where its legs stand
constexpr Chair CHAIRS[] = {{{63, -978}, {130, -978}, {64, -893}, {130, -893}}, {{-93, -1041}, {-39.5f, -998}, {-133, -974}, {-80, -932}}, {{270, -1012}, {325, -1054}, {310, -951}, {365, -984}}};

struct Crypt : Tomb {
    int wood = 0, planks = 0, bones = 0, pale = 0, red = 0;

    // ---- the dome, its floor
    void room() {
        // Cut where the niches and the door are: a grid of angles and heights, without what lies in a hole.
        struct Hole { float a0, a1, y0, y1; };
        std::vector<Hole> holes;
        for (const Niche& n : NICHES) holes.push_back({angle(n.x0, n.z0), angle(n.x1, n.z1), SILLS, LINTELS});
        for (Hole& h : holes) if (h.a1 < h.a0) h.a1 += 2 * PI;
        const float w = std::asin(62 / WIDE), w2 = std::asin(44 / WIDE);
        holes.push_back({-w, w, DOWN - 9, 52}), holes.push_back({-w2, w2, 50, 74});
        constexpr int PARTS = 8;
        for (int part = 0; part < PARTS; part++) {
            const float from = PI / 8 + PI / 4 * float(part), to = from + PI / 4;
            for (int up = 0; up < 2; up++) {
                std::vector<float> a, y;
                for (int i = 0; i <= 90; i++) a.push_back(from + (to - from) * float(i) / 90);
                if (!up) for (int j = 0; j <= 34; j++) y.push_back(170 - (170 - DOWN + 2) * float(j) / 34);
                else for (int j = 0; j <= 60; j++) y.push_back(Y0 + HIGH * std::sin(PI / 2 + (std::asin((170 - Y0) / HIGH) - PI / 2) * float(j) / 60));
                auto own = [&](const Hole& h, float t) { for (float q : {-2 * PI, 0.f, 2 * PI}) if (t + q > h.a0 - 1e-4f && t + q < h.a1 + 1e-4f) return true; return false; };
                if (!up) for (const Hole& h : holes) {
                    for (float q : {h.a0, h.a1}) for (float s : {-2 * PI, 0.f, 2 * PI}) if (q + s > from + 1e-3f && q + s < to - 1e-3f) a.push_back(q + s);
                    for (float q : {h.y0, h.y1}) if (q > DOWN) y.push_back(q);
                }
                std::sort(a.begin(), a.end()), std::sort(y.rbegin(), y.rend());
                const int n = int(a.size()) - 1, m = int(y.size()) - 1;
                Patch& p = sheet(up ? "dome" : "dome wall", n, m, [&](int i, int j) { return at(dome(a[size_t(i)], y[size_t(j)])); }, at(X0 + 9000 * std::sin((from + to) / 2), up ? 5000 : 0, Z0 + 9000 * std::cos((from + to) / 2)), up ? 0.62f : 1.05f);
                made(p, kDryStone).relief = 3, p.dark = DARK, p.robust = !up;
                if (up) continue;
                std::vector<uint32_t> left;
                for (int j = 0; j < m; j++)
                    for (int i = 0; i < n; i++) {
                        const float t = (a[size_t(i)] + a[size_t(i) + 1]) / 2, h = (y[size_t(j)] + y[size_t(j) + 1]) / 2;
                        bool in = false;
                        for (const Hole& q : holes) in = in || (h > q.y0 && h < q.y1 && own(q, t));
                        const size_t k = size_t(j * n + i) * 6;
                        if (!in) left.insert(left.end(), p.tri.begin() + long(k), p.tri.begin() + long(k) + 6);
                    }
                p.tri = left;
            }
        }
        for (int part = 0; part < 4; part++) {       // (the floor in four)
            const float sx = part % 2 ? 1.f : -1.f, sz = part / 2 ? 1.f : -1.f;
            Patch& f = sheet("floor", 48, 48, [=](int i, int j) {
                const float u = sx * float(i) / 48, v = sz * float(j) / 48, s = slim(DOWN);
                return at(X0 + u * std::sqrt(1 - v * v / 2) * (WIDE * s + 1), DOWN, std::min(Z0 + v * std::sqrt(1 - u * u / 2) * (DEEP * s + 1), FLAT + 1));
            }, at(X0, -9000, Z0), 0.8f);
            made(f, kPaving).robust = true, f.material = kPolish, f.dark = DARK;
        }
    }

    // ---- the niches, and who lies there
    void niche(const Niche& n) {
        const float a0 = angle(n.x0, n.z0); float a1 = angle(n.x1, n.z1);
        if (a1 < a0) a1 += 2 * PI;
        const V3 u = unit(V3{n.x1 - n.x0, 0, n.z1 - n.z0}), out{-u.z, 0, u.x};
        const V3 o = dot(out, V3{n.x0 - X0, 0, n.z0 - Z0}) > 0 ? out : out * -1;
        auto front = [&](float f, float y) { return dome(a0 + (a1 - a0) * f, y); };
        auto back = [&](float f, float y) { V3 p = mix(front(0, 13), front(1, 13), f) + o * n.deep; p.y = y; return p; };
        const V3 mid = (back(0.5f, 13) + front(0.5f, 13)) * 0.5f;
        auto stone = [&](Patch& p) { made(p, kDryStone).relief = 2, p.dark = DARK, p.robust = true; };
        stone(sheet("niche back", 24, 8, [&](int i, int j) { return at(back(float(i) / 24, LINTELS + (SILLS - LINTELS) * float(j) / 8)); }, at(mid + o * 3000), 1.2f));
        for (int e = 0; e < 2; e++)
            stone(sheet("niche end", 8, 8, [&](int i, int j) { const float y = LINTELS + (SILLS - LINTELS) * float(j) / 8; return at(mix(front(float(e), y), back(float(e), y), float(i) / 8)); }, at(mid + u * (e ? 3000.f : -3000.f)), 1.2f));
        for (int e = 0; e < 2; e++) {
            const float y = e ? LINTELS : SILLS;
            stone(sheet(e ? "niche roof" : "niche sill", 24, 8, [&](int i, int j) { return at(mix(back(float(i) / 24, y), front(float(i) / 24, y), float(j) / 8)); }, at(mid + V3{0, e ? 3000.f : -3000.f, 0}), 1.2f));
        }
        lies(n.first ? front(0, SILLS) : front(1, SILLS), n.first ? u : u * -1, o);
    }
    // One of his men, on his back. a: from his head to his feet; o: into the niche.
    void lies(V3 from, V3 a, V3 o) {
        const V3 origin = from + o * 40 + a * 14;
        auto to = [&](float along, float side, float up) { return at(origin + a * along + o * side + V3{0, up, 0}); };
        shade = 0.95f;
        skull({0, 0, 0}, 0, 0.94f * K, bones);
        Patch& s = r.patches.back();
        s.name = "bones";
        for (Vertex& v : s.v) {                      // (his face is up, and turned a little to one side)
            auto lay = [&](V3 q) { const float c = 0.94f, d = 0.34f; const float x = q.x * c + q.z * d, z = q.z * c - q.x * d; return a * -q.y + o * x + V3{0, z, 0}; };
            v.p = lay(v.p) + to(20, 0, 16), v.n = lay(v.n);
        }
        Patch& p = of(bones, "bones", kBark);
        auto limb = [&](std::vector<V3> q, std::vector<float> rad, int sides = 12) { for (float& f : rad) f *= K; pole(p, q, rad, sides, 0, 0, true); };
        // A long bone: thick at its ends.
        auto shaft = [&](V3 u, V3 v, float thin, float thick) {
            std::vector<V3> q; std::vector<float> rad;
            const V3 lift{0, 0, 0};
            for (int i = 0; i <= 14; i++) { const float t = float(i) / 14, e = std::pow(std::fabs(2 * t - 1), 5.f); q.push_back(mix(u, v, t) + lift), rad.push_back((thin + (thick - thin) * e) * (i == 0 || i == 14 ? 0.55f : 1)); }
            limb(q, rad);
        };
        for (int i = 0; i < 23; i++) {               // his spine
            const float x = 40 + 3.7f * float(i), up = 5 + 2 * std::sin(float(i) * 0.3f);
            limb({to(x - 1.3f, 0, up), to(x - 0.9f, 0, up), to(x + 0.9f, 0, up), to(x + 1.3f, 0, up)}, {2.4f, 3.4f, 3.4f, 2.4f}, 12);
            if (i % 2 == 0) limb({to(x, -5, up - 1), to(x, 5, up - 1)}, {0.9f, 0.9f}, 8);
        }
        for (int i = 0; i < 10; i++) {               // his ribs, sunk a little
            const float x = 56 + 5.2f * float(i), wide = 12 + 9 * std::sin(PI * (0.25f + 0.075f * float(i))), high = 14 + 7 * std::sin(PI * (0.2f + 0.07f * float(i))), ends = i < 7 ? 1.f : 0.62f;
            for (float side : {-1.f, 1.f}) {
                std::vector<V3> q; std::vector<float> rad;
                for (int k = 0; k <= 14; k++) {
                    const float t = PI * float(k) / 14 * ends * 0.96f;
                    q.push_back(to(x + 7 * std::sin(t * 0.5f), side * (wide * std::sin(t) + 1.5f), 5 + high * (1 - std::cos(t)) / 2)), rad.push_back(1.25f - 0.3f * float(k) / 14);
                }
                limb(q, rad, 8);
            }
        }
        limb({to(60, 0, 22), to(75, 0, 26), to(92, 0, 26), to(99, 0, 25)}, {2.4f, 2, 2, 1});         // his breastbone
        for (float side : {-1.f, 1.f}) {
            shaft(to(52, side * 3, 20), to(52, side * 25, 12), 1.3f, 1.8f);     // collarbone, shoulder blade
            limb({to(52, side * 22, 4), to(62, side * 17, 3), to(75, side * 14, 3)}, {4, 5, 1.4f});
            shaft(to(54, side * 27, 8), to(97, side * 33, 5), 2, 3.6f);         // his arm, along him, his hand on his hip
            shaft(to(98, side * 33, 5), to(134, side * 20, 12), 1.3f, 2.3f), shaft(to(99, side * 35, 5), to(135, side * 23, 10), 1.1f, 1.9f);
            for (int f = 0; f < 4; f++) limb({to(136, side * (20 - 2.6f * float(f)), 13), to(144, side * (17 - 3 * float(f)), 14), to(150, side * (15 - 3 * float(f)), 12), to(154, side * (14 - 3 * float(f)), 9)}, {1.2f, 1, 0.9f, 0.6f}, 8);
            std::vector<V3> hip; std::vector<float> rad;                      // the half of his pelvis
            for (int k = 0; k <= 12; k++) { const float t = PI * (0.05f + 0.9f * float(k) / 12); hip.push_back(to(120 + 14 * float(k) / 12, side * (3 + 15 * std::sin(t)), 7 + 9 * std::sin(t * 0.8f))), rad.push_back(2 + 1.6f * std::sin(t)); }
            limb(hip, rad);
            shaft(to(131, side * 17, 9), to(180, side * 11, 7), 2.5f, 4.6f);    // his leg
            shaft(to(181, side * 11, 7), to(222, side * 9, 5), 2.2f, 4), shaft(to(183, side * 14, 6), to(221, side * 12, 4), 1, 1.8f);
            limb({to(224, side * 10, 3), to(226, side * 10, 8), to(227, side * 10.5f, 15)}, {3.6f, 3.8f, 3});
            for (int f = 0; f < 5; f++) limb({to(226, side * (8.5f + float(f)), 13), to(228, side * (7 + 1.9f * float(f)), 21), to(227, side * (6.4f + 2.2f * float(f)), 27 - 0.8f * float(f))}, {1.6f, 1.2f, 0.8f}, 8);
        }
    }

    // ---- the door, as from the passage
    void door() {
        const std::vector<Flat> in = {{55.8f, 40}, {52.4f, 46.4f}, {46, 52.2f}, {30.5f, 61.4f}, {13.4f, 66}, {0, 67.4f}}, out = {{78.5f, 40}, {73.6f, 56.6f}, {61.7f, 70}, {45.7f, 78}, {21.9f, 82.6f}, {0, 84}};
        std::vector<Flat> a, b;
        for (int k = 0; k <= 12; k++) a.push_back({in[0][0], DOWN - 1 + (40 - DOWN + 1) * float(k) / 13}), b.push_back({out[0][0], a.back()[1]});
        for (const Flat& q : smooth(in, 5)) a.push_back(q);
        for (const Flat& q : smooth(out, 5)) b.push_back(q);
        for (auto* l : {&a, &b}) for (size_t i = l->size() - 1; i-- > 0;) l->push_back({-(*l)[i][0], (*l)[i][1]});
        // Across it: from the door out to the front, a groove along its middle, back to the wall. (how far across, how far before the wall)
        const std::vector<Flat> cutting = {{0, LEAF - FLAT - 1}, {0, 4}, {0.02f, 5.6f}, {0.09f, 6.4f}, {0.46f, 6.4f}, {0.475f, 6.1f}, {0.49f, 5.4f}, {0.51f, 5.4f}, {0.525f, 6.1f}, {0.54f, 6.4f}, {0.91f, 6.4f}, {0.98f, 5.6f}, {1, 4}, {1, -1}};
        Patch& p = sheet("door frame", int(a.size()) - 1, int(cutting.size()) - 1, [&](int i, int j) {
            const Flat &u = a[size_t(i)], &v = b[size_t(i)], &c = cutting[size_t(j)];
            return at(SILL + u[0] + (v[0] - u[0]) * c[0], u[1] + (v[1] - u[1]) * c[0], FLAT - (j == 0 ? LEAF - FLAT : c[1]));
        }, at(SILL, 0, 2000), 1.9f);
        made(p, kMarble, true).dark = DARK;
        for (float s : {-1.f, 1.f}) {
            const float x0 = s < 0 ? SILL - 57 : SILL + 0.2f, x1 = s < 0 ? SILL - 0.2f : SILL + 57, z = HINGES;
            Patch& q = wall("door leaf", cut({x0 * K, (DOWN - 0.5f) * K, x1 * K, 70 * K}, {}, 2), [z](float x, float y) { return V3{x, y, z * K}; }, {0, 0, -1}, 3.2f, true);
            q.solid = true, q.relief = 0.9f, q.plain = {0.10f, 0.06f, 0.03f}, q.dark = {16, 9, 5};
            for (Flat y : {Flat{10.7f, 25.5f}, Flat{-80, -65.4f}}) {
                const float a0 = s < 0 ? SILL - 55 : x0, a1 = s < 0 ? x1 : SILL + 55;
                block("door band", {at(a0, 0, z + 0.3f), at(a0, 0, z - 1.3f), at(a1, 0, z - 1.3f), at(a1, 0, z + 0.3f)}, y[0] * K, y[1] * K, 3.2f, kNone, 0.5f);
            }
        }
        flat("door gap", {at(SILL + 0.4f, 68, HINGES + 0.8f), at(SILL - 0.4f, 68, HINGES + 0.8f), at(SILL - 0.4f, DOWN - 1, HINGES + 0.8f), at(SILL + 0.4f, DOWN - 1, HINGES + 0.8f)}, 1).plain = {0.01f, 0.008f, 0.005f};
    }
    static constexpr float HINGES = FLAT - 2;        // (the leaves lie a little behind the frame's front)

    // ---- a torch before the wall, leaning as that does
    void torch(Flat c) {
        const float t = angle(c[0], c[1]);
        const V3 low = dome(t, 6.6f, 5), top = dome(t, 86, 9), n = unit(V3{X0 - low.x, 0, Z0 - low.z}), side{n.z, 0, -n.x};
        const size_t from = r.patches.size();
        Patch& p = turned("torch", {0, 0, 0}, {{0.2f, 92 * K}, {2.6f * K, 91 * K}, {3.4f * K, 88 * K}, {3.3f * K, 80 * K}, {2.7f * K, 62 * K}, {2.1f * K, 34 * K}, {1.4f * K, 9 * K}, {0.2f, 6.6f * K}}, 28, 2.4f);
        made(p, kTimber).dark = {15, 9, 5}, p.around = true;
        for (float y : {52.f, 84.f}) {
            std::vector<std::pair<float, float>> ring;
            for (int i = 0; i <= 12; i++) { const float e = 2 * PI * float(i) / 12; ring.push_back({((y > 60 ? 3.7f : 3.1f) + 0.9f * std::cos(e)) * K, (y + 0.9f * std::sin(e)) * K}); }
            turned("torch ring", {0, 0, 0}, ring, 28, 3, false).plain = {0.45f, 0.38f, 0.24f};
            r.patches.back().around = true;
        }
        for (size_t i = from; i < r.patches.size(); i++) for (Vertex& v : r.patches[i].v) { const V3 m = mix(low, top, (v.p.y / K - 6.6f) / 79.4f); v.p = v.p + V3{m.x, 0, m.z} * K; }
        shade = 0.6f;
        const V3 h = mix(low, top, 45.4f / 79.4f);
        bar(of(iron, "torch arm", kBark), at(h - n * 14), at(h), {0, 1, 0}, 3 * K, 3 * K);
        const V3 a = side * 8, f = top + n * 1;
        Patch& g = flat("torch flame", {at(f - a + V3{0, 26, 0}), at(f + a + V3{0, 26, 0}), at(f + a + V3{0, 2, 0}), at(f - a + V3{0, 2, 0})}, 1);
        g.ghost = true;
        r.candles.push_back({at(top + V3{0, 11, 0}), 5, n * (15 * K)});
    }

    // ---- the coffin
    void coffin() {
        const float x0 = 61.5f, x1 = 146, z0 = -1373, z1 = -1070, xm = (x0 + x1) / 2, ridge = 0.6f;
        const V3 mid = at(xm, -60, (z0 + z1) / 2);
        auto face = [&](const std::string& name, V3 a, V3 b, V3 c, V3 d, float detail) -> Patch& {
            Patch& p = sheet(name, 24, 8, [=](int i, int j) { return at(mix(mix(a, b, float(i) / 24), mix(d, c, float(i) / 24), float(j) / 8)); }, mid * 2 - at((a + b + c + d) * 0.25f), detail);
            for (Vertex& v : p.v) if (dot(v.n, v.p - mid) < 0) v.n = v.n * -1;
            p.solid = true;
            return p;
        };
        const float t0 = 64, t1 = 143.5f, u0 = -1369, u1 = -1074, b0 = 68, b1 = 139.5f, w0 = -1362, w1 = -1081, top = -35, foot = DOWN - 0.5f;
        face("coffin side", {t0, top, u0}, {t0, top, u1}, {b0, foot, w1}, {b0, foot, w0}, 2.6f).dark = {15, 9, 5};
        face("coffin side", {t1, top, u1}, {t1, top, u0}, {b1, foot, w0}, {b1, foot, w1}, 2.6f).dark = {15, 9, 5};
        face("coffin end", {t1, top, u0}, {t0, top, u0}, {b0, foot, w0}, {b1, foot, w0}, 2.6f).plain = {0.05f, 0.05f, 0.05f};
        face("coffin end", {t0, top, u1}, {t1, top, u1}, {b1, foot, w1}, {b0, foot, w1}, 2.6f).plain = {0.05f, 0.05f, 0.05f};
        box("coffin rim", at(x0, -35.7f, z0), at(x1, -26.4f, z1), 2.6f, kNone, 1.2f, false, true);
        const V3 a{xm, ridge, -1105}, b{xm, ridge, -1343};
        const float e = 0.7f, y = -26.6f;
        face("coffin roof", b, a, {x0 + e, y, z1 - e}, {x0 + e, y, z0 + e}, 3);
        face("coffin roof", a, b, {x1 - e, y, z0 + e}, {x1 - e, y, z1 - e}, 3);
        face("coffin gable", a, a + V3{0.01f, 0, 0}, {x1 - e, y, z1 - e}, {x0 + e, y, z1 - e}, 3);
        face("coffin gable", b, b + V3{0.01f, 0, 0}, {x0 + e, y, z0 + e}, {x1 - e, y, z0 + e}, 3);
        // Corner irons, a little proud of it.
        for (int k = 0; k < 4; k++) {
            const bool ea = k % 2, no = k / 2;
            for (int up = 0; up < 2; up++) {
                const float yy = up ? -45 : DOWN + 1, f = up ? 0.1f : 0.93f;
                const float cx = ea ? t1 + (b1 - t1) * f : t0 + (b0 - t0) * f, cz = no ? u1 + (w1 - u1) * f : u0 + (w0 - u0) * f, sx = ea ? 1.f : -1.f, sz = no ? 1.f : -1.f;
                box("coffin iron", at(cx - 9 * std::max(sx, 0.f) - 0.0f, yy, cz - 9 * std::max(sz, 0.f)) + V3{sx * 1.2f, 0, sz * 1.2f}, at(cx + 9 * std::max(-sx, 0.f), yy + 9.5f, cz + 9 * std::max(-sz, 0.f)) + V3{sx * 1.2f, 0, sz * 1.2f}, 2.4f, kNone, 0.6f);
            }
        }
        // The ruby on its western slope, and the setting on the eastern one where another belongs.
        const float slope = std::atan2(ridge - y, xm - x0 - e);
        for (float s : {-1.f, 1.f}) {
            const float far = 27.2f;
            const V3 n = unit(V3{s * std::sin(slope), std::cos(slope), 0}), c = V3{xm + s * far, ridge - far * std::tan(slope), -1224} + n * 0.15f, u{0, 0, 1}, v = cross(n, u);
            // (its ring)
            Patch& g = of(pale, "ruby ring", kBark);
            std::vector<V3> ring;
            for (int i = 0; i <= 32; i++) { const float t = 2 * PI * float(i) / 32; ring.push_back(at(c + u * (6.4f * std::cos(t)) + v * (5.4f * std::sin(t)))); }
            shade = 0.9f;
            pole(g, ring, std::vector<float>(ring.size(), 0.9f * K), 10);
            // (what it sits on: it covers what the stone hides of the lid)
            lathe(pale, "ruby's setting", c, n, {{0, 0.12f}, {10.6f, 0.12f}, {11.2f, 0.75f}, {12.4f, 0.75f}, {13, 0}}, 48, 0.86f);
            // (the stone, cut; or nothing but the hole)
            if (s < 0) lathe(red, "ruby", c, n, {{0, 5}, {3.4f, 4.6f}, {3.5f, 4.5f}, {5.7f, 1.8f}, {5.9f, 0.8f}, {5.6f, 0}}, 8, 1.5f);
            else lathe(planks, "ruby's place", c, n, {{0, 0.3f}, {5.6f, 0.3f}}, 32, 0.03f);
        }
        for (float z = z0 + 45; z < z1; z += 42) r.blocks.push_back({xm * K, z * K, 0, 0, 40 * K});
    }

    // Something turned, about any axis, made of a piece; from its first point on: (how far out, how far along).
    void lathe(int piece_, const std::string& name, V3 c, V3 axis, const std::vector<Flat>& prof, int n, float shade_) {
        const V3 u = unit(std::fabs(axis.y) < 0.9f ? cross(axis, V3{0, 1, 0}) : V3{1, 0, 0}), v = cross(axis, u);
        const int m = int(prof.size()) - 1;
        sheet(name, n, m, [&](int i, int j) { const float t = 2 * PI * float(i % n) / float(n); const Flat q = prof[size_t(j)]; return at(c + (u * std::cos(t) + v * std::sin(t)) * std::max(q[0], 0.02f) + axis * q[1]); }, at(c - axis * 0.01f), 1);
        Patch& p = r.patches.back();
        const Patch& q = r.patches[size_t(piece_)];
        p.like = piece_, p.material = kBark, p.w = p.h = 0;
        for (size_t k = 0; k < p.v.size(); k++) {    // (outwards by its profile, on either side of the axis)
            Vertex& e = p.v[k];
            const size_t j = k / size_t(n + 1), i = k % size_t(n + 1);
            const Flat f = prof[std::min(j + 1, size_t(m))], g = prof[j ? j - 1 : 0];
            const float t = 2 * PI * float(i) / float(n);
            e.n = unit((u * std::cos(t) + v * std::sin(t)) * (g[1] - f[1]) + axis * (f[0] - g[0]));
            if (dot(e.n, e.n) < 0.5f) e.n = axis;
            e.u = fold(e.u, q.w), e.v = fold(e.v, q.h), e.shade = shade_;
        }
    }
    // A wheel of twelve spokes about an axis that points outwards.
    void wheel(V3 c, V3 axis, float rad, float turn) {
        const float w = 3.4f, in = rad - 7.5f;
        lathe(planks, "wheel", c, axis, {{in, -w}, {in, -w * 0.4f}, {in, w * 0.4f}, {in, w}, {in + 0.6f, w + 0.5f}, {rad - 0.6f, w + 0.5f}, {rad, w}, {rad, 0}, {rad, -w}, {rad - 0.6f, -w - 0.5f}, {in + 0.6f, -w - 0.5f}, {in, -w}}, 96, 0.8f);
        for (Vertex& v : r.patches.back().v) {       // (its normals, straight from its cut)
            const V3 d = v.p * (1 / K) - c;
            const float h = dot(d, axis); const V3 o = d - axis * h;
            const float f = length(o);
            v.n = f < in + 0.3f ? unit(o) * -1 : f > rad - 0.3f ? unit(o) : axis * (h > 0 ? 1.f : -1.f);
        }
        lathe(planks, "wheel", c, axis, {{5.2f, -7}, {7.6f, -5}, {8.6f, 0}, {7.8f, 5}, {6.2f, 8}, {5.6f, 10}, {3.4f, 10.4f}, {3.2f, 9}, {0, 9}}, 40, 0.85f);
        const V3 u = unit(cross(axis, V3{0, 1, 0})), v = cross(axis, u);
        Patch& p = of(planks, "spokes", kBark);
        for (int k = 0; k < 12; k++) {
            const float t = turn + 2 * PI * float(k) / 12;
            const V3 d = u * std::cos(t) + v * std::sin(t);
            shade = 0.9f;
            bar(p, at(c + d * 6.5f), at(c + d * (in + 0.5f)), cross(axis, d), 4.4f * K, 3.6f * K, 0.02f, 0.42f);
        }
    }

    // ---- the cart: two boards that lean outwards, open before and behind
    void cart() {
        const V3 mid = at(CART, -20, (CART_N + CART_S) / 2);
        for (float s : {-1.f, 1.f}) {
            const V3 low{CART + s * 54, -81, 0}, top{CART + s * 100 - 4, 39, 0}, n = unit(V3{120, s * -42, 0}) * s;
            for (int in = 0; in < 2; in++) {
                const V3 off = n * (in ? -5.f : 0.f);
                Patch& p = sheet(in ? "cart board inside" : "cart board", 40, 14, [&](int i, int j) {
                    V3 q = mix(top, low, float(j) / 14) + off; q.z = CART_S + (CART_N - CART_S) * float(i) / 40; return at(q);
                }, in ? at(CART + s * 3000, 0, (CART_N + CART_S) / 2) : mid, 1.7f);
                p.dark = {18, 11, 6};
                if (in) p.robust = true;
            }
            Patch& e = of(planks, "cart edge", kBark);
            shade = 0.8f;
            for (float z : {CART_N - 1.5f, CART_S + 1.5f}) bar(e, at(low.x - n.x * 2.5f, low.y - n.y * 2.5f, z), at(top.x - n.x * 2.5f, top.y - n.y * 2.5f + 1, z), {1, 0, 0}, 7 * K, 5 * K, 0.01f);
            bar(e, at(top.x - n.x * 2.5f, top.y - n.y * 2.5f, CART_S - 0.5f), at(top.x - n.x * 2.5f, top.y - n.y * 2.5f, CART_N + 0.5f), {1, 0, 0}, 6 * K, 4 * K, 0.01f);
            for (float z : {AXLE_N, AXLE_S}) wheel({CART + s * 93, DOWN + 48.3f, z}, {s, 0, 0}, 48, z == AXLE_N ? 0.1f : 0.31f);
        }
        Patch& p = of(planks, "cart wood", kBark);
        shade = 0.62f, whole = true;
        for (int i = 0; i < 6; i++) bar(p, at(CART - 45 + 18 * float(i), -80, CART_S + 1), at(CART - 45 + 18 * float(i), -80, CART_N - 1), {1, 0, 0}, 17.6f * K, 4 * K, 0.01f);
        whole = false, shade = 0.75f;
        for (float z : {CART_N - 7, CART_S + 7}) bar(p, at(CART - 95, 33, z), at(CART + 95, 33, z), {0, 1, 0}, 9 * K, 6 * K, 0.02f);
        shade = 0.6f;
        for (float z : {AXLE_N, AXLE_S}) {
            bar(p, at(CART - 90, DOWN + 48.3f, z), at(CART - 58, DOWN + 48.3f, z), {0, 1, 0}, 8 * K, 8 * K), bar(p, at(CART + 58, DOWN + 48.3f, z), at(CART + 90, DOWN + 48.3f, z), {0, 1, 0}, 8 * K, 8 * K);
        }
        shade = 0.8f;
        bar(p, at(CART - 15, -76, CART_N - 70), at(CART - 15, -76, -998), {1, 0, 0}, 38 * K, 24 * K, 0.015f, 0.1f);     // its shaft
        shade = 0.85f;
        for (float z : {-1227.f, -1507.f}) pole(p, {at(CART - 126, DOWN + 9, z + 2), at(CART, DOWN + 9.4f, z), at(CART + 125.5f, DOWN + 9, z)}, {9.4f * K, 9 * K, 9.6f * K}, 24, 0, 0, true);    // the logs that hold its wheels
        // The ring on the shaft.
        Patch& g = of(pale, "cart ring", kBark);
        shade = 0.7f;
        std::vector<V3> ring;
        for (int i = 0; i <= 28; i++) { const float t = 2 * PI * float(i) / 28; ring.push_back(at(CART + 6, -76 + 8.5f * std::cos(t), -1006 + 8.5f * std::sin(t))); }
        pole(g, ring, std::vector<float>(ring.size(), 1.1f * K), 10);
        for (float z = CART_S - 5; z < CART_N + 30; z += 55) r.blocks.push_back({CART * K, z * K, 0, 0, 108 * K});
        for (float z = CART_N + 60; z < -995; z += 30) r.blocks.push_back({(CART - 15) * K, z * K, 0, 0, 22 * K});
    }

    // ---- the chariot: a painted shell, open behind
    static float line(const std::vector<Flat>& l, float y) {
        for (size_t i = 0; i + 1 < l.size(); i++) if (y <= l[i + 1][0]) return l[i][1] + (l[i + 1][1] - l[i][1]) * std::clamp((y - l[i][0]) / (l[i + 1][0] - l[i][0]), 0.f, 1.f);
        return l.back()[1];
    }
    // On its shell: f from one of its rear edges round before to the other (-1 to 1), at a height; in: so far within it.
    static V3 shell(float f, float y, float in = 0) {
        static const std::vector<Flat> REAR = {{DOWN - 2, -103}, {-20, -82}, {-15, -64}, {14, -22}, {30, -2}, {39, 14}};
        const float rear = line(REAR, y), k = y < -58 ? 1 - 0.03f * std::pow((-58 - y) / 40, 2.f) : std::pow(std::max(0.f, 1 - std::pow((y + 58) / 97.2f, 1.9f)), 1 / 2.3f);
        const float s = f < 0 ? -1.f : 1.f, g = std::fabs(f), w = std::max(0.f, HALF * k - in), l = std::max(0.f, 62 * k - in), mid = 5;
        if (g > 0.55f) return chariot(mid + (rear - mid) * (g - 0.55f) / 0.45f, BODY + s * w, y);
        const float t = PI / 2 * g / 0.55f, e = 2 / 2.3f;
        return chariot(mid + l * std::pow(std::max(std::cos(t), 0.f), e), BODY + s * w * std::pow(std::sin(t), e), y);
    }
    void chariot_() {
        auto high = [](int j, int m) { return DOWN - 0.5f + (39 - DOWN + 0.4f) * std::sin(PI / 2 * std::pow(1 - float(j) / float(m), 0.8f)); };
        const V3 mid = at(chariot(-20, BODY, -50));
        for (int in = 0; in < 2; in++) {
            Patch& p = sheet(in ? "chariot inside" : "chariot", 96, 44, [&](int i, int j) { return at(shell(float(i) / 48 - 1, high(j, 44), in ? 4.f : 0.f)); }, mid, 1.9f);
            for (Vertex& v : p.v) if ((dot(v.n, v.p - mid) < 0) != bool(in)) v.n = v.n * -1;
            if (in) { p.plain = {0.05f, 0.035f, 0.025f}, p.robust = true; }
        }
        Patch& e = of(planks, "chariot edge", kBark);
        shade = 0.6f;
        for (float s : {-1.f, 1.f}) {
            std::vector<V3> q;
            for (int j = 0; j <= 44; j++) q.push_back(at(shell(s, high(j, 44), 2)));
            pole(e, q, std::vector<float>(q.size(), 2.6f * K), 10);
        }
        whole = true, shade = 0.5f;
        for (int i = 0; i < 9; i++) { const float c = BODY - 64 + 16 * float(i), f = 38 - 0.0085f * (c - BODY) * (c - BODY); bar(e, at(chariot(-98, c, DOWN + 9)), at(chariot(f, c, DOWN + 9)), ACROSS, 15.7f * K, 4 * K, 0.01f); }
        whole = false;
        for (float s : {-1.f, 1.f}) {                // the rails to hold on to
            std::vector<V3> q;
            for (const Flat& f : smooth({{-75, -23}, {-73, -10}, {-64, 3}, {-48, 11}, {-30, 15}, {-12, 17}, {-3, 16}}, 6)) {
                const float t = (f[0] + 75) / 72;
                q.push_back(at(chariot(f[0], BODY + s * (69 - 22 * t), f[1])));
            }
            shade = 1.1f;
            pole(of(pale, "chariot rail", kBark), q, std::vector<float>(q.size(), 2.3f * K), 14, 0, 0, true);
            wheel(chariot(0, s * 97, DOWN + 50), ACROSS * s, 50, 0.05f);
        }
        shade = 0.6f;
        bar(e, at(chariot(0, -94, DOWN + 50)), at(chariot(0, -62, DOWN + 50)), {0, 1, 0}, 8 * K, 8 * K), bar(e, at(chariot(0, 82, DOWN + 50)), at(chariot(0, 94, DOWN + 50)), {0, 1, 0}, 8 * K, 8 * K);
        // The boss before: bronze, with its studs.
        const V3 c = chariot(64, BODY - 2, -45);
        Patch& b = sheet("chariot boss", 60, 14, [&](int i, int j) {
            const float t = 2 * PI * float(i) / 60, q = float(j) / 14, rad = 26 * q;
            const float up = 5 * std::sqrt(std::max(0.f, 1 - q * q * 0.96f)) + 3.2f * std::exp(-q * q * 60) + (q > 0.86f ? 1.2f * std::sin((q - 0.86f) / 0.14f * PI) : 0) - 2;
            return at(c + ACROSS * (rad * std::sin(t)) + V3{0, rad * std::cos(t), 0} + AHEAD * up);
        }, at(c - AHEAD * 60), 2.8f);
        b.plain = {0.45f, 0.42f, 0.32f}, b.one = true;
        for (int i = 0; i < 6; i++) {
            const float t = 2 * PI * float(i) / 6;
            shade = 1;
            lathe(pale, "boss stud", c + ACROSS * (17.5f * std::sin(t)) + V3{0, 17.5f * std::cos(t), 0} + AHEAD * 1.6f, AHEAD, {{0, 1.9f}, {0.8f, 1.7f}, {1.5f, 1}, {1.8f, 0}}, 16, 0.95f);
        }
        // Its shafts, on the ground, and their bands.
        for (const auto& [a, far] : {Flat{-36, 282}, Flat{86 - 30, 267}}) {
            shade = 0.72f;
            bar(e, at(chariot(30, a, DOWN + 8)), at(chariot(far, a, DOWN + 6.6f)), ACROSS, 12 * K, 12.5f * K, 0.01f, 0.15f);
            shade = 0.95f;
            for (float f : {96.f, 172.f, 246.f}) bar(of(pale, "shaft band", kBark), at(chariot(f - 9, a, DOWN + 7.4f)), at(chariot(f + 9, a, DOWN + 7.2f)), ACROSS, 14 * K, 14.4f * K, 0, 0.12f);
            for (float f = 90; f < 285; f += 40) { const V3 q = chariot(std::min(f, far), a, 0) * K; r.blocks.push_back({q.x, q.z, 0, 0, 9 * K}); }
        }
        for (const auto& [f, s, rad] : std::vector<std::array<float, 3>>{{10, 10, 72}, {-55, -40, 50}, {-55, 60, 50}, {0, -98, 12}, {-30, -98, 12}, {30, -98, 12}, {0, 98, 12}, {-30, 98, 12}, {30, 98, 12}, {-60, 10, 60}}) { const V3 q = chariot(f, s, 0) * K; r.blocks.push_back({q.x, q.z, 0, 0, rad * K}); }
    }

    // ---- a chair: a hide on four legs, two of them long ones, with a bow between
    void chair(const Chair& c) {
        const V3 b0{c.back0[0], 0, c.back0[1]}, b1{c.back1[0], 0, c.back1[1]}, f0{c.front0[0], 0, c.front0[1]}, f1{c.front1[0], 0, c.front1[1]};
        const V3 mid = (b0 + b1 + f0 + f1) * 0.25f, across = unit(b1 - b0), ahead = unit((f0 + f1 - b0 - b1) * 0.5f);
        const float seat = -66;
        Patch& p = of(planks, "chair", kBark);
        shade = 0.62f;
        auto post = [&](V3 q, float y1, float rad) { pole(p, {at(q.x, DOWN, q.z), at(q.x, (DOWN + y1) / 2, q.z), at(q.x, y1 - 1, q.z), at(q.x, y1, q.z)}, {rad * K, rad * K, rad * K, rad * 0.8f * K}, 16, 0, 0, true); };
        post(b0, 32, 3.5f), post(b1, 32, 3.5f), post(f0, seat - 1, 3.6f), post(f1, seat - 1, 3.6f);
        pole(p, {at(b0 - across * 12 + V3{0, 33, 0}), at((b0 + b1) * 0.5f + V3{0, 33.6f, 0}), at(b1 + across * 12 + V3{0, 33, 0})}, {2 * K, 2.4f * K, 2 * K}, 14, 0, 0, true);
        auto bow = [&](V3 a, V3 b, float y, float rise, float thick) {
            std::vector<V3> q;
            for (int i = 0; i <= 20; i++) { const float t = float(i) / 20; V3 e = mix(a, b, t); e.y = y + rise * 4 * t * (1 - t); q.push_back(at(e)); }
            pole(p, q, std::vector<float>(q.size(), thick * K), 12);
        };
        bow(b0, b1, -1.3f, 9.5f, 2);
        bow(f0, f1, seat - 14, 11, 2.4f), bow(b0, f0, seat - 14, 11, 2.2f), bow(b1, f1, seat - 14, 11, 2.2f), bow(b0, b1, seat - 14, 11, 2.2f);
        // The hide: its corners pulled out over the legs, so that its edges run inwards.
        auto hide = [&](float u, float v, float y) {
            const float a = std::fabs(u), b = std::fabs(v), in = 0.10f;
            const float x = u * (1.13f - in * (1 - b * b)), z = v * (1.13f - in * (1 - a * a));
            V3 q = mix(mix(b0, b1, 0.5f + x / 2), mix(f0, f1, 0.5f + x / 2), 0.5f + z / 2);
            q.y = y - 2.6f * (1 - u * u) * (1 - v * v);
            return at(q);
        };
        Patch& h = sheet("chair hide", 24, 24, [&](int i, int j) { return hide(float(i) / 12 - 1, float(j) / 12 - 1, seat + 1.2f); }, at(mid + V3{0, -400, 0}), 2.2f);
        h.plain = {0.42f, 0.36f, 0.27f};
        Patch& w = sheet("chair hide under", 12, 12, [&](int i, int j) { return hide(float(i) / 6 - 1, float(j) / 6 - 1, seat); }, at(mid + V3{0, 400, 0}), 0.8f);
        w.plain = {0.12f, 0.09f, 0.06f};
        std::vector<V3> hem;
        for (int k = 0; k <= 96; k++) { const int e = k / 24 % 4; const float t = float(k % 24) / 12 - 1; hem.push_back(e == 0 ? hide(t, -1, seat + 0.6f) : e == 1 ? hide(1, t, seat + 0.6f) : e == 2 ? hide(-t, 1, seat + 0.6f) : hide(-1, -t, seat + 0.6f)); }
        shade = 0.8f;
        pole(of(pale, "chair hem", kBark), hem, std::vector<float>(hem.size(), 0.9f * K), 8);
        shade = 1.2f;
        for (int k = 0; k < 24; k++) {
            const int e = k / 6; const float t = (float(k % 6) + 0.1f) / 3 - 1;
            const V3 q = (e == 0 ? hide(t, -0.93f, seat + 1.2f) : e == 1 ? hide(0.93f, t, seat + 1.2f) : e == 2 ? hide(-t, 0.93f, seat + 1.2f) : hide(-0.93f, -t, seat + 1.2f)) * (1 / K);
            lathe(pale, "chair stud", q, {0, 1, 0}, {{0, 1.1f}, {0.8f, 0.9f}, {1.3f, 0}}, 10, 1.1f);
        }
        (void)ahead;
        r.blocks.push_back({mid.x * K, mid.z * K, 0, 0, 42 * K});
        for (V3 q : {b0, b1, f0, f1}) r.blocks.push_back({q.x * K, q.z * K, 0, 0, 7 * K});
    }

    // ---- where the wall stops one
    void blocks() {
        for (float t = 0; t < 2 * PI; t += 0.035f) { const V3 p = dome(t, DOWN, -40) * K; if (std::fabs(std::remainder(t, 2 * PI)) > 0.2f) r.blocks.push_back({p.x, p.z, 0, 0, 48 * K}); }
        r.blocks.push_back({-90 * K, (FLAT - 7) * K, (SILL - 56) * K, 100 * K, 0}), r.blocks.push_back({(SILL + 56) * K, (FLAT - 7) * K, 290 * K, 100 * K, 0});
    }
};
}  // namespace

// What the pictures' floor mirrors, of things and of the light on the walls, is taken from other views: it mirrors them anew.
static bool wrong(V3 eye, V3 p, V3) {
    const V3 e = eye * (1 / K), a = p * (1 / K);
    if (a.y > DOWN + 0.5f) return false;
    static const std::vector<std::array<float, 4>> THINGS = [] {     // round things: where, how wide, how high
        std::vector<std::array<float, 4>> q;
        for (float z : {-1340.f, -1290.f, -1220.f, -1150.f, -1100.f}) q.push_back({103.7f, z, 52, 6});
        for (float z : {-1490.f, -1400.f, -1300.f, -1200.f}) q.push_back({CART, z, 112, 48});
        q.push_back({CART - 15, -1100, 30, -55}), q.push_back({CART - 15, -1040, 30, -55});
        const V3 c = chariot(-15, BODY, 0);
        q.push_back({c.x, c.z, 118, 48});
        for (const Chair& s : CHAIRS) q.push_back({(s.back0[0] + s.front1[0]) / 2, (s.back0[1] + s.front1[1]) / 2, 54, 40});
        return q;
    }();
    const float far = std::max(1.f, std::hypot(a.x - e.x, a.z - e.z)), up = (e.y - DOWN) / far, x = (a.x - e.x) / far, z = (a.z - e.z) / far;
    for (float d = 0; d < 2600; d += 8) {
        const float qx = a.x + x * d, qz = a.z + z * d, y = DOWN + up * d;
        if (y > 320) return false;
        for (const auto& t : THINGS) if (y < t[3] && std::hypot(qx - t[0], qz - t[1]) < t[2]) return true;
        const float s = slim(y), m = (qx - X0) / (WIDE * s), n = (qz - Z0) / (DEEP * s);
        if (m * m + n * n < 1 && qz < FLAT) continue;
        if (std::fabs(qx - SILL) < 90 && qz > Z0) return y < 95;
        const float w = angle(qx, qz);
        for (const Flat& t : TORCHES) if (std::fabs(std::remainder(w - angle(t[0], t[1]), 2 * PI)) < 0.03f + 0.0009f * std::max(0.f, y - 60) && y > 0) return true;
        for (const Niche& t : NICHES) if (std::fabs(std::remainder(w - (angle(t.x0, t.z0) + std::remainder(angle(t.x1, t.z1) - angle(t.x0, t.z0), 2 * PI) / 2), 2 * PI)) < 0.18f && y > -34 && y < 60) return true;
        return false;
    }
    return false;
}

Room dragontomb() {
    Crypt m;
    Room& r = m.r;
    r.x0 = (X0 - WIDE) * K, r.x1 = (X0 + WIDE) * K, r.z0 = (Z0 - DEEP) * K, r.z1 = (FLAT + 2) * K, r.floor = DOWN * K, r.high = (Y0 + HIGH + 4) * K, r.eye = -DOWN * K;
    r.lens = {220.87f, 184.06f, 160.97f, 96.02f, -0.0022f};
    for (Flat s : {Flat{-139, -478}, {96, -478}, {332, -478}, {-135, -777}, {96, -777}, {346, -777}, {-126, -1231}, {354, -1231}, {-113, -1624}, {96, -1624}, {343, -1624}, {-94, -1872}, {96, -1872}, {339, -1872}}) r.spots.push_back(at(s[0], 0, s[1]));
    r.polished = true, r.wrong = wrong;
    r.start = at(SILL, 0, -330), r.startYaw = 180;
    r.doors.push_back({(SILL - 60) * K, -250 * K, (SILL + 60) * K, -190 * K, {0, 0, 1}, "passage", -128 * hall::K, 106.7f * hall::K, 0});
    r.hearth = at(X0, 190, Z0), r.hearthOut = 0, r.fire = false;
    r.lamps = {{at(815, 22, -735), {8, 0.4f, 0.3f}, 420}};       // red light, in the first niche
    r.round = {at(96, 0, -500), at(-140, 0, -500), at(-135, 0, -777), at(-300, 0, -800), at(-250, 0, -1240), at(-126, 0, -1500), at(-300, 0, -1760), at(96, 0, -1872), at(96, 0, -1500), at(340, 0, -1624), at(500, 0, -1850), at(354, 0, -1300), at(560, 0, -1100), at(600, 0, -800), at(346, 0, -777), at(100, 0, -800), at(230, 0, -1230), at(215, 0, -900), at(340, 0, -700), at(96, 0, -478), at(SILL, 0, -270)};
    m.wood = m.piece("wood piece", 53, {40, 141, 98, 141, 98, 158, 40, 158}, 58 * 1.15f, 26, 3);
    m.planks = m.piece("plank piece", 65, {82, 72, 138, 77, 136, 92, 80, 89}, 95, 32, 2.6f);
    m.bones = m.piece("bone piece", 68, {65, 97, 72, 97, 72, 102, 65, 102}, 18, 15, 4);
    m.pale = m.piece("pale piece", 61, {236, 91.5f, 262, 86.8f, 262, 88.2f, 236, 93.2f}, 30, 4, 4);
    m.red = m.piece("ruby piece", 53, {150, 105, 159, 105, 157, 110, 152, 110}, 10, 6, 5);
    m.iron = m.planks;
    m.around = 60, m.down = 40;
    m.room();
    for (const Niche& n : NICHES) m.niche(n);
    m.door();
    m.coffin();
    m.cart();
    m.chariot_();
    for (const Chair& c : CHAIRS) m.chair(c);
    for (const Flat& t : TORCHES) m.torch(t);
    m.blocks();
    return std::move(m.r);
}
