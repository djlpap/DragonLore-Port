// The hall under the catacombs' trapdoor (TRAP.KFG), measured from its 48 views: six spots, eight ways to look from each. Stairs come
// down into it from a landing, between two banisters of marble; six pillars stand half in the walls, and four torches burn before
// them; and in the wall across there is a great oak door, that of a tomb.
//
// It is made larger by K, so that the eye is as high as everywhere. z is towards the wall behind the stairs, x to the right of
// that; the game's own middle is 0, and so is the height of its eye in the hall.
#include "tomb.h"

namespace {
constexpr float K = 2.02f;
constexpr float DOWN = -65.3f, UP = 157.5f, WEST = -120, EAST = 331.5f, MID = 105.75f, DOOR = -203.3f, BACK = 309;      // the walls
constexpr float STAIR0 = 51.2f, STAIR1 = 160.3f, LANDING = 22.5f;
// The treads: where their front edges are, and how high they lie.
constexpr float FRONT[] = {6.3f, 31.3f, 56.2f, 81.6f, 105.8f, 129.4f, 154.2f, 179}, HIGH[] = {-54.6f, -43.6f, -32.6f, -21.5f, -10.3f, 0.6f, 11.6f, LANDING};
constexpr float RAIL = 62, KNEE = 32, PEAK = 194, NOSE = 3.4f, LOW = -24.2f, TOP = 52.6f;     // the banisters: so far from the middle; from where to where they rise, and how high they are
constexpr float LEAF = -204.6f, SILL = 106.7f;       // the door's plane, and where its leaves meet
constexpr float HATCH = 268;                         // the hatch one comes in by, over the landing: its middle

const V3 DARK{15, 12.5f, 8.5f};
V3 at(float x, float y, float z) { return V3{x, y, z} * K; }
float rail(float z) { return z < KNEE ? LOW : z < PEAK ? LOW + (TOP - LOW) * (z - KNEE) / (PEAK - KNEE) : TOP; }

struct Passage : Tomb {
    int marble = 0, oak = 0;      // pieces of the pictures: for what they show only in the dark, or not at all
    // ---- walls, floor and ceiling
    void hall() {
        constexpr float cell = 6;
        auto high = [](float x0, float x1, const std::vector<Box2>& holes) { return cut({x0 * K, (DOWN - 1) * K, x1 * K, (UP + 1) * K}, holes, cell); };
        for (float x : {WEST, EAST}) {
            Patch& p = wall("side wall", high(DOOR, BACK, {}), [x](float z, float y) { return V3{x * K, y, z}; }, {x == WEST ? 1.f : -1.f, 0, 0}, 0.9f, x == EAST);
            made(p, kDryStone, true).relief = 4;
        }
        // (the opening's edge lies under the frame)
        std::vector<Box2> hole = {{45, DOWN - 2, 168.5f, 52}, {58, 51, 155.5f, 62.5f}};
        for (Box2& b : hole) b = {b.a0 * K, b.b0 * K, b.a1 * K, b.b1 * K};
        made(wall("door wall", high(WEST, EAST, hole), [](float x, float y) { return V3{x, y, DOOR * K}; }, {0, 0, 1}, 0.9f), kDryStone, true).relief = 4;
        made(wall("back wall", high(WEST, EAST, {}), [](float x, float y) { return V3{x, y, BACK * K}; }, {0, 0, -1}, 0.9f, true), kDryStone, true).relief = 4;
        Patch& f = wall("floor", cut({WEST * K, (DOOR - 2) * K, EAST * K, BACK * K}, {}, 12), [](float x, float z) { return V3{x, DOWN * K, z}; }, {0, 1, 0}, 0.9f);
        made(f, kPaving).robust = true, f.material = kPolish;
        const float w = 31;
        Patch& c = wall("ceiling", cut({WEST * K, DOOR * K, EAST * K, BACK * K}, {{(MID - w) * K, (HATCH - w) * K, (MID + w) * K, (HATCH + w) * K}}, 10), [](float x, float z) { return V3{x, UP * K, z}; }, {0, -1, 0}, 0.6f);
        made(c, kDryStone).relief = 4;
        for (Patch& p : r.patches) if (p.name != "floor" && !p.from) p.solid = p.robust = true, p.dark = DARK;
        f.solid = true, f.dark = DARK;
    }

