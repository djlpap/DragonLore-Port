// The burial chamber under the western mound (CAT1.KFG), measured from its 96 views: twelve spots, eight ways to look from
// each. A round hall, 37 m across if one is as tall as on the farm, under a vault on eight ribs; a platform on either side; and
// the passage to it, down five steps from the standing stones.
//
// The game has it six times as large as the farm: here it is made smaller, so that the eye is as high everywhere. z is towards
// the hall's far end, x to the right of that, from the middle of the passage.
#include "maker.h"

namespace {
constexpr float K = 0.16f;                       // so much smaller than the game has it
constexpr float at_x(float x) { return (x + 1335) * K; }
constexpr float FLOOR = -824 * K, MID = 2435 * K, ROUND = 3700 * K, FACE = 1868 * K, TOP = -278 * K;     // of the hall; the platforms' faces, and how high they are
constexpr float SIDE = 941 * K, AXIS = -10 * K, CEILING = 668 * K, STEPS = -6515 * K, OUT = -7517 * K;   // of the passage
constexpr float FRAMES[] = {-1240, -2590, -3942, -5262, -6640};                                          // where the five frames in it are

const V3 HALL{21, 12.5f, 6.5f}, PASSAGE{18, 14.5f, 11.5f};     // the walls' colours where the game has them black

// How far from the middle the vault is, and how high: from the wall up.
const std::vector<Flat> VAULT = {{3715, 668}, {3690, 790}, {3625, 910}, {3480, 1070}, {3200, 1275}, {2800, 1465}, {2300, 1635}, {1700, 1770}, {1000, 1862}, {400, 1897}, {0, 1902}};
// A rib: its lower edge, of three arches, from the wall to the middle, and its upper one.
const std::vector<std::vector<Flat>> ARCHES = {{{3330, 415}, {3395, 520}, {3400, 660}, {3310, 845}, {3105, 1020}, {2802, 1140}, {2550, 1203}, {2299, 1214}, {2033, 1165}},
                                               {{2033, 1165}, {1951, 1290}, {1750, 1440}, {1500, 1512}, {1250, 1485}, {1017, 1395}},
                                               {{1017, 1395}, {900, 1530}, {685, 1650}, {400, 1705}, {120, 1712}}};
const std::vector<Flat> BACK = {{3690, 208}, {3655, 700}, {3490, 900}, {3250, 1110}, {2900, 1300}, {2400, 1510}, {1950, 1650}, {1476, 1775}, {685, 1868}, {120, 1893}};
// Half of a frame in the passage, its inner edge from the floor up to the middle: from point to point, each part curved. (x from the middle, height)
const std::vector<std::vector<Flat>> FRAME = {{{640, -828}, {713, -727}, {806, -601}, {853, -474}},
                                              {{790, -462}, {824, -303}, {849, -154}, {862, -4}, {850, 80}},
                                              {{713, 95}, {787, 219}, {835, 368}, {843, 465}},
                                              {{716, 473}, {770, 535}, {780, 590}, {735, 622}, {580, 612}, {400, 572}, {250, 494}},
                                              {{250, 494}, {225, 562}, {150, 572}, {70, 520}, {0, 437}}};
// The dark points along the foot of the platforms' faces: along, from the middle of each pair of skulls, and how high.
const std::vector<std::vector<Flat>> POINTS = {{{0, -782}, {58, -722}, {118, -640}}, {{126, -755}, {250, -745}, {386, -702}, {487, -636}}, {{487, -636}, {569, -735}, {675, -650}, {789, -418}}};
constexpr float EACH = 1578, PAIRS = 2435;       // from pair to pair, and where the middle one is

// A smooth line through points, `n` pieces between two.
std::vector<Flat> smooth(const std::vector<Flat>& c, int n) {
    std::vector<Flat> o;
    for (size_t i = 0; i + 1 < c.size(); i++) {
        const Flat &a = c[i ? i - 1 : 0], &b = c[i], &d = c[i + 1], &e = c[std::min(i + 2, c.size() - 1)];
        for (int k = 0; k < n; k++) {
            const float t = float(k) / float(n);
            Flat q;
            for (size_t m = 0; m < 2; m++) q[m] = b[m] + 0.5f * t * (d[m] - a[m] + t * (2 * a[m] - 5 * b[m] + 4 * d[m] - e[m] + t * (3 * (b[m] - d[m]) + e[m] - a[m])));
            o.push_back(q);
        }
    }
    o.push_back(c.back());
    return o;
}
std::vector<Flat> smooth(const std::vector<std::vector<Flat>>& parts, int n) {
    std::vector<Flat> o;
    for (const auto& p : parts) for (const Flat& q : smooth(p, n)) o.push_back(q);
    return o;
}
float height(const std::vector<Flat>& line, float r) {   // of a line whose first number goes down
    for (size_t i = 0; i + 1 < line.size(); i++) if (r >= line[i + 1][0]) return line[i][1] + (line[i + 1][1] - line[i][1]) * std::clamp((r - line[i][0]) / (line[i + 1][0] - line[i][0]), 0.f, 1.f);
    return line.back()[1];
}

struct Chamber : Maker {
    int iron = 0, bone_ = 0, old = 0, rock = 0;

    static constexpr float INNER = 3270, HEART = 2470 * K;   // the posts' side towards the middle, and where that is
    static V3 round(float angle, float far, float y) { return {std::sin(angle) * far, y, MID + std::cos(angle) * far}; }     // about the hall's middle

