// The tavern (OBRG.KFG), measured from its 24 views: where the same thing is seen from two of the
// three spots, the two lines of sight cross at its place. The room is 713 wide and 1,048 long, and
// the eye 100 above the floor.
#include "room.h"
#include <algorithm>
#include <functional>

namespace {
constexpr float PI = 3.14159265f;
constexpr float L = -353, R = 360, DOOR = 518, BACK = -530, FLOOR = -100;
constexpr float EAVES = 155;                      // the side walls' top
constexpr float MID = (L + R) / 2, SLOPE = 0.81f;
float roofAt(float x) { return EAVES + (x < MID ? x - L : R - x) * SLOPE; }

struct Maker {
    Room r;

    Patch& add(const std::string& name, float detail) {
        r.patches.emplace_back();
        r.patches.back().name = name;
        r.patches.back().detail = detail;
        return r.patches.back();
    }
    // A flat piece: any convex outline, seen with its corners clockwise.
    Patch& flat(const std::string& name, std::vector<V3> c, float detail = 2) {
        Patch& p = add(name, detail);
        V3 u = unit(c[1] - c[0]), n = {0, 0, 0};
        for (size_t i = 1; i + 1 < c.size(); i++) n = n + cross(c[i + 1] - c[0], c[i] - c[0]);
        n = unit(n);
        V3 w = cross(u, n);
        float a0 = 1e9f, b0 = 1e9f, a1 = -1e9f, b1 = -1e9f;
        for (V3 q : c) {
            float a = dot(q, u), b = dot(q, w);
            a0 = std::min(a0, a), a1 = std::max(a1, a), b0 = std::min(b0, b), b1 = std::max(b1, b);
        }
        for (V3 q : c) p.v.push_back({q, n, dot(q, u) - a0, dot(q, w) - b0});
        for (uint32_t i = 1; i + 1 < c.size(); i++) p.tri.insert(p.tri.end(), {0, i, i + 1});
        p.w = a1 - a0, p.h = b1 - b0;
        return p;
    }
    struct Box2 { float a0, b0, a1, b1; };
    // A wall of rectangles that share one patch, so that its texture has no seams.
    Patch& wall(const std::string& name, const std::vector<Box2>& parts, std::function<V3(float, float)> at, V3 n, float detail) {
        Patch& p = add(name, detail);
        float a0 = 1e9f, b0 = 1e9f, a1 = -1e9f, b1 = -1e9f;
        for (const Box2& q : parts) {
            a0 = std::min(a0, q.a0), a1 = std::max(a1, q.a1), b0 = std::min(b0, q.b0), b1 = std::max(b1, q.b1);
        }
        for (const Box2& q : parts) {
            uint32_t i = uint32_t(p.v.size());
            for (int k = 0; k < 4; k++) {
                float a = k == 1 || k == 2 ? q.a1 : q.a0, b = k >= 2 ? q.b1 : q.b0;
                p.v.push_back({at(a, b), n, a - a0, b1 - b});
            }
            p.tri.insert(p.tri.end(), {i, i + 1, i + 2, i, i + 2, i + 3});
        }
        p.w = a1 - a0, p.h = b1 - b0;
        return p;
    }
    // A wall with holes in it, cut into rectangles.
    static std::vector<Box2> cut(Box2 all, const std::vector<Box2>& holes) {
        std::vector<float> a = {all.a0, all.a1}, b = {all.b0, all.b1};
        for (const Box2& h : holes) a.insert(a.end(), {h.a0, h.a1}), b.insert(b.end(), {h.b0, h.b1});
        std::sort(a.begin(), a.end()), std::sort(b.begin(), b.end());
        std::vector<Box2> out;
        for (size_t i = 0; i + 1 < a.size(); i++)
            for (size_t j = 0; j + 1 < b.size(); j++) {
                float am = (a[i] + a[i + 1]) / 2, bm = (b[j] + b[j + 1]) / 2;
                bool in = a[i + 1] - a[i] > 0.01f && b[j + 1] - b[j] > 0.01f;
                for (const Box2& h : holes) in = in && !(am > h.a0 && am < h.a1 && bm > h.b0 && bm < h.b1);
                if (in) out.push_back({a[i], b[j], a[i + 1], b[j + 1]});
            }
        return out;
    }
    // Of a solid thing about `mid`: its faces look away from there, and are painted only from views before them.
    static void solid(Patch& p, V3 mid) {
        float s = 0;
        for (const Vertex& v : p.v) s += dot(v.n, unit(v.p - mid));
        if (s < 0) for (Vertex& v : p.v) v.n = v.n * -1;
        p.solid = true;
    }
    // An upright block on any outline (as seen from above, clockwise with z up the page).
    void block(const std::string& name, const std::vector<V3>& c, float y0, float y1, float detail, bool top = true, bool bottom = true) {
        V3 mid{0, (y0 + y1) / 2, 0};
        for (V3 q : c) mid.x += q.x / float(c.size()), mid.z += q.z / float(c.size());
        for (size_t i = 0; i < c.size(); i++) {
            V3 a = c[i], b = c[(i + 1) % c.size()];
            if (length(a - b) < 0.5f) continue;
            solid(flat(name + " side", {{b.x, y1, b.z}, {a.x, y1, a.z}, {a.x, y0, a.z}, {b.x, y0, b.z}}, detail), mid);
        }
        std::vector<V3> t, u;
        for (V3 q : c) t.push_back({q.x, y1, q.z}), u.insert(u.begin(), {q.x, y0, q.z});
        if (top) solid(flat(name + " top", t, detail), mid);
        if (bottom) solid(flat(name + " under", u, detail / 2), mid);
    }
    void box(const std::string& name, V3 a, V3 b, float detail, bool top = true, bool bottom = true) {
        block(name, {{a.x, 0, a.z}, {a.x, 0, b.z}, {b.x, 0, b.z}, {b.x, 0, a.z}}, a.y, b.y, detail, top, bottom);
    }
    // A band of quads between rings of points: ring(j, i) for i = 0..n (the last is the first again).
    Patch& rings(const std::string& name, int rows, int n, std::function<V3(int, int)> ring, float detail) {
        Patch& p = add(name, detail);
        std::vector<float> down(size_t(rows), 0.f);
        float wide = 0;
        for (int j = 0; j < rows; j++) {
            float round = 0;
            for (int i = 0; i < n; i++) round += length(ring(j, i + 1) - ring(j, i));
            wide = std::max(wide, round);
            if (j) down[size_t(j)] = down[size_t(j - 1)] + std::max(0.05f, length(ring(j, 0) - ring(j - 1, 0)));
        }
        for (int j = 0; j < rows; j++)
            for (int i = 0; i <= n; i++) {
                V3 a = ring(j, (i + 1) % n) - ring(j, (i + n - 1) % n), b = ring(std::min(j + 1, rows - 1), i) - ring(std::max(j - 1, 0), i);
                p.v.push_back({ring(j, i), unit(cross(b, a)), wide * float(i) / float(n), down[size_t(j)]});
            }
        for (int j = 0; j + 1 < rows; j++)
            for (int i = 0; i < n; i++) {
                uint32_t a = uint32_t(j * (n + 1) + i), b = a + uint32_t(n + 1);
                p.tri.insert(p.tri.end(), {a, a + 1, b + 1, a, b + 1, b});
            }
        p.w = wide, p.h = down.back();
        return p;
    }
    // Something turned: radius and height, from the top down.
    Patch& turned(const std::string& name, V3 c, const std::vector<std::pair<float, float>>& prof, int n, float detail) {
        Patch& p = rings(name, int(prof.size()), n, [&](int j, int i) {
            float t = 2 * PI * float(i % n) / float(n);
            return V3{c.x + std::sin(t) * prof[size_t(j)].first, c.y + prof[size_t(j)].second, c.z + std::cos(t) * prof[size_t(j)].first};
        }, detail);
        solid(p, c + V3{0, prof[0].second / 2, 0});
        return p;
    }
    void goblet(float x, float y, float z) {
        turned("goblet", {x, y, z}, {{5.2f, 22}, {6.0f, 17}, {5.6f, 13}, {3.4f, 9.6f}, {0.9f, 8.2f}, {0.7f, 2}, {2, 0.9f}, {6.6f, 0.3f}}, 16, 1).material = kGlass;
    }
    void candle(float x, float y, float z, float tall, bool dish) {
        if (dish) turned("dish", {x, y, z}, {{0.1f, 2.6f}, {2.2f, 2.2f}, {6.0f, 1.2f}, {8.2f, 3.0f}, {8.8f, 2.6f}, {6.4f, 0.1f}}, 20, 3);
        turned("candle", {x, y, z}, {{0.05f, tall}, {1.5f, tall - 0.2f}, {1.7f, 0}}, 12, 1).material = kWax;
        r.candles.push_back({{x, y + tall + 2.6f, z}, 1});
    }
    // A slab of tree trunk: its top, and a rough edge that swells out.
    void slab(const std::string& name, const std::vector<V3>& top, V3 mid, float out, float thick, float detail) {
        std::vector<V3> c = top;
        const V3 core = mid + V3{0, top[0].y - thick / 2 - mid.y, 0};
        solid(flat(name + " top", c, detail), core);
        const float swell[6] = {0, 0.55f, 0.95f, 1.0f, 0.7f, -0.2f}, down[6] = {0, 0.08f, 0.3f, 0.55f, 0.82f, 1};
        int n = int(c.size());
        solid(rings(name + " edge", 6, n, [=](int j, int i) {
            V3 q = c[size_t(((n - i) % n + n) % n)];
            V3 a = c[size_t(((n - i + 1) % n + n) % n)] - c[size_t(((n - i - 1) % n + n) % n)];
            V3 o = unit({-a.z, 0, a.x});
            if (dot(o, q - mid) < 0) o = o * -1;
            return q + o * (out * swell[j]) - V3{0, thick * down[j], 0};
        }, detail), core);
        std::vector<V3> under;
        for (auto i = c.rbegin(); i != c.rend(); ++i) under.push_back(*i - V3{0, thick, 0});
        solid(flat(name + " under", under, 0.5f), core);
    }
    void stool(float x, float z) {
        std::vector<V3> c;
        for (int i = 0; i < 24; i++) c.push_back({x + 21.5f * std::sin(2 * PI * float(i) / 24), -64, z + 21.5f * std::cos(2 * PI * float(i) / 24)});
        slab("stool", c, {x, 0, z}, 2, 10.5f, 3);
        turned("stool leg", {x, -100, z}, {{9, 27}, {7, 14}, {8, 6}, {13, 0}}, 8, 2);
        r.blocks.push_back({x, z, 0, 0, 25});
    }
    void bench(float x0, float x1) {
        box("bench", {x0, -75, 145}, {x1, -68, 366}, 3);
        for (float z : {172.f, 330.f}) box("bench leg", {x0 + 14, -100, z}, {x1 - 14, -75, z + 14}, 1.5f, false, false);
        r.blocks.push_back({x0, 145, x1, 366, 0});
    }
    void longTable(float x0, float x1) {
        x0 += 6, x1 -= 6;
        float m = (x0 + x1) / 2, h = (x1 - x0) / 2, z0 = 82, z1 = 400;
        const float END = 100;   // the ends are drawn out, not round
        std::vector<V3> c;
        for (int i = 0; i <= 20; i++) c.push_back({m - h * std::cos(PI * float(i) / 20), -50.4f, z1 - END + END * std::sin(PI * float(i) / 20)});
        for (int i = 0; i <= 20; i++) c.push_back({m + h * std::cos(PI * float(i) / 20), -50.4f, z0 + END - END * std::sin(PI * float(i) / 20)});
        slab("long table", c, {m, 0, (z0 + z1) / 2}, 6, 11, 4);
        for (float z : {138.f, 312.f}) box("table leg", {m - 20, -100, z}, {m + 20, -69, z + 26}, 1.5f, false, false);
        r.blocks.push_back({x0, z0 + 20, x1, z1 - 20, 0});
        r.blocks.push_back({m, z0 + h, 0, 0, h}), r.blocks.push_back({m, z1 - h, 0, 0, h});
    }
    void roundTable(float x, float z) {
        std::vector<V3> c;
        for (int i = 0; i < 48; i++) c.push_back({x + 70 * std::sin(2 * PI * float(i) / 48), -45, z + 70 * std::cos(2 * PI * float(i) / 48)});
        slab("round table", c, {x, 0, z}, 8, 15.5f, 4);
        turned("table foot", {x, -100, z}, {{16, 35}, {12, 24}, {13, 10}, {22, 0}}, 12, 1.5f);
        r.blocks.push_back({x, z, 0, 0, 84});
    }
};

}  // namespace

