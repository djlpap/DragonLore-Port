// The catacombs under the eastern mound (CAT2.KFG), measured from its 98 views: twelve spots, eight ways to look from each. Down
// five steps and through a gate into a long corridor, with the track of a great stone ball on its floor; two round rooms north of
// it, and in the south, behind a second gate, a cell with a trapdoor.
//
// The numbers here are the game's; all is made larger by K, so that the eye is as high as everywhere. z is north, x east.
#include "tomb.h"

namespace {
using namespace deep;
constexpr float UP = 63.5f;                                      // the ceiling
constexpr float WEST = -791, EAST = 1000, NORTH = 68.7f, MID = (NORTH + SOUTH) / 2;     // the corridor
constexpr float HALF = 90.8f, OTHER = -183;           // the passages north and south: half their width, and their middles
constexpr float OUT = -650, CELL0 = 460, CELL1 = 748, CELL = -480;
constexpr float ROUND = 242, HIGH = 209, ROOMS = 443;            // the round rooms: how far their walls are from their middles, how high their domes

const V3 STONE{19, 13.5f, 10};                                   // the walls' colour where the game has them black
V3 at(float x, float y, float z) { return {x * K, y * K, z * K}; }

// Half of a frame, its inner edge from the floor up to the middle, each part curved: x for a passage 941 to either side, and the height.
const std::vector<std::vector<Flat>> FRAME = {{{645, -85}, {713, -74.5f}, {806, -61.6f}, {853, -47}},
                                              {{790, -47.3f}, {826, -31}, {855, -16}, {880, -1}, {868, 8}},
                                              {{724, 9.7f}, {793, 21}, {850, 33}, {872, 42.5f}},
                                              {{745, 44.6f}, {805, 50}, {840, 55}, {795, 58.6f}, {600, 59.5f}, {410, 56.5f}, {255, 49.8f}},
                                              {{255, 49.8f}, {228, 55}, {165, 56.8f}, {75, 52}, {0, 44.6f}}};
// The gates' bars that go across, how high.
constexpr float ACROSS[] = {20.6f, 7.7f, -6, -18.8f, -30.9f, -43, -56.6f};

float dome(float y) { const float h = (y - DOWN) / HIGH; return ROUND * std::sqrt(std::max(0.f, 1 - h * h)); }     // how far from the middle at that height

struct Catacombs : Tomb {
    int stone = 0;

    // ---- walls, floors and ceilings
    // A wall along x (at z) or z (at x) that looks `to` + or -, with holes that go from the floor to the ceiling.
    void side(bool alongX, float where, float a, float b, float to, std::vector<Flat> holes = {}) {
        std::vector<Box2> gone;
        for (const Flat& h : holes) gone.push_back({h[0], DOWN - 3, h[1], UP + 3});
        std::vector<Box2> parts = cut({a, DOWN - 1, b, UP + 1}, gone, 4);
        for (Box2& q : parts) q = {q.a0 * K, q.b0 * K, q.a1 * K, q.b1 * K};
        Patch& p = wall("wall", parts, [=](float s, float y) { return alongX ? V3{s, y, where * K} : V3{where * K, y, s}; }, alongX ? V3{0, 0, to} : V3{to, 0, 0}, 1.55f, alongX ? to > 0 : to < 0);
        made(p, kDryStone).relief = 2.6f, p.solid = true, p.dark = STONE;
    }
    void level(const char* name, Box2 b, bool up, float detail) {
        std::vector<Box2> parts = cut(b, {}, 6);
        for (Box2& q : parts) q = {q.a0 * K, q.b0 * K, q.a1 * K, q.b1 * K};
        Patch& p = wall(name, parts, [=](float x, float z) { return V3{x, (up ? DOWN : UP) * K, z}; }, {0, up ? 1.f : -1.f, 0}, detail);
        made(p, kPaving).relief = up ? 1.8f : 1.5f, p.solid = p.robust = true, p.dark = STONE;
    }
    void walls() {
        side(true, SOUTH, WEST, EAST, 1, {{IN - HALF, IN + HALF}, {CELL0, CELL1}});
        side(true, NORTH, WEST, EAST, -1, {{IN - HALF, IN + HALF}, {OTHER - HALF, OTHER + HALF}});
        side(false, WEST, OUT, 222, 1);
        side(false, IN + HALF, OUT, SOUTH, -1), side(false, IN + HALF, NORTH, 222, -1);
        side(false, OTHER - HALF, NORTH, 222, 1), side(false, OTHER + HALF, NORTH, 222, -1);
        side(false, EAST, SOUTH, NORTH, -1);
        side(false, CELL0, CELL, SOUTH, 1), side(false, CELL1, CELL, SOUTH, -1), side(true, CELL, CELL0, CELL1, 1);
        level("floor", {WEST, SOUTH, EAST, NORTH}, true, 1.35f), level("ceiling", {WEST, SOUTH, EAST, NORTH}, false, 1.2f);
        level("floor", {IN - HALF, -540, IN + HALF, SOUTH}, true, 1.35f), level("ceiling", {IN - HALF, OUT, IN + HALF, SOUTH}, false, 1.2f);
        for (float x : {IN, OTHER}) level("floor", {x - HALF, NORTH, x + HALF, 224}, true, 1.35f), level("ceiling", {x - HALF, NORTH, x + HALF, 222}, false, 1.2f);
        level("floor", {CELL0, CELL, CELL1, SOUTH}, true, 1.35f), level("ceiling", {CELL0, CELL, CELL1, SOUTH}, false, 1.2f);
    }

