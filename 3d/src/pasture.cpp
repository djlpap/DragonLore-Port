// The fenced meadow east of the kennel (PAT1.KFG), with the open shelter the bone lies in: measured from its 183 views
// (one more is damaged on the CD), 23 spots, eight ways to look from each. The eye is 122 above the ground.
#include "outdoor.h"

namespace {
constexpr float GROUND = -122, SIZE = 0.9f;
const V3 MIDDLE{-150, 0, -900};
// The fence, post by post, from the south side of the gap one comes in at round to the north side of it.
const std::vector<Flat> POSTS = {{-1315, -2073}, {-885, -2068}, {-455, -2067}, {-10, -2020}, {410, -1975}, {850, -1855}, {1255, -1740}, {1190, -1312}, {1125, -875}, {1020, -465}, {925, -40},
                                 {651, 308}, {387, 640}, {-50, 678}, {-486, 680}, {-826, 470}, {-1150, 125}, {-1265, -285}, {-1365, -710}, {-1385, -1135}, {-1385, -1565}};
// The shelter: its walls' outer faces, the front and the back; the pillars at its corners are so wide.
constexpr float LEFT = -346, RIGHT = 5, FRONT = 0, BACK = 490, WALL = 30, SILL = -8, BEAM = 87, TOP = 108;
constexpr Flat BED0 = {-314, 36}, BED1 = {-28, 432};

// How far the mountains are from MIDDLE, every 12 degrees (0: north, 90: east), at the heights UP.
constexpr float UP[] = {-125, -20, 175, 450, 900};
constexpr float FAR[30][5] = {
    {3290, 3350, 3519, 3560, 3620}, {3340, 3400, 3565, 3600, 3650}, {3240, 3300, 3409, 3450, 3500}, {3290, 3350, 3510, 3560, 3620}, {3270, 3330, 3453, 3687, 3720}, {3288, 3348, 3452, 3491, 3585}, {2590, 2650, 2733, 2780, 2850},
    {2286, 2346, 2478, 2661, 2750}, {2093, 2153, 2209, 2407, 2600}, {2240, 2300, 2484, 2881, 3000}, {2590, 2650, 2764, 2918, 3000}, {3190, 3250, 3377, 3497, 3650}, {3327, 3387, 3522, 4308, 4390}, {3440, 3500, 3632, 3863, 4480},
    {3340, 3400, 3464, 3735, 3760}, {3405, 3465, 3588, 3685, 3699}, {3540, 3600, 3708, 3738, 3815}, {3840, 3900, 4143, 4267, 4300}, {4340, 4400, 4608, 4965, 4965}, {4640, 4700, 4931, 5000, 5050}, {4040, 4100, 4400, 4500, 4600},
    {2400, 2700, 3057, 3150, 3200}, {1750, 2488, 2934, 2949, 3000}, {1650, 2476, 2921, 2975, 3050}, {1650, 2401, 2555, 2600, 2700}, {1750, 2284, 2430, 2491, 2600}, {1900, 2180, 2281, 2500, 2700}, {2600, 2848, 2954, 3055, 3150},
    {2890, 2950, 3064, 3100, 3200}, {2790, 2850, 2993, 3050, 3150}};
float mountains(float angle, float y) { return offAt(UP, FAR, angle, y); }

// How high they are, every 3 degrees.
constexpr float HIGH[120] = {
    390, 410, 420, 425, 430, 380, 400, 420, 420, 400, 370, 330, 300, 340, 330, 380, 540, 590, 380, 420, 700, 640, 420, 365, 350, 375, 490, 570, 600, 570,
    460, 480, 440, 340, 340, 430, 440, 380, 420, 590, 610, 560, 400, 480, 600, 740, 650, 430, 420, 610, 760, 610, 500, 640, 600, 420, 480, 620, 720, 750,
    730, 510, 330, 400, 520, 430, 370, 400, 600, 600, 420, 600, 690, 640, 600, 620, 630, 450, 400, 380, 350, 330, 280, 390, 380, 300, 340, 310, 350, 330,
    340, 350, 360, 320, 350, 300, 300, 330, 460, 610, 420, 310, 300, 270, 300, 400, 360, 490, 610, 630, 400, 250, 280, 320, 560, 300, 270, 330, 370, 380};
float skyline(float angle) { return highAt(HIGH, angle); }

struct Pasture : Outdoor {
    // Round posts, and three rails from each to the next, nailed on past it.
    void fence() {
        dice = 99;
        for (size_t i = 0; i < POSTS.size(); i++) {
            const Flat q = POSTS[i];
            const float g = ground(POSTS[i][0], POSTS[i][1]);
            Patch& p = of(bark, "fence post", kBark);
            shade = roll(0.85f, 1.1f);
            const V3 lean{roll(-2, 2), 0, roll(-2, 2)};
            std::vector<V3> pts;
            std::vector<float> rs;
            for (int k = 0; k <= 14; k++) {
                const float t = float(k) / 14;
                pts.push_back(V3{q[0] + 0.6f * std::sin(t * 9 + q[0]), g - 10 + 133 * t, q[1] + 0.6f * std::cos(t * 7 + q[1])} + lean * t), rs.push_back(12.2f - 0.9f * t + 0.35f * std::sin(t * 23 + q[1]));
            }
            pole(p, pts, rs, 22, 0, 0, true);
            if (i + 1 == POSTS.size()) break;
            const Flat e = POSTS[i + 1];
            const V3 d = unit({e[0] - q[0], 0, e[1] - q[1]}), s{d.z, 0, -d.x};
            const float g1 = ground(POSTS[i + 1][0], POSTS[i + 1][1]);
            for (int k = 0; k < 3; k++) {
                const float up = 105 - 31 * float(k), out = ((int(i) + k) % 2 ? 1.f : -1.f) * 8;
                shade = roll(0.8f, 1.05f);
                bar(of(plank, "fence rail", kBark), V3{q[0], g + up + roll(-2, 2), q[1]} - d * roll(16, 30) + s * out, V3{e[0], g1 + up + roll(-2, 2), e[1]} + d * roll(16, 30) + s * out, {0, 1, 0}, 15.5f, 8, 0.02f, 0.2f);
            }
            line(q[0], q[1], e[0], e[1], 17);
        }
    }