Room tavern() {
    Maker m;
    Room& r = m.r;
    r.x0 = L, r.x1 = R, r.z0 = BACK, r.z1 = DOOR, r.floor = FLOOR;

    m.flat("floor", {{L, FLOOR, DOOR}, {R, FLOOR, DOOR}, {R, FLOOR, BACK}, {L, FLOOR, BACK}}, 2.4f).clone = 34;

    // The side walls. Three windows each: a sill, and beyond the wall the eaves, hanging down to 88.
    constexpr float DEEP = 34, OUT = 82;
    const std::vector<Maker::Box2> left = {{-368, 36, -270, 126}, {-55, 36, 38, 126}, {237, 36, 336, 126}};
    const std::vector<Maker::Box2> right = {{-352, 36, -254, 126}, {-46, 36, 50, 126}, {256, 36, 355, 126}};
    for (const auto& h : left) r.windows.push_back({h.a0 + 3, h.a1 - 3, 38, 62});   // (higher up the eaves are before the sun)
    for (int s = 0; s < 2; s++) {
        const auto& holes = s ? right : left;
        const float x = s ? R : L, o = s ? 1.f : -1.f;
        // `a` runs the way it is read from inside: towards the door on the left, away from it on the right.
        auto parts = Maker::cut({BACK, FLOOR, DOOR, EAVES + 18}, holes);
        Patch& w = m.wall(s ? "right wall" : "left wall", parts, [=](float a, float b) { return V3{x, b, a}; }, {-o, 0, 0}, 2.8f);
        w.clone = 14, w.how = Patch::kColumn;
        if (s) for (Vertex& q : w.v) q.u = w.w - q.u;
        for (const auto& h : holes) {
            const float x2 = x + o * DEEP;
            auto q = [&](const char* name, V3 a, V3 b, V3 c, V3 d) { s ? m.flat(name, {b, a, d, c}, 2.5f) : m.flat(name, {a, b, c, d}, 2.5f); };
            q("sill", {x2, h.b0, h.a0}, {x2, h.b0, h.a1}, {x, h.b0, h.a1}, {x, h.b0, h.a0});
            q("lintel", {x, h.b1, h.a0}, {x, h.b1, h.a1}, {x2, h.b1, h.a1}, {x2, h.b1, h.a0});
            q("window side", {x, h.b1, h.a0}, {x2, h.b1, h.a0}, {x2, h.b0, h.a0}, {x, h.b0, h.a0});
            q("window side", {x2, h.b1, h.a1}, {x, h.b1, h.a1}, {x, h.b0, h.a1}, {x2, h.b0, h.a1});
        }
        V3 a{x, EAVES, BACK - 100}, b{x, EAVES, DOOR + 100}, c{x + o * OUT, EAVES - OUT * SLOPE, DOOR + 100}, d{x + o * OUT, EAVES - OUT * SLOPE, BACK - 100};
        s ? m.flat("eaves", {b, a, d, c}, 0.5f) : m.flat("eaves", {a, b, c, d}, 0.5f);
        // The roof, and its beams.
        const float UP = 17;
        V3 e{x, EAVES + UP, BACK}, f{x, EAVES + UP, DOOR}, g{MID, roofAt(MID) + UP, DOOR}, h{MID, roofAt(MID) + UP, BACK};
        s ? m.flat("roof", {e, f, g, h}, 1.2f) : m.flat("roof", {f, e, h, g}, 1.2f);
        for (float z : {503.f, 325.f, 172.f, 25.f, -135.f, -335.f, -515.f}) {
            const float a = z - 14, b = z + 14, T = roofAt(MID);
            m.flat("rafter", {{x, EAVES, a}, {x, EAVES, b}, {MID, T, b}, {MID, T, a}}, 2);
            m.flat("rafter side", {{x, EAVES, a}, {MID, T, a}, {MID, T + UP, a}, {x, EAVES + UP, a}}, 1.5f);
            m.flat("rafter side", {{x, EAVES, b}, {MID, T, b}, {MID, T + UP, b}, {x, EAVES + UP, b}}, 1.5f);
        }
        // Hills and sky, far off.
        const float X = x + o * 3000;
        m.flat("outside", {{X, 1000, -5000}, {X, 1000, 5000}, {X, -700, 5000}, {X, -700, -5000}}, 0.12f).material = kSky;
    }
    m.flat("outside", {{-3000, 2600, DOOR + 3000}, {3000, 2600, DOOR + 3000}, {3000, 600, DOOR + 3000}, {-3000, 600, DOOR + 3000}}, 0.15f).material = kSky;

    // The two ends. That with the door has four windows, two of them high up with the sky in them.
    const std::vector<Maker::Box2> ends = {{-172, 172, -105, 217}, {103, 172, 170, 217}};
    auto parts = Maker::cut({L, FLOOR, R, EAVES + 80}, ends);
    // Above that the gable narrows.
    Patch& w = m.wall("door wall", parts, [](float a, float b) { return V3{a, b, DOOR}; }, {0, 0, -1}, 2.8f);
    w.clone = 14, w.how = Patch::kColumn;
    m.flat("door gable", {{L, EAVES + 80, DOOR}, {MID, roofAt(MID) + 80, DOOR}, {R, EAVES + 80, DOOR}}, 1);
    for (const auto& h : ends) {
        const float z = DOOR + DEEP;
        m.flat("high sill", {{h.a0, h.b0, z}, {h.a1, h.b0, z}, {h.a1, h.b0, DOOR}, {h.a0, h.b0, DOOR}}, 2);
        m.flat("high side", {{h.a0, h.b1, DOOR}, {h.a0, h.b1, z}, {h.a0, h.b0, z}, {h.a0, h.b0, DOOR}}, 2);
        m.flat("high side", {{h.a1, h.b1, z}, {h.a1, h.b1, DOOR}, {h.a1, h.b0, DOOR}, {h.a1, h.b0, z}}, 2);
        m.flat("high lintel", {{h.a0, h.b1, DOOR}, {h.a1, h.b1, DOOR}, {h.a1, h.b1, z}, {h.a0, h.b1, z}}, 2);
    }
    m.flat("back wall", {{R, EAVES + 18, BACK}, {L, EAVES + 18, BACK}, {L, FLOOR, BACK}, {R, FLOOR, BACK}}, 2.4f);
    m.flat("back gable", {{MID, roofAt(MID) + 19, BACK}, {L, EAVES + 18, BACK}, {R, EAVES + 18, BACK}}, 2).clone = 20;

    // The hearth.
    m.box("hearth", {-140, FLOOR, BACK}, {152, -87, -370}, 3, true, false);
    m.box("mantel", {-140, 18, BACK}, {153, 49, -372}, 3.5f);
    for (int s = 0; s < 2; s++) {   // stone pillars, wider at their head, where the mantel lies on them
        const float P[][3] = {{18, 2, -374}, {9, 6, -378}, {0, 13, -385}, {-15, 26, -394}, {-40, 31, -400}, {-64, 22, -397}, {-87, 17, -394}};
        const float o = s ? -115.f : 129.f, i = s ? -69.f : 83.f, d = s ? 1.f : -1.f;
        Patch& p = m.add("pillar", 3.5f);
        for (int j = 0; j < 7; j++) {
            const V3 c[4] = {{i, P[j][0], -470}, {i, P[j][0], P[j][2]}, {o + d * P[j][1], P[j][0], P[j][2]}, {o - d * 2, P[j][0], -465}};
            const float u[4] = {0, 100, 150, 250};
            const V3 n[3] = {{d, 0, 0}, {0, 0, 1}, {-d, 0, 0}};
            for (int k = 0; k < 3; k++)
                for (int e = 0; e < 2; e++) p.v.push_back({c[k + e], n[k], u[k + e], 18 - P[j][0]});
        }
        for (uint32_t j = 0; j < 6; j++)
            for (uint32_t k = 0; k < 3; k++) {
                uint32_t a = j * 6 + k * 2, b = a + 6;
                p.tri.insert(p.tri.end(), {a, a + 1, b + 1, a, b + 1, b});
            }
        p.w = 250, p.h = 105;
    }
    {   // the chimney: straight, then drawn in with a curve
        const float P[][4] = {{49, -118, 126, -392}, {101, -116, 126, -394}, {106, -106, 116, -400}, {114, -96, 107, -407}, {126, -87, 99, -414},
                              {140, -80, 93, -420}, {156, -75, 90, -426}, {300, -71, 91, -436}, {460, -70, 90, -442}};
        Patch& p = m.add("chimney", 2.6f);
        for (int j = 0; j < 9; j++) {
            const float *q = P[j], ym = 460 - q[0];
            const V3 c[4] = {{q[2], q[0], BACK}, {q[2], q[0], q[3]}, {q[1], q[0], q[3]}, {q[1], q[0], BACK}};
            const float u[4] = {0, 140, 140 + (126.f + 118.f), 280 + 244.f};
            for (int k = 0; k < 3; k++)
                for (int e = 0; e < 2; e++) {
                    V3 n = k == 0 ? V3{1, 0, 0} : k == 1 ? V3{0, 0, 1} : V3{-1, 0, 0};
                    float uu = k == 1 ? 140 + (126 - c[1 + e].x) : u[k + e];
                    if (k == 2 && e == 0) uu = 140 + 244.f;
                    p.v.push_back({c[k + e], n, uu, ym});
                }
        }
        for (uint32_t j = 0; j < 8; j++)
            for (uint32_t k = 0; k < 3; k++) {
                uint32_t a = (j + 1) * 6 + k * 2, b = j * 6 + k * 2;
                p.tri.insert(p.tri.end(), {a, a + 1, b + 1, a, b + 1, b});
            }
        p.w = 524, p.h = 411;
    }
    m.turned("pot", {4, -87, -470}, {{0.1f, 50}, {24, 50}, {29, 55}, {31, 57}, {30, 52}, {29, 49}, {36, 42}, {41, 32}, {42, 23}, {38, 11}, {28, 3}, {10, 0}}, 32, 4);
    m.turned("barrel", {-304, FLOOR, -497}, {{0.1f, 47}, {23, 47}, {25, 47}, {29, 37}, {30.5f, 25}, {29, 10}, {25, 0}}, 24, 3);
    r.blocks.push_back({-304, -497, 0, 0, 33});
    m.candle(78, 49, -362, 15, false);
    m.candle(-49, 49, -362, 15, false);
    r.blocks.push_back({-140, BACK, 153, -370, 0});
    r.hearth = {4, -80, -428};

    // The bar and the cupboard over it, both a little askew.
    const std::vector<V3> bar = {{251, 0, -85}, {224, 0, -404}, {169, 0, -409}, {172, 0, BACK}, {216, 0, BACK}, {216, 0, -454}, {262, 0, -450}, {296, 0, -85}};
    {
        std::vector<V3> c(bar.rbegin(), bar.rend());
        for (size_t i = 0; i < c.size(); i++) {
            V3 a = c[i], b = c[(i + 1) % c.size()];
            m.flat("bar side", {{b.x, -13, b.z}, {a.x, -13, a.z}, {a.x, FLOOR, a.z}, {b.x, FLOOR, b.z}}, 3.4f);
        }
        m.flat("bar top", {{251, -13, -85}, {296, -13, -85}, {262, -13, -450}, {224, -13, -404}}, 2.5f);
        m.flat("bar top", {{224, -13, -404}, {262, -13, -450}, {216, -13, -454}, {169, -13, -409}}, 2.5f);
        m.flat("bar top", {{169, -13, -409}, {216, -13, -454}, {216, -13, BACK}, {172, -13, BACK}}, 2.5f);
    }
    r.blocks.push_back({224, BACK, R, -85, 0}), r.blocks.push_back({169, BACK, 224, -404, 0});
    {
        const std::vector<V3> c = {{R, 0, -106}, {R, 0, BACK}, {165, 0, BACK}, {165, 0, -410}, {223, 0, -403}, {255, 0, -119}};
        for (size_t i = 1; i < c.size(); i++) {
            V3 a = c[i], b = c[(i + 1) % c.size()];
            Maker::solid(m.flat("cupboard side", {{b.x, 151, b.z}, {a.x, 151, a.z}, {a.x, 74, a.z}, {b.x, 74, b.z}}, 3.2f), {300, 110, -470});
        }
        m.flat("cupboard under", {{R, 74, -106}, {255, 74, -119}, {223, 74, -403}, {R, 74, -403}}, 1);
        m.flat("cupboard under", {{R, 74, -403}, {165, 74, -410}, {165, 74, BACK}, {R, 74, BACK}}, 1);
        m.flat("cupboard top", {{255, 151, -119}, {R, 151, -106}, {R, 151, -403}, {223, 151, -403}}, 1);
        m.flat("cupboard top", {{165, 151, -410}, {R, 151, -403}, {R, 151, BACK}, {165, 151, BACK}}, 1);
    }

    // Tables and seats.
    m.longTable(-270, -132), m.longTable(98, 238);
    m.bench(-144, -89), m.bench(44, 99), m.bench(-338, -283), m.bench(262, 317);
    m.roundTable(-229, -189), m.roundTable(137, -47);
    for (auto s : {std::pair<float, float>{-160, -101}, {-150, -265}, {-307, -111}, {-307, -267}, {40, -67}, {112, 48}, {252, -28}, {180, -155}}) m.stool(s.first, s.second);

    // On them. Places are as the views at the first and the middle spot show them on a level 68 below the eye.
    auto on = [](float x, float z, float ex, float ez, float k) { return std::pair<float, float>{ex + (x - ex) * k, ez + (z - ez) * k}; };
    for (auto g : {std::pair<float, float>{-290, 320}, {-252, 296}, {-287, 262}, {-287, 232}, {-283, 164}, {-288, 133},
                   {243, 343}, {243, 317}, {243, 255}, {235, 236}, {228, 182}, {240, 147}}) {
        auto p = on(g.first, g.second, -9.25f, 280.4f, 0.741f);
        m.goblet(p.first, -50.4f, p.second);
    }
    for (auto g : {std::pair<float, float>{-290, 288}, {-290, 198}, {240, 293}, {240, 205}}) {
        auto p = on(g.first, g.second, -9.25f, 280.4f, 0.741f);
        m.candle(p.first, -50.4f, p.second, 14, true);
    }
    for (auto g : {std::pair<float, float>{200, -35}, {236, -58}, {177, -72}, {213, -95}}) {
        auto p = on(g.first, g.second, 0, 0, 0.662f);
        m.goblet(p.first, -45, p.second);
    }
    m.candle(137.5f, -45, -44, 14, true);
    for (auto g : {std::pair<float, float>{-231, -207}, {-214, -203}, {-227, -179}, {-207, -178}}) m.goblet(g.first, -45, g.second);
    m.candle(-220, -45, -192, 14, true);

    // The jugs over the bar.
    for (float z : {-236.f, -294.f, -341.f, -389.f, -438.f})
        m.turned("jug", {318, 56, z}, {{6, 20}, {7, 17}, {10, 12}, {10.5f, 7}, {7, 1}, {0.1f, 0}}, 14, 3);
    return std::move(m.r);
}