    // ---- the hall
    void hall() {
        const float open = std::asin(SIDE / ROUND);     // (half of the opening to the passage)
        const float up = CEILING - FLOOR + 4;
        for (float s : {-1.f, 1.f}) {
            constexpr int N = 300, M = 46;
            const float open = std::asin(std::fabs(AXIS + s * SIDE) / ROUND);
            Patch& p = sheet("hall wall", N, M, [=](int i, int j) {
                const float a = s * (PI - open + 0.002f) * float(i) / N;
                return round(a, ROUND, CEILING - up * float(j) / M);
            }, {s * 5000, 0, MID}, 1.3f);
            made(p, kDryStone).relief = 3, p.dark = HALL;
            constexpr int L = 90;
            const std::vector<Flat> line = smooth(VAULT, 9);
            Patch& v = sheet("vault", N, L, [&](int i, int j) {
                const Flat q = line[line.size() - 1 - size_t(j)];
                return round(s * PI * float(i) / N, std::max(0.5f, q[0] * K), q[1] * K);
            }, {s * 3000, 5000, MID}, 0.95f);
            made(v, kRubble).relief = 2.4f, v.dark = HALL;
        }
        const float in = std::sqrt(ROUND * ROUND - FACE * FACE);     // the platforms reach so far to either side of the middle
        const float mouth = MID - ROUND * std::cos(open), x0 = AXIS - SIDE;
        Patch& f = wall("floor", [&] {
            std::vector<Box2> all = cut({-FACE - 2, mouth - 34, FACE + 2, MID + ROUND + 2}, {}, 7);
            for (const Box2& b : cut({x0, STEPS - 2, AXIS + SIDE, mouth - 34}, {}, 7)) all.push_back(b);
            return all;
        }(), [](float x, float z) { return V3{x, FLOOR, z}; }, {0, 1, 0}, 1.35f);
        made(f, kPaving).relief = 2, f.solid = f.robust = true, f.dark = {20, 13.5f, 8.5f};
        for (float s : {-1.f, 1.f}) {
            constexpr int N = 150, M = 40;
            auto far = [=](float z) { return std::sqrt(std::max(0.f, ROUND * ROUND - (z - MID) * (z - MID))) + 1; };
            Patch& t = sheet("platform", N, M, [=](int i, int j) {
                const float z = MID - in + 2 * in * float(i) / N;
                return V3{s * (FACE + (far(z) - FACE) * float(j) / M), TOP, z};
            }, {s * 400, -5000, MID}, 1.1f);
            made(t, kPaving).relief = 1.8f, t.robust = true, t.dark = HALL;
            Patch& w = sheet("platform face", 200, 18, [=](int i, int j) { return V3{s * FACE, TOP - (TOP - FLOOR + 1) * float(j) / 18, MID - in + 2 * in * float(i) / 200}; }, {s * 5000, 0, MID}, 1.9f);
            made(w, kDryStone).relief = 2;
            // The dark points before it: a plate, cut out along its upper edge.
            std::vector<Flat> edge;
            const std::vector<Flat> half = smooth(POINTS, 5);
            for (int k = -2; k <= 2; k++) {
                for (size_t i = half.size(); i-- > 0;) edge.push_back({float(k) * EACH - half[i][0], half[i][1]});
                for (const Flat& q : half) edge.push_back({float(k) * EACH + q[0], q[1]});
            }
            std::vector<Flat> line;
            for (const Flat& q : edge) if (const float z = (PAIRS + q[0]) * K; std::fabs(z - MID) < in && (line.empty() || z > line.back()[0] + 0.08f)) line.push_back({z, q[1] * K});
            const int n = int(line.size()) - 1;
            Patch& p = sheet("points", n, 5, [&](int i, int j) { const Flat q = line[size_t(i)]; return V3{s * (FACE - 3), q[1] + (FLOOR - 1 - q[1]) * float(j) / 5, q[0]}; }, {s * 5000, 0, MID}, 1.9f);
            made(p, kEarth), p.plain = {0.07f, 0.045f, 0.02f};
            Patch& e = sheet("points edge", n, 1, [&](int i, int j) { const Flat q = line[size_t(i)]; return V3{s * (FACE - 3 + 3.5f * float(j)), q[1], q[0]}; }, {0, -4000, MID}, 1.2f);
            made(e, kEarth), e.plain = {0.07f, 0.045f, 0.02f};
            for (int k = -1; k <= 1; k++)
                for (float o : {-278.f, 278.f}) skull({s * (FACE + 2), -425 * K, (PAIRS + float(k) * EACH + o) * K}, -s * PI / 2, 1.07f);
        }
        for (int k = -8; k <= 8; k++) {
            const float a = (float(k) * 20) * PI / 180;
            if (std::fabs(std::fabs(a) - PI) < open + 0.06f) continue;
            skull(round(a, ROUND + 2, 50 * K), a + PI, 1.12f);
        }
        // An iron rope all round.
        shade = 0.5f;
        Patch& w = of(iron, "wall rope", kBark);
        std::vector<V3> pts;
        for (int i = 0; i <= 200; i++) pts.push_back(round(-PI + open + 2 * (PI - open) * float(i) / 200, ROUND - 2.5f, 634 * K));
        pole(w, pts, std::vector<float>(pts.size(), 1.3f), 8);
    }

