// The road west of the farm (RDOG.KFG), where the farmer's cow strays: measured from its 120 views, 15 spots, eight ways
// to look from each. A meadow with a pond, between a broken gate and the mountains; south of its fence the road, which
// leads to the standing stones. The same land as the kennel's, and as large, but the eye is 86.3 above the ground here.
#include "outdoor.h"

namespace {
constexpr float GROUND = -86.3f, SIZE = 0.65f;
const V3 MIDDLE{-100, 0, -2100};

const std::vector<Flat> SHORE = {{-675, -850}, {-400, -475}, {-200, -340}, {50, -275}, {350, -290}, {550, -450}, {700, -650}, {725, -1000}, {800, -1400}, {1050, -1675}, {1225, -1875}, {1260, -2100},
                                 {1200, -2450}, {1000, -2675}, {700, -2785}, {400, -2750}, {285, -2550}, {325, -2300}, {500, -2075}, {560, -1875}, {475, -1725}, {250, -1550}, {0, -1500}, {-200, -1575},
                                 {-400, -1675}, {-650, -1665}, {-810, -1500}, {-810, -1300}, {-700, -1050}};
const std::vector<Flat> ROAD = {{6500, -3420}, {3600, -3365}, {3000, -3350}, {2700, -3290}, {2400, -3180}, {2000, -3110}, {1700, -3130}, {1400, -3220}, {1000, -3280}, {200, -3290}, {-800, -3240}, {-1300, -3190}, {-1600, -3240},
                                {-1850, -3380}, {-2200, -3520}, {-2600, -3580}, {-3200, -3560}, {-6500, -3700}},
                        PATH = {{110, -3200}, {140, -2950}, {160, -2500}, {140, -2250}, {50, -1900}, {-25, -1600}, {-40, -1500}};
// The fences, from post to post: from the gate to the east and to the west, and the one by the pond.
const std::vector<std::vector<Flat>> FENCES = {
    {{266, -2970}, {462, -2977}, {735, -2988}, {1025, -2986}, {1334, -2965}, {1610, -2930}, {1890, -2870}, {2208, -2833}, {2499, -2870}, {2790, -2890}, {3065, -2911}, {3339, -2974}, {3630, -3020}},
    {{16, -2968}, {-176, -2972}, {-474, -2975}, {-779, -2970}, {-1090, -2966}, {-1368, -2890}, {-1633, -2820}, {-1918, -2740}, {-2210, -2650}, {-2480, -2560}},
    {{-1810, -795}, {-1523, -796}, {-1224, -798}, {-918, -804}, {-616, -807}}};
// How far the mountains are from MIDDLE, every 12 degrees (0: north, 90: east), at the heights UP.
constexpr float UP[] = {-60, 175, 450, 800, 1300};
constexpr float FAR[30][5] = {
    {2646, 2927, 3174, 3298, 3585}, {2637, 3006, 3241, 3400, 3700}, {2595, 2749, 2906, 3058, 3295}, {1824, 2162, 2515, 2836, 3050}, {1945, 2254, 2514, 2932, 3064},
    {2355, 2406, 2644, 2912, 3100}, {2336, 2417, 2686, 2873, 3100}, {2493, 2541, 2900, 3300, 3600}, {3542, 3611, 3710, 3900, 4100}, {5200, 5200, 5200, 5200, 5200},
    {5200, 5200, 5200, 5200, 5200}, {3145, 3166, 3343, 3980, 4100}, {3085, 3126, 3287, 3413, 3600}, {2550, 2637, 2706, 3200, 3600}, {2429, 2501, 2778, 2894, 3200},
    {2366, 2456, 2690, 2902, 3100}, {2357, 2523, 2862, 3066, 3250}, {2275, 2416, 2817, 3114, 3300}, {2348, 2482, 2800, 3300, 3700}, {3189, 3244, 4176, 4300, 4500},
    {5200, 5200, 5200, 5200, 5200}, {3300, 3400, 3600, 3900, 4200}, {2750, 2800, 2850, 3000, 3300}, {2600, 2650, 2700, 2750, 3000}, {2700, 2750, 2800, 2927, 3038},
    {2800, 2820, 2860, 2937, 3150}, {2850, 2900, 3000, 3243, 3400}, {2600, 2620, 2660, 2776, 2950}, {2422, 2644, 2857, 3200, 3500}, {2697, 3058, 3200, 3500, 3800}};
// Where they begin to rise: one can't walk further. In the west the ground itself goes up (m.lay.mounds), before that.
constexpr float FOOT[30] = {2646, 2637, 2595, 1824, 1945, 2355, 2336, 2493, 3542, 5200, 5200, 3145, 3085, 2550, 2429, 2366, 2357, 2275, 2348, 3189, 5200, 3300, 2074, 1773, 1832, 2111, 2124, 2300, 2422, 2697};
float mountains(float angle, float y) { return offAt(UP, FAR, angle, y); }

// How high they are, every 3 degrees.
constexpr float HIGH[120] = {
    1080, 780, 740, 760, 740, 800, 1050, 1170, 1100, 890, 810, 830, 770, 740, 760, 1060, 1170, 1080, 930, 830, 790, 780, 765, 740, 720, 690, 690, 760, 810, 830,
    780, 600, 400, 60, 60, 60, 60, 120, 300, 430, 650, 720, 1080, 1000, 760, 880, 840, 760, 840, 900, 1060, 960, 850, 830, 790, 780, 760, 740, 740, 740,
    810, 830, 900, 970, 1050, 1080, 1050, 980, 930, 870, 900, 900, 900, 860, 850, 860, 930, 1010, 990, 800, 200, 60, 60, 60, 60, 200, 450, 640, 690, 720,
    770, 750, 700, 800, 830, 880, 1000, 1170, 1160, 1030, 960, 960, 1030, 900, 700, 740, 920, 1060, 1120, 1010, 820, 730, 760, 770, 760, 730, 760, 850, 970, 1150};
float skyline(float angle) { return highAt(HIGH, angle); }

struct Road : Fenced {
    int tall = 0, low = 0;   // pieces of the stones