    // ---- the pillars, half in the walls
    void pillars() {
        const std::vector<std::pair<float, float>> head = {{36.5f, 158}, {36.5f, 145}, {35, 143.2f}, {31, 142.4f}, {30, 141}, {33.5f, 139.6f}, {36.2f, 135.5f}, {36.4f, 128.5f}, {34, 124.2f}, {28.5f, 122.6f}, {25, 120.4f}, {25, 118.4f}, {27.5f, 116.8f}, {30.4f, 113.5f}, {30.6f, 109.5f}, {28, 105.4f}, {20.5f, 104}};
        const std::vector<std::pair<float, float>> shaft = {{20.2f, 105}, {21.2f, 90}, {23.3f, 70}, {24.8f, 50}, {25, 30}, {24, 10}, {22.6f, -3}, {20, -16}, {17.8f, -27}, {16.8f, -35.4f}, {18.6f, -37.4f}, {23.5f, -40.4f}, {29.4f, -43}, {30.6f, -44.2f}};
        const std::vector<std::pair<float, float>> foot = {{26, -44}, {29.5f, -45}, {32.3f, -46.8f}, {33.9f, -50}, {34.3f, -55}, {34.3f, -66}};
        for (float x : {WEST + 8, EAST - 8})
            for (float z : {-191.f, 50.f, 300.f}) {
                int n = 0;
                for (const auto* prof : {&head, &shaft, &foot}) {
                    std::vector<std::pair<float, float>> q = *prof;
                    for (auto& e : q) e.first *= K, e.second *= K;
                    Patch& p = turned("pillar", at(x, 0, z), q, 96, n == 1 ? 1.1f : 1.3f);
                    made(p, kMarble, true).around = true, p.dark = DARK, n++;
                }
                r.blocks.push_back({x * K, z * K, 0, 0, 34 * K});
            }
    }

    // Any surface, of the piece of marble.
    void slab(const std::string& name, int n, int m, const std::function<V3(int, int)>& at_, V3 mid) {
        sheet(name, n, m, at_, mid, 1);
        Patch& p = r.patches.back();
        const Patch& q = r.patches[size_t(marble)];
        p.like = marble, p.material = kBark, p.w = p.h = 0;
        for (Vertex& v : p.v) v.u = fold(v.u, q.w), v.v = fold(v.v, q.h), v.shade = 0.85f;
    }