    // ---- the ribs, on their posts
    void ribs() {
        const std::vector<Flat> low = smooth(ARCHES, 6);
        const float thick = 95 * K;
        for (int k = 0; k < 8; k++) {
            const float a = float(k) * PI / 4;
            const V3 out{std::sin(a), 0, std::cos(a)}, side{out.z, 0, -out.x}, mid{0, 0, HEART};
            auto place = [&](Flat q, float s) { return mid + out * (q[0] * K) + side * (s * thick / 2) + V3{0, q[1] * K, 0}; };
            std::vector<Flat> in, back;
            for (size_t i = 0; i < low.size(); i++) {
                if (k == 4 && low[i][1] < 700) continue;     // (over the passage)
                in.push_back(k == 0 && low[i][1] < 520 ? Flat{low[i][0], 208 + (low[i][1] - 415) * 3} : low[i]);
                // Straight away from a middle that lies under it, till it meets the upper edge.
                const Flat c{1500, 300};
                const float x = low[i][0] - c[0], y = low[i][1] - c[1];
                float t = 1;
                while (t < 6) {
                    const Flat q{c[0] + x * t, c[1] + y * t};
                    if (q[0] >= 3690 || q[1] >= height(BACK, q[0])) break;
                    t += 0.004f;
                }
                Flat q{c[0] + x * t, c[1] + y * t};
                if (low[i][0] < 700) q = {low[i][0], height(BACK, low[i][0])};
                if (i == 0) q = {3690, in[0][1]};
                back.push_back(q);
            }
            const int n = int(in.size()) - 1;
            for (float s : {-1.f, 1.f}) {
                Patch& p = sheet("rib", n, 6, [&](int i, int j) { const float t = float(j) / 6; const Flat &b = back[size_t(i)], &q = in[size_t(i)]; return place({b[0] + (q[0] - b[0]) * t, b[1] + (q[1] - b[1]) * t}, s); }, mid - side * (s * 3000), 1.3f);
                made(p, kEarth), p.plain = {0.07f, 0.05f, 0.025f};
            }
            Patch& u = sheet("rib under", n, 3, [&](int i, int j) { return place(in[size_t(i)], -1 + 2 * float(j) / 3); }, mid + V3{0, 4000, 0} + out * 200, 1.5f);
            made(u, kEarth), u.plain = {0.11f, 0.08f, 0.05f};
            if (k == 4) continue;
            // Its post: two uprights with bars between them.
            const bool far = k == 0;     // (that at the far end stands on the ground, and is lower)
            const float foot = far ? FLOOR - 1 : TOP - 1, head = far ? 210 : 418;
            auto at = [&](float r_, float y) { return mid + out * (r_ * K) + V3{0, y, 0}; };
            stick("post", at(INNER + 83, foot), at(INNER + 83, head * K), side, thick, 166 * K, 2.2f, 1.2f, kEarth);
            stick("post", at(3607, foot), at(3607, head * K), side, thick, 165 * K, 1.8f, 1.2f, kEarth);
            for (Flat b : far ? std::vector<Flat>{{-98, 205}, {-330, -219}, {-828, -442}} : std::vector<Flat>{{180, 415}, {-155, 5}}) stick("post bar", at(INNER + 160, (b[0] + b[1]) / 2 * K), at(3530, (b[0] + b[1]) / 2 * K), side, thick * 0.94f, (b[1] - b[0]) * K, 2, 1, kEarth);
            const V3 c = at(3480, 0);
            r.blocks.push_back({c.x, c.z, 0, 0, 40});
            // A chain from the post to where the rib's first arch ends.
            chain(at(INNER + 30, (head + 6) * K), at(2040, 1150 * K), 210 * K, 13);
        }
    }

    // A chain that hangs down between two points: rings, each turned from the last; sag: how far its middle is under the line between them.
    void chain(V3 a, V3 b, float sag, int links, float size = 1) {
        Patch& p = of(iron, "chain", kBark);
        auto at = [&](float t) { return mix(a, b, t) - V3{0, 4 * sag * t * (1 - t), 0}; };
        for (int k = 0; k < links; k++) {
            const V3 u = at(float(k) / float(links)), v = at(float(k + 1) / float(links)), d = unit(v - u), c = (u + v) * 0.5f;
            V3 s = std::fabs(d.y) < 0.95f ? unit(cross(d, V3{0, 1, 0})) : V3{1, 0, 0};
            const V3 o = cross(d, s);
            shade = 0.55f;
            const float turn = k % 2 ? PI / 4 : -PI / 4;
            s = s * std::cos(turn) + o * std::sin(turn);
            const float half = length(v - u) * 0.62f, wide = 3.6f * size;
            std::vector<V3> ring;
            for (int i = 0; i <= 20; i++) {
                const float t = 2 * PI * float(i) / 20, x = std::cos(t), y = std::sin(t);
                ring.push_back(c + d * (half * std::copysign(std::pow(std::fabs(x), 0.75f), x)) + s * (wide * std::copysign(std::pow(std::fabs(y), 0.75f), y)));
            }
            pole(p, ring, std::vector<float>(ring.size(), 1.15f * size), 8);
        }
    }