    // White plaster, painted straight from the views.
    Patch& white(Patch& p, V3 mid) {
        solid(p, mid), made(p, kLime, true), p.robust = true, p.relief = 1.5f;
        return p;
    }
    // A square timber in the same white from a to b: `s` the way it is `wide`.
    void beam(const std::string& name, V3 a, V3 b, V3 s, float wide, float thick) {
        const V3 d = unit(b - a);
        s = unit(s - d * dot(s, d));
        const V3 o = cross(d, s), mid = (a + b) * 0.5f;
        constexpr float E = 1.6f;
        std::vector<Flat> c;
        for (int k = 0; k < 4; k++)
            for (int i = 0; i <= 3; i++) {
                const float t = float(k) * PI / 2 + PI / 2 * float(i) / 3, sx = k == 0 || k == 3 ? 1.f : -1.f, sy = k < 2 ? 1.f : -1.f;
                c.push_back({sx * (wide / 2 - E) + E * std::cos(t), sy * (thick / 2 - E) + E * std::sin(t)});
            }
        const int n = std::max(2, int(length(b - a) / 12));
        Patch& p = rings(name, n + 1, int(c.size()), [&](int j, int i) { const Flat f = c[size_t(i) % c.size()]; return mix(a, b, float(j) / float(n)) + s * f[0] + o * f[1]; }, 1.6f);
        solid(p, mid);
        // (each of its faces looks away from its own middle line)
        for (Vertex& v : p.v) { const V3 out = v.p - (a + d * dot(v.p - a, d)); if (dot(v.n, out) < 0) v.n = v.n * -1; }
        made(p, kLimeWood, true, false), p.robust = true;
        for (int end = 0; end < 2; end++) {
            const V3 e = end ? b : a;
            white(flat(name + " end", {e + s * (wide / 2 - E) + o * (thick / 2 - E), e - s * (wide / 2 - E) + o * (thick / 2 - E), e - s * (wide / 2 - E) - o * (thick / 2 - E), e + s * (wide / 2 - E) - o * (thick / 2 - E)}, 1.2f), mid);
        }
    }
    // A thin pole in the lattice, with the stumps of its twigs.
    void stick(V3 a, V3 b) {
        shade = roll(0.75f, 1.05f);
        Patch& p = of(bark, "lattice", kBark);
        std::vector<V3> pts;
        std::vector<float> rs;
        const float w = roll(0, 6);
        for (int i = 0; i <= 12; i++) {
            const float t = float(i) / 12;
            pts.push_back(mix(a, b, t) + V3{0, 0, 1.3f * std::sin(t * 6 + w)}), rs.push_back(3.6f - 0.7f * t + 0.25f * std::sin(t * 17 + w));
        }
        pole(p, pts, rs, 12, 0, 0, true);
        for (int i = 0; i < 3; i++) {
            const V3 q = mix(a, b, roll(0.15f, 0.85f)), d = unit(V3{roll(-0.3f, 0.3f), 0.8f, roll(-1, 1)});
            pole(p, {q, q + d * 5, q + d * 9}, {2.2f, 1.8f, 1.2f}, 8, 0, 0, true);
        }
    }
    void shelter() {
        dice = 606;
        const float foot = GROUND - 8;
        for (int side = 0; side < 2; side++) {
            const float s = side ? 1.f : -1.f, x = side ? RIGHT : LEFT, in = x - s * WALL;
            // The low wall, inside and out, its sill of wood, and the beam along the top.
            const V3 wm{(x + in) / 2, -60, (FRONT + BACK) / 2};
            white(wall("shelter wall", cut({FRONT + 38, foot, BACK - 70, SILL - 3}, {}, 9), [x](float z, float y) { return V3{x, y, z}; }, {s, 0, 0}, 2.f), wm);
            white(wall("shelter wall", cut({FRONT + 38, foot, BACK - 50, SILL - 3}, {}, 9), [in](float z, float y) { return V3{in, y, z}; }, {-s, 0, 0}, 1.8f), wm);
            shade = 0.9f;
            bar(of(plank, "sill", kBark), {(x + in) / 2 + s * 1.5f, SILL - 1.5f, FRONT + 36}, {(x + in) / 2 + s * 1.5f, SILL - 1.5f, BACK - 68}, {1, 0, 0}, WALL + 4, 5, 0.004f, 0.25f);
            const float bx = x - s * 12;
            beam("shelter beam", {bx, (BEAM + TOP) / 2, FRONT + 34}, {bx, (BEAM + TOP) / 2, BACK - 66}, {0, 1, 0}, TOP - BEAM, 22);
            // Two braces under it.
            beam("brace", {bx, BEAM - 38, FRONT + 36}, {bx, BEAM + 3, FRONT + 82}, {0, 1, -1}, 13, 11);
            beam("brace", {bx, BEAM - 38, BACK - 68}, {bx, BEAM + 3, BACK - 114}, {0, 1, 1}, 13, 11);
            // The poles between: from z at the sill to z under the beam.
            const std::vector<Flat> stand = side ? std::vector<Flat>{{109, 117}, {198, 169}, {182, 207}, {279, 252}, {236, 271}, {323, 336}, {394, 356}} : std::vector<Flat>{{54, 92}, {126, 114}, {173, 195}, {209, 173}, {245, 264}, {272, 241}, {334, 324}, {385, 372}};
            for (size_t k = 0; k < stand.size(); k++) stick({bx + (k % 2 ? 2.5f : -2.5f), SILL, stand[k][0]}, {bx + (k % 2 ? -2.f : 2.f), BEAM + 2, stand[k][1]});
            // The pillars: the front one goes up through the roof, so does the rear one; both end in a scroll.
            const float px0 = side ? RIGHT - 42 : LEFT - 4, px1 = side ? RIGHT + 4 : LEFT + 42;
            pillar("front pillar", px0, FRONT - 1, px1, FRONT + 38, 3), pillar("rear pillar", px0, BACK - 74, px1, BACK, 5);
            const float cx = (px0 + px1) / 2;
            stub(cx, FRONT + 20), stub(cx, BACK - 36);
            buttress(px0 - 2, px1 + 2);
        }
        // The wall at the back.
        const V3 bm{(LEFT + RIGHT) / 2, 0, BACK - 40};
        white(wall("back wall", cut({LEFT + WALL, foot, RIGHT - WALL, TOP + 6}, {}, 10), [](float x, float y) { return V3{x, y, BACK - 57}; }, {0, 0, -1}, 1.8f), bm);
        white(wall("back wall", cut({LEFT + 38, foot, RIGHT - 38, TOP}, {}, 10), [](float x, float y) { return V3{x, y, BACK - 14}; }, {0, 0, 1}, 1.3f), bm);
        arch();
        beam("front beam", {LEFT + 30, BEAM + 14, FRONT + 20}, {RIGHT - 30, BEAM + 14, FRONT + 20}, {0, 1, 0}, 14, 20);
        for (int side = 0; side < 2; side++) {   // braces behind the arch, from the pillars up to that beam
            const float s = side ? 1.f : -1.f, x = side ? RIGHT - 40 : LEFT + 40;
            beam("front brace", {x, BEAM - 28, FRONT + 24}, {x - s * 42, BEAM + 10, FRONT + 24}, {-s, -1, 0}, 11, 10);
        }
        roof();
        bed();
        r.blocks.push_back({LEFT - 4, FRONT - 52, LEFT + 44, BACK, 0}), r.blocks.push_back({RIGHT - 44, FRONT - 52, RIGHT + 4, BACK, 0}), r.blocks.push_back({LEFT, BACK - 60, RIGHT, BACK, 0});
    }
    // A pillar, a little wider at its foot, its edges rounded.
    void pillar(const std::string& name, float x0, float z0, float x1, float z1, float wider) {
        const V3 mid{(x0 + x1) / 2, 0, (z0 + z1) / 2};
        const std::vector<V3> c = outline({{x0, 0, z0}, {x0, 0, z1}, {x1, 0, z1}, {x1, 0, z0}}, 4, 4);
        constexpr int N = 24;
        std::vector<std::vector<V3>> row;
        for (int j = 0; j <= N; j++) {
            const float t = float(j) / N, y = TOP - 4 + (GROUND - 4 - TOP) * t;
            row.emplace_back();
            for (V3 q : c) { const V3 o = q - V3{mid.x, 0, mid.z}; const float L = std::max(1.f, length(o)); row.back().push_back(q + o * (wider * t * t / L) + V3{0, y, 0}); }
        }
        const int n = int(c.size());
        Patch& p = rings(name, N + 1, n, [&](int j, int i) { return row[size_t(j)][size_t(i % n)]; }, 2.f);
        outwards(p, row), made(p, kLime, true), p.robust = true;
    }
    // What stands out over the roof: a square post whose head curls over to both sides.
    void stub(float x, float z) {
        box("roof post", {x - 16, TOP - 4, z - 13}, {x + 16, 166, z + 13}, 1.6f, kLime, 2.5f, true, false);
        for (size_t i = r.patches.size() - 2; i < r.patches.size(); i++) r.patches[i].robust = true, r.patches[i].one = true;
        for (float s : {-1.f, 1.f}) {   // the curls: a thick leaf that bends out and down
            std::vector<std::vector<V3>> row;
            constexpr int N = 14;
            for (int j = 0; j <= N; j++) {
                const float t = float(j) / N, a = PI * 0.95f * t, thick = 7.5f * (1 - 0.75f * t);
                const V3 c{x, 154 + 13 * std::sin(a), z + s * (11 + 13 * (1 - std::cos(a)))}, o{0, std::sin(a) + 0.001f, -s * std::cos(a)};
                row.push_back({c + o * thick + V3{-15, 0, 0}, c + o * thick + V3{15, 0, 0}, c - o * (thick * 0.55f) + V3{15, 0, 0}, c - o * (thick * 0.55f) + V3{-15, 0, 0}});
            }
            Patch& p = rings("roof post curl", N + 1, 4, [&](int j, int i) { return row[size_t(j)][size_t(i % 4)]; }, 1.6f);
            outwards(p, row), made(p, kLimeWood, true), p.robust = true;
        }
    }
    // Before each front pillar: a low block with a round shoulder.
    void buttress(float x0, float x1) {
        std::vector<V3> side;   // its outline, seen from the right: z and y
        side.push_back({0, GROUND - 8, FRONT + 2}), side.push_back({0, -29, FRONT + 2});
        for (int i = 0; i <= 14; i++) { const float t = PI / 2 * float(i) / 14; side.push_back({0, -66 + 36 * std::cos(t), FRONT - 4 - 36 * std::sin(t)}); }
        for (int i = 1; i <= 5; i++) { const float t = float(i) / 5; side.push_back({0, -66 + (GROUND - 8 + 66) * t, FRONT - 40 - 12 * t * t}); }
        const V3 mid{(x0 + x1) / 2, -90, FRONT - 15};
        const int n = int(side.size());
        for (float x : {x0, x1}) {
            std::vector<V3> c;
            for (V3 q : side) c.push_back({x, q.y, q.z});
            white(flat("buttress side", c, 2), mid);
        }
        std::vector<V3> front(side.begin() + 1, side.end());
        Patch& p = add("buttress", 2);
        float down = 0;
        for (int j = 0; j < n - 1; j++) {
            const V3 q = front[size_t(j)], d = front[size_t(std::min(j + 1, n - 2))] - front[size_t(std::max(j - 1, 0))];
            if (j) down += length(q - front[size_t(j) - 1]);
            for (int i = 0; i < 2; i++) p.v.push_back({{i ? x1 : x0, q.y, q.z}, unit({0, -d.z, d.y}), i ? x1 - x0 : 0, down});
            const uint32_t k = uint32_t(j) * 2;
            if (j) p.tri.insert(p.tri.end(), {k - 2, k - 1, k + 1, k - 2, k + 1, k});
        }
        p.w = x1 - x0, p.h = down;
        white(p, mid);
    }
    // The round arch between the front pillars: a band of plaster, open above to both sides.
    void arch() {
        const float cx = (LEFT + RIGHT) / 2, spring = 8, R = 132, rise_ = 85;
        constexpr int N = 48;
        auto at = [&](int i, float more, float z) {
            const float t = PI * float(i) / N;
            return V3{cx - (R + more) * std::cos(t), spring + (rise_ + more) * std::sin(t), z};
        };
        const float z0 = FRONT + 6, z1 = FRONT + 30, thick = 11;
        for (int f = 0; f < 4; f++) {   // before, behind, under, over
            Patch& p = add("arch", 2);
            float along = 0;
            for (int i = -1; i <= N + 1; i++) {   // (its ends go straight down into the pillars' sides)
                const int k = std::clamp(i, 0, N);
                V3 a = f < 2 ? at(k, 0, f ? z1 : z0) : at(k, f == 2 ? 0 : thick, z0), b = f < 2 ? at(k, thick, f ? z1 : z0) : at(k, f == 2 ? 0 : thick, z1);
                if (i != k) a.y = b.y = GROUND - 6;
                const float t = PI * float(k) / N;
                const V3 out{-std::cos(t), std::sin(t), 0}, n = f == 0 ? V3{0, 0, -1} : f == 1 ? V3{0, 0, 1} : f == 2 ? out * -1.f : out;
                if (i >= 0) along += length(a - p.v[p.v.size() - 2].p);
                p.v.push_back({a, n, along, 0}), p.v.push_back({b, n, along, length(b - a)});
                const uint32_t v = uint32_t(p.v.size());
                if (i >= 0) p.tri.insert(p.tri.end(), {v - 4, v - 3, v - 1, v - 4, v - 1, v - 2});
            }
            p.w = along, p.h = f < 2 ? thick : z1 - z0;
            p.solid = true, made(p, kLimeWood, true), p.robust = true;
        }
    }
    // Thatch: a thick hide, a little higher in the middle, that sticks out all round.
    void roof() {
        const float x0 = LEFT - 29, x1 = RIGHT + 24, z0 = FRONT - 31, z1 = BACK + 15, cx = (x0 + x1) / 2, half = (x1 - x0) / 2;
        auto rough = [](float x, float z) { return 1.6f * std::sin(x * 0.07f + z * 0.03f) * std::sin(z * 0.061f + 1) + 1.1f * std::sin(x * 0.17f + 2 * std::sin(z * 0.08f)); };
        auto over = [&](float x, float z) { const float a = (x - cx) / half; return 117 + 13 * (1 - a * a) + rough(x, z); };
        const float CELL = 7;
        const int nx = int((x1 - x0) / CELL), nz = int((z1 - z0) / CELL);
        auto thatch = [&](Patch& p) { p.solid = true, p.relief = 2.5f, made(p, kStraw, true, false), p.robust = true; };
        for (int face = 0; face < 2; face++) {   // its top, and what one sees of it from inside
            Patch& p = add(face ? "thatch under" : "thatch", face ? 1.2f : 1.3f);
            for (int j = 0; j <= nz; j++)
                for (int i = 0; i <= nx; i++) {
                    const float x = x0 + (x1 - x0) * float(i) / float(nx), z = z0 + (z1 - z0) * float(j) / float(nz);
                    const bool rim = !i || !j || i == nx || j == nz;
                    // Underneath it hangs lower over the front pillars than at its edge.
                    const float hang = z < FRONT + 40 ? 11 * std::clamp((z - z0) / 26, 0.f, 1.f) * std::clamp((FRONT + 38 - z) / 24, 0.f, 1.f) : 0;
                    const float y = face ? 107 - hang * std::clamp((half - std::fabs(x - cx)) / 24, 0.f, 1.f) * (std::fabs(x - cx) > 176 ? 0.f : std::clamp((std::fabs(x - cx) - 128) / 14, 0.25f, 1.f)) + 0.8f * rough(z, x) * (rim ? 0.f : 1.f) + 4 * (1 - (x - cx) * (x - cx) / half / half) : over(x, z) - (rim ? 3.f : 0.f);
                    p.v.push_back({{x, y, z}, {0, face ? -1.f : 1.f, 0}, x - x0, z - z0});
                    if (i && j) { const uint32_t k = uint32_t(j * (nx + 1) + i), w = uint32_t(nx) + 1; p.tri.insert(p.tri.end(), {k - w - 1, k - w, k, k - w - 1, k, k - 1}); }
                }
            const uint32_t w = uint32_t(nx) + 1;
            for (uint32_t j = 0; j <= uint32_t(nz); j++)
                for (uint32_t i = 0; i < w; i++) {
                    const uint32_t k = j * w + i;
                    V3 n = unit(cross(p.v[j < uint32_t(nz) ? k + w : k].p - p.v[j ? k - w : k].p, p.v[i + 1 < w ? k + 1 : k].p - p.v[i ? k - 1 : k].p));
                    p.v[k].n = (n.y < 0) != (face > 0) ? n * -1 : n;
                }
            p.w = x1 - x0, p.h = z1 - z0, thatch(p);
        }
        // The rim: straw ends, from the under side's edge up to the top's.
        const Flat c[5] = {{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}, {x0, z0}};
        for (int s = 0; s < 4; s++) {
            const float L = std::hypot(c[s + 1][0] - c[s][0], c[s + 1][1] - c[s][1]);
            const int n = int(L / 5);
            const V3 d = unit({c[s + 1][0] - c[s][0], 0, c[s + 1][1] - c[s][1]}), out{d.z, 0, -d.x};
            Patch& p = add("thatch rim", 2);
            for (int i = 0; i <= n; i++) {
                const V3 q = V3{c[s][0], 0, c[s][1]} + d * (L * float(i) / float(n));
                const float a = (q.x - cx) / half, lo = 107 + 4 * (1 - a * a), hi = over(q.x, q.z) - 3;
                for (int j = 0; j <= 4; j++) {
                    const float t = float(j) / 4, bulge = 5 * std::sin(PI * t) + (j && j < 4 ? 1.3f * std::sin(float(i) * 1.9f + float(j) * 2.3f) : 0);
                    p.v.push_back({{q.x + out.x * bulge, hi + (lo - hi) * t, q.z + out.z * bulge}, unit(out + V3{0, 0.8f * std::cos(PI * t), 0}), L * float(i) / float(n), 18 * t});
                    const uint32_t k = uint32_t(p.v.size()) - 1;
                    if (i && j) p.tri.insert(p.tri.end(), {k - 6, k - 1, k, k - 6, k, k - 5});
                }
            }
            p.w = L, p.h = 18, thatch(p);
        }
    }
    static float bedAt(float x, float z) {
        const float in = std::min({x - BED0[0], BED1[0] - x + 0.f, (z - BED0[1]) * 0.9f});
        const float e = std::clamp(in / 26, 0.f, 1.f);
        return GROUND + 1 + 16 * std::sqrt(e * (2 - e)) + (1.3f * std::sin(x * 0.05f + 1) * std::sin(z * 0.043f) + 0.7f * std::sin(x * 0.19f + z * 0.13f)) * e;
    }
    void bed() {
        const int nx = 58, nz = 80;
        Patch& p = add("straw", 2);
        for (int j = 0; j <= nz; j++)
            for (int i = 0; i <= nx; i++) {
                const float x = BED0[0] + (BED1[0] - BED0[0]) * float(i) / nx, z = BED0[1] + (BED1[1] - BED0[1]) * std::pow(float(j) / nz, 1.15f);
                const float e = 1.5f;
                p.v.push_back({{x, bedAt(x, z), z}, unit({bedAt(x - e, z) - bedAt(x + e, z), 2 * e, bedAt(x, z - e) - bedAt(x, z + e)}), x - BED0[0], z - BED0[1]});
                if (i && j) { const uint32_t k = uint32_t(j * (nx + 1) + i), w = nx + 1; p.tri.insert(p.tri.end(), {k - w - 1, k - w, k, k - w - 1, k, k - 1}); }
            }
        p.w = BED1[0] - BED0[0], p.h = BED1[1] - BED0[1], p.robust = true, p.relief = 2, made(p, kStraw, true, false);
    }