    // ---- the stairs and their banisters
    void stairs() {
        const V3 under{MID * K, -400 * K, 700 * K};
        for (int k = 0; k < 8; k++) {
            const float y = HIGH[k], before = k ? HIGH[k - 1] : DOWN, z = FRONT[k], back = k < 7 ? FRONT[k + 1] : BACK + 1;
            const int deep = k < 7 ? 6 : 24;
            // The tread, a rounded edge, the front.
            Patch& f = sheet("step", 48, deep + 9, [&](int i, int j) {
                const float x = STAIR0 + 0.1f + (STAIR1 - STAIR0 - 0.2f) * float(i) / 48;
                if (j <= deep) return at(x, y, back + 0.2f + (z + 0.9f - back - 0.2f) * float(j) / float(deep));
                if (j <= deep + 5) { const float t = PI / 2 * float(j - deep) / 5; return at(x, y - 0.9f + 0.9f * std::cos(t), z + 0.9f - 0.9f * std::sin(t)); }
                return at(x, y - 0.9f + (before - 0.5f - y + 0.9f) * float(j - deep - 5) / 4, z);
            }, under, 1.3f);
            made(f, kPaving).dark = DARK;
        }
        // From the crest of the rail outwards: its round back, a groove, and a moulding under it.
        const std::vector<Flat> half = {{0, 0}, {3, -0.04f}, {6, -0.4f}, {8.4f, -1.5f}, {10.2f, -3.3f}, {11.2f, -5.4f}, {11.4f, -6.9f}, {10.8f, -7.6f}, {10.1f, -7.9f}, {10.4f, -8.2f}, {12, -8.5f}, {12.5f, -9.2f}, {12.2f, -10.4f}, {11, -10.9f}, {8, -10.9f}};
        std::vector<Flat> line;
        for (size_t i = half.size(); i-- > 1;) line.push_back({-half[i][0], half[i][1]});
        for (const Flat& q : half) line.push_back(q);
        std::vector<float> along;           // z of its cuts: the front end twice, rounded; more of them where it bends
        for (int i = 0; i <= 6; i++) along.push_back(NOSE + 3 * (1 - std::cos(PI / 2 * float(i) / 6)));
        for (float z = NOSE + 5; z < BACK; z += 4) along.push_back(z);
        for (float b : {KNEE, PEAK}) for (float d = -4; d <= 4; d++) along.push_back(b + d);
        along.push_back(BACK + 1);
        std::sort(along.begin(), along.end());
        along.erase(std::unique(along.begin(), along.end(), [](float a, float b) { return b - a < 0.02f; }), along.end());
        // (bends are round)
        auto crest = [](float z) { float s = 0; for (int i = -4; i <= 4; i++) s += rail(z + float(i) * 1.1f); return s / 9; };
        const int n = int(along.size()), m = int(line.size()) - 1;
        for (float side : {-1.f, 1.f}) {
            const float mid = MID + side * RAIL;
            Patch& p = sheet("banister", n, m, [&](int i, int j) {
                const Flat q = line[size_t(side < 0 ? j : m - j)];
                if (!i) return at(mid, crest(NOSE) - 6 + q[1] * 0.02f, NOSE);
                const float z = along[size_t(i - 1)], in = std::max(0.f, 3 - std::sqrt(std::max(0.f, 9 - std::pow(std::max(0.f, NOSE + 3 - z), 2.f))));
                return at(mid + q[0] * (1 - in / 12.5f), crest(z) - 6 + (q[1] + 6) * (1 - in / 6), z);
            }, at(mid, -900, 1500), 1.6f);
            made(p, kMarble, true).dark = DARK;
            // What it rests on: its two sides, and the front.
            for (float e : {-8.05f, 8.05f}) {
                const float x = mid + e;
                const bool inside = e * side < 0;      // (the outer one is black in all of the pictures)
                if (!inside) {
                    slab("banister outside", 60, 14, [&](int i, int j) {
                        const float z = 6 + (BACK + 1 - 6) * float(i) / 60, y0 = crest(z) - 10.6f;
                        return at(x, y0 + (DOWN - 0.5f - y0) * float(j) / 14, z);
                    }, at(mid, 0, 150));
                    continue;
                }
                Patch& w = sheet("banister side", 60, 12, [&](int i, int j) {
                    const float z = 6 + (BACK + 1 - 6) * float(i) / 60, y0 = crest(z) - 10.6f;
                    return at(x, y0 + (DOWN - 0.5f - y0) * float(j) / 12, z);
                }, at(mid, 0, 150), 1);
                made(w, kPaving).dark = DARK;
            }
            slab("banister front", 8, 14, [&](int i, int j) { return at(mid - 8.05f + 16.1f * float(i) / 8, LOW - 10 + (DOWN - 0.5f - LOW + 10) * float(j) / 14, 6); }, at(mid, -40, 100));
            r.blocks.push_back({(mid - 12.5f) * K, NOSE * K, (mid + 12.5f) * K, (BACK + 1) * K, 0});
        }
    }