    // ---- the light that hangs where the ribs meet: six arms, chains between them
    void chandelier() {
        Patch& p = of(iron, "chandelier", kBark);
        shade = 0.7f;
        const V3 hub{0, 1690 * K, HEART};
        turned("chandelier hub", hub + V3{0, -9, 0}, {{0.2f, 14}, {6, 12}, {7.5f, 6}, {5, 1}, {3, -3}, {0.2f, -5}}, 32, 2.4f), r.patches.back().plain = {0.1f, 0.08f, 0.05f};
        V3 node[6];
        for (int k = 0; k < 6; k++) {
            const float a = (30 + 60 * float(k)) * PI / 180;
            const V3 o{std::sin(a), 0, std::cos(a)};
            auto at = [&](float r_, float y) { return V3{0, y * K, HEART} + o * (r_ * K); };
            std::vector<V3> arm;
            for (const Flat& q : smooth(std::vector<Flat>{{12, 1665}, {55, 1450}, {120, 1300}, {220, 1130}, {330, 995}, {430, 945}, {510, 955}, {548, 1010}}, 5)) arm.push_back(at(q[0], q[1]));
            std::vector<float> rad;
            for (size_t i = 0; i < arm.size(); i++) rad.push_back(2.4f - 0.9f * float(i) / float(arm.size()));
            pole(p, arm, rad, 12);
            node[k] = at(550, 1010);
            turned("candle dish", node[k], {{1, 3}, {6, 3.2f}, {6.6f, 2.2f}, {3, 0.4f}, {0.8f, -2.5f}, {0.1f, -4}}, 24, 2.4f), r.patches.back().plain = {0.1f, 0.08f, 0.05f};
            turned("candle", node[k] + V3{0, 2, 0}, {{0.1f, 25}, {1.7f, 25}, {2.1f, 24}, {2.2f, 1}, {2.3f, 0}}, 20, 2).material = kWax;
            r.candles.push_back({node[k] + V3{0, 30, 0}, 1});
        }
        for (int k = 0; k < 6; k++) chain(node[k], node[(k + 1) % 6], 200 * K, 9, 0.75f);
    }

    // ---- the passage
    void passage() {
        const float z1 = MID - ROUND * std::cos(std::asin(SIDE / ROUND)) + 3, x0 = AXIS - SIDE, x1 = AXIS + SIDE;
        for (float x : {x0, x1}) {
            Patch& p = wall("passage wall", cut({OUT, FLOOR - 2, z1, CEILING + 1}, {}, 5), [x](float z, float y) { return V3{x, y, z}; }, {x == x0 ? 1.f : -1.f, 0, 0}, 1.7f, x == x1);
            made(p, kMenhir).relief = 3, p.solid = true, p.dark = PASSAGE;
        }
        Patch& c = wall("passage ceiling", cut({x0, OUT, x1, z1 + 2}, {}, 8), [](float x, float z) { return V3{x, CEILING, z}; }, {0, -1, 0}, 1.3f);
        made(c, kPaving).relief = 1.5f, c.solid = c.robust = true, c.dark = PASSAGE;
        // The frames: plates with a curved and pointed edge.
        const std::vector<Flat> half = smooth(FRAME, 6);
        const float thick = 80 * K;
        int seen[2] = {-1, -1};
        for (float z_ : FRAMES) {
            const float z = z_ * K;
            for (float s : {-1.f, 1.f}) {
                std::vector<Flat> in, out;
                for (const Flat& q : half) {
                    in.push_back({AXIS + s * q[0] * K, q[1] * K});
                    // (to the wall, or to the ceiling, with the corner between)
                    out.push_back(q[1] < 400 || (q[0] > 700 && q[1] < 473) ? Flat{AXIS + s * (SIDE + 1), q[1] * K} : Flat{AXIS + s * std::min(SIDE + 1, q[0] * K * (q[0] > 700 ? 1.4f : 1.1f)), CEILING + 1});
                }
                const int n = int(in.size()) - 1;
                for (float e : {-1.f, 1.f}) {
                    Patch& p = sheet("frame", n, 4, [&](int i, int j) { const Flat &a = in[size_t(i)], &b = out[size_t(i)]; const float t = float(j) / 4; return V3{a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, z + e * thick / 2}; }, {AXIS, 0, z - e * 3000}, 1.7f);
                    made(p, kEarth), p.plain = {0.06f, 0.05f, 0.035f};
                    // From outside no view shows the last two: they are as the one before them.
                    int& as = seen[s > 0];
                    if (e < 0 && z_ == FRAMES[2]) as = int(r.patches.size()) - 1;
                    if (e < 0 && z_ < FRAMES[2]) p.like = as;
                }
                Patch& p = sheet("frame edge", n, 2, [&](int i, int j) { const Flat& a = in[size_t(i)]; return V3{a[0], a[1], z + thick * (float(j) / 2 - 0.5f)}; }, {AXIS + s * 3000, 300, z}, 1.9f);
                made(p, kEarth), p.plain = {0.10f, 0.10f, 0.08f};
                r.blocks.push_back({AXIS + s * 830 * K, z, 0, 0, 14});
                for (float e : {-215.f, 215.f}) if (z_ + e < -1300) skull({AXIS + s * (SIDE + 1), 30 * K, z + e * K}, -s * PI / 2, 1.12f);
            }
        }
        // The steps, and the mist outside.
        const float front[6] = {-6515, -6747, -6958, -7106, -7314, -7620};
        for (int k = 0; k < 5; k++) {
            const float y = (-824 + 87.2f * float(k + 1)) * K, before = (-824 + 87.2f * float(k)) * K, z = front[k] * K, back = front[k + 1] * K;
            Patch& f = sheet("step", 60, 12, [&](int i, int j) {
                // The tread, a rounded edge, the front.
                const float x = x0 + (x1 - x0) * float(i) / 60, d = back - z;
                if (j <= 4) return V3{x, y, z + d * (1 - float(j) / 4) * 0.98f + d * 0.02f - 1.2f * float(j) / 4};
                if (j <= 8) { const float t = PI / 2 * float(j - 4) / 4; return V3{x, y - 1.2f + 1.2f * std::cos(t), z - 1.2f + 1.2f * std::sin(t)}; }
                return V3{x, y - 1.2f + (before - 1 - y + 1.2f) * float(j - 8) / 4, z};
            }, {0, FLOOR - 200, z - 300}, 1.7f);
            made(f, kPaving);
        }
        const float far = -2700;
        Patch& s = flat("outside", {{AXIS + 1500, 900, far}, {AXIS - 1500, 900, far}, {AXIS - 1500, -650, far}, {AXIS + 1500, -650, far}}, 0.33f);
        for (Vertex& v : s.v) v.n = {0, 0, 1};
        s.material = kSky, s.one = s.solid = true, s.plain = {0.55f, 0.62f, 0.56f};
    }

