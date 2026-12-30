// The shed in the pasture beyond the farm's gate (NICH.KFG), where the bowl lies: measured from its 160 views, 20 spots,
// eight ways to look from each. Everything here is smaller than on the farm, in the game's units: the eye is 89 above
// the ground. The mountains stand close, and are as far off as the pictures show them to be, each at its own distance.
#include "outdoor.h"

namespace {
constexpr float GROUND = -89, SIZE = 0.65f;
const V3 MIDDLE{200, 0, -2700};
// The shed's corners: front left, back left, back right, front right. Its roof rises from the left wall to the right one, along ACROSS.
constexpr Flat FL = {-251, -1400}, BL = {-450, -1170}, BR = {162, -642}, FR = {659, -1188};
const V3 ACROSS{0.7502f, 0, 0.6612f}, ALONG{-0.6612f, 0, 0.7502f};
float roofAt(float x, float z) { return 66 + (x * ACROSS.x + z * ACROSS.z + 1112) * 0.2616f; }

const std::vector<Flat> SHORE = {{-710, -4200}, {-654, -3920}, {-500, -3790}, {-290, -3710}, {25, -3780}, {354, -3696}, {550, -3815}, {760, -3955}, {1180, -3955}, {1355, -4200},
                                 {1355, -4445}, {1215, -4536}, {620, -4536}, {60, -4480}, {-150, -4655}, {-360, -4914}, {-500, -4900}, {-620, -4585}};
const std::vector<Flat> ROAD = {{3900, -3300}, {3300, -3340}, {2800, -3400}, {2400, -3420}, {2100, -3330}, {1800, -3230}, {1400, -3180}, {600, -3240}, {0, -3230}, {-700, -3220},
                                {-950, -3260}, {-1060, -3400}, {-1020, -3700}, {-940, -4200}, {-850, -4800}, {-850, -5600}, {-1000, -6600}, {-1200, -7600}};
// The fence, in stretches from post to post.
const std::vector<std::vector<Flat>> FENCES = {
    {{659, -1188}, {866, -1376}, {1083, -1589}, {1318, -1781}, {1558, -1948}, {1570, -2280}, {1570, -2620}, {1330, -2976}, {1036, -2988}, {740, -2988}, {460, -2975}, {266, -2970}},
    {{16, -2968}, {-175, -2975}, {-477, -2968}, {-775, -2966}, {-1080, -2968}, {-1370, -2886}, {-1376, -2576}, {-1376, -2261}, {-1380, -1950}, {-1130, -1787}, {-908, -1580}, {-690, -1380}, {-450, -1170}},
    {{-1370, -2886}, {-1664, -2800}, {-1958, -2712}, {-2252, -2622}, {-2481, -2548}},
    {{3303, -3200}, {3304, -2986}, {3304, -2700}, {3300, -2410}},
    {{3303, -3481}, {3303, -3692}, {3303, -3980}}};
// How far the mountains are from MIDDLE, every 12 degrees (0: north, 90: east), at the heights UP.
constexpr float UP[] = {-60, 175, 450, 800, 1300};
constexpr float FAR[30][5] = {
    {3800, 3810, 3828, 3946, 4297}, {3380, 3448, 3540, 3700, 3900}, {2720, 2745, 3064, 3345, 3588}, {2634, 2673, 2939, 3198, 3298}, {2569, 2615, 2813, 2967, 3401},
    {2485, 2540, 2796, 2932, 3200}, {2497, 2581, 2797, 2899, 3150}, {2623, 2716, 2965, 3119, 3350}, {5200, 5200, 5200, 5200, 5200}, {5600, 5600, 5600, 5600, 5600}, {5200, 5200, 5200, 5200, 5200},
    {2534, 2581, 2702, 2766, 2950}, {2418, 2558, 2669, 3130, 3258}, {2015, 2159, 2175, 3067, 3250}, {1992, 2034, 2162, 2929, 3100}, {1992, 2088, 2870, 3000, 3150}, {4900, 4900, 4900, 4900, 4900},
    {4900, 4900, 4900, 4900, 4900}, {2932, 3007, 3209, 3437, 4060}, {2195, 2271, 3475, 3785, 3950}, {2348, 3326, 3536, 3765, 3950}, {2378, 2586, 3053, 3254, 3446}, {2448, 2854, 3429, 3577, 3750},
    {2722, 2882, 3346, 3476, 4026}, {2678, 2736, 3396, 3543, 3645}, {3159, 3212, 3422, 3530, 3701}, {3211, 3326, 3590, 3953, 3993}, {3182, 3256, 3425, 3569, 3772}, {3313, 3407, 3656, 3857, 4000},
    {4000, 4040, 4076, 4185, 4314}};
float mountains(float angle, float y) {
    float a = std::fmod(angle / (2 * PI) * 30 + 60, 30.f);
    const int i = int(a) % 30;
    a -= std::floor(a);
    int k = 0;
    while (k < 3 && y > UP[k + 1]) k++;
    const float t = std::clamp((y - UP[k]) / (UP[k + 1] - UP[k]), 0.f, 1.2f);
    auto at = [&](int n) { return FAR[n % 30][k] + (FAR[n % 30][k + 1] - FAR[n % 30][k]) * t; };
    // (a smooth line through the four round about)
    const float p0 = at(i + 29), p1 = at(i), p2 = at(i + 1), p3 = at(i + 2);
    return std::clamp(p1 + 0.5f * a * (p2 - p0 + a * (2 * p0 - 5 * p1 + 4 * p2 - p3 + a * (3 * (p1 - p2) + p3 - p0))), std::min(p1, p2) - 60, std::max(p1, p2) + 60);
}

// How high they are, every 3 degrees.
constexpr float HIGH[120] = {
    732, 705, 732, 930, 1100, 1193, 1156, 1107, 1043, 893, 818, 968, 1107, 1182, 1118, 950, 775, 780, 800, 770, 717, 668, 630, 608, 563, 555, 668, 732, 826, 630,
    400, 600, 800, 850, 850, 850, 850, 800, 850, 1200, 1516, 1441, 1272, 800, 784, 765, 822, 935, 1028, 1159, 1028, 859, 840, 800, 784, 784, 784, 652, 596, 578,
    604, 600, 700, 850, 850, 850, 850, 800, 700, 650, 634, 717, 702, 822, 985, 803, 878, 890, 953, 916, 830, 777, 788, 882, 1013, 983, 900, 830, 863, 863,
    912, 912, 1025, 1050, 1126, 1088, 1040, 1060, 1030, 1163, 1182, 1150, 1163, 1182, 1088, 830, 800, 1013, 1171, 1110, 919, 807, 770, 713, 638, 695, 882, 1130, 1150, 1085};
float skyline(float angle) {
    float a = std::fmod(angle / (2 * PI) * 120 + 240, 120.f);
    const int i = int(a) % 120;
    a -= std::floor(a);
    return HIGH[i] + (HIGH[(i + 1) % 120] - HIGH[i]) * a + 15;
}

float fromRoad(float x, float z) {
    float least = 1e18f;
    for (size_t i = 0; i + 1 < ROAD.size(); i++) {
        const float ax = ROAD[i][0], az = ROAD[i][1], dx = ROAD[i + 1][0] - ax, dz = ROAD[i + 1][1] - az;
        const float t = std::clamp(((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz), 0.f, 1.f), ex = ax + dx * t - x, ez = az + dz * t - z;
        least = std::min(least, ex * ex + ez * ez);
    }
    return std::sqrt(least);
}

struct Kennel : Outdoor {
    std::vector<int> boards;   // pieces of them, for others to be made of

    int board() { return boards[size_t(roll() * float(boards.size())) % boards.size()]; }

    void fence() {
        dice = 99, shade = 1.5f;
        for (size_t n = 0; n < FENCES.size(); n++) {
            const std::vector<Flat>& f = FENCES[n];
            for (size_t i = 0; i < f.size(); i++) {
                const Flat q = f[i], b = f[i ? i - 1 : 0], e = f[std::min(i + 1, f.size() - 1)];
                const V3 way = unit({e[0] - b[0], 0, e[1] - b[1]});
                const bool gate = (n == 0 && i + 1 == f.size()) || (n == 1 && !i) || (n > 2 && !i), wall = (n == 0 && !i) || (n == 1 && i + 1 == f.size());
                const float g = ground(q[0], q[1]);
                if (!gate && !wall && !(n == 2 && !i)) {
                    const V3 lean{roll(-2, 2), 0, roll(-2, 2)};
                    bar(of(board(), "fence post", kBark), {q[0], g - 8, q[1]}, V3{q[0], g + 77 + roll(-2, 2), q[1]} + lean, way, 22, 20, 0.012f, 0.14f);
                }
                if (i + 1 == f.size()) break;
                const V3 d = unit({e[0] - q[0], 0, e[1] - q[1]}), s{d.z, 0, -d.x};
                const float g1 = ground(e[0], e[1]);
                for (int k = 0; k < 3; k++) {
                    const float up = 68 - 22.5f * float(k), out = ((int(i) + k) % 2 ? 1.f : -1.f) * 5;
                    bar(of(board(), "fence rail", kBark), V3{q[0], g + up + roll(-1.5f, 1.5f), q[1]} - d * (wall && !i ? 0 : 9 + roll(-3, 3)) + s * out, V3{e[0], g1 + up + roll(-1.5f, 1.5f), e[1]} + d * (9 + roll(-3, 3)) + s * out, {0, 1, 0}, 13, 8, 0.02f, 0.2f);
                }
                line(q[0], q[1], e[0], e[1], 12);
            }
        }
    }
    // Two square posts and a beam over them.
    void gate(V3 a, V3 b) {
        shade = 1.6f;
        const V3 d = unit(b - a);
        for (V3 q : {a, b}) {
            bar(of(board(), "gate post", kBark), {q.x, GROUND - 10, q.z}, {q.x, 88, q.z}, d, 24, 22, 0.006f, 0.12f);
            r.blocks.push_back({q.x, q.z, 0, 0, 15});
        }
        bar(of(board(), "gate beam", kBark), V3{a.x, 95, a.z} - d * 58, V3{b.x, 95, b.z} + d * 58, {0, 1, 0}, 17, 22, 0.006f, 0.15f);
    }

    // Upright boards from a to b, with gaps that let the light through; `top` how high at each place. skip: from and to, where some are missing.
    void boarded(Flat a, Flat b, const std::function<float(float, float)>& top, float wide, Flat skip = {0, 0}) {
        const V3 A{a[0], 0, a[1]}, B{b[0], 0, b[1]}, d = unit(B - A);
        const float L = length(B - A);
        const int n = int(std::lround(L / wide));
        for (int i = 0; i < n; i++) {
            const float at = L * (float(i) + 0.5f) / float(n), w = L / float(n) - roll(1.5f, 6.5f);
            if (at > skip[0] && at < skip[1]) continue;
            const V3 q = A + d * (at + roll(-1, 1));
            shade = roll(1.3f, 1.95f);
            bar(of(board(), "board", kBark), {q.x, ground(q.x, q.z) - 6 + roll(0, 4), q.z}, {q.x + roll(-1.5f, 1.5f), top(q.x, q.z), q.z}, d, w, 5, 0.022f, 0.12f);
        }
        line(a[0], a[1], b[0], b[1], 12);
    }
    void shed() {
        dice = 4242;
        auto under = [](float x, float z) { return roofAt(x, z) - 4; };
        boarded(BL, BR, under, 32);
        boarded(BR, FR, under, 31);
        boarded(FL, BL, [](float x, float z) { return roofAt(x, z) - 5; }, 30.4f, {116, 176});
        const V3 fl{FL[0], 0, FL[1]}, bl{BL[0], 0, BL[1]}, br{BR[0], 0, BR[1]}, fr{FR[0], 0, FR[1]};
        const V3 left = unit(bl - fl), back = unit(br - bl), right = unit(fr - br);
        const V3 inLeft{ACROSS.x, 0, ACROSS.z}, inBack{back.z, 0, -back.x}, inRight = ACROSS * -1.f;
        auto beam = [&](const char* name, V3 p, V3 q, float high, float thick, float dark) { shade = dark * 1.7f, bar(of(board(), name, kBark), p, q, {0, 1, 0}, high, thick, 0.012f, 0.16f); };
        auto up = [](V3 p, float y) { return V3{p.x, y, p.z}; };
        // The back wall's rail inside, the right one's: inside high up, outside low down; the left one's two, and its brace.
        beam("shed rail", up(bl + back * 6 + inBack * 7, 65), up(br - back * 4 + inBack * 7, 65), 13, 8, 0.8f);
        beam("shed rail", up(br + right * 6 + inRight * 9, 125), up(fr + inRight * 9, 125), 22, 13, 0.9f);
        beam("shed rail", up(br + inRight * -7, -47), up(fr + inRight * -7, -47), 13, 8, 0.8f);
        beam("shed rail", up(fl + left * 55 - inLeft * 7, -44), up(bl - inLeft * 7, -36), 17, 9, 0.9f);
        beam("shed rail", up(fl + left * 60 + inLeft * 8, -72), up(bl + inLeft * 8, -68), 12, 8, 0.8f);
        beam("shed brace", up(fl + left * 30 + inLeft * 8, 38), up(fl + left * 210 + inLeft * 8, -62), 12, 8, 0.8f);
        // The roof: a beam under its middle from the back wall out to the front, and planks up the slope.
        const V3 m0 = bl + back * 372.f, m1{322, 0, -1452};
        beam("roof beam", up(m0, roofAt(m0.x, m0.z) - 19), up(m1, roofAt(m1.x, m1.z) - 19), 24, 17, 0.7f);
        const V3 slope = unit(V3{ACROSS.x, 0.2616f, ACROSS.z}), front0{-262, 0, -1412}, front1{672, 0, -1378}, rear0 = bl + (bl - fl) * 0.05f, rear1 = br + ALONG * 26.f + ACROSS * 14.f;
        const float s0 = std::min(dot(front0, ALONG), dot(front1, ALONG)), s1 = dot(rear1, ALONG);
        for (float s = s0 + 8; s < std::max(s1, dot(rear0, ALONG)); s += 16.2f) {
            float from = -1130, to = -276;   // along ACROSS
            // Cut off by the front edge and by the back wall.
            for (int k = 0; k < 2; k++) {
                const V3 p = k ? rear0 : front0, q = k ? rear1 : front1, e = q - p;
                const float ds = dot(e, ALONG), da = dot(e, ACROSS), at = dot(p, ACROSS) + da * (s - dot(p, ALONG)) / ds;
                if (k == 0 && s < dot(front0, ALONG)) from = std::max(from, at);
                if (k == 0 && s > dot(front0, ALONG)) from = std::max(from, -1130.f);
                if (k == 1 && s > dot(rear0, ALONG)) from = std::max(from, at);
            }
            if (const float end = dot(front1, ALONG), wallEnd = dot(fr, ALONG); s < wallEnd) to = -276 + (dot(front1, ACROSS) + 276) * (wallEnd - s) / (wallEnd - end);
            from += roll(-9, 5), to += roll(-3, 6);
            if (to - from < 25) continue;
            const V3 a = ACROSS * from + ALONG * s, b = ACROSS * to + ALONG * s;
            shade = roll(1.0f, 1.7f);
            const float lift = 3 + roll(-1, 1);
            bar(of(board(), "roof plank", kBark), {a.x, roofAt(a.x, a.z) + lift, a.z}, {b.x, roofAt(b.x, b.z) + lift, b.z}, cross(slope, unit(cross(slope, ALONG)) * -1.f), 16.6f, 5, 0.008f, 0.15f);
        }
    }

    // A bowl hewn out of one piece of wood: uneven, its outside and its inside each from a piece of the picture of it.
    void bowl(const char* name, V3 c, float rad, float high, int outside, int within) {
        constexpr int N = 144;
        shade = 1;
        auto rim = [](float t) { return 1 + 0.022f * std::sin(t * 2 + 0.6f) + 0.012f * std::sin(t * 5 + 2) + 0.006f * std::sin(t * 13); };
        auto cuts = [](float t, float d) { return 0.011f * std::min(1.f, d * 5) * std::sin(t * 17 + 3 * std::sin(d * 7)) * std::sin(d * 23 + 2 * std::sin(t * 3)); };   // (what the knife left)
        for (int in = 0; in < 2; in++) {
            Patch& p = of(in ? within : outside, name, kBark);
            const Patch& q = r.patches[size_t(p.like)];
            const int rows = in ? 40 : 44;
            const uint32_t base = uint32_t(p.v.size());
            auto at = [&](int j, int i) {
                const float t = 2 * PI * float(i) / N, d = float(j) / float(rows);   // d: 0 at the rim, 1 in the middle below
                float R, y;
                if (!in) {
                    const float a = d * PI / 2 * 1.02f;                              // round, on a small flat foot
                    R = rad * std::pow(std::max(0.f, std::cos(std::min(a, PI / 2))), 0.80f), y = high * (1 - std::pow(std::sin(std::min(a, PI / 2)), 0.92f));
                    if (y < 1.2f) y = 0.4f;
                } else {
                    const float a = d * PI / 2;
                    R = (rad - 4.2f) * std::cos(a), y = high - (high - 6) * std::pow(std::sin(a), 0.95f);
                    if (j < 4) R += (rad - (rad - 4.2f)) * std::pow(1 - float(j) / 4, 2.f), y = high + 1.5f * std::sin(PI * float(j) / 4) * 0.6f - (j ? (high - 6) * 0.02f * float(j) : 0);   // the rounded rim
                }
                const float k = rim(t) + cuts(t, d) * (d < 0.95f);
                return V3{c.x + std::sin(t) * R * k, c.y + y + (1.6f * std::sin(t * 2 + 1.1f) + 0.7f * std::sin(t * 3)) * (1 - d) * (1 - d), c.z + std::cos(t) * R * k};
            };
            std::vector<float> down(size_t(rows) + 1, 0.f);
            for (int j = 1; j <= rows; j++) down[size_t(j)] = down[size_t(j) - 1] + length(at(j, 0) - at(j - 1, 0));
            for (int j = 0; j <= rows; j++)
                for (int i = 0; i <= N; i++) {
                    const V3 a = at(j, (i + 1) % N) - at(j, (i + N - 1) % N), b = at(std::min(j + 1, rows), i % N) - at(std::max(j - 1, 0), i % N);
                    V3 n = unit(cross(b, a));
                    if (length(cross(b, a)) < 1e-3f) n = {0, in ? 1.f : -1.f, 0};
                    if (!in && dot(n, at(j, i % N) - (c + V3{0, high, 0})) < 0) n = n * -1;
                    if (in && dot(n, c + V3{0, high * 2.2f, 0} - at(j, i % N)) < 0) n = n * -1;
                    // Outside the piece goes round it, to and fro; inside it lies flat over it: nowhere a seam, nowhere drawn out.
                    const V3 q3 = at(j, i % N) - c;
                    const float u = in ? fold(q3.x + rad, q.w) : fold(float(i) / N * std::max(2.f, std::round(2 * PI * rad / q.w / 2) * 2) * q.w, q.w), v = in ? fold(q3.z + rad + (high - q3.y) * 0.4f, q.h) : fold(down[size_t(j)], q.h);
                    p.v.push_back({at(j, i % N), n, u, v, 0, in ? 0.62f + 0.33f * float(rows - j) / float(rows) : 0.95f - 0.35f * float(j) / float(rows)});
                    if (i && j) { const uint32_t k = base + uint32_t(j * (N + 1) + i), w = N + 1; p.tri.insert(p.tri.end(), {k - w - 1, k - w, k, k - w - 1, k, k - 1}); }
                }
        }
    }
};
}  // namespace

Room kennel() {
    Kennel m;
    Room& r = m.r;
    m.lay = {GROUND, {100, -1020, 560, 400}, smooth(SHORE, 8)};
    m.lay.mounds = {{1280, -2542, 300, 170, 66, 0.35f}, {-1230, -2715, 150, 150, 56, 0}, {1797, -4214, 140, 110, 64, 0.4f}};
    m.west = -2900, m.east = 4000, m.south = -6500, m.north = 700, m.middle = MIDDLE, m.size = SIZE;
    r.x0 = -2500, r.x1 = 3300, r.z0 = -5250, r.z1 = 400, r.floor = GROUND;
    r.lens = {227.41f, 272.9f, 161.73f, 97.94f, 0.12f * PI / 180};
    r.outdoors = true, r.eye = -GROUND, r.high = 520, r.water = GROUND - 3, r.flat = m.lay.house;
    r.ground = [lay = m.lay](float x, float z) { return lay.at(x, z); };
    r.mountains = mountains, r.skyline = skyline;
    r.grows = [shore = m.lay.shore](float x, float z) { return fromRoad(x, z) > 128 && inside(shore, x, z) < -22; };
    r.start = {-930, 0, -4500}, r.startYaw = -4, r.startPitch = 2;
    r.doors = {{-2000, -5230, 400, -5120, {0, 0, -1}, "farm", 300, 110, 181}, {3200, -3480, 3303, -3203, {1, 0, 0}, "", 0, 0, 0, "The pasture beyond this gate isn't built yet."}};
    r.round = {{-930, 0, -4500}, {-1040, 0, -3400}, {-600, 0, -3230}, {141, 0, -3150}, {141, 0, -2800}, {-900, 0, -2300}, {-500, 0, -1600}, {330, 0, -1290}, {-250, 0, -1150}, {1000, 0, -1800}, {1000, 0, -2650}, {141, 0, -2800},
               {141, 0, -3150}, {1900, 0, -3270}, {3150, 0, -3350}, {2300, 0, -3000}, {1900, 0, -2000}, {800, 0, -700}, {-500, 0, -300}, {-1700, 0, -1500}, {-1900, 0, -2300}};

    // Bark, planks, leaves and rock out of the pictures that have them largest.
    m.bark = m.piece("bark", 119, {13, 60, 9, 145, 22, 145, 22, 60}, 134, 26, 2.6f);
    m.fine = m.piece("fine bark", 119, {285, 96, 285, 147, 291, 147, 290, 96}, 88, 12, 3);
    for (const std::array<float, 8>& q : {std::array<float, 8>{77.5f, 2, 77.5f, 168, 92, 168, 92, 2}, {115.5f, 2, 115.5f, 169, 128.5f, 169, 128.5f, 2}, {151, 2, 151, 170, 164, 170, 164, 2}, {172, 2, 172, 171, 185, 171, 185, 2}, {188, 2, 188, 172, 204, 172, 204, 2}, {97, 2, 97, 168, 111, 168, 111, 2}})
        m.boards.push_back(m.piece("board", 3, q, 190, (q[4] - q[0]) * 1.35f, 2.6f));
    m.whole = true;
    m.plank = m.boards[0];
    m.blade = m.piece("blade", 90, {120, 128, 200, 128, 200, 146, 120, 146}, 150, 34, 2);
    m.rock = m.piece("rock", 113, {150, 70, 226, 70, 226, 100, 150, 100}, 260, 100, 1);
    const int outside = m.piece("bowl outside", 5, {236, 172, 310, 172, 296, 190, 252, 190}, 74, 24, 5), within = m.piece("bowl inside", 5, {252, 156, 298, 156, 298, 163, 252, 163}, 46, 18, 5);
    r.patches[size_t(outside)].object = r.patches[size_t(within)].object = 21;

    m.land();
    m.pond();
    m.fence();
    m.gate({16, 0, -2968}, {266, 0, -2970});
    m.gate({3303, 0, -3481}, {3303, 0, -3200});
    m.line(3303, -3481, 3303, -3200, 12);
    m.shed();
    m.line(1100, -2480, 1460, -2600, 110), m.line(-1230, -2715, -1230, -2715, 100), m.line(1797, -4214, 1797, -4214, 100);
    // One can't walk up the mountains.
    for (float a = 0; a < 360; a += 3) {
        const float t = a * PI / 180, u = t + 3 * PI / 180, d0 = mountains(t, -60) - 40, d1 = mountains(u, -60) - 40;
        m.line(MIDDLE.x + d0 * std::sin(t), MIDDLE.z + d0 * std::cos(t), MIDDLE.x + d1 * std::sin(u), MIDDLE.z + d1 * std::cos(u), 30);
    }

    // Trees: where they stand, how thick, how high.
    const float trees[][4] = {{970, -1313, 20, 430}, {-940, -1669, 8, 340}, {-1266, -2147, 8, 340}, {-1347, -1362, 8, 340}, {935, -2830, 17, 400}, {1450, -2143, 8, 340}, {-175, -3065, 7, 330}, {37, -3499, 8, 330},
                              {-1267, -3262, 9, 350}, {-1204, -3731, 7, 350}, {-660, -3700, 15, 420}, {645, -3595, 15, 400}, {1330, -3750, 8, 340}, {1844, -3850, 9, 350}, {1981, -3468, 9, 340}, {1410, -4320, 8, 340},
                              {2479, -3733, 9, 350}, {3110, -3597, 9, 360}, {-1106, -4267, 9, 350}, {-320, -5080, 9, 350}, {-659, -5657, 9, 350}, {4804, -2800, 10, 360}};
    uint32_t n = 101;
    for (const auto& t : trees) m.tree(t[0], t[1], t[2], t[3] / 1.18f, n++);
    for (const auto& t : {std::array<float, 3>{-1367, -3568, 0.42f}, {-1703, -3479, 0.45f}, {-1516, -3430, 0.40f}, {-1477, -3002, 0.45f}, {-1126, -3046, 0.40f}, {-765, -3009, 0.36f}, {469, -3058, 0.36f}, {1126, -3398, 0.42f}, {1011, -3866, 0.42f},
                          {788, -3467, 0.42f}, {384, -3459, 0.40f}, {-813, -4195, 0.42f}, {3165, -3618, 0.42f}, {3122, -3154, 0.42f}, {725, -1494, 0.40f}, {695, -2226, 0.42f}})
        m.agave(t[0], t[1], t[2] * 0.85f, n++);

    m.bowl("bowl", {425, GROUND - 2.5f, -1215}, 43, 34, outside, within);
    r.things = {{21, "bowl", {425, GROUND + 25, -1215}}};
    return std::move(m.r);
}