    // ---- a round room under a dome that leans in from the floor up, and how the passage runs into that
    void room(float x) {
        auto on = [=](float angle, float y, float in = 0) { return at(x + std::sin(angle) * (dome(y) - in), y, ROOMS + std::cos(angle) * (dome(y) - in)); };
        for (float s : {-1.f, 1.f}) {
            constexpr int N = 260, M = 44, L = 60;
            const float full = std::asin(1.f) * 2;
            Patch& p = sheet("round wall", N, M, [=](int i, int j) {
                const float y = UP - (UP - DOWN + 1) * float(j) / M;
                return on(s * (full - std::asin(HALF / dome(y))) * float(i) / N, y);
            }, at(x + s * 4000, 0, ROOMS), 1.3f);
            made(p, kDryStone).relief = 2.6f, p.dark = STONE;
            Patch& v = sheet("dome", N, L, [=](int i, int j) {     // (evenly along the curve)
                const float a0 = std::asin((UP - DOWN) / HIGH), h = std::sin(a0 + (PI / 2 - a0) * (1 - float(j) / L));
                return on(s * full * float(i) / N, DOWN + HIGH * std::min(h, 0.99999f));
            }, at(x + s * 2000, 5000, ROOMS), 1.05f);
            made(v, kDryStone).relief = 2.4f, v.dark = STONE;
            // The passage's wall, to where it meets the dome.
            Patch& w = sheet("wall", 16, 30, [=](int i, int j) {
                const float y = UP - (UP - DOWN + 1) * float(j) / 30, d = dome(y);
                return at(x + s * HALF, y, 221 + (ROOMS - std::sqrt(d * d - HALF * HALF) - 221) * float(i) / 16);
            }, at(x + s * 4000, 0, 260), 1.55f);
            made(w, kDryStone).relief = 2, w.dark = STONE;
        }
        Patch& c = sheet("ceiling", 40, 12, [=](int i, int j) {
            const float a = -HALF + 2 * HALF * float(i) / 40, d = dome(UP);
            return at(x + a, UP, 221 + (ROOMS - std::sqrt(d * d - a * a) - 221) * float(j) / 12);
        }, at(x, 4000, 260), 1.2f);
        made(c, kPaving).relief = 1.5f, c.dark = STONE;
        Patch& f = sheet("floor", 72, 72, [=](int i, int j) {      // a round one, of squares pulled out to it
            const float u = -1 + 2 * float(i) / 72, v = -1 + 2 * float(j) / 72;
            return at(x + u * std::sqrt(1 - v * v / 2) * (ROUND + 1), DOWN, ROOMS + v * std::sqrt(1 - u * u / 2) * (ROUND + 1));
        }, at(x, -4000, ROOMS), 1.35f);
        made(f, kPaving).relief = 1.8f, f.robust = true, f.dark = STONE;
        // (what of the passage's floor lies before it)
        Patch& g = sheet("floor", 40, 6, [=](int i, int j) { const float a = -HALF + 2 * HALF * float(i) / 40; return at(x + a, DOWN, 224 + (ROOMS - std::sqrt(ROUND * ROUND - a * a) + 1.5f - 224) * float(j) / 6); }, at(x, -4000, 224), 1.35f);
        made(g, kPaving), g.robust = true, g.dark = STONE;
    }

