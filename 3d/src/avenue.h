// The land of the standing stones: the paved way through the mist between two rows of them, the round places, the hill with its circle and
// the mounds with their doors. Both places on it are built from this: the way (stones.cpp), and the circle up on the hill (circle.cpp).
// Where things are: x and z as the game counts there, y from the eye of one who stands on the way.
#pragma once
#include "outdoor.h"

inline constexpr float GROUND = -84.7f, SIZE = 0.62f;
inline constexpr float ROUND = 580, WEST_X = -150, EAST_X = 3840, MID_Z = -3685;    // the round places
inline constexpr float WAY0 = -3885, WAY1 = -3487;                                  // the paved way's edges

// Stones as high as a man's eyes and higher: x, z, how high over the ground, how wide.
inline constexpr float STONES[][4] = {
    // north of the way, and south of it
    {454, -3371, 85, 90}, {639, -3375, 85, 74}, {830, -3372, 85, 98}, {1021, -3407, 85, 80}, {1228, -3383, 102, 96}, {1422, -3379, 112, 96}, {1623, -3389, 85, 94}, {1823, -3380, 101, 94},
    {2023, -3388, 80, 90}, {2218, -3384, 97, 83}, {2416, -3389, 116, 91}, {2600, -3381, 85, 86}, {2781, -3388, 105, 72}, {2998, -3370, 96, 96}, {3225, -3377, 85, 92}, {3319, -3231, 85, 90},
    {457, -4011, 85, 94}, {630, -3995, 85, 74}, {831, -3985, 85, 83}, {1022, -3985, 85, 68}, {1225, -4001, 85, 71}, {1427, -3995, 85, 90}, {1625, -3985, 96, 95}, {1823, -3988, 85, 71},
    {2022, -3998, 101, 88}, {2217, -3984, 85, 70}, {2413, -3985, 85, 88}, {2602, -3999, 85, 86}, {2784, -3998, 115, 88}, {3015, -3986, 85, 80}, {3246, -4018, 85, 94}, {3321, -4144, 85, 90},
    // round the western place
    {-365, -3019, 90, 90}, {-585, -2974, 85, 86}, {-708, -3253, 85, 76}, {-778, -3372, 85, 74}, {-771, -3948, 85, 84}, {-742, -4063, 85, 76}, {-648, -4164, 85, 88}, {-553, -4244, 85, 78}, {-446, -4313, 85, 80},
    {-323, -4363, 85, 88}, {-199, -4377, 85, 78}, {-69, -4357, 85, 92}, {59, -4341, 85, 86}, {173, -4282, 85, 90}, {280, -4203, 85, 92}, {368, -4111, 85, 84},
    {45, -3036, 88, 90}, {240, -2954, 85, 84}, {290, -3164, 85, 92}, {376, -3260, 85, 82},
    {-604, -3151, 85, 96}, {-494, -3076, 85, 84}, {168, -3088, 85, 84}, {-752, -2936, 85, 74}, {402, -2940, 85, 76},
    // about the mounds
    {-1400, -1725, 85, 80}, {-1303, -1838, 85, 80}, {-1341, -1978, 85, 94}, {-1373, -2123, 85, 80}, {-1416, -2298, 85, 90}, {-1398, -2465, 85, 65}, {-1312, -2589, 85, 88}, {-1214, -2665, 85, 89}, {-1058, -2736, 85, 72}, {-921, -2829, 85, 88},
    {-405, -2093, 90, 92}, {89, -2087, 90, 88}, {898, -1640, 85, 80}, {1010, -1725, 85, 80}, {977, -1977, 85, 87}, {995, -2123, 85, 66}, {1036, -2297, 85, 86}, {1036, -2468, 85, 67}, {939, -2584, 85, 87}, {843, -2662, 85, 86}, {692, -2748, 85, 68}, {552, -2804, 85, 86},
    // on along the way to the west
    {-978, -3379, 96, 97}, {-1202, -3388, 108, 85}, {-1391, -3386, 84, 94}, {-1579, -3386, 116, 88}, {-1774, -3381, 99, 93}, {-1962, -3391, 80, 90}, {-2174, -3389, 97, 93}, {-2365, -3383, 85, 93}, {-2559, -3392, 110, 96}, {-2773, -3390, 103, 88},
    {-986, -3985, 86, 91}, {-1197, -3991, 117, 83}, {-1391, -3993, 84, 93}, {-1579, -3991, 86, 97}, {-1774, -3995, 86, 83}, {-1964, -3996, 101, 87}, {-2164, -3992, 84, 76}, {-2363, -3985, 94, 96}, {-2562, -3991, 85, 97}, {-2760, -3995, 84, 95}, {-2962, -3991, 85, 78}, {-3159, -3990, 86, 94}, {-3352, -3982, 86, 78}};

// Rocks far off, as they stand before the sky: how high, at even steps across.
inline constexpr float NORTH_EAST[] = {0, 290, 345, 400, 430, 460, 470, 475, 490, 540, 470, 600, 740, 750, 845, 860, 800, 650, 590, 725, 745, 690, 500, 460, 0};
inline constexpr float SOUTH_EAST[] = {0, 170, 390, 560, 650, 685, 680, 650, 540, 430, 515, 620, 595, 430, 385, 365, 390, 440, 360, 280, 170, 0};
inline constexpr float EAST_LEFT[] = {0, 430, 440, 450, 470, 490, 505, 520, 400, 0}, EAST_RIGHT[] = {0, 500, 520, 505, 495, 480, 470, 500, 510, 505, 490, 0};
inline constexpr float FAR_SOUTH[] = {0, 150, 210, 270, 215, 260, 190, 230, 120, 0};