    // ---- the door
    void door() {
        const std::vector<Flat> in = {{57.3f, 40}, {53.8f, 44.6f}, {47.3f, 49}, {31.3f, 56}, {13.8f, 60}, {0, 61}}, out = {{78.9f, 40}, {74, 52.6f}, {62, 62.6f}, {46, 68.6f}, {22, 71.6f}, {0, 72.4f}};    // half of its arch, from the middle
        std::vector<Flat> a, b;
        for (int k = 0; k <= 12; k++) a.push_back({in[0][0], DOWN - 1 + (40 - DOWN + 1) * float(k) / 13}), b.push_back({out[0][0], a.back()[1]});
        for (const Flat& q : smooth(in, 5)) a.push_back(q);
        for (const Flat& q : smooth(out, 5)) b.push_back(q);
        for (auto* l : {&a, &b}) for (size_t i = l->size() - 1; i-- > 0;) l->push_back({-(*l)[i][0], (*l)[i][1]});
        // Across it: from the door out to the front, an edge, a groove along its middle, another edge, back to the wall. (how far across, z)
        const std::vector<Flat> cutting = {{0, LEAF - 1}, {0, -200}, {0, -199.2f}, {0.02f, -198.3f}, {0.05f, -197.8f}, {0.09f, -197.6f}, {0.46f, -197.6f}, {0.475f, -197.9f}, {0.49f, -198.6f}, {0.51f, -198.6f}, {0.525f, -197.9f}, {0.54f, -197.6f}, {0.91f, -197.6f}, {0.95f, -197.8f}, {0.98f, -198.3f}, {1, -199.2f}, {1, DOOR - 1}};
        Patch& p = sheet("door frame", int(a.size()) - 1, int(cutting.size()) - 1, [&](int i, int j) {
            const Flat &u = a[size_t(i)], &v = b[size_t(i)], &c = cutting[size_t(j)];
            return at(SILL + u[0] + (v[0] - u[0]) * c[0], u[1] + (v[1] - u[1]) * c[0], c[1]);
        }, at(SILL, 0, -2000), 1.4f);
        made(p, kMarble, true).dark = DARK;
        for (float s : {-1.f, 1.f}) {
            const float x0 = s < 0 ? SILL - 58 : SILL + 0.2f, x1 = s < 0 ? SILL - 0.2f : SILL + 58;
            Patch& q = wall("door leaf", cut({x0 * K, (DOWN - 0.5f) * K, x1 * K, 62 * K}, {}, 1.4f), [](float x, float y) { return V3{x, y, LEAF * K}; }, {0, 0, 1}, 2.6f);
            q.solid = true, q.relief = 0.9f, q.plain = {0.10f, 0.06f, 0.03f}, q.dark = {16, 9, 5};
            for (Flat y : {Flat{18.4f, 29.8f}, Flat{-52.6f, -41.1f}}) {
                const float a0 = s < 0 ? SILL - 56.7f : x0, a1 = s < 0 ? x1 : SILL + 55.7f;
                block("door band", {at(a0, 0, LEAF - 0.3f), at(a0, 0, LEAF + 1.3f), at(a1, 0, LEAF + 1.3f), at(a1, 0, LEAF - 0.3f)}, y[0] * K, y[1] * K, 2.6f, kNone, 0.5f);
            }
        }
        flat("door gap", {at(SILL - 0.4f, 62, LEAF - 0.8f), at(SILL + 0.4f, 62, LEAF - 0.8f), at(SILL + 0.4f, DOWN - 1, LEAF - 0.8f), at(SILL - 0.4f, DOWN - 1, LEAF - 0.8f)}, 1).plain = {0.01f, 0.008f, 0.005f};
        // The bands' studs.
        auto stud = [&](float x, float y) {
            Patch& q = sheet("stud", 12, 5, [&](int i, int j) {
                const float t = 2 * PI * float(i) / 12, e = PI / 2 * float(j) / 5;
                return at(x + 1.1f * std::sin(e) * std::sin(t), y + 1.1f * std::sin(e) * std::cos(t), LEAF + 1.2f + 0.8f * std::cos(e));
            }, at(x, y, LEAF - 5), 3);
            q.plain = {0.6f, 0.55f, 0.42f};
        };
        for (int k = 0; k < 4; k++) {
            const float f = float(k) * 13.3f;
            for (float y : {20.8f, 27.4f}) stud(52.9f + f, y), stud(121.7f + f, y);
            stud(59.3f + f, 24.1f), stud(115.5f + f, 24.1f);
        }
        for (float x : {57.7f, 67.8f, 78.8f, 89.4f, 100.8f, 124.3f, 134.9f, 146.3f, 157.4f}) stud(x, -46.9f);
        for (float x : {62.5f, 73.f, 84.5f, 95.f, 119.5f, 130.f, 141.f, 152.f}) for (float y : {-43.6f, -50.2f}) stud(x, y);
    }