    // A sheet of iron: as sheet(), of a piece.
    Patch& plated(const std::string& name, int n, int m, const std::function<V3(int, int)>& at, V3 mid) {
        const Flat q{r.patches[size_t(iron)].w, r.patches[size_t(iron)].h};
        Patch& p = sheet(name, n, m, at, mid, 1);
        p.like = iron, p.material = kBark;
        for (Vertex& v : p.v) {
            v.u = fold(v.u, q[0]), v.v = fold(v.v, q[1]);
            // Hammered: uneven, and darker here and there.
            const V3 q_ = v.p * 0.16f, w = v.p * 0.43f;
            const float a = std::sin(q_.x + 1.7f * std::sin(q_.y * 0.7f + q_.z)) * std::sin(q_.y * 1.1f - q_.z * 0.8f), b = std::sin(w.x * 1.2f + w.y * 0.8f + std::sin(w.z)) * std::sin(w.y * 1.3f - w.x * 0.5f + w.z * 0.9f);
            const V3 bump{0.10f * std::sin(w.y * 1.7f + q_.x * 2) + 0.06f * a, 0.10f * std::sin(w.x * 1.5f + w.z * 1.4f + q_.y), 0.10f * std::sin(w.y * 1.1f - w.z * 1.3f + q_.x)};
            v.n = unit(v.n + bump), v.shade = 0.42f * (1 + 0.28f * a + 0.22f * b);
        }
        return p;
    }

    // ---- the frames: plates with a curved and pointed edge, a skull in the wall before and behind each
    // place: from the passage's middle, height, and along it.
    // skulls: 1: those before it, 2: those behind; left: the same on that side, if others.
    void frame(const std::function<V3(float, float, float)>& place, float half, int skulls = 3, int left = -1, float off = 22) {
        const std::vector<Flat> line = smooth(FRAME, 6);
        const float thick = 6;
        for (float s : {-1.f, 1.f}) {
            std::vector<Flat> in, out;
            for (const Flat& q : line) {
                const float x = q[0] / 941 * half;
                in.push_back({s * x, q[1]});
                // (to the wall, or to the ceiling, with the corner between)
                out.push_back(q[1] < 40 || (q[0] > 700 && q[1] < 44.65f) ? Flat{s * (half + 0.7f), q[1]} : Flat{s * std::min(half + 0.7f, x * (q[0] > 700 ? 1.4f : 1.1f)), UP + 0.7f});
            }
            const int n = int(in.size()) - 1;
            for (float e : {-1.f, 1.f}) {
                Patch& p = plated("frame", n, 14, [&](int i, int j) { const Flat &a = in[size_t(i)], &b = out[size_t(i)]; const float t = float(j) / 14; return place(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, e * thick / 2); }, place(0, 0, -e * 2000));
                p.solid = true;
            }
            plated("frame edge", n, 2, [&](int i, int j) { const Flat& a = in[size_t(i)]; return place(a[0], a[1], thick * (float(j) / 2 - 0.5f)); }, place(s * 2000, 180, 0));
            const V3 foot = place(s * half, 0, 0), out_ = unit(foot - place(0, 0, 0));
            r.blocks.push_back({foot.x, foot.z, 0, 0, 15 * K});
            for (int e : {-1, 1}) {
                if (!((s < 0 && left >= 0 ? left : skulls) & (e < 0 ? 1 : 2))) continue;
                const V3 q = place(s * (half + 0.5f), 4.5f, float(e) * off);
                skull(q, std::atan2(-out_.x, -out_.z), 0.92f);
            }
        }
    }
    void frames() {
        // (none where the cell opens, nor where the plate is that lets the ball go)
        for (float x : {-570.3f, -438.7f, -309.7f, -51.1f, 78.8f, 206.9f, 321.5f, 450.4f, 781.5f, 906.7f})
            frame([=](float l, float y, float a) { return at(x + a, y, MID + l); }, NORTH - MID, 3, x == 78.8f || x == 450.4f ? 1 : x == 781.5f ? 2 : 3);
        for (float z : {-544.f, -415.5f, -287.f, -159.f}) frame([=](float l, float y, float a) { return at(IN + l, y, z + a); }, HALF, z < -500 ? 2 : 3);
        for (float x : {IN, OTHER})
            for (float z : {95.f, 216.f}) frame([=](float l, float y, float a) { return at(x + l, y, z + a); }, HALF, z < 100 ? 2 : 1);
        constexpr float IN_CELL = (CELL0 + CELL1) / 2, WIDE = (CELL1 - CELL0) / 2;
        frame([](float l, float y, float a) { return at(IN_CELL + l, y, -352 + a); }, WIDE, 1, -1, 18);
        frame([](float l, float y, float a) { return at(IN_CELL + l, y, -476 + a); }, WIDE, 2, -1, 14);
    }