    // ---- a man's skull, set into a wall: x to its left, y up, z out of the wall, which is at 0
    static float skullAt(V3 p) {
        p.x = std::fabs(p.x);
        float d = egg(p, {0, 6.5f, 2}, {11.2f, 12.5f, 16});                     // the brain's case
        d = soft(d, egg(p, {0, -2, 10}, {7.6f, 8, 7}), 4);
        d = soft(d, bone(p, {1.5f, 5, 15.5f}, {8.2f, 4.4f, 12.6f}, 1.9f, 1.7f), 1.8f);   // the brows
        d = soft(d, egg(p, {7.4f, -3, 11.4f}, {2.9f, 2.7f, 2.8f}), 1.8f);         // the cheeks
        d = soft(d, bone(p, {8.4f, -3, 10}, {10.6f, -1.5f, 2}, 1.3f, 1.2f), 1);
        d = soft(d, egg(p, {0, -9, 11.6f}, {5.4f, 4.4f, 5.4f}), 2.5f);            // the upper teeth
        d = soft(d, bone(p, {0, 1.5f, 16.8f}, {0, -1.8f, 17.8f}, 1.2f, 0.9f), 1);  // the nose's root
        const float jaw = std::min(bone(p, {3.4f, -16.6f, 12}, {8.6f, -13, 6}, 2.6f, 1.9f), std::min(bone(p, {0, -17, 12.6f}, {3.6f, -16.6f, 11.8f}, 2.9f, 2.6f), bone(p, {8.6f, -13, 6}, {9.3f, -3, 4}, 1.9f, 1.4f)));
        d = soft(d, jaw, 1.1f);
        d = -soft(-d, egg(p, {4.4f, 0.8f, 17}, {3.1f, 3, 6}), 0.9f);              // the eyes
        d = -soft(-d, egg(p, {0, -4.6f, 18}, {1.8f, 2.7f, 4}), 0.7f);             // the nose
        d = -soft(-d, egg(p, {0, -12.7f, 16.6f}, {4.6f, 0.45f, 5}), 0.5f);        // between the teeth
        d = -soft(-d, egg(p, {8, -9.4f, 10}, {2.6f, 3.2f, 5}), 1.2f);             // under the cheeks
        return d;
    }
    std::vector<V3> cast, looks;
    // Its skin is a piece of the one that a view has close by: in the others they are but a few points large.
    void skull(V3 at, float yaw, float size_, int skin = -1) {
        const bool set = skin < 0;
        if (set) skin = old;
        constexpr int N = 88, M = 60;
        const V3 mid{0, -2, 2};
        if (cast.empty())
            for (int j = 0; j <= M; j++)
                for (int i = 0; i < N; i++) {   // from outside in, till one meets bone; closer together before than behind
                    const float a0 = 2 * PI * float(i) / N, a = a0 - 0.45f * std::sin(a0), e = PI * (0.5f - float(j) / M);
                    const V3 way{std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e)};
                    float t = 30, was = t;
                    while (t > 0.5f && skullAt(mid + way * t) > 0) was = t, t -= 0.22f;
                    for (int k = 0; k < 7; k++) { const float m = (t + was) / 2; (skullAt(mid + way * m) > 0 ? was : t) = m; }
                    const V3 q = mid + way * t;
                    constexpr float E = 0.12f;
                    cast.push_back(q);
                    looks.push_back(unit({skullAt(q + V3{E, 0, 0}) - skullAt(q - V3{E, 0, 0}), skullAt(q + V3{0, E, 0}) - skullAt(q - V3{0, E, 0}), skullAt(q + V3{0, 0, E}) - skullAt(q - V3{0, 0, E})}));
                }
        const float S = std::sin(yaw), C = std::cos(yaw);
        auto turn = [&](V3 q) { return V3{q.x * C + q.z * S, q.y, -q.x * S + q.z * C}; };
        if (set) {   // (hidden from the wall behind it, a little more than it covers)
            Patch& g = add("skull rim", 1);
            for (int i = 0; i < 24; i++) { const float a = 2 * PI * float(i) / 24; g.v.push_back({at + turn({15.5f * std::sin(a), -2.5f + 22.5f * std::cos(a), 3}) * size_, turn({0, 0, 1}), 0, 0}); if (i > 1) g.tri.insert(g.tri.end(), {0u, uint32_t(i) - 1, uint32_t(i)}); }
            g.ghost = true, g.w = g.h = 1;
        }
        Patch& p = of(skin, "skull", kBark);
        const Patch& q_ = r.patches[size_t(skin)];
        const float wide = 2 * PI * 12.5f * size_, high = PI * 17 * size_;
        for (int j = 0; j <= M; j++)
            for (int i = 0; i <= N; i++) {
                const size_t k = size_t(j * N + i % N);
                p.v.push_back({at + turn(cast[k]) * size_, turn(looks[k]), wide * float(i) / N, high * float(j) / M});
                Vertex& v = p.v.back();
                v.u = fold(v.u, q_.w), v.v = fold(v.v, q_.h), v.shade = (set ? 0.9f : 1) * (0.25f + 0.75f * std::clamp(skullAt(cast[k] + looks[k] * 2.5f) / 2.3f, 0.f, 1.f));
                const uint32_t q = uint32_t(j * (N + 1) + i), w = N + 1;
                if (i && j) p.tri.insert(p.tri.end(), {q - w - 1, q - w, q, q - w - 1, q, q - 1});
            }
        p.solid = true;
    }