    // ---- the torches
    void torches() {
        for (const auto& [c, n] : std::vector<std::pair<V3, V3>>{{{WEST, 0, -81.5f}, {1, 0, 0}}, {{EAST, 0, -81.5f}, {-1, 0, 0}}, {{-12.3f, 0, DOOR}, {0, 0, 1}}, {{224.8f, 0, DOOR}, {0, 0, 1}}}) {
            const V3 o = c + n * 5.5f, side{n.z, 0, -n.x};
            Patch& p = turned("torch", o * K, {{0.2f, 25.5f * K}, {2 * K, 25.6f * K}, {2.5f * K, 24.6f * K}, {2.5f * K, 20 * K}, {2.2f * K, 14 * K}, {1.7f * K, 0}, {1.1f * K, -9.5f * K}, {0.2f, -11 * K}}, 28, 2.4f);
            made(p, kTimber).dark = {15, 9, 5}, p.around = true;
            // The ring that holds it, and what that hangs on.
            std::vector<std::pair<float, float>> ring;
            for (int i = 0; i <= 12; i++) { const float t = 2 * PI * float(i) / 12; ring.push_back({(3 + 0.75f * std::cos(t)) * K, (14.3f + 0.75f * std::sin(t)) * K}); }
            turned("torch ring", o * K, ring, 28, 3, false).plain = {0.45f, 0.38f, 0.24f};
            r.patches.back().around = true;
            stick("torch arm", (c - n) * K + V3{0, 14.3f * K, 0}, (o - n * 3.2f) * K + V3{0, 14.3f * K, 0}, side, 2.6f, 2.6f, 2.4f, 1, kNone);
            // (the flame that the pictures have there)
            const V3 a = side * 5.5f, f = c + n * 6;
            Patch& g = flat("torch flame", {(f - a + V3{0, 42, 0}) * K, (f + a + V3{0, 42, 0}) * K, (f + a + V3{0, 21, 0}) * K, (f - a + V3{0, 21, 0}) * K}, 1);
            g.ghost = true;
            r.candles.push_back({(o + V3{0, 31.5f, 0}) * K, 5, n * (13 * K)});
        }
    }

    // ---- the hatch over the landing: a hole that one drops through, and leaps back up to (the films TRAPCUT2 and TRAPCUT)
    void hatch() {
        constexpr float w = 27, HIGH = 26;
        for (float s : {-1.f, 1.f}) {
            shade = 0.75f;
            bar(of(oak, "hatch frame", kBark), at(MID + s * (w + 2), UP + 1, HATCH - w - 5), at(MID + s * (w + 2), UP + 1, HATCH + w + 5), {1, 0, 0}, 5 * K, 5 * K, 0.03f);
            bar(of(oak, "hatch frame", kBark), at(MID - w, UP + 1, HATCH + s * (w + 2)), at(MID + w, UP + 1, HATCH + s * (w + 2)), {0, 0, 1}, 5 * K, 5 * K, 0.03f);
        }
        // The shaft: stone, and soon too dark to see.
        for (int side = 0; side < 4; side++) {
            const float c = side % 2 ? 0.f : side ? -1.f : 1.f, e = side % 2 ? side == 1 ? 1.f : -1.f : 0.f;
            slab("hatch shaft", 16, 12, [&](int i, int j) {
                const float a = (float(i) / 8 - 1) * (w + 2), up = HIGH * float(j) / 12;
                return at(MID + c * (w + 1.5f) + e * a, UP + 1 + up, HATCH + e * (w + 1.5f) - c * a);
            }, at(MID + c * 400, UP + 15, HATCH + e * 400));
            for (Vertex& v : r.patches.back().v) { const float up = (v.p.y / K - UP - 1) / HIGH; v.shade = 0.55f * (1 - up) * (1 - up); }
        }
        slab("hatch dark", 4, 4, [&](int i, int j) { return at(MID + (float(i) / 2 - 1) * (w + 2), UP + 1 + HIGH, HATCH + (float(j) / 2 - 1) * (w + 2)); }, at(MID, UP + 400, HATCH));
        for (Vertex& v : r.patches.back().v) v.shade = 0.02f;
    }
};
}