    // ---- on the floor: the ball's track, the steps, the trapdoor; and the stone in the wall that lets the ball go
    void rails() {
        for (float z : {14.2f, -79.6f}) stick("rail", at(WEST, DOWN + 4, z), at(EAST, DOWN + 4, z), {0, 0, 1}, 4.7f * K, 8.6f * K, 1.7f, 0.5f * K, kEarth);
        for (Patch& p : r.patches) if (p.name == "rail") p.plain = {0.08f, 0.06f, 0.035f};
    }
    void steps() {
        const float front[6] = {-535, -558, -579, -594, -614, OUT - 4};
        for (int k = 0; k < 5; k++) {
            const float y = DOWN + 8.93f * float(k + 1), before = DOWN + 8.93f * float(k), z = front[k], back = front[k + 1];
            Patch& f = sheet("step", 60, 12, [&](int i, int j) {
                const float x = IN - HALF + 2 * HALF * float(i) / 60, d = back - z;     // the tread, a rounded edge, the front
                if (j <= 4) return at(x, y, z + d * (1 - float(j) / 4) * 0.98f + d * 0.02f - 0.7f * float(j) / 4);
                if (j <= 8) { const float t = PI / 2 * float(j - 4) / 4; return at(x, y - 0.7f + 0.7f * std::cos(t), z - 0.7f + 0.7f * std::sin(t)); }
                return at(x, y - 0.7f + (before - 0.6f - y + 0.7f) * float(j - 8) / 4, z);
            }, at(IN, DOWN - 120, z - 180), 1.7f);
            made(f, kPaving);
        }
        const float far = -2500, x = IN * K;
        Patch& s = flat("outside", {{x + 1500, 900, far}, {x - 1500, 900, far}, {x - 1500, -650, far}, {x + 1500, -650, far}}, 0.33f);
        for (Vertex& v : s.v) v.n = {0, 0, 1};
        s.material = kSky, s.one = s.solid = true, s.plain = {0.55f, 0.62f, 0.56f};
    }
    void trapdoor() {
        const float x0 = 555.5f, x1 = 646.5f, z0 = -470, z1 = -407.5f, mid = (x0 + x1) / 2;
        Patch& p = sheet("trapdoor", 40, 30, [=](int i, int j) {     // its edge rounded down
            const float u = float(i) / 40, v = float(j) / 30, e = std::min({u, 1 - u, v, 1 - v}) * 60;
            return at(x0 + (x1 - x0) * u, DOWN + 1.6f - (e < 1 ? 1.5f * (1 - e) * (1 - e) : 0), z0 + (z1 - z0) * v);
        }, at(mid, -4000, z0), 2.6f);
        made(p, kFlag).relief = 0.8f, p.dark = STONE, p.part = LID;
        // Under it: its thickness, and the dark. Then the dark round it, and its ring.
        shade = 0.55f;
        Patch& under = of(iron, "trapdoor slab", kBark);
        under.part = LID;
        bar(under, at(mid, DOWN - 2.6f, z0 + 0.8f), at(mid, DOWN - 2.6f, z1 - 0.8f), {1, 0, 0}, (x1 - x0 - 1.6f) * K, 6 * K);
        shade = 0.02f;                       // (above the floor's uneven stones, and a hair under the lid)
        bar(of(iron, "trapdoor pit", kBark), at(mid, DOWN + 1.2f, z0 + 0.3f), at(mid, DOWN + 1.2f, z1 - 0.3f), {1, 0, 0}, (x1 - x0 - 0.6f) * K, 0.5f * K);
        Patch& d = of(iron, "trapdoor rim", kBark);
        shade = 0.12f;
        for (const auto& [a, b] : {std::pair<V3, V3>{at(x0 - 1.4f, DOWN, z0 - 1), at(x1 + 1.4f, DOWN, z0 - 1)}, {at(x0 - 1.4f, DOWN, z1 + 1), at(x1 + 1.4f, DOWN, z1 + 1)}}) bar(d, a, b, {0, 0, 1}, 3.6f * K, 0.5f * K);
        for (float x : {x0 - 1.4f, x1 + 1.4f}) bar(d, at(x, DOWN, z0 - 2), at(x, DOWN, z1 + 2), {1, 0, 0}, 3.6f * K, 0.5f * K);
        shade = 0.4f;
        Patch& q = of(iron, "trapdoor ring", kBark);
        q.part = LID;
        std::vector<V3> pts;
        for (int i = 0; i <= 40; i++) { const float a = 2 * PI * float(i) / 40; pts.push_back(at(601 + 7.5f * std::cos(a), DOWN + 2.6f + 0.6f * std::sin(a), -437 + 7.5f * std::sin(a))); }
        pole(q, pts, std::vector<float>(pts.size(), 0.75f * K), 12);
        turned("trapdoor eye", at(601, DOWN + 1.4f, -430), {{0.1f, 4.2f}, {2.6f, 3.6f}, {4, 2}, {4.6f, 0}}, 20, 2.4f), r.patches.back().plain = {0.05f, 0.04f, 0.03f}, r.patches.back().part = LID;
    }
    void plate() {
        const float x0 = 93.7f, x1 = 112.6f, y0 = -11.4f, y1 = 5.6f;
        Patch& p = sheet("plate", 16, 16, [=](int i, int j) {
            const float u = float(i) / 16, v = float(j) / 16, e = std::min({u, 1 - u, v, 1 - v}) * 16;
            return at(x0 + (x1 - x0) * u, y1 + (y0 - y1) * v, SOUTH + (e < 1 ? -0.6f : 0.9f));
        }, at(103, 0, -4000), 4);
        p.part = PLATE, made(p, kFlag);
        shade = 0.12f;
        Patch& d = of(iron, "plate rim", kBark);
        for (float y : {y0 - 0.4f, y1 + 0.4f}) bar(d, at(x0 - 1, y, SOUTH), at(x1 + 1, y, SOUTH), {0, 1, 0}, 1.5f * K, 0.7f * K);
        for (float x : {x0 - 0.4f, x1 + 0.4f}) bar(d, at(x, y0 - 1, SOUTH), at(x, y1 + 1, SOUTH), {1, 0, 0}, 1.5f * K, 0.7f * K);
    }