    // The bench: a thick board on two legs, cut out below, and a bar between them.
    void bench() {
        dice = 17;
        const V3 a{54, 0, -68}, b{118, 0, -254}, d = unit(b - a), s{d.z, 0, -d.x};
        const float g = ground(86, -160);
        shade = 1;
        for (float o : {-10.6f, 10.6f}) bar(of(plank, "bench seat", kBark), V3{a.x, g + 44, a.z} + s * o, V3{b.x, g + 44, b.z} + s * o, s, 20.8f, 7, 0.004f, 0.2f);
        for (float t : {0.13f, 0.87f}) {
            const V3 q = mix(a, b, t);
            for (float o : {-1.f, 1.f}) shade = 0.9f, bar(of(plank, "bench leg", kBark), V3{q.x, g - 6, q.z} + s * (o * 13.5f), V3{q.x, g + 41, q.z} + s * (o * 9.6f), s, 15, 8, 0.004f, 0.2f);
        }
        shade = 0.85f;
        bar(of(plank, "bench rail", kBark), V3{0, g + 21, 0} + mix(a, b, 0.09f), V3{0, g + 21, 0} + mix(a, b, 0.91f), {0, 1, 0}, 11, 6, 0.004f, 0.2f);
        line(a.x, a.z, b.x, b.z, 24);
    }
    // Round stones about where a fire was.
    void stones() {
        dice = 23;
        for (int i = 0; i < 9; i++) {
            const float t = 2 * PI * (float(i) + roll(-0.12f, 0.12f)) / 9, x = -52 + std::sin(t) * 52, z = -178 + std::cos(t) * 52, R = roll(17, 23), flat_ = roll(0.62f, 0.78f), turn = roll(0, 6), w1 = roll(0, 6), w2 = roll(0, 6);
            const float g = ground(x, z);
            constexpr int N = 40, M = 24;
            shade = roll(0.9f, 1.1f);
            Patch& p = of(rock, "stone", kBark);
            const Patch& q = r.patches[size_t(p.like)];
            const uint32_t base = uint32_t(p.v.size());
            for (int j = 0; j <= M; j++)
                for (int k = 0; k <= N; k++) {
                    auto at = [&](int jj, int kk) {
                        const float e = PI * float(jj) / M, a = 2 * PI * float(kk) / N;
                        const V3 n{std::sin(e) * std::sin(a), std::cos(e), std::sin(e) * std::cos(a)};
                        const float b = R * (1 + 0.10f * std::sin(n.x * 2.6f + w1) * std::cos(n.z * 2.2f + w2) + 0.05f * std::sin(n.y * 5 + n.x * 4 + w2) + 0.02f * std::sin(n.z * 11 + w1));
                        const V3 o{n.x * b * 1.12f, n.y * b * flat_, n.z * b * 0.92f};
                        return V3{x + o.x * std::cos(turn) + o.z * std::sin(turn), g + R * flat_ * 0.62f + o.y, z - o.x * std::sin(turn) + o.z * std::cos(turn)};
                    };
                    const V3 c{x, g + R * flat_ * 0.62f, z}, me = at(j, k);
                    V3 n = unit(cross(at(std::min(j + 1, M), k) - at(std::max(j - 1, 0), k), at(j, k + 1) - at(j, k - 1)));
                    if (!j || j == M) n = {0, j ? -1.f : 1.f, 0};
                    if (dot(n, me - c) < 0) n = n * -1;
                    p.v.push_back({me, n, fold((me.x - x) * 1.f + 40, q.w), fold((me.z - z) + (me.y - g) * 0.8f + 40, q.h), 0, shade * (0.6f + 0.4f * std::clamp((me.y - g) / (R * 0.7f), 0.f, 1.f))});
                    if (j && k) { const uint32_t v = base + uint32_t(j * (N + 1) + k), w = N + 1; p.tri.insert(p.tri.end(), {v - w - 1, v - w, v, v - w - 1, v, v - 1}); }
                }
            r.blocks.push_back({x, z, 0, 0, R});
        }
    }
    // The bone: a shaft that swells to both ends, with two knobs at each.
    void bone(V3 a, V3 b, int from) {
        shade = 1;
        Patch& p = of(from, "bone", kBark);
        const V3 d = unit(b - a), up{0, 1, 0}, s = unit(cross(up, d));
        const float L = length(b - a);
        const Patch& q = r.patches[size_t(p.like)];
        // Round balls and a waist, one skin: how far out it is, along and about its middle line.
        constexpr int N = 120, M = 40;
        auto out = [&](float t, float g) {   // g: 0 up, a quarter: along s
            const float x = t * L, e = std::min(x, L - x), c = std::sin(g), h = std::cos(g);
            const float shaft = 3.5f + 2.2f * std::exp(-e / 11);
            float R = shaft;
            for (float k : {-1.f, 1.f}) {   // a knob to each side
                const float R0 = k > 0 ? 6.4f : 5.8f, along = e - R0, side = 5.0f * k * c;
                const float rest = R0 * R0 - along * along - (5.0f * h) * (5.0f * h);
                if (rest > 0 && side + std::sqrt(rest) > 0) { const float w = side + std::sqrt(rest); R = R + std::log1p(std::exp((w - R) * 1.4f)) / 1.4f; }
            }
            return std::min(e < 0.01f ? 0.f : 1e9f, R * std::min(1.f, std::sqrt(e / 2.4f)));
        };
        auto at = [&](int j, int k) {
            const float t = 0.5f - 0.5f * std::cos(PI * float(j) / N), g = 2 * PI * float(k) / M, R = out(t, g);
            return a + d * (t * L) + (up * (std::cos(g) * 0.86f) + s * std::sin(g)) * R + up * (1.6f * std::sin(PI * t));
        };
        for (int j = 0; j <= N; j++)
            for (int k = 0; k <= M; k++) {
                const V3 me = at(j, k), axis = a + d * dot(me - a, d);
                V3 n = unit(cross(at(std::min(j + 1, N), k) - at(std::max(j - 1, 0), k), at(j, k + 1) - at(j, k - 1)));
                if (!j || j == N) n = d * (j ? 1.f : -1.f);
                else if (dot(n, me - axis) < 0) n = n * -1;
                p.v.push_back({me, n, fold(L * float(j) / N * 0.9f, q.w), fold(float(k) / M * 2 * q.h, q.h), 0, 0.95f});
                if (j && k) { const uint32_t v = uint32_t(j * (M + 1) + k), w = M + 1; p.tri.insert(p.tri.end(), {v - w - 1, v - w, v, v - w - 1, v, v - 1}); }
            }
    }
};
}  // namespace