    // A standing stone, weathered: `high` over the ground, `wide` across its widest place; point: how much it tapers to its top.
    void stone(float x, float z, float wide, float high, float point, float turn, int from) {
        constexpr int N = 72, M = 48;
        const float g = ground(x, z) - 8, S = std::sin(turn), C = std::cos(turn), w1 = x * 0.37f, w2 = z * 0.29f;
        shade = roll(0.9f, 1.05f);
        Patch& p = of(from, "standing stone", kBark);
        const Patch& q = r.patches[size_t(p.like)];
        const uint32_t base = uint32_t(p.v.size());
        auto at = [&](int j, int i) {
            const float t = 1 - std::pow(1 - float(j) / M, 1.5f), a = 2 * PI * float(i % N) / N;            // t: 0 at the foot, 1 at the top, the rows closer there
            const float side = wide / 2 * std::pow(std::max(0.f, 1 - std::pow(t, 2.2f + point)), 0.55f) * (1 - point * 0.20f * t) * (0.93f + 0.07f * std::sin(PI * std::min(1.f, t * 1.6f)));
            const float bumps = 1 + 0.045f * std::sin(a * 2 + t * 4 + w1) + 0.03f * std::sin(a * 3 - t * 9 + w2) + 0.016f * std::sin(a * 7 + 5 * std::sin(t * 11 + w1)) + 0.010f * std::sin(a * 13 + t * 37 + w2) + 0.007f * std::sin(t * 61 + a * 5);
            const float u = std::sin(a) * side * bumps, v = std::cos(a) * side * bumps * 0.74f;
            return V3{x + u * C + v * S + wide * 0.05f * std::sin(t * 2.4f + w2), g + (high + 8) * t, z - u * S + v * C + wide * 0.05f * std::sin(t * 2.1f + w1)};
        };
        const float folds = std::max(1.f, std::round(wide * 1.36f / q.h));
        for (int j = 0; j <= M; j++)
            for (int i = 0; i <= N; i++) {
                const V3 me = at(j, i);
                V3 n = unit(cross(at(std::min(j + 1, M), i) - at(std::max(j - 1, 0), i), at(j, i + 1) - at(j, i + N - 1)));
                if (j == M) n = {0, 1, 0};
                else if (n.x * (me.x - x) + n.z * (me.z - z) < 0) n = n * -1;
                p.v.push_back({me, n, fold(me.y - g + w1, q.w), fold(float(i) / N * 2 * folds * q.h, q.h), 0, shade * (0.72f + 0.28f * std::min(1.f, (me.y - g) / 40))});
                if (i && j) { const uint32_t k = base + uint32_t(j * (N + 1) + i), w = N + 1; p.tri.insert(p.tri.end(), {k - w - 1, k - w, k, k - w - 1, k, k - 1}); }
            }
        r.blocks.push_back({x, z, 0, 0, wide * 0.44f});
    }
    // One wing of the gate still hangs open, into the meadow; the other lies in the path, in pieces.
    void wings() {
        dice = 77, shade = 1.5f;
        const V3 a{20, 0, -2952}, b{27, 0, -2850}, d = unit(b - a), up{0, 1, 0};
        const float g = lay.level;
        for (int k = 0; k < 6; k++) bar(of(board(), "gate wing", kBark), V3{a.x, g + 9 + 13.5f * float(k), a.z}, V3{b.x, g + 9 + 13.5f * float(k) + roll(-1.5f, 1.5f), b.z} + d * roll(0, 5), up, 6.5f, 4, 0.02f);
        const float high[] = {118, 95, 78};
        for (int k = 0; k < 3; k++) { const V3 q = mix(a, b, 0.04f + 0.46f * float(k)) + V3{4, 0, 0}; bar(of(board(), "gate wing", kBark), {q.x, g + 1, q.z}, {q.x, g + high[k], q.z}, d, 9.5f, 6, 0.01f); }
        line(a.x, a.z, b.x, b.z, 10);
        const V3 c{205, 0, -2868};
        for (int k = 0; k < 5; k++) {   // (on the ground, one half on the other)
            const float t = 0.95f + roll(-0.16f, 0.16f), L = roll(34, 56);
            const V3 w{std::sin(t), 0, std::cos(t)}, s{w.z, 0, -w.x}, q = c + s * (13.f * float(k) - 26) + V3{roll(-8, 8), 0, roll(-8, 8)};
            const float y0 = ground(q.x - w.x * L, q.z - w.z * L) + 2.5f, y1 = ground(q.x + w.x * L, q.z + w.z * L) + 2.5f + (k == 2 ? 9 : 0);
            bar(of(board(), "gate wing", kBark), {q.x - w.x * L, y0, q.z - w.z * L}, {q.x + w.x * L, y1, q.z + w.z * L}, s, 7, 4, 0.02f);
        }
        for (float e : {-26.f, 24.f}) {
            const V3 w{std::sin(0.95f), 0, std::cos(0.95f)}, s{w.z, 0, -w.x}, q = c + w * e;
            bar(of(board(), "gate wing", kBark), {q.x - s.x * 34, ground(q.x, q.z) + 6.5f, q.z - s.z * 34}, {q.x + s.x * 34, ground(q.x, q.z) + 7.5f, q.z + s.z * 34}, w, 9, 5, 0.01f);
        }
    }
};
}  // namespace