    // ---- the gates: posts, and between two of them a leaf that swings. hinge, lock: where its outer bars are.
    void gate(int part, float GATE, const std::vector<float>& posts, const std::vector<float>& bars, float hinge, float lock, Flat box, float face) {
        auto rod = [&](Patch& p, V3 a, V3 b, float rad) {
            shade = 0.16f;
            pole(p, {a, mix(a, b, 0.33f), mix(a, b, 0.67f), b}, {rad * K, rad * K, rad * K, rad * K}, 10, 0, 0, true);
        };
        for (int leaf = 0; leaf < 2; leaf++) {
            Patch& p = of(iron, leaf ? "gate" : "gate posts", kBark);
            p.part = leaf ? part : 0;
            if (leaf) for (float x : bars) rod(p, at(x, 46, GATE), at(x, -62, GATE), 1.65f);
            else for (float x : posts) rod(p, at(x, UP + 0.5f, GATE), at(x, DOWN - 0.5f, GATE), 1.75f);
            for (float y : ACROSS) {
                if (leaf) { rod(p, at(hinge, y, GATE), at(lock, y, GATE), 1.15f); continue; }
                const float low = std::min(hinge, lock), high = std::max(hinge, lock), a = posts.front() < -500 ? IN - HALF : CELL0, b = posts.front() < -500 ? IN + HALF : CELL1;
                rod(p, at(a, y, GATE), at(low - 1.5f, y, GATE), 1.15f), rod(p, at(high + 1.5f, y, GATE), at(b, y, GATE), 1.15f);
            }
            if (!leaf) continue;
            shade = 0.13f;
            bar(p, at(box[0], -24.7f, GATE), at(box[1], -24.7f, GATE), {0, 1, 0}, 13 * K, 5 * K, 0, 0.12f);
            // (it hides from the views what is behind it, a little more than it covers)
            Patch& g = add("gate rim", 1);
            auto hide = [&](V3 a, V3 b, V3 s) { const uint32_t k = uint32_t(g.v.size()); for (V3 q : {a - s, b - s, b + s, a + s}) g.v.push_back({q, {0, 0, 1}, 0, 0}); g.tri.insert(g.tri.end(), {k, k + 1, k + 2, k, k + 2, k + 3}); };
            for (float x : bars) hide(at(x, 48, GATE), at(x, -64, GATE), at(GATE > -157 ? 5.4f : 3.8f, 0, 0));
            for (float x : posts) hide(at(x, UP, GATE), at(x, DOWN, GATE), at(3.8f, 0, 0));
            const float a = posts.front() < -500 ? IN - HALF : CELL0, b = posts.front() < -500 ? IN + HALF : CELL1;
            for (float y : ACROSS) hide(at(a, y, GATE), at(b, y, GATE), at(0, 3, 0));
            hide(at(box[0] - 2, -24.7f, GATE), at(box[1] + 2, -24.7f, GATE), at(0, 8.5f, 0));
            g.ghost = true, g.w = g.h = 1;
        }
        for (float x : {bars[1], bars[bars.size() - 2]}) {
            skull(at(x, 7.5f, GATE) - V3{0, 0, std::cos(face) * 5}, face, 0.8f);
            r.patches.back().part = part;
        }
    }
    void gates() {
        gate(GATE_IN, GATE, {-775, -760, -633, -618}, {-742, -726, -708, -692, -674, -660}, HINGE, -636, {-655, -633.5f}, PI);
        gate(GATE_CELL, GATE2, {474, 488, 503, 516.5f, 532, 660, 675, 694, 709, 724, 738}, {549.6f, 565.8f, 584.5f, 600.6f, 617.3f, 633.2f}, HINGE2, 657, {632, 657.5f}, 0);
    }