    // ---- the two boulders of the trap, and whom it caught
    void boulder(V3 c, float rad, V3 shape, float seed) {
        constexpr int N = 90, M = 60;
        Patch& p = of(rock, "boulder", kBark);
        const Patch& q_ = r.patches[size_t(rock)];
        auto at = [=](int j, int i) {
            const float a = 2 * PI * float(i % N) / N, e = PI * float(j) / M, S = std::sin(e);
            const V3 n{std::sin(a) * S, std::cos(e), std::cos(a) * S};
            const float g = 1 + 0.025f * std::sin(n.x * 4 + seed) * std::sin(n.y * 5 + seed * 2) + 0.012f * std::sin(n.z * 11 + n.x * 7 + seed) + 0.006f * std::sin(n.y * 23 + n.z * 19);
            return c + V3{n.x * shape.x, n.y * shape.y, n.z * shape.z} * (rad * g);
        };
        for (int j = 0; j <= M; j++)
            for (int i = 0; i <= N; i++) {
                V3 n = unit(cross(at(std::min(j + 1, M), i) - at(std::max(j - 1, 0), i), at(j, (i + 1) % N) - at(j, (i + N - 1) % N)));
                const V3 o = at(j, i);
                if (j == 0 || j == M) n = {0, j ? -1.f : 1.f, 0};
                if (dot(n, o - c) < 0) n = n * -1;
                p.v.push_back({o, n, fold(2 * PI * rad * float(i) / N, q_.w), fold(PI * rad * float(j) / M, q_.h)});
                const uint32_t k = uint32_t(j * (N + 1) + i), w = N + 1;
                if (i && j) p.tri.insert(p.tri.end(), {k - w - 1, k - w, k, k - w - 1, k, k - 1});
            }
        p.solid = true;
    }
    static V3 here(float x, float y, float z) { return {at_x(x), y * K, z * K}; }
    void trap() {
        boulder(here(-1505, 386, -2179), 152 * K, {1.12f, 0.92f, 1.05f}, 1);
        boulder(here(-1990, -372, -3269), 200 * K, {1.06f, 0.95f, 1.1f}, 4);
        chain(here(-1500, 530, -2179), here(-1490, 672, -2179), 0, 3);
        chain(here(-2040, -190, -3275), here(-2215, 672, -3340), 0, 11);
        const V3 b = here(-1990, 0, -3269);
        r.blocks.push_back({b.x - 6, b.z, 0, 0, 52});

        // (what the views show of it on the wall is not the wall's)
        Patch& g = add("skeleton's place", 1);
        for (const Flat& q : {Flat{-3680, 60}, Flat{-3060, 60}, Flat{-3060, -640}, Flat{-3680, -640}}) g.v.push_back({{AXIS - SIDE + 1.5f, q[1] * K, q[0] * K}, {1, 0, 0}});
        g.tri = {0, 1, 2, 0, 2, 3}, g.ghost = true, g.w = g.h = 1;

        // The skeleton: held between the lower one and the wall. The game's own units, each bone a little thicker at its ends.
        shade = 1;
        Patch& p = of(bone_, "skeleton", kBark);
        auto limb = [&](V3 a, V3 c, float mid, float end) {
            std::vector<V3> pts;
            std::vector<float> rad;
            for (int i = 0; i <= 12; i++) {
                const float t = float(i) / 12, e = std::fabs(2 * t - 1);
                pts.push_back(mix(a, c, t)), rad.push_back((mid + (end - mid) * e * e * e * e) * K);
            }
            pole(p, pts, rad, 10, 0, 0, true);
        };
        const V3 neck = here(-2262, -165, -3362), hips = here(-2268, -492, -3372);
        // Its spine, a bone at a time.
        for (int i = 0; i < 17; i++) {
            const float t = float(i) / 17, u = t + 0.045f;
            auto on = [&](float s) { return mix(neck, hips, s) + V3{-0.9f * std::sin(PI * s) - 1, 0, 0}; };
            pole(p, {on(t), mix(on(t), on(u), 0.5f), on(u)}, {13 * K, 10 * K, 13 * K}, 10, 0, 0, true);
        }
        // Ribs: about the chest from the spine to the breastbone.
        const V3 chest = neck + V3{4.5f, -7, 0};
        for (int k = 0; k < 9; k++)
            for (float s : {-1.f, 1.f}) {
                const float t = float(k) / 8, wide = 11 * (0.62f + 0.38f * std::sin(PI * (0.25f + 0.62f * t))), y = neck.y - 5 - 24 * t;
                std::vector<V3> pts;
                for (int i = 0; i <= 14; i++) {
                    const float a = PI * (k > 6 ? 0.72f : 1.f) * float(i) / 14;
                    pts.push_back({chest.x - 5.2f * std::cos(a) + (i > 0 ? 0.6f : 0), y - 3.6f * std::sin(a * 0.5f), chest.z + s * wide * std::pow(std::sin(a), 0.8f)});
                }
                pole(p, pts, std::vector<float>(pts.size(), 0.85f), 8, 0, 0, true);
            }
        limb({chest.x + 5.6f, neck.y - 6, chest.z}, {chest.x + 5.8f, neck.y - 27, chest.z}, 9, 8);
        // Hips.
        for (float s : {-1.f, 1.f}) {
            std::vector<V3> pts;
            for (int i = 0; i <= 16; i++) { const float a = 2 * PI * float(i) / 16; pts.push_back(hips + V3{3.6f + 5 * std::cos(a), 1 + 5.5f * std::sin(a), s * (5.5f + 2.5f * std::sin(a))}); }
            pole(p, pts, std::vector<float>(pts.size(), 1.6f), 9);
        }
        // Arms: one hangs down, its hand on the ground; the other lies behind the boulder. Legs, stretched out over the paving.
        const V3 s0 = neck + V3{0.5f, -4, -11}, s1 = neck + V3{0.5f, -4, 11};
        limb(neck + V3{2, -3, 0}, s0, 6, 8), limb(neck + V3{2, -3, 0}, s1, 6, 8);
        const V3 e0 = here(-2292, -385, -3500), w0 = here(-2235, -560, -3560), e1 = here(-2290, -385, -3235), w1 = here(-2225, -575, -3200);
        limb(s0, e0, 9, 15), limb(e0, w0 + V3{0.8f, 0, 0.6f}, 7, 10), limb(e0, w0 - V3{0.8f, 0, 0.6f}, 6, 9);
        limb(s1, e1, 9, 15), limb(e1, w1 + V3{0.8f, 0, 0.6f}, 7, 10), limb(e1, w1 - V3{0.8f, 0, 0.6f}, 6, 9);
        for (const V3& w : {w0, w1})
            for (int f = 0; f < 5; f++) {
                const V3 d = unit({0.35f + 0.13f * float(f), -1, -0.45f + 0.22f * float(f)});
                limb(w, w + d * 7, 4, 6), limb(w + d * 7.3f, w + d * 11, 3.4f, 5), limb(w + d * 11.2f, w + d * (13.5f + 1.2f * std::sin(float(f) * 0.8f)), 3, 4);
            }
        const V3 h0 = hips + V3{4, -2, -8}, h1 = hips + V3{4, -2, 8}, k0 = here(-2040, -560, -3455), k1 = here(-2050, -640, -3140), f0 = here(-1850, -795, -3470), f1 = here(-1870, -795, -3130);
        // (under the boulder, which hangs over them)
        for (int i = 0; i < 2; i++) {
            const V3 h = i ? h1 : h0, k = i ? k1 : k0, f = i ? f1 : f0;
            limb(h, k, 12, 21), limb(k, f + V3{0, 0, 0.9f}, 10, 16), limb(k, f - V3{0, 0, 1.1f}, 6, 9);
            limb(f + V3{-1.5f, -1, 0}, f + V3{4, 4, 0.5f}, 11, 14);
            for (int t = 0; t < 5; t++) {
                const V3 d = unit({0.75f, 0.72f, -0.24f + 0.12f * float(t)});
                limb(f + V3{2.5f, 2.5f, 0}, f + V3{2.5f, 2.5f, 0} + d * 10, 4.5f, 7), limb(f + V3{2.5f, 2.5f, 0} + d * 10.4f, f + V3{2.5f, 2.5f, 0} + d * (14 - 0.4f * float(t)), 3.6f, 5);
            }
        }
        // Its head, sunk on its breast.
        skull(here(-2250, -84, -3362), PI / 2, 0.74f, bone_);
        Patch& head = r.patches.back();
        head.name = "skeleton head";
        for (Vertex& v : head.v) {
            const V3 c = here(-2250, -84, -3362), q = v.p - c;
            constexpr float A = 0.42f;
            v.p = c + V3{q.x * std::cos(A) + q.y * std::sin(A), q.y * std::cos(A) - q.x * std::sin(A), q.z};
            v.n = {v.n.x * std::cos(A) + v.n.y * std::sin(A), v.n.y * std::cos(A) - v.n.x * std::sin(A), v.n.z};
        }
    }