// The hills: where, how wide each way, how high, how steep they rise at their edge.
struct Hill { float x, z, rx, rz, high, steep; };
inline constexpr Hill HILLS[] = {{-838, -1690, 300, 320, 178, 2.2f}, {-968, -1925, 180, 158, 98, 8}, {500, -1690, 300, 320, 178, 2.2f}, {606, -1925, 180, 158, 98, 8}};
// That of the circle: its middle, and how high the views from up there are over those from the way.
inline constexpr float CIRCLE_X = -138, CIRCLE_Z = -808, UP = 150;
inline float wave(float x, float z) { return 3.5f * std::sin(x * 0.041f + std::sin(z * 0.023f)) * std::sin(z * 0.037f) + 2 * std::sin(x * 0.093f + z * 0.071f); }
inline float mound(float x, float z) {
    float sum = 0;
    for (const Hill& h : HILLS) {
        const float a = (x - h.x) / h.rx, b = (z - h.z) / h.rz, t = 1 - std::sqrt(a * a + b * b);
        if (t > 0) sum += std::pow(h.high * (1 - std::pow(1 - t, h.steep)), 5.f);
    }
    // Two broad ones in one, highest in the circle's middle.
    float t = 0;
    for (const auto& h : {std::array<float, 4>{-195, -1150, 800, 915}, {-138, -770, 1090, 1100}}) {
        const float a = (x - h[0]) / h[2], b = (z - h[1]) / h[3];
        t = std::max(t, 1 - std::pow(a * a * a * a + b * b * b * b, 0.25f));
    }
    if (t > 0) {
        const float r = std::clamp((std::hypot(x - CIRCLE_X, z - CIRCLE_Z) - 470) / 370, 0.f, 1.f);
        sum += std::pow((UP - 34 * r * r * (3 - 2 * r)) * (1 - std::pow(1 - t, 7.f)), 5.f);
    }
    if (sum <= 0) return 0;
    const float up = std::pow(sum, 0.2f);
    return up + std::min(1.f, up / 40) * wave(x, z);
}
// The doors under the skulls.
inline constexpr float DOOR_WIDE = 66, DOOR_Z = -2012, DOOR_BACK = -1840, DOOR_TOP = -2;
inline constexpr float DOORS[2] = {-968, 606};

// Beyond the western round: the crossing, the three gates that stand north of it (z, and the x of their two stones), and the way through them,
// that ends in loose stones.
inline constexpr float CROSS_X = -3200, CROSS = 500, GATE_WAY0 = -3360, GATE_WAY1 = -2956;
inline constexpr float GATES[3][3] = {{-2765, -3487, -2886}, {-2019, -3488, -2892}, {-1188, -3467, -2914}};
inline float loose(float x) {   // how far its end is from -1600 there
    constexpr Flat END[] = {{-3360, -95}, {-3250, -115}, {-3244, -72}, {-3177, -70}, {-3168, -14}, {-3129, -150}, {-3052, -146}, {-3069, 75}, {-3000, 1}, {-2956, 30}};
    for (size_t i = 1; i < sizeof END / sizeof *END; i++) if (x < END[i][0] || i + 1 == sizeof END / sizeof *END) return END[i - 1][1] + (END[i][1] - END[i - 1][1]) * std::clamp((x - END[i - 1][0]) / (END[i][0] - END[i - 1][0]), 0.f, 1.f);
    return 0;
}

inline bool paved(float x, float z) {
    if ((z > MID_Z && std::hypot(x - CROSS_X, z - MID_Z) < CROSS) || (x > GATE_WAY0 && x < GATE_WAY1 && z > MID_Z && z < -1250)) return true;
    if (x > -3870 && z > WAY0 && z < WAY1) return true;
    for (float c : {WEST_X, EAST_X}) if ((x - c) * (x - c) + (z - MID_Z) * (z - MID_Z) < ROUND * ROUND) return true;
    return x > -278 && x < -28 && z > MID_Z && z < -2470;
}

// The circle: its tall stones, by their tops over the eye there, how wide, and how blunt; between each two stands a dolmen, but for the way in.
struct Tall { float x, z, top, wide, point; };
inline constexpr Tall TALL[] = {{-373, -29, 181, 128, 0.8f}, {-63, 27, 181, 100, 1.1f}, {238, -61, 181, 120, 0.9f}, {482, -266, 179, 112, 1}, {635, -540, 177, 102, 1}, {691, -865, 181, 94, 1.1f}, {605, -1181, 179, 106, 0.8f},
                                {399, -1441, 180, 104, 0.7f}, {101, -1594, 200, 142, 0.6f}, {-425, -1568, 205, 158, 0.5f}, {-741, -1391, 185, 106, 0.8f}, {-915, -1113, 183, 108, 0.7f}, {-968, -783, 183, 116, 0.7f}, {-883, -455, 181, 126, 0.7f}, {-673, -183, 182, 124, 0.7f}};
inline constexpr int WAY_IN = 8;
// How far each dolmen stands on from the middle between its stones, and how far in from there.
inline constexpr float DOLMENS[][2] = {{-7, 3}, {-15, -18}, {-2, 41}, {-6, 16}, {-4, 10}, {3, 23}, {-2, 3}, {-10, -10}, {0, 0}, {-7, -7}, {-14, 38}, {-13, 11}, {-16, -10}, {-26, -8}, {-16, -3}};

struct Stones : Outdoor {
    static Patch& rocky(Patch& p) { return p.solid = true, made(p, kMenhir, true, false); }