    // ---- the ball, and what is left of it: the pieces about the spot where it breaks
    void ball() {
        // (rough as hewn stone is: hollows, pits, and a few long cracks)
        constexpr int N = 300, M = 170;
        const V3 mid = at(BALL, DOWN + BIG - 7.6f, BALL_Z);
        auto grain = [](V3 n, float f, float s) { const V3 q = n * f; return std::sin(q.x + 1.9f * std::sin(q.y * 0.8f + s)) * std::sin(q.y * 1.1f + 1.7f * std::sin(q.z * 0.9f + s)) * std::sin(q.z * 1.2f + 1.8f * std::sin(q.x * 0.7f - s)); };
        auto deep_ = [=](V3 n) {
            const float crack = std::fabs(std::sin(n.x * 2.6f + 1.4f * std::sin(n.y * 3.1f + 1) + 0.5f * std::sin(n.z * 9)) + 0.35f * std::sin(n.z * 4 + n.y * 2));
            return 0.016f * grain(n, 7, 1) + 0.010f * grain(n, 17, 2) + 0.007f * grain(n, 41, 3) + 0.004f * grain(n, 83, 4) - 0.012f * std::exp(-crack * crack * 1600);
        };
        {
            Patch& b = of(rock, "boulder", kBark);
            const Flat q{r.patches[size_t(rock)].w, r.patches[size_t(rock)].h};
            auto on = [=](float j, float i) {
                const float a = 2 * PI * i / N, e = PI * std::clamp(j / M, 0.0005f, 0.9995f), S = std::sin(e);
                const V3 n{std::sin(a) * S, std::cos(e), std::cos(a) * S};
                return n * (BIG * K * (1 + deep_(n)));
            };
            for (int j = 0; j <= M; j++)
                for (int i = 0; i <= N; i++) {
                    const V3 p = on(float(j), float(i)), w = unit(p);
                    V3 n = unit(cross(on(float(j) + 0.5f, float(i)) - on(float(j) - 0.5f, float(i)), on(float(j), float(i) + 0.5f) - on(float(j), float(i) - 0.5f)));
                    if (dot(n, w) < 0) n = n * -1;
                    b.v.push_back({mid + p, n, fold(2 * PI * BIG * K * float(i) / N * 0.9f, q[0]), fold(PI * BIG * K * float(j) / M * 0.9f, q[1]), 0, 0.55f * std::clamp(1 + 26 * deep_(w), 0.35f, 1.45f)});
                    const uint32_t k = uint32_t(j * (N + 1) + i), wide = N + 1;
                    if (i && j) b.tri.insert(b.tri.end(), {k - wide - 1, k - wide, k, k - wide - 1, k, k - 1});
                }
            b.solid = true;
        }
        r.patches.back().part = STONE_BALL, r.patches.back().loose = true, r.patches.back().name = "ball";
        Patch& p = of(stone, "shards", kBark);
        p.part = SHARDS, p.loose = true;
        std::vector<Flat> had = {{-645, -2}};          // (the key's place)
        dice = 90210;
        int large = 0;
        for (int tries = 0; tries < 900 && had.size() < 47; tries++) {
            const float a = roll(0, 2 * PI), d = 92 * std::sqrt(roll()), x = -688 + d * std::cos(a), z = -36 + d * 0.85f * std::sin(a), big = tries < 400 ? roll(11, 18) : roll(3, 7);
            bool room_ = x > -752;
            for (size_t i = 0; i < had.size(); i++) room_ = room_ && std::hypot(had[i][0] - x, had[i][1] - z) > (i ? big * 1.05f : 8 + big);
            if (!room_ || (big > 10 && ++large > 24)) continue;
            had.push_back({x, z}), shard(p, {x, DOWN - 1, z}, big);
        }
    }
    // One of them: a crooked pyramid, its faces rough.
    void shard(Patch& p, V3 c, float big) {
        const int n = 3 + int(roll() * 2.99f);
        const V3 tip = c + V3{roll(-0.45f, 0.45f) * big, big * roll(1.0f, 1.7f), roll(-0.45f, 0.45f) * big};
        std::vector<V3> foot;
        const float turn = roll(0, 6);
        for (int i = 0; i < n; i++) { const float a = turn + 2 * PI * (float(i) + roll(-0.22f, 0.22f)) / float(n), d = big * roll(0.8f, 1.15f); foot.push_back(c + V3{std::cos(a) * d, roll(-1, 0.2f), std::sin(a) * d}); }
        const Patch& q = r.patches[size_t(p.like)];
        auto rough = [&](V3 v) { return (std::sin(v.x * 0.9f + v.y * 1.3f) * std::sin(v.z * 1.1f - v.y * 0.7f) + 0.6f * std::sin(v.x * 2.3f + v.z * 1.9f + v.y * 2.7f)) * 0.018f * big; };
        constexpr int M = 10;
        for (int i = 0; i < n; i++) {
            const V3 a = foot[size_t(i)], b = foot[size_t((i + 1) % n)];
            V3 face = unit(cross(b - a, tip - a));
            if (dot(face, (a + b) * 0.5f - c + V3{0, big * 0.3f, 0}) < 0) face = face * -1;
            const float own = roll(0.85f, 1.15f), u0 = roll(0, q.w), v0 = roll(0, q.h);
            const uint32_t k = uint32_t(p.v.size());
            auto on = [&](float u, float v) { const V3 w = mix(mix(a, b, u), tip, v); return w + face * (rough(w) * std::min(1.f, 5 * std::min({v + 0.1f, 1 - v, (1 - v) * u + 0.02f, (1 - v) * (1 - u) + 0.02f}))); };
            for (int j = 0; j <= M; j++)
                for (int e = 0; e <= M; e++) {
                    const float u = float(e) / M, v = float(j) / M * 0.985f;
                    const V3 w = on(u, v), du = on(std::min(1.f, u + 0.05f), v) - on(std::max(0.f, u - 0.05f), v), dv = on(u, std::min(0.985f, v + 0.05f)) - on(u, std::max(0.f, v - 0.05f));
                    V3 m = unit(cross(du, dv));
                    if (dot(m, face) < 0) m = m * -1;
                    p.v.push_back({w * K, m, fold(u0 + dot(w - a, unit(b - a)) * K, q.w), fold(v0 + length(w - mix(a, b, u)) * K, q.h), 0, own * 0.62f * (0.55f + 0.45f * std::min(1.f, v * 3 + 0.1f))});
                    const uint32_t o = k + uint32_t(j * (M + 1) + e), wide = M + 1;
                    if (j && e) p.tri.insert(p.tri.end(), {o - wide - 1, o - wide, o, o - wide - 1, o, o - 1});
                }
        }
        p.solid = true;
    }