    // ---- the key on the ground: a large ring, a short shank and its bit, all of bone
    void key(int piece_) {
        Patch& p = of(piece_, "key", kBark);
        const V3 ring = here(-2010, -828, 4925), bit = here(-2060, -828, 4600), d = unit(bit - ring), s = unit(cross({0, 1, 0}, d));
        const float y = 2.2f;
        std::vector<V3> pts;
        for (int i = 0; i <= 40; i++) { const float a = 2 * PI * float(i) / 40; pts.push_back(ring + d * (10.5f * std::cos(a)) + s * (12.5f * std::sin(a)) + V3{0, y, 0}); }
        pole(p, pts, std::vector<float>(pts.size(), 2.1f), 14);
        std::vector<V3> shank;
        std::vector<float> rad;
        for (int i = 0; i <= 24; i++) { const float t = float(i) / 24; shank.push_back(ring + d * (10.5f + 42 * t) + V3{0, y, 0}), rad.push_back(1.9f + (t < 0.14f ? 1.2f * std::sin(PI * t / 0.14f) : 0) + (t > 0.55f && t < 0.68f ? 0.8f * std::sin(PI * (t - 0.55f) / 0.13f) : 0)); }
        pole(p, shank, rad, 14, 0, 0, true);
        const V3 b = ring + d * 46 + V3{0, y, 0};
        bar(p, b + s * 1, b - s * 17, d, 9, 3.4f), bar(p, b - s * 16 - d * 3, b - s * 21 - d * 3, d, 4, 3.2f), bar(p, b - s * 16 + d * 3.4f, b - s * 20 + d * 3.4f, d, 3, 3.2f);
        r.things = {{18, "key", (ring + bit) * 0.5f}};
    }
};
}  // namespace