    // A stone of its own, painted from the views: rows of it by how wide it is at each height (shares of `wide`), its foot a little in the ground.
    void stone(const std::string& name, float x, float z, float foot, float high, float wide, float deep, const std::vector<Flat>& prof, float turn, float lean, float uneven, float detail) {
        constexpr int N = 56;
        const int M = std::clamp(int(high / 2.6f), 30, 90);
        const float S = std::sin(turn), C = std::cos(turn), w1 = x * 0.37f, w2 = z * 0.29f;
        auto at = [&](int j, int i) {
            const float t = 1 - std::pow(float(j) / float(M), 1.7f), a = 2 * PI * float(i % N) / N;    // 1 at the top, where the rows are closer
            size_t k = 0;
            while (k + 2 < prof.size() && t > prof[k + 1][0]) k++;
            const Flat &p = prof[k ? k - 1 : 0], &q = prof[k], &e = prof[k + 1], &f = prof[std::min(k + 2, prof.size() - 1)];
            const float s = std::clamp((t - q[0]) / (e[0] - q[0]), 0.f, 1.f), m0 = (e[1] - p[1]) / 2, m1 = (f[1] - q[1]) / 2;
            float r_ = q[1] + s * (m0 + s * (3 * (e[1] - q[1]) - 2 * m0 - m1 + s * (m0 + m1 - 2 * (e[1] - q[1]))));
            if (k + 2 == prof.size()) r_ = q[1] * std::sqrt(std::max(0.f, 1 - s * s));                // (round at its top)
            // Rather with flat faces than round, and weathered.
            const float flat_ = 1 + 0.045f * std::cos(5 * a + w1 + t * 1.3f) + 0.02f * std::cos(3 * a + w2);
            const float bumps = 1 + uneven * (0.03f * std::sin(a * 3 - t * 9 + w2) + 0.018f * std::sin(a * 7 + 5 * std::sin(t * 11 + w1)) + 0.012f * std::sin(a * 13 + t * 37 + w2) + 0.008f * std::sin(t * 61 + a * 5));
            const float u = std::sin(a) * wide / 2 * r_ * flat_ * bumps + lean * wide * t * t, v = std::cos(a) * deep / 2 * r_ * flat_ * bumps;
            return V3{x + u * C + v * S, foot + high * t, z - u * S + v * C};
        };
        std::vector<std::vector<V3>> row(size_t(M) + 1);
        for (int j = 0; j <= M; j++) for (int i = 0; i < N; i++) row[size_t(j)].push_back(at(j, i));
        Patch& p = rings(name, M + 1, N, at, detail);
        float s = 0;
        for (const Vertex& v : p.v) s += v.n.x * (v.p.x - x) + v.n.z * (v.p.z - z);
        if (s < 0) for (Vertex& v : p.v) v.n = v.n * -1;
        for (int i = 0; i <= N; i++) p.v[size_t(i)].n = {0, 1, 0};
        rocky(p);
    }
    void standing(float x, float z, float high, float wide) {
        // They are of two kinds: broad ones that come to a point, and upright ones, round like eggs.
        const float k = std::clamp((wide - 68) / 26, 0.f, 1.f), max = std::max(1.f, 1.03f - 0.03f * k);
        auto between = [&](float a, float b) { return (a + (b - a) * k) / max; };
        const std::vector<Flat> prof = {{0, between(0.88f, 1.f)}, {0.17f, between(0.97f, 1.01f)}, {0.40f, between(1.02f, 0.94f)}, {0.62f, between(0.88f, 0.68f)}, {0.84f, between(0.64f, 0.42f)}, {1, 0}};
        // Its flat side to the nearest way, from where the views are.
        float turn = x * 0.7f + z * 0.31f;
        turn = 0.35f * std::sin(turn);
        const float g = ground(x, z) + mound(x, z) - 7;
        stone("stone", x, z, g, high + 7, wide, wide * 0.88f, prof, turn, 0.03f * std::sin(x + z), 1, 1.35f);
        r.blocks.push_back({x, z, 0, 0, wide * 0.44f});
    }
    // Stones on the hill, and the great ones.
    void menhir(const std::string& name, float x, float z, float foot, float top, float wide, float deep, float turn, float point, float detail, float lean = 0, float foot_ = 0.94f) {
        const std::vector<Flat> prof = {{0, foot_}, {0.12f, foot_ + (1 - foot_) * 0.6f}, {0.35f, 0.99f}, {0.58f, 0.92f}, {0.78f, 0.80f - 0.12f * point}, {0.92f, 0.58f - 0.26f * point}, {1, 0}};
        stone(name, x, z, foot, top - foot, wide, deep, prof, turn, lean, 0.8f, detail);
        r.blocks.push_back({x, z, 0, 0, wide * 0.46f});
    }
    // Those of the circle: smooth, like a bullet.
    void tall(const Tall& u) {
        const float foot = GROUND + mound(u.x, u.z) - 14, b = 1 - u.point;
        stone("hill stone", u.x, u.z, foot, UP + u.top - foot, u.wide * 0.96f, u.wide * 1.1f, {{0, 0.94f}, {0.15f, 0.99f}, {0.35f, 1}, {0.55f, 0.93f}, {0.72f, 0.77f + 0.12f * b}, {0.86f, 0.54f + 0.18f * b}, {0.95f, 0.31f + 0.2f * b}, {1, 0}}, std::atan2(CIRCLE_X - u.x, CIRCLE_Z - u.z), 0.01f * std::sin(u.x), 0.7f, 1.3f);
        r.blocks.push_back({u.x, u.z, 0, 0, u.wide * 0.46f});
    }
    // One of the three great gates in the west: two worn blocks, as high as three men, with a third over them, blunt at its western end.
    void gate(const float (&g)[3]) {
        const float z = g[0];
        constexpr int N = 64, M = 64;
        auto round_ = [](float a, float b, float t, float p) { const float c = std::cos(t), s = std::sin(t), k = std::pow(std::pow(std::fabs(c), p) + std::pow(std::fabs(s), p), -1 / p); return Flat{a * c * k, b * s * k}; };
        for (int e = 0; e < 2; e++) {
            const float x = g[1 + e], own = x * 0.37f + z * 0.21f, wide = e ? 74 : 76, deep = e ? 68 : 72, turn = 0.16f;
            Patch& p = rings("gate leg", M + 1, N, [&](int j, int i) {
                const float t = 1 - float(j) / M, a = 2 * PI * float(i % N) / N;
                const float w = t < 0.2f ? 0.95f + 0.05f * std::sin(t / 0.2f * PI / 2) : t < 0.45f ? 1 - 0.03f * (t - 0.2f) / 0.25f : 0.97f - 0.17f * std::pow((t - 0.45f) / 0.55f, 1.2f);
                const float bumps = 1 + 0.020f * std::sin(a * 3 - t * 7 + own) + 0.014f * std::sin(a * 5 + 4 * std::sin(t * 9 + own)) + 0.010f * std::sin(a * 11 + t * 31 + own) + 0.007f * std::sin(t * 53 + a * 4);
                const Flat q = round_(wide * w * bumps, deep * w * bumps, a, 5);
                return V3{x + q[0] * std::cos(turn) + q[1] * std::sin(turn), GROUND - 10 + (256 - GROUND + 10) * t, z - q[0] * std::sin(turn) + q[1] * std::cos(turn)};
            }, 0.8f);
            outwards(p, [&](V3 v) { return V3{v.x - x, 0, v.z - z}; });
            rocky(p);
            r.blocks.push_back({x, z, 0, 0, 70});
        }
        // What lies on them: its edges along, seen from above, and how high it is in its middle and at its ends.
        const float x0 = g[1] - 124, x1 = g[2] + 196;
        constexpr int L = 90;
        Patch& p = rings("gate stone", L + 1, N, [&](int j, int i) {
            const float t = float(j) / L, x = x0 + (x1 - x0) * t, end = std::min(t, 1 - t) * (x1 - x0), in = end < 16 ? 16 - std::sqrt(std::max(0.f, 256 - (16 - end) * (16 - end))) : 0;
            const float u = std::min(1.f, (x - x0) / 190), deep = 52 + 66 * u * (2 - u), mid = z + 14 - 14 * u;
            const float a = 2 * PI * float(i % N) / N;
            const Flat q = round_(deep - in, 1, a, 6);
            const float under = 250 + 34 * std::pow(std::max(0.f, 1 - end / 95), 1.6f), top = 343 + 27 * std::sin(PI * std::pow(t, 0.9f)) + 2.6f * std::sin(t * 21 + z) + 1.9f * std::sin(t * 43 + q[0] * 0.05f) - in * 0.8f;
            const float lump = 1 + 0.018f * std::sin(t * 17 + q[1] * 2 + z) + 0.010f * std::sin(t * 39 + a * 3);
            return V3{x, (under + top) / 2 + q[1] * (top - under) / 2, mid + q[0] * lump};
        }, 0.8f);
        outwards(p, [&](V3 v) { return V3{0, v.y - 305, (v.z - z) * 0.5f}; });
        for (int e = 0; e < 2; e++) {
            std::vector<V3> c;
            const size_t at = r.patches.size() - 1;
            for (int i = 0; i < N; i++) c.push_back(r.patches[at].v[size_t(e ? L * (N + 1) : 0) + size_t(i)].p);
            if (e) std::reverse(c.begin(), c.end());
            Patch& f = flat("gate stone end", c, 0.8f);
            for (Vertex& v : f.v) v.n = {e ? 1.f : -1.f, 0, 0};
            rocky(f);
            std::swap(r.patches[r.patches.size() - 1], r.patches[r.patches.size() - 2]);
        }
        rocky(r.patches.back());
    }
    static void outwards(Patch& p, const std::function<V3(V3)>& way) {
        float s = 0;
        for (const Vertex& v : p.v) s += dot(v.n, way(v.p));
        if (s < 0) for (Vertex& v : p.v) v.n = v.n * -1;
    }
    void menhirLeg(V3 q, float top, float wide, float turn, float detail) {
        stone("dolmen leg", q.x, q.z, q.y, top - q.y, wide, wide * 0.72f, {{0, 1}, {0.3f, 0.97f}, {0.7f, 0.9f}, {0.985f, 0.86f}, {1, 0}}, turn, 0, 0.7f, detail);
        r.blocks.push_back({q.x, q.z, 0, 0, wide * 0.45f});
    }