    // ---- the key among them: a ring, a shank and its bit, of bone
    void key(int piece_) {
        Patch& p = of(piece_, "key", kBark);
        shade = 1.1f;
        const V3 ring = at(-645, DOWN + 1.3f, -7), d = unit(V3{-0.25f, 0, 1}), s = unit(cross({0, 1, 0}, d));
        std::vector<V3> pts, shank;
        for (int i = 0; i <= 40; i++) { const float a = 2 * PI * float(i) / 40; pts.push_back(ring + d * (6.4f * std::cos(a)) + s * (7.6f * std::sin(a))); }
        pole(p, pts, std::vector<float>(pts.size(), 1.75f), 14);
        for (int i = 0; i <= 10; i++) shank.push_back(ring + d * (6.4f + 26 * float(i) / 10));
        pole(p, shank, std::vector<float>(shank.size(), 1.6f), 14, 0, 0, true);
        const V3 b = ring + d * 27;
        bar(p, b + s * 1, b + s * 8, d, 3.4f, 2.6f), bar(p, b - d * 6 + s * 1, b - d * 6 + s * 7, d, 3, 2.6f);
        r.things = {{19, "key", ring + d * 14}};
    }

    void blocks() {
        auto box = [&](float x0, float z0, float x1, float z1) { r.blocks.push_back({x0 * K, z0 * K, x1 * K, z1 * K, 0}); };
        box(-1000, -760, WEST, 250), box(IN + HALF, -760, CELL0, SOUTH), box(CELL1, -760, 1200, SOUTH), box(CELL0, -760, CELL1, CELL);
        box(IN + HALF, NORTH, OTHER - HALF, 250), box(OTHER + HALF, NORTH, 1200, 250), box(EAST, -300, 1200, 300);
        // What stands fast of the gates.
        box(IN - HALF, GATE - 3, HINGE, GATE + 3), box(-634, GATE - 3, IN + HALF, GATE + 3), box(CELL0, GATE2 - 3, HINGE2, GATE2 + 3), box(657, GATE2 - 3, CELL1, GATE2 + 3);
        for (float x : {IN, OTHER}) {
            const float open = std::asin(HALF / ROUND);
            for (float a = open + 0.05f; a < 2 * PI - open - 0.04f; a += 0.09f) r.blocks.push_back({(x - std::sin(a) * (ROUND + 14)) * K, (ROOMS - std::cos(a) * (ROUND + 14)) * K, 0, 0, 32 * K});
        }
    }
};
}  // namespace