static float climb(float x, float z) {
    x /= K, z /= K;
    if (std::fabs(x - MID) > RAIL) return 0;
    const float t = (z - (FRONT[0] - 12)) / (FRONT[7] - FRONT[0] + 12);
    return (LANDING - DOWN) * K * std::clamp(t, 0.f, 1.f);
}

// What the pictures' floor mirrors of the pillars, the door and the banisters is taken from other views: it mirrors them anew.
// Nor are the walls behind the stairs black anywhere below: that is the banisters' unlit side.
static bool wrong(V3 eye, V3 p, V3 c) {
    const V3 e = eye * (1 / K), a = p * (1 / K);
    if (a.y > DOWN + 0.5f) {
        if (!(a.x < WEST + 1 || a.x > EAST - 1 || a.z > BACK - 1)) return false;
        for (float s : {-RAIL - 12, RAIL + 12}) {         // (nor is a banister's edge the wall's)
            const float t = (MID + s - e.x) / (a.x - e.x), z = e.z + (a.z - e.z) * t;
            if (t > 0 && t < 1 && z > 0 && e.y + (a.y - e.y) * t < rail(z) + 4) return true;
        }
        return a.z > 20 && a.y < 95 && c.x < 24;
    }
    if (c.x < 30 || c.x > 125) return true;
    const float far = std::hypot(a.x - e.x, a.z - e.z), up = (e.y - DOWN) / std::max(far, 1.f), x = (a.x - e.x) / std::max(far, 1.f), z = (a.z - e.z) / std::max(far, 1.f);
    for (float d = 0; d < 520; d += 3) {
        const float qx = a.x + x * d, qz = a.z + z * d, y = DOWN + up * d;
        if (y > UP) return false;
        if (qx > MID - RAIL - 14 && qx < MID + RAIL + 14 && qz > 0) return y < 60;
        if (qz < DOOR) return qx > 24 && qx < 189 && y < 75;
        if (qx < WEST || qx > EAST || qz > BACK) return false;
        for (float px : {WEST + 8, EAST - 8}) for (float pz : {-191.f, 50.f, 300.f}) if (std::hypot(qx - px, qz - pz) < 38) return true;
    }
    return false;
}

Room passage() {
    Passage m;
    Room& r = m.r;
    r.x0 = WEST * K, r.x1 = EAST * K, r.z0 = DOOR * K, r.z1 = BACK * K, r.floor = DOWN * K, r.high = (UP + 4) * K, r.eye = -DOWN * K;
    r.lens = {221.53f, 243.91f, 158.81f, 100.45f, -0.40f * PI / 180};
    r.spots = {at(103, 64.4f, 229), at(103, 35.6f, 117), at(103, -4.3f, -19), at(-28, -4.3f, -99), at(103, -0.2f, -99), at(224, -2.8f, -99)};
    r.climb = climb;
    r.polished = true, r.wrong = wrong;
    r.start = at(103, 0, 229), r.startYaw = 180;
    r.hearth = at(MID, 60, 40), r.hearthOut = 0, r.fire = false;
    r.lamps = {{at(MID, 100, 235), {7, 5.2f, 3.4f}, 620}, {at(MID, 40, -60), {5, 3.6f, 2.2f}, 700}, {at(-60, 70, 170), {5, 3.7f, 2.4f}, 520}, {at(272, 70, 170), {5, 3.7f, 2.4f}, 520}};
    r.round = {at(MID, 0, 150), at(MID, 0, -20), at(-40, 0, -40), at(-40, 0, 200), at(-60, 0, 260), at(-60, 0, -120), at(MID, 0, -170), at(270, 0, -120), at(260, 0, 250), at(230, 0, -30), at(MID, 0, -40), at(MID, 0, 240)};
    m.marble = m.piece("marble piece", 17, {30, 66, 60, 66, 60, 120, 30, 120}, 38 * K, 62 * K, 1.4f);
    m.oak = m.piece("oak piece", 39, {70, 160, 70, 62, 125, 62, 125, 160}, 46.5f * K, 26 * K, 2.6f);
    m.hall();
    m.pillars();
    m.stairs();
    m.door();
    m.torches();
    m.hatch();
    return std::move(m.r);
}