    // ---- paved with large flat stones
    void paving(const std::string& name, float x0, float z0, float x1, float z1, const std::function<bool(float, float)>& there) {
        constexpr float CELL = 8;
        const int nx = std::max(1, int((x1 - x0) / CELL)), nz = std::max(1, int((z1 - z0) / CELL));
        Patch& p = add(name, 1.05f);
        std::vector<int> id(size_t(nx + 1) * size_t(nz + 1), -1);
        auto at = [&](int i, int j) {
            int& k = id[size_t(j) * size_t(nx + 1) + size_t(i)];
            if (k < 0) {
                const float x = x0 + (x1 - x0) * float(i) / float(nx), z = z0 + (z1 - z0) * float(j) / float(nz);
                k = int(p.v.size()), p.v.push_back({{x, lay.level + 3, z}, {0, 1, 0}, x - x0, z - z0});
            }
            return uint32_t(k);
        };
        for (int j = 0; j < nz; j++)
            for (int i = 0; i < nx; i++) {
                if (!there(x0 + (x1 - x0) * (float(i) + 0.5f) / float(nx), z0 + (z1 - z0) * (float(j) + 0.5f) / float(nz))) continue;
                const uint32_t a = at(i, j), b = at(i + 1, j), c = at(i + 1, j + 1), d = at(i, j + 1);
                p.tri.insert(p.tri.end(), {a, b, c, a, c, d});
            }
        p.w = x1 - x0, p.h = z1 - z0, p.solid = true, p.robust = true, p.relief = 3.2f;
        made(p, kFlag, true), p.plain = {0.42f, 0.44f, 0.38f};
    }