Room catacombs() {
    Catacombs m;
    Room& r = m.r;
    r.x0 = (WEST - 160) * K, r.x1 = (EAST + 1) * K, r.z0 = OUT * K, r.z1 = (ROOMS + ROUND) * K, r.floor = DOWN * K, r.high = (DOWN + HIGH + 2) * K, r.eye = -DOWN * K;
    r.lens = {195.6f, 163, 161.3f, 99.4f, 0.1f * PI / 180};
    for (Flat s : {Flat{-707, 443}, {-183, 443}, {-702, 170}, {-184, 170}, {-704, -21}, {-453, -21}, {-175, -21}, {102, -21}, {326, -21}, {582, -21}, {-704, -306}, {598, -254}}) r.spots.push_back(at(s[0], 0, s[1]));
    r.start = at(IN, 0, -500), r.startYaw = 0;
    r.doors = {{(IN - HALF) * K, (OUT - 40) * K, (IN + HALF) * K, -526 * K, {0, 0, -1}, "stones", -2215, 606, 180}};
    r.windowsBehind = true, r.aside = 1;
    r.windows = {{(IN - HALF + 2) * K, (IN + HALF - 2) * K, -40 * K, (UP - 1) * K}};
    r.hearth = at(15, 4, MID), r.hearthOut = 0, r.fire = false;
    r.round = {at(IN, 0, -120), at(IN, 0, 200), at(IN, 0, 440), at(IN + 150, 0, 520), at(IN - 150, 0, 420), at(IN, 0, 300), at(IN + 60, 0, 40), at(OTHER, 0, MID), at(OTHER, 0, 300), at(OTHER - 120, 0, 480), at(OTHER + 140, 0, 440), at(OTHER, 0, 280), at(OTHER, 0, 0),
               at(600, 0, -20), at(600, 0, -260), at(500, 0, -300), at(600, 0, -390), at(600, 0, -100), at(740, 0, -30), at(0, 0, -30), at(-590, 0, 20), at(IN, 0, -200), at(IN, 0, -520)};

    // What one sees of these is made of pieces of the pictures.
    m.iron = m.piece("iron", 95, {30, 141, 38, 141, 38, 158, 30, 158}, 14, 36, 3);
    m.rock = m.piece("ball piece", 77, {146, 88, 200, 88, 200, 138, 146, 138}, 74, 80, 2.4f);
    r.patches[size_t(m.rock)].object = 1001;
    m.stone = m.piece("shard piece", 97, {136, 100, 153, 100, 153, 134, 136, 134}, 14, 34, 3);
    m.old = m.piece("skull piece", 63, {237, 79, 253, 79, 253, 88, 237, 88}, 22, 14, 4);
    const int k = m.piece("key piece", 98, {138, 81.5f, 149, 81.5f, 149, 84, 138, 84}, 24, 8, 3);
    r.patches[size_t(k)].object = 19;
    m.around = 60, m.down = 40;
    m.walls();
    for (float x : {IN, OTHER}) m.room(x);
    m.frames();
    m.rails();
    m.steps();
    m.trapdoor();
    m.plate();
    m.gates();
    m.ball();
    m.key(k);
    m.blocks();
    for (Patch& p : r.patches) {
        if (p.from == 0) p.solid = true;
        if (p.stuff == kEarth) p.dark = {14, 10.5f, 6.5f};
    }
    // The light: a dim, warm one here and there, as the pictures have it.
    const V3 warm{9, 5.6f, 3.0f};
    r.lamps = {{at(IN - 30, 30, 443), warm, 560}, {at(OTHER, 30, 443), warm * 1.7f, 640}, {at(-505, 4, MID), warm, 560}, {at(OTHER, 4, 30), warm * 0.9f, 520},
               {at(265, 4, MID), warm, 520}, {at(604, 6, -60), warm, 560}, {at(604, 6, -415), warm * 0.9f, 480}, {at(975, 20, MID), warm * 0.7f, 420}};
    return std::move(m.r);
}