Room chamber() {
    Chamber m;
    Room& r = m.r;
    r.x0 = -ROUND, r.x1 = ROUND, r.z0 = OUT, r.z1 = MID + ROUND, r.floor = FLOOR, r.high = 1905 * K, r.eye = -FLOOR;
    r.lens = {195.7f, 162.7f, 161, 99.4f, 0.3f * PI / 180};
    for (V3 s : {V3{-2665, 0, 4574}, {-1345, 0, 4574}, {22, 0, 4574}, {-2488, 0, 2593}, {-1372, 0, 2593}, {22, 0, 2593}, {-2665, 0, 715}, {-1321, 0, 715}, {22, 0, 715}, {-1372, 0, -1517}, {-1372, 0, -3369}, {-1372, 0, -5197}}) r.spots.push_back({at_x(s.x), 0, s.z * K});
    r.start = {AXIS, 0, STEPS + 50}, r.startYaw = 0;
    r.doors = {{AXIS - SIDE, STEPS - 60, AXIS + SIDE, STEPS + 14, {0, 0, -1}, "stones", -2215, -968, 180}};
    r.windowsBehind = true;
    r.windows = {{AXIS - SIDE + 3, AXIS + SIDE - 3, -388 * K, CEILING - 2}};
    r.hearth = {0, 600 * K, MID}, r.hearthOut = 0, r.fire = false;
    r.round = {{0, 0, -700}, {0, 0, -260}, {0, 0, 200}, {-150, 0, 200}, {-150, 0, 700}, {0, 0, 850}, {180, 0, 700}, {180, 0, 100}, {0, 0, 0}, {0, 0, -600}, {0, 0, STEPS + 30}};

    // What one sees of these is made of pieces of the pictures.
    m.iron = m.piece("iron", 52, {43, 52, 61, 52, 61, 140, 43, 140}, 20, 82, 2.6f);
    m.bone_ = m.piece("bone", 90, {72, 103, 80, 103, 80, 108, 72, 108}, 12, 8, 4);
    m.rock = m.piece("boulder piece", 82, {123, 35, 157, 35, 157, 58, 123, 58}, 33, 27, 4);
    m.old = m.piece("skull piece", 4, {281, 78, 304, 78, 304, 88, 281, 88}, 22, 12, 4);
    const int k = m.piece("key piece", 33, {257, 160.4f, 269, 160.4f, 269, 163.4f, 257, 163.4f}, 24, 8, 3);
    r.patches[size_t(k)].object = 18;
    m.hall();
    m.ribs();
    m.chandelier();
    m.passage();
    m.trap();
    m.key(k);
    for (Patch& p : r.patches) {
        if (p.from == 0) p.solid = true;
        if (p.stuff == kEarth) p.dark = {14, 10.5f, 6.5f};
    }

    // The walls, all round, the platforms and the passage.
    const float open = std::asin(SIDE / ROUND);
    for (float a = open + 0.06f; a < 2 * PI - open - 0.05f; a += 0.07f) r.blocks.push_back({-std::sin(a) * (ROUND + 40), MID - std::cos(a) * (ROUND + 40), 0, 0, 52});
    const float in = std::sqrt(ROUND * ROUND - FACE * FACE), mouth = MID - ROUND * std::cos(open);
    for (float s : {-1.f, 1.f}) {
        r.blocks.push_back({std::min(s * FACE, s * ROUND), MID - in, std::max(s * FACE, s * ROUND), MID + in, 0});
        r.blocks.push_back({s > 0 ? AXIS + SIDE : AXIS - SIDE - 200, OUT, s > 0 ? AXIS + SIDE + 200 : AXIS - SIDE, mouth, 0});
    }
    return std::move(m.r);
}