    // ---- the hills, with openings for the doors
    void hills() {
        constexpr float CELL = 13;
        const float x0 = -1255, z0 = -2115, x1 = 980, z1 = 355;
        const int nx = int((x1 - x0) / CELL), nz = int((z1 - z0) / CELL);
        Patch& p = add("hill", 0.95f);
        auto X = [&](int i) { return x0 + (x1 - x0) * float(i) / float(nx); };
        auto Z = [&](int j) { return z0 + (z1 - z0) * float(j) / float(nz); };
        for (int j = 0; j <= nz; j++)
            for (int i = 0; i <= nx; i++) {
                const float x = X(i), z = Z(j), e = 4;
                p.v.push_back({{x, lay.level - 4 + mound(x, z), z}, unit({mound(x - e, z) - mound(x + e, z), 2 * e, mound(x, z - e) - mound(x, z + e)}), x - x0, z - z0});
            }
        const uint32_t w = uint32_t(nx) + 1;
        for (uint32_t j = 1; j <= uint32_t(nz); j++)
            for (uint32_t i = 1; i < w; i++) {
                const float x = (X(int(i)) + X(int(i) - 1)) / 2, z = (Z(int(j)) + Z(int(j) - 1)) / 2;
                bool open = false;
                for (float d : DOORS) open = open || (std::fabs(x - d) < DOOR_WIDE && z < DOOR_Z);
                const uint32_t k = j * w + i;
                if (!open && std::max({mound(X(int(i)), Z(int(j))), mound(X(int(i) - 1), Z(int(j))), mound(X(int(i)), Z(int(j) - 1)), mound(X(int(i) - 1), Z(int(j) - 1))}) > 0) p.tri.insert(p.tri.end(), {k - w - 1, k - w, k, k - w - 1, k, k - 1});
            }
        p.w = x1 - x0, p.h = z1 - z0;
        p.material = kGround, p.robust = p.strict = true, p.stuff = kGrass, p.plain = {0.30f, 0.33f, 0.24f};
        for (float d : DOORS) door(d);
    }
    void door(float mid) {
        const float floor = lay.level + 0.5f;
        for (float s : {-1.f, 1.f}) {   // its sides: in front as high as the slope beside them
            Patch& p = add("mound door side", 0.9f);
            constexpr int N = 24, M = 8;
            const float x = mid + s * DOOR_WIDE;
            for (int i = 0; i <= N; i++)
                for (int j = 0; j <= M; j++) {
                    const float z = -2095 + (DOOR_BACK + 2095) * float(i) / N, top = z < DOOR_Z ? lay.level - 4 + mound(x + s * 6, z) + 3 : DOOR_TOP + 1, y = floor - 4 + (std::max(floor - 4, top) - floor + 4) * float(j) / M;
                    p.v.push_back({{x + s * 2 * std::sin(z * 0.11f + y * 0.07f), y, z}, {-s, 0, 0}, z + 2095, DOOR_TOP + 60 - y});
                    if (i && j) { const uint32_t k = uint32_t(i * (M + 1) + j), w = M + 1; p.tri.insert(p.tri.end(), {k - w - 1, k - w, k, k - w - 1, k, k - 1}); }
                }
            p.w = DOOR_BACK + 2095, p.h = DOOR_TOP + 60 - floor + 4;
            made(p, kGrass, true), p.robust = p.front = true, p.plain = {0.16f, 0.18f, 0.14f};   // (no view shows them but from far aside)
        }
        // Over it, up to the grass; its ceiling, and the dark at its end.
        Patch& p = add("mound lintel", 0.9f);
        constexpr int N = 16;
        for (int i = 0; i <= N; i++) {
            const float x = mid - DOOR_WIDE - 2 + (2 * DOOR_WIDE + 4) * float(i) / N;
            for (float y : {DOOR_TOP + 1.5f * std::sin(x * 0.2f), std::max(DOOR_TOP + 3, lay.level - 4 + mound(x, DOOR_Z) + 1)}) p.v.push_back({{x, y, DOOR_Z}, {0, 0, -1}, x - mid + DOOR_WIDE + 2, 60 - y});
            if (i) { const uint32_t k = uint32_t(i * 2); p.tri.insert(p.tri.end(), {k - 2, k - 1, k + 1, k - 2, k + 1, k}); }
        }
        p.w = 2 * DOOR_WIDE + 4, p.h = 64, made(p, kGrass, true), p.robust = true, p.plain = {0.2f, 0.22f, 0.16f};
        const float a = mid - DOOR_WIDE - 3, b = mid + DOOR_WIDE + 3;
        flat("mound door ceiling", {{a, DOOR_TOP, DOOR_Z}, {b, DOOR_TOP, DOOR_Z}, {b, DOOR_TOP, DOOR_BACK}, {a, DOOR_TOP, DOOR_BACK}}, 0.5f).plain = {0.07f, 0.075f, 0.065f};
        flat("mound door end", {{a, DOOR_TOP, DOOR_BACK}, {b, DOOR_TOP, DOOR_BACK}, {b, floor - 4, DOOR_BACK}, {a, floor - 4, DOOR_BACK}}, 0.5f).plain = {0.03f, 0.033f, 0.03f};
        r.blocks.push_back({mid - DOOR_WIDE - 160, DOOR_Z - 70, mid - DOOR_WIDE, DOOR_BACK, 0}), r.blocks.push_back({mid + DOOR_WIDE, DOOR_Z - 70, mid + DOOR_WIDE + 160, DOOR_BACK, 0});
        r.blocks.push_back({mid - DOOR_WIDE - 10, DOOR_Z + 40, mid + DOOR_WIDE + 10, DOOR_BACK, 0});
    }