Room road() {
    Road m;
    Room& r = m.r;
    m.lay = {GROUND, {140, -2960, 130, 130}, smooth(SHORE, 8)};
    m.lay.mounds = {{1330, -2530, 280, 170, 66, 0.35f}, {-1200, -2705, 160, 150, 58, 0}, {1797, -4214, 140, 110, 64, 0.4f}, {-3000, -1650, 1180, 1180, 960, 0}, {-2560, 60, 1150, 1150, 900, 0}};
    m.west = -4300, m.east = 4500, m.south = -5600, m.north = 900, m.middle = MIDDLE, m.size = SIZE;
    r.x0 = -2720, r.x1 = 3560, r.z0 = -4500, r.z1 = 700, r.floor = GROUND;
    r.lens = {221.95f, 266.35f, 160.05f, 98.78f, 0};
    r.outdoors = true, r.eye = -GROUND, r.high = 520, r.water = GROUND - 3, r.flat = m.lay.house;
    r.ground = [lay = m.lay](float x, float z) { return lay.at(x, z); };
    r.mountains = mountains, r.skyline = skyline;
    r.grows = [shore = m.lay.shore](float x, float z) { return away(ROAD, x, z) > 112 && away(PATH, x, z) > 100 && inside(shore, x, z) < -22; };
    r.start = {3180, 0, -3350}, r.startYaw = 276, r.startPitch = 1;
    r.doors = {{3430, -3560, 3560, -3190, {1, 0, 0}, "farm", 1240, -170, 150}};
    r.round = {{3180, 0, -3350}, {1890, 0, -3150}, {900, 0, -3270}, {140, 0, -3230}, {140, 0, -2700}, {60, 0, -2000}, {-300, 0, -1950}, {-751, 0, -1900}, {-1500, 0, -1900}, {-1450, 0, -1050}, {-900, 0, -1000}, {-1000, 0, -1450},
               {-1200, 0, -1900}, {-700, 0, -2600}, {60, 0, -2600}, {140, 0, -2850}, {140, 0, -3230}, {-1000, 0, -3230}, {-2100, 0, -3480}, {-2500, 0, -3570}, {-1900, 0, -3500}, {-1290, 0, -3960}, {600, 0, -4200}, {2200, 0, -3900}, {2900, 0, -3450}};

    // Bark, planks, leaves and rock out of the pictures that have them largest.
    m.bark = m.piece("bark", 48, {157, 17, 162, 82, 181, 82, 174.5f, 17}, 110, 32, 2.8f);
    m.fine = m.piece("fine bark", 28, {280, 55, 277.5f, 110, 288, 110, 289.5f, 55}, 92, 16, 3.2f);
    for (const std::array<float, 8>& q : {std::array<float, 8>{95, 40, 95, 145, 106, 145, 106, 40}, {122.5f, 40, 122.5f, 145, 131, 145, 131, 40}, {131, 40, 131, 145, 141, 145, 141, 40}})
        m.boards.push_back(m.piece("board", 68, q, 130, (q[4] - q[0]) * 1.3f, 3));
    m.boards.push_back(m.piece("board", 65, {58, 128.5f, 129, 121.5f, 129, 131.5f, 58, 140.5f}, 95, 14, 3.2f));
    m.whole = true;
    m.plank = m.boards[0];
    m.blade = m.piece("blade", 15, {120, 126, 200, 126, 200, 144, 120, 144}, 150, 34, 2);
    m.rock = m.piece("rock", 4, {60, 60, 130, 60, 130, 95, 60, 95}, 260, 100, 1);
    m.tall = m.piece("tall stone", 73, {105, 52, 103, 122, 129, 122, 126, 52}, 230, 88, 1.4f);
    m.low = m.piece("low stone", 79, {204, 104, 197, 147, 232, 147, 221, 104}, 80, 58, 2);

    m.land();
    m.pond();
    m.fence(FENCES, [](size_t n, size_t i) { return n < 2 && !i; }, [](size_t, size_t) { return false; });
    m.gate({16, 0, -2968}, {266, 0, -2970}, true);
    m.wings();
    m.line(1180, -2590, 1480, -2500, 105), m.line(-1200, -2705, -1200, -2705, 105), m.line(1797, -4214, 1797, -4214, 100);
    m.line(-2560, -3950, -2750, -3700, 30), m.line(-2700, -3350, -2700, -3100, 30);   // beside the road's end
    // One can't walk up the mountains.
    for (int i = 0; i < 30; i++) {
        const float a = float(i) * PI / 15, b = float(i + 1) * PI / 15, d0 = FOOT[i] - 30, d1 = FOOT[(i + 1) % 30] - 30;
        if (d0 < 5000 || d1 < 5000) m.line(MIDDLE.x + d0 * std::sin(a), MIDDLE.z + d0 * std::cos(a), MIDDLE.x + d1 * std::sin(b), MIDDLE.z + d1 * std::cos(b), 30);
    }

    // The stones: three tall ones, and low ones on both sides of the road.
    m.dice = 616;
    m.stone(-2776, -4079, 162, 308, 0.7f, 0.4f, m.tall), m.stone(-2740, -3026, 164, 325, 0.9f, 1.9f, m.tall), m.stone(-4913, -3617, 170, 318, 0.8f, 0.9f, m.tall);
    for (const std::array<float, 4>& q : {std::array<float, 4>{-2519, -3745, 98, 94}, {-2837, -3720, 96, 92}, {-3331, -3740, 96, 90}, {-3850, -3710, 100, 95}, {-4350, -3800, 95, 92}, {-2768, -3400, 95, 93}, {-3300, -3370, 98, 90}, {-3850, -3420, 95, 94},
                                          {-4350, -3500, 98, 90}, {-2400, -3160, 150, 102}, {-2200, -3825, 146, 98}})
        m.stone(q[0], q[1], q[2], q[3], 0.1f, q[0] * 0.013f, m.low);

    // Trees: where they stand, how thick, how high.
    const float trees[][4] = {{891, -1139, 16, 400}, {941, -780, 12, 380}, {-1396, -2190, 20, 440}, {-942, -1674, 7, 330}, {-909, -2234, 8, 340}, {-512, -3650, 15, 410}, {-1149, -1218, 7, 330}, {926, -2831, 17, 410}, {-557, -341, 10, 360},
                              {642, -3603, 15, 400}, {-1635, -2569, 6, 330}, {438, 215, 11, 370}, {-1685, -1431, 7, 330}, {1255, -1533, 10, 360}, {415, -4089, 9, 350}, {-235, -9, 9, 350}, {2740, -2553, 16, 410}, {16, -3707, 8, 340},
                              {1337, -3754, 9, 350}, {2479, -3737, 8, 340}, {2284, -1426, 10, 360}, {1443, -2155, 9, 340}, {-176, -3063, 7, 330}, {-1088, -3706, 7, 330}, {3127, -3603, 8, 340}, {1837, -3840, 8, 340}, {1438, -694, 10, 360},
                              {1892, -2137, 9, 350}, {-664, -107, 9, 350}, {-2601, -4218, 9, 350}, {-35, -4356, 9, 350}, {1856, -1905, 9, 350}, {-2870, -3262, 9, 350}, {-2389, -3818, 7, 330}, {-1700, -3660, 7, 330}, {1975, -3465, 6, 330},
                              {1185, -4085, 8, 340}, {3264, -2757, 10, 360}, {3804, -3036, 11, 370}, {3891, -3646, 10, 360}, {2085, -2497, 8, 340}, {4500, -3600, 11, 370}, {4321, -3139, 10, 360}, {-4750, -4336, 12, 370}};
    uint32_t n = 701;
    for (const auto& t : trees) m.tree(t[0], t[1], t[2], t[3] / 1.18f, n++);
    for (const auto& t : {std::array<float, 3>{-335, -1790, 0.42f}, {-262, -2419, 0.42f}, {-1377, -2592, 0.36f}, {-560, -2890, 0.36f}, {-375, -2219, 0.38f}, {636, -3148, 0.40f}, {-447, -3658, 0.38f}, {-1214, -3739, 0.36f}, {396, -3447, 0.42f}, {120, -3425, 0.40f}, {947, -3599, 0.36f},
                          {-1327, -3393, 0.38f}, {-1602, -3449, 0.42f}, {-1513, -2996, 0.42f}, {-435, -3052, 0.40f}, {-200, -3435, 0.38f}, {880, -3100, 0.40f}, {887, -3453, 0.38f}, {720, -3440, 0.42f}, {1600, -3015, 0.40f}, {1561, -3369, 0.40f}, {2400, -3024, 0.40f}, {1385, -3395, 0.42f},
                          {1394, -2990, 0.40f}, {2706, -3082, 0.38f}, {2627, -3426, 0.40f}, {3340, -3490, 0.40f}, {2104, -2978, 0.40f}})
        m.agave(t[0], t[1], t[2] * 0.85f, n++);
    return std::move(m.r);
}