Room pasture() {
    Pasture m;
    Room& r = m.r;
    m.lay = {GROUND, {-170, 200, 260, 330}, {}};
    m.lay.mounds = {{-1050, -550, 235, 215, 84, 0.3f}, {2250, -380, 420, 330, 95, 0}};
    m.west = -3600, m.east = 2900, m.south = -4800, m.north = 2600, m.middle = MIDDLE, m.size = SIZE;
    r.x0 = -1520, r.x1 = 1250, r.z0 = -2060, r.z1 = 670, r.floor = GROUND;
    r.lens = {236.73f, 277.43f, 159.4f, 100.04f, 0};
    r.outdoors = true, r.eye = -GROUND, r.high = 640, r.flat = m.lay.house;
    r.ground = [lay = m.lay](float x, float z) { return x > BED0[0] && x < BED1[0] && z > BED0[1] && z < BED1[1] ? std::max(lay.at(x, z), Pasture::bedAt(x, z)) : lay.at(x, z); };
    r.mountains = mountains, r.skyline = skyline;
    r.grows = [](float x, float z) { return !(x > LEFT - 12 && x < RIGHT + 12 && z > FRONT + 4 && z < BACK + 8); };
    r.uses = [](V3 at, int facing) { return at.x == 795 && at.z == -1754 && !facing ? 0 : 1; };   // (that view is damaged)
    r.start = {-1230, 0, -1800}, r.startYaw = 52, r.startPitch = 0;
    r.doors = {{-1520, -2060, -1410, -1580, {-1, 0, 0}, "kennel", -3345, 3130, 270}};
    r.round = {{-1230, 0, -1800}, {-700, 0, -1500}, {-190, 0, -833}, {-190, 0, -300}, {-190, 0, -60}, {-190, 0, 200}, {-190, 0, -60}, {-300, 0, -330}, {-480, 0, 100}, {-420, 0, 580}, {100, 0, 570}, {300, 0, 200}, {500, 0, -300},
               {800, 0, -833}, {900, 0, -1500}, {0, 0, -1800}, {-700, 0, -1500}, {-1200, 0, -900}};

    m.bark = m.piece("bark", 150, {132, 122, 132, 196, 156, 196, 151, 122}, 118, 36, 3.2f);
    m.fine = m.piece("fine bark", 150, {63, 104, 63, 198, 76, 198, 76, 104}, 118, 18, 3.2f);
    m.plank = m.piece("board", 151, {4, 143.5f, 250, 142.5f, 250, 154.5f, 4, 156}, 280, 14, 2.6f);
    m.blade = m.piece("blade", 100, {118, 168, 200, 158, 200, 172, 135, 184}, 130, 26, 2);
    m.rock = m.piece("stone skin", 82, {181, 143.5f, 189, 143, 190, 146.5f, 182, 147}, 60, 26, 2);
    const int pale = m.piece("bone", 42, {140, 143.2f, 157, 141.8f, 157, 144, 140, 145}, 46, 6, 5);
    r.patches[size_t(pale)].object = 20;

    m.land();
    m.fence();
    m.shelter();
    m.bench();
    m.stones();
    m.line(-1190, -480, -930, -600, 105);
    m.line(-1385, -1565, -1520, -1565, 17), m.line(-1315, -2073, -1520, -2073, 17);   // beside the way out

    // Trees: where they stand, how thick, how high.
    const float trees[][4] = {{180, -227, 27, 640}, {-1375, -1220, 27, 540}, {-1395, -2050, 30, 600}, {1361, -449, 22, 575}, {1159, -1997, 24, 560}, {-1729, -359, 21, 560}, {-723, 391, 20, 570}, {-338, 1185, 21, 560}, {660, 870, 20, 560},
                              {1978, -2166, 19, 520}, {-1720, -3100, 18, 480}, {-2551, -2496, 20, 520}, {-2900, -2330, 21, 520}, {-2250, -2900, 18, 480}, {-2700, -2900, 18, 480}};
    uint32_t n = 411;
    for (const auto& t : trees) m.tree(t[0], t[1], t[2], t[3] / 1.18f, n++);
    for (const auto& t : {std::array<float, 3>{377, -823, 0.42f}, {725, -1313, 0.40f}, {-118, -1404, 0.42f}, {-262, -1252, 0.42f}, {-752, -1220, 0.38f}, {-15, -560, 0.40f}, {1063, -1702, 0.40f}, {-185, -1465, 0.34f}, {-700, -1146, 0.34f}, {-417, -1779, 0.40f},
                          {-15, -915, 0.34f}, {-225, -1076, 0.36f}, {-1628, -2155, 0.42f}, {-1898, -1942, 0.40f}, {-1941, -1359, 0.40f}, {-900, -2200, 0.40f}, {-375, -150, 0.26f}, {1500, -1100, 0.4f}, {300, -2300, 0.4f}})
        m.agave(t[0], t[1], t[2], n++);
    m.bamboo(-392, -96, 235, 5);
    m.bamboo(1386, -1530, 330, 6), m.bamboo(-2150, -1250, 330, 7);

    m.bone({-256, Pasture::bedAt(-256, 258) + 5.5f, 258}, {-185, Pasture::bedAt(-185, 284) + 5.5f, 284}, pale);
    r.things = {{20, "bone", {-220, GROUND + 22, 271}}};
    return std::move(m.r);
}