    // ---- a giant's skull, without its lower jaw: x to its left, y up from its teeth, z to where it looks; from its middle
    static float skullAt(V3 p) {
        p.x = std::fabs(p.x);
        float d = egg(p, {0, 165, -26}, {146, 92, 188});                                        // the brain's case
        d = soft(d, egg(p, {0, 166, 96}, {96, 78, 82}), 40);                                    // the forehead
        d = soft(d, bone(p, {10, 188, 164}, {86, 178, 142}, 17, 15), 14);                       // the brows
        d = soft(d, egg(p, {0, 118, 150}, {54, 60, 50}), 22);                                   // between eyes and mouth
        d = soft(d, bone(p, {0, 118, 176}, {0, 108, 188}, 12, 9), 8);                           // the nose's root
        d = soft(d, egg(p, {0, 72, 150}, {58, 34, 68}), 20);                                    // the upper jaw
        d = soft(d, egg(p, {78, 112, 138}, {30, 30, 27}), 16);                                  // the cheek
        d = soft(d, bone(p, {92, 160, 138}, {86, 118, 140}, 12, 13), 10);                       // the eye's outer rim
        d = soft(d, bone(p, {86, 102, 126}, {126, 92, 60}, 13, 10), 9);                         // the bone from the cheek to the ear
        d = soft(d, bone(p, {126, 92, 60}, {138, 88, 14}, 10, 13), 6);
        d = soft(d, bone(p, {57, 48, 104}, {76, 74, 58}, 14, 5), 8);                            // behind the teeth
        d = -soft(-d, egg(p, {50, 148, 188}, {34, 31, 58}), 8);                                 // the eyes
        d = -soft(-d, egg(p, {0, 92, 206}, {21, 25, 40}), 7);                                   // the nose
        d = -soft(-d, egg(p, {122, 148, 92}, {30, 46, 44}), 18);                                // the temples
        d = -soft(-d, egg(p, {0, 34, 130}, {40, 30, 66}), 12);                                  // the mouth's roof
        return d;
    }
    void skull(V3 at, float yaw, float size_) {
        constexpr int N = 256, M = 128;
        const float S = std::sin(yaw), C = std::cos(yaw);
        const V3 mid{0, 140, 20};
        std::vector<V3> pt(size_t(N) * size_t(M + 1));
        for (int j = 0; j <= M; j++)
            for (int i = 0; i < N; i++) {   // from outside in, till one meets bone
                const float a = 2 * PI * float(i) / N, e = PI * (0.5f - float(j) / M);
                const V3 way{std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e)};
                float t = 330, was = t;
                while (t > 4 && skullAt(mid + way * t) > 0) was = t, t -= 2.5f;
                for (int k = 0; k < 7; k++) { const float m = (t + was) / 2; (skullAt(mid + way * m) > 0 ? was : t) = m; }
                pt[size_t(j * N + i)] = mid + way * t;
            }
        auto place = [&](V3 q) { q = q * size_; return V3{at.x + q.x * C + q.z * S, at.y + q.y, at.z - q.x * S + q.z * C}; };
        Patch& p = add("skull", 1);
        const float wide = 2 * PI * 190 * size_, high = PI * 175 * size_;
        for (int j = 0; j <= M; j++)
            for (int i = 0; i <= N; i++) {
                const V3 q = pt[size_t(j * N + i % N)];
                constexpr float E = 1.2f;
                const V3 n = unit({skullAt(q + V3{E, 0, 0}) - skullAt(q - V3{E, 0, 0}), skullAt(q + V3{0, E, 0}) - skullAt(q - V3{0, E, 0}), skullAt(q + V3{0, 0, E}) - skullAt(q - V3{0, 0, E})});
                p.v.push_back({place(q), {n.x * C + n.z * S, n.y, -n.x * S + n.z * C}, wide * float(i) / N, high * float(j) / M});
                if (i && j) { const uint32_t k = uint32_t(j * (N + 1) + i), w = N + 1; p.tri.insert(p.tri.end(), {k - w - 1, k - w, k, k - w - 1, k, k - 1}); }
            }
        p.w = wide, p.h = high;
        rocky(p), p.stuff = kMenhir;
        // Its teeth, along the jaw's edge: the fourth from the middle, on each side, is a fang.
        for (int k = -6; k <= 6; k++) {
            if (!k) continue;
            const float a = (std::fabs(float(k)) - 0.5f) * 0.262f, fang = std::abs(k) == 3 ? 1.f : 0.f;
            const V3 q{(k < 0 ? -56 : 56) * std::sin(a), 0, 100 + 104 * std::pow(std::cos(a), 0.62f)};
            const V3 c = place({q.x, 0, q.z});
            const float foot = c.y + (fang > 0 ? 2.f : 27.f + 4 * std::fabs(std::sin(float(k) * 2.f))) * size_, top = c.y + 62 * size_, w = (fang > 0 ? 17.f : 13.5f) * size_;
            turned("skull tooth", {c.x, 0, c.z}, {{w * 0.62f, top}, {w * 0.60f, mix({0, 0, top}, {0, 0, foot}, 0.35f).z}, {w * 0.46f, mix({0, 0, top}, {0, 0, foot}, 0.7f).z}, {w * (fang > 0 ? 0.20f : 0.34f), mix({0, 0, top}, {0, 0, foot}, 0.93f).z}, {0.1f, foot}}, 14, 1.6f);
            rocky(r.patches.back());
        }
    }

    // Rocks far off, that rise straight out of the mist: a ridge with this outline, across the way one sees it from `from`.
    template <size_t N> void rocks(V3 mid, V3 from, float wide, const float (&high)[N]) {
        const V3 d = unit({mid.x - from.x, 0, mid.z - from.z}), s{d.z, 0, -d.x};
        constexpr int W = 240, D = 48;
        const float deep = wide * 0.42f;
        Patch& p = add("far rocks", 0.42f);
        auto at = [&](float u, float v) {
            const float a = std::clamp(u, 0.f, 1.f) * float(N - 1), k = std::floor(std::min(a, float(N) - 1.001f)), t = a - k;
            const float h = high[size_t(k)] + (high[size_t(k) + 1] - high[size_t(k)]) * t;
            const float shift = 0.18f * std::sin(u * 19) + 0.10f * std::sin(u * 47 + 1), b = std::fabs(v * 2 - 1 + shift * (1 - std::fabs(v * 2 - 1)));
            const float over = std::pow(std::max(0.f, 1 - std::pow(b, 1.9f)), 0.62f) * (1 - 0.13f * (1 - std::cos((v - 0.5f) * 5)) * std::fabs(std::sin(u * 61 + v * 9)));
            return mid + s * ((u - 0.5f) * wide) + d * ((v - 0.5f) * deep) + V3{0, lay.level - 20 + (h - lay.level + 20) * over, 0};
        };
        for (int j = 0; j <= D; j++)
            for (int i = 0; i <= W; i++) {
                const float u = float(i) / W, v = float(j) / D, e = 0.004f;
                V3 n = unit(cross(at(u, std::min(1.f, v + e)) - at(u, std::max(0.f, v - e)), at(std::min(1.f, u + e), v) - at(std::max(0.f, u - e), v)));
                if (n.y < 0) n = n * -1;
                p.v.push_back({at(u, v), n, wide * u, deep * v * 1.6f});
                if (i && j) { const uint32_t k = uint32_t(j * (W + 1) + i), w = W + 1; p.tri.insert(p.tri.end(), {k - w - 1, k - w, k, k - w - 1, k, k - 1}); }
            }
        p.w = wide, p.h = deep * 1.6f, p.solid = p.robust = true, made(p, kCrag, true), p.plain = {0.20f, 0.25f, 0.16f};
    }

    // ---- the circle on the hill
    // The stone that lies over two others: straight below, lumpy above.
    void dolmenOver(V3 a, V3 b, float under, float top, float wide, float detail) {
        const V3 d = unit({b.x - a.x, 0, b.z - a.z}), s{d.z, 0, -d.x};
        const float len = length(b - a), own = a.x * 0.013f + a.z * 0.007f;
        constexpr int N = 40, M = 36;
        Patch& p = rings("dolmen", M + 1, N, [&](int j, int i) {
            const float t = float(j) / M, end = std::min(t, 1 - t) * len, in = end < 7 ? 7 - std::sqrt(std::max(0.f, 49 - (7 - end) * (7 - end))) : 0;   // (its edges are worn)
            const float g = 2 * PI * float(i) / N, c = std::cos(g), q = std::sin(g), k = 1 / std::pow(std::pow(std::fabs(c), 9.f) + std::pow(std::fabs(q), 9.f), 1 / 9.f);
            const float h = (top - under) / 2, lump = q > 0 ? q * k * (2.6f * std::sin(t * 7.5f + own * 9) + 1.8f * std::sin(t * 15 + own * 5 + c) - 2.5f) : 0;   // (lumpy above, straight below)
            const float y = (under + top) / 2 + q * k * (h - in) + std::min(1.f, end / 22) * lump, out = c * k * (wide / 2 - in) * (1 + 0.05f * std::sin(t * 9 + own * 7));
            return V3{a.x, 0, a.z} + d * (len * t + (t < 0.5f ? -1.f : 1.f) * 2.5f * std::sin(q * 2 + own)) + s * out + V3{0, y, 0};
        }, detail);
        float o = 0;
        const V3 mid{(a.x + b.x) / 2, (under + top) / 2, (a.z + b.z) / 2};
        for (const Vertex& v : p.v) { const V3 w = v.p - mid; o += dot(v.n, w - d * dot(w, d)); }
        if (o < 0) for (Vertex& v : p.v) v.n = v.n * -1;
        // Its two ends.
        for (int e = 0; e < 2; e++) {
            const uint32_t from = uint32_t(e ? M * (N + 1) : 0);
            std::vector<V3> c;
            for (int i = 0; i < N; i++) c.push_back(r.patches.back().v[from + uint32_t(i)].p);
            if (e) std::reverse(c.begin(), c.end());
            Patch& f = flat("dolmen end", c, detail);
            for (Vertex& v : f.v) v.n = d * (e ? 1.f : -1.f);
            rocky(f);
            std::swap(r.patches[r.patches.size() - 1], r.patches[r.patches.size() - 2]);
        }
        rocky(r.patches.back());
    }
    void circle() {
        // Low ones on both sides of the way up.
        for (const Tall& u : {Tall{-369, -2003, 64, 70, 0}, {92, -1992, 62, 72, 0.3f}, {-362, -1902, 107, 66, 0}, {-393, -1747, 127, 60, 0}, {110, -1880, 105, 90, 0.8f}})
            menhir("hill stone", u.x, u.z, GROUND + mound(u.x, u.z) - 14, std::max(u.top, GROUND + mound(u.x, u.z) + 62), u.wide, u.wide * 0.8f, 0.3f * std::sin(u.x), u.point, 1.1f, 0, u.z < -1950 ? 0.55f : 0.94f);
        constexpr int N = int(sizeof TALL / sizeof *TALL);
        for (int i = 0; i < N; i++) {
            const Tall& u = TALL[i];
            tall(u);
            if (i == WAY_IN) continue;
            const Tall& w = TALL[(i + 1) % N];
            const V3 d = unit({w.x - u.x, 0, w.z - u.z}), mid = V3{(u.x + w.x) / 2, 0, (u.z + w.z) / 2} + d * DOLMENS[i][0] + V3{d.z, 0, -d.x} * DOLMENS[i][1];
            const V3 a = mid - d * 47, b = mid + d * 47;
            for (V3 q : {a, b}) menhirLeg({q.x, GROUND + mound(q.x, q.z) - 9, q.z}, UP + 8, 57, std::atan2(d.x, d.z) + PI / 2, 1.3f);
            dolmenOver(mid - d * 82, mid + d * 82, UP + 4, UP + 47, 66, 1.3f);
        }
    }

    // ---- all that lies about them
    void avenue(bool above = false) {
        land();
        hills();
        const auto disc = [](float cx, float hole) { return [cx, hole](float x, float z) { const float d = std::hypot(x - cx, z - MID_Z); return d < ROUND && d > hole; }; };
        paving("west paving", WEST_X - ROUND, MID_Z - ROUND, WEST_X + ROUND, MID_Z + ROUND, disc(WEST_X, 167));
        paving("east paving", EAST_X - ROUND, MID_Z - ROUND, EAST_X + ROUND, MID_Z + ROUND, disc(EAST_X, 0));
        auto outside = [](float x, float z) { return std::hypot(x - WEST_X, z - MID_Z) > ROUND - 9 && std::hypot(x - EAST_X, z - MID_Z) > ROUND - 9; };
        paving("way paving", 360, WAY0, 3340, WAY1, outside);
        paving("far west paving", -3870, WAY0, -650, WAY1, outside);
        {   // (round about the crossing, on its northern side)
            const float a0 = std::asin((WAY1 - MID_Z) / CROSS);
            constexpr int N = 150, M = 50;
            Patch& p = add("crossing paving", 1.05f);
            for (int j = 0; j <= M; j++)
                for (int i = 0; i <= N; i++) {
                    const float a = a0 + (PI - 2 * a0) * float(i) / N, t = float(j) / M, x = CROSS_X + CROSS * std::cos(a) , z = WAY1 + (MID_Z + CROSS * std::sin(a) - WAY1) * t;
                    p.v.push_back({{x, lay.level + 3, z}, {0, 1, 0}, x - CROSS_X + CROSS, z - MID_Z});
                    if (i && j) { const uint32_t k = uint32_t(j * (N + 1) + i); p.tri.insert(p.tri.end(), {k, k - 1, k - N - 2, k, k - N - 2, k - N - 1}); }
                }
            p.w = 2 * CROSS, p.h = CROSS, p.solid = true, p.robust = true, p.relief = 3.2f;
            made(p, kFlag, true), p.plain = {0.42f, 0.44f, 0.38f};
        }
        paving("gate paving", GATE_WAY0, MID_Z + 420, GATE_WAY1, -1440, [](float x, float z) { return std::hypot(x - CROSS_X, z - MID_Z) > CROSS - 9 && z < -1600 - loose(x); });
        // Its last stones lie loose.
        for (const auto& c : std::vector<std::vector<Flat>>{{{-3333, -1225}, {-3270, -1225}, {-3281, -1333}, {-3330, -1333}}, {{-3331, -1369}, {-3275, -1369}, {-3286, -1467}, {-3325, -1477}}, {{-3201, -1115}, {-3134, -1115}, {-3128, -1231}, {-3204, -1231}},
                                                             {{-3193, -1268}, {-3096, -1268}, {-3137, -1395}, {-3160, -1395}}, {{-3250, -1333}, {-3189, -1348}, {-3181, -1440}, {-3248, -1440}}, {{-3100, -1341}, {-3034, -1341}, {-3051, -1413}, {-3110, -1413}}, {{-3003, -1401}, {-2969, -1401}, {-2971, -1545}, {-3035, -1586}}}) {
            std::vector<V3> q;
            for (const Flat& f : c) q.push_back({f[0], GROUND + 3.5f, f[1]});
            Patch& p = flat("loose slab", q, 1);
            for (Vertex& v : p.v) v.n = {0, 1, 0};
            p.solid = p.robust = true, made(p, kFlag, true), p.plain = {0.42f, 0.44f, 0.38f};
        }
        paving("far east paving", 4350, WAY0, 5480, WAY1, outside);
        paving("north paving", -278, -3125, -28, -2200, [&](float x, float z) {   // (it ends in single stones)
            if (!outside(x, z)) return false;
            const float t = (z + 2500) / 300;
            return t < 0 || rise(std::floor(x / 62) * 317, std::floor(z / 62) * 211) / 5 > t * 1.9f - 0.75f;
        });

        for (const auto& s : STONES) standing(s[0], s[1], s[2], s[3]);
        // The eastern round is as the western one: its stones east of the middle, but where the road comes in.
        for (int i = 0; i < 26; i++) {
            const float a = (float(i) - 12.5f) * 11.6f * PI / 180;   // from the north, over the east
            const float x = EAST_X + 692 * std::sin(a + PI / 2), z = MID_Z + 692 * std::cos(a + PI / 2);
            if (std::fabs(z - MID_Z) > 260 && x > 3400) standing(x, z, 85, 72 + 24 * std::fabs(std::sin(float(i) * 1.7f)));
        }
        for (float x : {4680.f, 4880.f, 5080.f, 5280.f}) standing(x, -3384, 88, 88), standing(x + 12, -3990, 85, 80);

        // The great stones in the middle of the rounds; the eastern one on a base.
        menhir("great stone", WEST_X, MID_Z, GROUND - 8, 222, 172, 150, 0.1f, 0, 1.6f, 0.02f);
        menhir("great stone", 3790, -3680, GROUND + 50, 212, 112, 142, 0, 0.9f, 1.6f, 0.01f);
        box("great stone base", {3700, GROUND - 4, -3782}, {3880, GROUND + 59, -3580}, 1.6f, kMenhir, 7);
        r.blocks.push_back({3700, -3782, 3880, -3580, 0});

        circle();
        // In the west the way comes to a crossing with three great stones about it; north of that stand the gates.
        for (const auto& g : GATES) gate(g);
        for (const auto& s : {std::array<float, 5>{-3612, -3350, 212, 192, 150}, {-3750, -3681, 205, 134, 120}, {-3588, -4030, 212, 158, 130}}) menhir("west stone", s[0], s[1], GROUND - 8, s[2], s[3], s[4], 0.2f, s[1] > -3500 ? 0.1f : 0.8f, 0.9f);

        skull({-880, 0, -1769}, 213.9f * PI / 180, 1), skull({542, 0, -1768}, 146.1f * PI / 180, 1);

        const V3 last{3171, 0, -3685};
        if (above) {   // (as the views from the hill have them)
            const V3 there{CIRCLE_X, 0, CIRCLE_Z};
            rocks({3847, 0, 760}, there, 1560, EAST_LEFT), rocks({4160, 0, -900}, there, 1990, EAST_RIGHT);
        } else rocks({5300, 0, -40}, last, 2750, NORTH_EAST);
        rocks({5124, 0, -5157}, last, 1720, SOUTH_EAST);
        rocks({4188, 0, -6082}, last, 600, FAR_SOUTH);
    }
};
