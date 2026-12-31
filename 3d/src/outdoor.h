// What the places out of doors are built with: ground, water, mountains and sky, trees and plants.
#pragma once
#include "maker.h"

// A smooth closed line through the shore's points.
inline std::vector<Flat> smooth(const std::vector<Flat>& c, int each) {
    std::vector<Flat> out;
    const size_t n = c.size();
    for (size_t i = 0; i < n; i++)
        for (int k = 0; k < each; k++) {
            const Flat &a = c[(i + n - 1) % n], &b = c[i], &d = c[(i + 1) % n], &e = c[(i + 2) % n];
            const float t = float(k) / float(each);
            Flat q;
            for (size_t j = 0; j < 2; j++) q[j] = b[j] + 0.5f * t * (d[j] - a[j] + t * (2 * a[j] - 5 * b[j] + 4 * d[j] - e[j] + t * (3 * (b[j] - d[j]) + e[j] - a[j])));
            out.push_back(q);
        }
    return out;
}
// How far inside the line a place is (outside: less than 0).
inline float inside(const std::vector<Flat>& c, float x, float z) {
    float least = 1e18f;
    bool in = false;
    for (size_t i = 0, j = c.size() - 1; i < c.size(); j = i++) {
        const float ax = c[j][0], az = c[j][1], dx = c[i][0] - ax, dz = c[i][1] - az;
        const float t = std::clamp(((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz), 0.f, 1.f);
        const float ex = ax + dx * t - x, ez = az + dz * t - z;
        least = std::min(least, ex * ex + ez * ez);
        if ((c[i][1] > z) != (az > z) && x < ax + dx * (z - az) / dz) in = !in;
    }
    return in ? std::sqrt(least) : -std::sqrt(least);
}
// How far a place is from a line through points.
inline float away(const std::vector<Flat>& line, float x, float z) {
    float least = 1e18f;
    for (size_t i = 0; i + 1 < line.size(); i++) {
        const float ax = line[i][0], az = line[i][1], dx = line[i + 1][0] - ax, dz = line[i + 1][1] - az;
        const float t = std::clamp(((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz), 0.f, 1.f), ex = ax + dx * t - x, ez = az + dz * t - z;
        least = std::min(least, ex * ex + ez * ez);
    }
    return std::sqrt(least);
}
// The ground's own rise and fall; none where one looks for it flat. (The same in grass.vert.)
inline float rise(float x, float z) {
    return 3.2f * std::sin(x * 0.0131f + 1.3f) * std::sin(z * 0.0117f) + 1.7f * std::sin(x * 0.031f + z * 0.022f) * std::sin(z * 0.037f - x * 0.012f + 2);
}

// How far off mountains are, at an angle about their middle and a height, by a table of 30 angles and five heights.
inline float offAt(const float (&UP)[5], const float (&FAR)[30][5], float angle, float y) {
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
// How high they are, by a table of 120 angles.
inline float highAt(const float (&HIGH)[120], float angle) {
    float a = std::fmod(angle / (2 * PI) * 120 + 240, 120.f);
    const int i = int(a) % 120;
    a -= std::floor(a);
    return HIGH[i] + (HIGH[(i + 1) % 120] - HIGH[i]) * a + 15;
}

constexpr float OUT = 9000;   // how far off the sky is, and mountains whose own distance isn't known

// How the ground lies.
struct Lay {
    float level = 0;                        // its height
    std::array<float, 4> house{};           // flat there: about x z, so far to each side
    std::vector<Flat> shore;                // the pond's
    struct Mound { float x, z, rx, rz, high, turn; };
    std::vector<Mound> mounds{};             // hillocks of earth (the grass that grass.vert makes stays under them)
    float at(float x, float z) const {
        float up = 0;
        for (const Mound& m : mounds) {
            const float S = std::sin(m.turn), C = std::cos(m.turn), dx = x - m.x, dz = z - m.z, a = (dx * C - dz * S) / m.rx, b = (dx * S + dz * C) / m.rz, d = 1 - a * a - b * b;
            if (d > 0) up += m.high * d * std::sqrt(d) * (1 + 0.08f * std::sin(a * 7 + b * 4));
        }
        const float in = inside(shore, x, z), flat = std::clamp(std::max({(std::fabs(x - house[0]) - house[2]) / 200, (std::fabs(z - house[1]) - house[3]) / 200, 0.f}), 0.f, 1.f);
        const float dip = in > -30 ? std::clamp((in + 30) / 160, 0.f, 1.f) : 0;
        return level + up + rise(x, z) * flat * (1 - std::min(1.f, dip * 4)) - 45 * dip * dip * (3 - 2 * dip);
    }
};

struct Outdoor : Maker {
    Lay lay;
    float west = 0, east = 0, south = 0, north = 0;   // the ground near by
    V3 middle;                                        // of the mountains' ring
    float size = 1;                                   // how large the place's things are in its units: the farm's 1
    int bark = 0, fine = 0, plank = 0, blade = 0, rock = 0;

    float ground(float x, float z) const { return lay.at(x, z); }

    // ---- trees
    void leaf(Patch& p, V3 at, V3 way, V3 up, float len, float wide, float sway) {
        const Patch& q = r.patches[size_t(p.like)];
        way = unit(way);
        const V3 s = unit(cross(way, up)), n = cross(s, way);
        const uint32_t k = uint32_t(p.v.size());
        const float u = roll(0, q.w * 0.7f), v = roll(0.1f, 0.6f) * q.h, du = q.w * 0.3f, dv = q.h * 0.3f;
        const float own = roll(0.65f, 1.3f);
        const V3 mid = at + way * (len * 0.45f) - n * (len * 0.05f);
        p.v.push_back({at, n, u, v + dv / 2, sway, own});
        p.v.push_back({mid + s * (wide / 2) + n * (wide * 0.18f), unit(n - s * 0.35f), u + du / 2, v, sway, own});
        p.v.push_back({mid, n, u + du / 2, v + dv / 2, sway, own});
        p.v.push_back({mid - s * (wide / 2) + n * (wide * 0.18f), unit(n + s * 0.35f), u + du / 2, v + dv, sway, own});
        p.v.push_back({at + way * len - n * (len * 0.12f), n, u + du, v + dv / 2, sway, own});
        p.tri.insert(p.tri.end(), {k, k + 1, k + 2, k, k + 2, k + 3, k + 1, k + 4, k + 2, k + 2, k + 4, k + 3});
    }
    struct Kindof { float tall, thick, fork, spread; int limbs; };
    void branch(size_t wood, size_t green, V3 at, V3 way, float rad, float len, int left, float tall, float base, bool limb = false) {
        std::vector<V3> pts = {at};
        std::vector<float> rs = {limb ? rad * 0.75f : rad};   // (a limb begins as part of the trunk, and bends out of it)
        const V3 out = way;
        if (limb) way = {0, 1, 0};
        const int n = limb ? std::max(12, int(len / (rad * 0.55f))) : std::max(3, int(len / (32 * size)));
        const float to = left ? 0.66f : 0.25f;
        V3 bend{roll(-1, 1), 0, roll(-1, 1)};
        for (int i = 1; i <= n; i++) {
            way = unit(way + bend * (0.05f + 0.05f * roll()) + V3{0, 0.03f, 0} * (left > 1 ? 1.f : -0.9f) + V3{roll(-1, 1), roll(-1, 1), roll(-1, 1)} * 0.05f);
            if (limb && i <= 8) way = unit(mix({0, 1, 0}, out, 0.125f * float(i)));
            at = at + way * (len / float(n));
            pts.push_back(at), rs.push_back(rad * (1 + (to - 1) * float(i) / float(n)) * (limb && i < 7 ? 0.75f + 0.42f * std::sin(PI / 8.4f * float(i)) : 1.f));
        }
        const float s0 = std::clamp((pts[0].y - base) / tall, 0.f, 1.f), s1 = std::clamp((at.y - base) / tall, 0.f, 1.f);
        pole(r.patches[wood], pts, rs, rad > 14 * size ? 20 : rad > 5 * size ? 10 : 6, s0 * s0 * 0.5f, s1 * s1 * 0.5f);
        if (!left || left == 1)
            for (int i = 0; i < (left ? 10 : 20); i++) {   // leaves about its end
                const float t = roll(left ? 0.4f : 0.15f, 1);
                const size_t j = std::min(pts.size() - 2, size_t(t * float(pts.size() - 1)));
                const V3 q = mix(pts[j], pts[j + 1], t * float(pts.size() - 1) - float(j));
                const V3 d = unit(way * 0.7f + V3{roll(-1, 1), roll(-0.35f, 0.5f), roll(-1, 1)});
                const float big = roll(0.7f, 1.35f);
                leaf(r.patches[green], q, d, {roll(-0.5f, 0.5f), 1, roll(-0.5f, 0.5f)}, 19 * big * size, 10 * big * size, std::min(0.99f, s1 * s1 * 0.5f + 0.18f + 0.1f * roll()));
            }
        if (!left) return;
        const int many = 2 + (roll() < 0.65f);
        const float turn = roll(0, 2 * PI);
        const V3 a = unit(std::fabs(way.y) < 0.9f ? cross(way, {0, 1, 0}) : cross(way, {1, 0, 0})), b = cross(way, a);
        for (int i = 0; i < many; i++) {
            const float g = turn + 2 * PI * (float(i) + roll(-0.2f, 0.2f)) / float(many), open = roll(0.45f, 0.85f);
            branch(wood, green, at, way + (a * std::cos(g) + b * std::sin(g)) * open, rs.back() * roll(0.72f, 0.88f), len * roll(0.62f, 0.82f), left - 1, tall, base);
        }
    }
    void tree(float x, float z, float thick, float tall, uint32_t seed) {
        shade = 1;
        dice = seed * 7919 + 13;
        const float base = ground(x, z) - 6;
        const size_t wood = r.patches.size();
        of(thick > 30 * size ? bark : fine, "tree wood", kBark).loose = true;
        const size_t green = r.patches.size();
        of(blade, "tree leaves", kLeaf).loose = true;
        tall *= 1.18f;
        const float fork = tall * roll(0.17f, 0.25f);
        const V3 lean{roll(-0.09f, 0.09f), 1, roll(-0.09f, 0.09f)};
        std::vector<V3> pts;
        std::vector<float> rs;
        for (int i = 0; i <= 12; i++) {   // the trunk, wider at its foot
            const float t = float(i) / 12;
            pts.push_back(V3{x, base, z} + lean * (fork * t) + V3{std::sin(t * 3) * thick * 0.08f, 0, std::cos(t * 3) * thick * 0.06f});
            rs.push_back(thick * (0.86f - 0.12f * t + 0.45f * std::exp(-t * 11)));
        }
        const V3 end = pts.back();
        for (float t = 15; t <= 90; t += 15) pts.push_back(end + lean * (thick * 0.4f * std::sin(t * PI / 180))), rs.push_back(thick * std::max(0.02f, 0.74f * std::cos(t * PI / 180)));   // (closed at its top, between the limbs)
        pole(r.patches[wood], pts, rs, thick > 30 * size ? 28 : 16);
        const int limbs = thick > 30 * size ? 3 : 2 + (roll() < 0.5f), levels = tall > 560 * size ? 4 : 3;
        const float turn = roll(0, 2 * PI);
        for (int i = 0; i < limbs; i++) {
            const float g = turn + 2 * PI * (float(i) + roll(-0.15f, 0.15f)) / float(limbs), open = roll(0.5f, 0.95f);
            branch(wood, green, end - lean * (thick * 0.9f) + V3{std::cos(g), 0, std::sin(g)} * (thick * 0.13f), {std::cos(g) * open, 1, std::sin(g) * open}, thick * roll(0.5f, 0.62f), tall * roll(0.25f, 0.30f), levels, tall, base, true);
        }
        r.veils.push_back({{x, base + tall * 0.70f, z}, tall * 0.55f, tall * 0.42f, true}), r.veils.push_back({{x, base + tall * 0.3f, z}, thick * 1.6f, tall * 0.4f, true});
        r.blocks.push_back({x, z, 0, 0, thick * 1.05f});
    }
    // ---- plants
    // A long leaf like a sword's, out and up from `at`, bent over by its weight.
    void sword(Patch& p, V3 at, float turn, float rise_, float len, float wide, float droop, float sway) {
        const Patch& q = r.patches[size_t(p.like)];
        constexpr int N = 9;
        const uint32_t k = uint32_t(p.v.size());
        const V3 s{std::cos(turn), 0, -std::sin(turn)};
        V3 c = at;
        float a = rise_;
        const float own = roll(0.7f, 1.25f);
        const float v0 = roll(0, 0.25f) * q.h, v1 = q.h - roll(0, 0.25f) * q.h;
        for (int j = 0; j <= N; j++) {
            const float t = float(j) / N;
            const V3 d{std::sin(turn) * std::cos(a), std::sin(a), std::cos(turn) * std::cos(a)}, n = unit(cross(s, d) * -1.f);
            const float w = wide * std::min(1.f, 0.45f + t * 2.2f) * std::sqrt(std::max(0.f, 1 - std::pow(t, 2.6f))) / 2;
            for (int i = 0; i < 3; i++) p.v.push_back({c + s * (w * float(i - 1)) + n * (i == 1 ? -w * 0.35f : 0), unit(n + s * (0.5f * float(1 - i))), q.w * t, i == 0 ? v0 : i == 1 ? (v0 + v1) / 2 : v1, std::min(0.99f, sway * t * t), own * (0.5f + 0.5f * std::min(1.f, t * 2.5f))});
            if (j) for (uint32_t i = 0; i < 2; i++) { const uint32_t o = k + uint32_t(j) * 3 + i; p.tri.insert(p.tri.end(), {o - 3, o - 2, o + 1, o - 3, o + 1, o}); }
            c = c + d * (len / N), a -= droop * (0.4f + t) / N;
        }
    }
    void agave(float x, float z, float big, uint32_t seed) {
        dice = seed * 104729 + 7;
        Patch& p = of(blade, "agave", kBlade);
        p.loose = true;
        const V3 at{x, ground(x, z) - 4, z};
        r.veils.push_back({{x, at.y + 20 * big, z}, (size < 1 ? 250 : 185) * big, 130 * big});
        for (int i = 0; i < (size < 1 ? 60 : 120); i++) {
            const float out = std::sqrt(roll()), turn = 2 * PI * (float(i) * 0.618034f) + roll(-0.2f, 0.2f);
            sword(p, at + V3{std::sin(turn) * out * 14 * big, 0, std::cos(turn) * out * 14 * big}, turn, 1.22f - 1.14f * std::pow(out, 0.8f) + roll(-0.1f, 0.1f), big * roll(130, 260), std::sqrt(big) * roll(10, 17), roll(0.55f, 1.4f), 0.45f);
        }
        r.blocks.push_back({x, z, 0, 0, 20 * big});
    }
    void bamboo(float x, float z, float tall, uint32_t seed) {
        dice = seed * 31337 + 3;
        const float base = ground(x, z) - 3;
        const size_t stem = r.patches.size();
        of(blade, "bamboo stem", kBlade).loose = true;
        const size_t green = r.patches.size();
        of(blade, "bamboo leaves", kBlade).loose = true;
        for (int i = 0; i < 11; i++) {
            const float turn = roll(0, 2 * PI), open = roll(0.05f, 0.62f), high = tall * roll(0.72f, 1);
            std::vector<V3> pts;
            std::vector<float> rs;
            for (int j = 0; j <= 10; j++) {
                const float t = float(j) / 10;
                pts.push_back({x + std::sin(turn) * (3 + high * open * t * t), base + high * t, z + std::cos(turn) * (3 + high * open * t * t)});
                rs.push_back(2.1f - 1.4f * t);
            }
            pole(r.patches[stem], pts, rs, 6, 0, 0.7f);
            for (int j = 0; j < 46; j++) {
                const float t = std::pow(roll(0.12f, 1), 0.5f);
                const size_t k = std::min(size_t(9), size_t(t * 10));
                sword(r.patches[green], mix(pts[k], pts[k + 1], t * 10 - float(k)), roll(0, 2 * PI), roll(-0.3f, 0.95f), roll(24, 44), roll(5, 8), roll(0.2f, 1.3f), 0.3f);
                for (size_t v = r.patches[green].v.size() - 30; v < r.patches[green].v.size(); v++) r.patches[green].v[v].sway = std::min(0.99f, 0.7f * t + r.patches[green].v[v].sway);
            }
        }
        r.veils.push_back({{x, base + tall * 0.62f, z}, tall * 0.4f, tall * 0.45f});
        r.blocks.push_back({x, z, 0, 0, 10});
    }
    void fern(Patch& p, float x, float z, float big) {
        const V3 at{x, ground(x, z) - 2, z};
        for (int i = 0; i < 34; i++) {
            const float out = roll(), turn = 2 * PI * (float(i) * 0.618034f) + roll(-0.3f, 0.3f);
            sword(p, at, turn, 1.4f - 0.95f * out, big * roll(34, 58), big * roll(4, 7), roll(0.4f, 1.2f), 0.4f);
        }
    }

    // ---- the ground, near and far
    void land() {
        constexpr float CELL = 32;
        const int nx = int((east - west) / CELL), nz = int((north - south) / CELL);
        Patch& p = add("ground", 0.62f);
        for (int j = 0; j <= nz; j++)
            for (int i = 0; i <= nx; i++) {
                const float x = west + (east - west) * float(i) / float(nx), z = south + (north - south) * float(j) / float(nz);
                p.v.push_back({{x, ground(x, z), z}, {}, x - west, z - south});
            }
        const uint32_t w = uint32_t(nx) + 1;
        for (uint32_t j = 0; j <= uint32_t(nz); j++)
            for (uint32_t i = 0; i < w; i++) {
                const uint32_t k = j * w + i;
                const V3 a = p.v[i + 1 < w ? k + 1 : k].p - p.v[i ? k - 1 : k].p, b = p.v[j < uint32_t(nz) ? k + w : k].p - p.v[j ? k - w : k].p;
                p.v[k].n = unit(cross(b, a));
                if (i && j) p.tri.insert(p.tri.end(), {k - w - 1, k - w, k, k - w - 1, k, k - 1});
            }
        p.w = east - west, p.h = north - south;
        p.material = kGround, p.robust = p.strict = true, p.stuff = kGrass;
        const float O = OUT + (r.endless ? 4200 : 60);   // (that ring goes along with the eye)
        Patch& far = wall("far ground", cut({middle.x - O, middle.z - O, middle.x + O, middle.z + O}, {{west + 8, south + 8, east - 8, north - 8}}, 420),
                          [this](float x, float z) { return V3{x, lay.level - 1.5f, z}; }, {0, 1, 0}, r.endless ? 0.05f : 0.085f);
        far.material = kGround, far.robust = far.strict = true, far.stuff = kGrass, far.plain = {0.37f, 0.38f, 0.31f};
        // The mountains and the sky's foot, as the pictures have them; and the sky over it, which the shader makes.
        // Near ones have a ring of their own, cut off along the top of them (bake.cpp finds it), before that of the hills and clouds far away.
        const float foot = lay.level - 40;
        auto ring = [&](const char* name, int N, int ROWS, float top, float tall, const std::function<float(float, float)>& off, const std::function<float(float, float)>& clear) {
            Patch& m = add(name, 5400 / (2 * PI * OUT));
            for (int j = 0; j <= ROWS; j++)
                for (int i = 0; i <= N; i++) {
                    const float a = 2 * PI * float(i) / float(N) + PI, t = float(j) / float(ROWS), y = top + (foot - top) * t, far_ = off(a, y);   // (its seam is behind the house)
                    m.v.push_back({{middle.x + far_ * std::sin(a), y, middle.z + far_ * std::cos(a)}, {-std::sin(a), 0, -std::cos(a)}, 2 * PI * OUT * float(i) / float(N), (top - foot) * t * tall, clear(a, y)});
                    if (i && j) { const uint32_t k = uint32_t(j * (N + 1) + i), n = uint32_t(N); m.tri.insert(m.tri.end(), {k - n - 2, k - n - 1, k, k - n - 2, k, k - 1}); }
                }
            m.w = 2 * PI * OUT, m.h = (top - foot) * tall;
            m.material = kFar, m.plain = middle;
        };
        const float top = r.mountains ? 3900 : r.endless ? 3300 : 2650;
        ring(r.mountains ? "hills" : "mountains", 256, 12, top, 1, [](float, float) { return OUT; }, [&](float, float y) { return r.mountains ? std::clamp((y - 2300) / 1500, 0.f, 0.97f) : 0.f; });
        if (r.mountains) ring("mountains", 512, 60, 1700, 2.6f, r.mountains, [](float, float) { return 0.99f; });   // (near ones are larger than their place on the ring)
        Patch& d = add("sky", 0.0001f);
        for (int j = 0; j <= 16; j++)
            for (int i = 0; i <= 64; i++) {
                const float a = 2 * PI * float(i) / 64, e = PI / 2 * float(j) / 16;
                const V3 n{std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e)};
                d.v.push_back({V3{middle.x, top - 120, middle.z} + n * (OUT + 30), n * -1, 0, 0});
                if (i && j) { const uint32_t k = uint32_t(j * 65 + i); d.tri.insert(d.tri.end(), {k - 66, k - 65, k, k - 66, k, k - 1}); }
            }
        d.w = d.h = 1, d.material = kDome;
    }
    void pond() {
        constexpr float CELL = 25;
        float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
        for (const Flat& q : lay.shore) x0 = std::min(x0, q[0]), x1 = std::max(x1, q[0]), z0 = std::min(z0, q[1]), z1 = std::max(z1, q[1]);
        x0 -= 30, x1 += 30, z0 -= 30, z1 += 30;
        const int nx = int((x1 - x0) / CELL), nz = int((z1 - z0) / CELL);
        Patch& p = add("water", 0.4f);
        std::vector<int> id(size_t(nx + 1) * size_t(nz + 1), -1);
        auto at = [&](int i, int j) {
            int& k = id[size_t(j) * size_t(nx + 1) + size_t(i)];
            if (k < 0) {
                const float x = x0 + float(i) * CELL, z = z0 + float(j) * CELL;
                k = int(p.v.size()), p.v.push_back({{x, r.water, z}, {0, 1, 0}, x - x0, z - z0, std::clamp((r.water - ground(x, z)) / 42, 0.f, 0.99f)});
            }
            return uint32_t(k);
        };
        for (int j = 0; j < nz; j++)
            for (int i = 0; i < nx; i++) {
                if (inside(lay.shore, x0 + (float(i) + 0.5f) * CELL, z0 + (float(j) + 0.5f) * CELL) < -30) continue;
                const uint32_t a = at(i, j), b = at(i + 1, j), c = at(i + 1, j + 1), d = at(i, j + 1);
                p.tri.insert(p.tri.end(), {a, b, c, a, c, d});
            }
        p.w = float(nx) * CELL, p.h = float(nz) * CELL, p.material = kWater, p.robust = true;
        for (size_t i = 0; i < lay.shore.size(); i++) {
            const Flat &a = lay.shore[i], &b = lay.shore[(i + 1) % lay.shore.size()];
            line(a[0], a[1], b[0], b[1], 12);
        }
    }
    void line(float ax, float az, float bx, float bz, float rad) {   // one cannot step over it
        const int n = std::max(1, int(std::hypot(bx - ax, bz - az) / 22));
        for (int i = 0; i < n; i++) r.blocks.push_back({ax + (bx - ax) * float(i) / float(n), az + (bz - az) * float(i) / float(n), 0, 0, rad});
    }

    // A hill of rock behind the fence's corner.
    void hill(float x, float z, float rx, float rz, float high, float turn) {
        constexpr int N = 48;
        Patch& p = of(rock, "hill", kBark);
        const Patch& q = r.patches[size_t(rock)];
        const float S = std::sin(turn), C = std::cos(turn);
        for (int j = 0; j <= N; j++)
            for (int i = 0; i <= N; i++) {
                const float a = 2 * float(i) / N - 1, b = 2 * float(j) / N - 1, d = std::max(0.f, 1 - a * a - b * b);
                const float jag = 1 + 0.35f * std::sin(a * 9 + b * 5) * std::sin(b * 11 - a * 3) + 0.2f * std::sin(a * 23 + 2 * std::sin(b * 17));
                p.v.push_back({{x + a * rx * C + b * rz * S, lay.level - 10 + high * d * jag, z - a * rx * S + b * rz * C}, {}, fold((a + 1) * rx, q.w), fold((b + 1) * rz, q.h), 0, 0.85f});
            }
        for (uint32_t j = 0; j <= N; j++)
            for (uint32_t i = 0; i <= N; i++) {
                const uint32_t k = j * (N + 1) + i;
                const V3 a = p.v[i < N ? k + 1 : k].p - p.v[i ? k - 1 : k].p, b = p.v[j < N ? k + N + 1 : k].p - p.v[j ? k - N - 1 : k].p;
                p.v[k].n = unit(cross(b, a));
                if (p.v[k].n.y < 0) p.v[k].n = p.v[k].n * -1;
                if (i && j) p.tri.insert(p.tri.end(), {k - N - 2, k - N - 1, k, k - N - 2, k, k - 1});
            }
    }
};

// Where the fences and gates are of posts and rails: the kennel and the road.
struct Fenced : Outdoor {
    std::vector<int> boards;   // pieces of them, for others to be made of

    int board() { return boards[size_t(roll() * float(boards.size())) % boards.size()]; }

    // In stretches from post to post. bare: no post there, but a gate's, a wall, or another stretch's; flush: nor do the rails reach over it.
    void fence(const std::vector<std::vector<Flat>>& all, const std::function<bool(size_t, size_t)>& bare, const std::function<bool(size_t, size_t)>& flush) {
        dice = 99, shade = 1.5f;
        for (size_t n = 0; n < all.size(); n++) {
            const std::vector<Flat>& f = all[n];
            for (size_t i = 0; i < f.size(); i++) {
                const Flat q = f[i], b = f[i ? i - 1 : 0], e = f[std::min(i + 1, f.size() - 1)];
                const V3 way = unit({e[0] - b[0], 0, e[1] - b[1]});
                const float g = ground(q[0], q[1]);
                if (!bare(n, i)) {
                    const V3 lean{roll(-2, 2), 0, roll(-2, 2)};
                    bar(of(board(), "fence post", kBark), {q[0], g - 8, q[1]}, V3{q[0], g + 77 + roll(-2, 2), q[1]} + lean, way, 22, 20, 0.012f, 0.14f);
                }
                if (i + 1 == f.size()) break;
                const V3 d = unit({e[0] - q[0], 0, e[1] - q[1]}), s{d.z, 0, -d.x};
                const float g1 = ground(e[0], e[1]);
                for (int k = 0; k < 3; k++) {
                    const float up = 68 - 22.5f * float(k), out = ((int(i) + k) % 2 ? 1.f : -1.f) * 5;
                    bar(of(board(), "fence rail", kBark), V3{q[0], g + up + roll(-1.5f, 1.5f), q[1]} - d * (flush(n, i) ? 0 : 9 + roll(-3, 3)) + s * out, V3{e[0], g1 + up + roll(-1.5f, 1.5f), e[1]} + d * (9 + roll(-3, 3)) + s * out, {0, 1, 0}, 13, 8, 0.02f, 0.2f);
                }
                line(q[0], q[1], e[0], e[1], 12);
            }
        }
    }
    // Two square posts and a beam over them; round: a thicker one, that lies in forks at their tops.
    void gate(V3 a, V3 b, bool round = false) {
        shade = 1.6f;
        const V3 d = unit(b - a), s{d.z, 0, -d.x};
        for (V3 q : {a, b}) {
            bar(of(board(), "gate post", kBark), {q.x, lay.level - 10, q.z}, {q.x, 88, q.z}, d, 24, 22, 0.006f, 0.12f);
            r.blocks.push_back({q.x, q.z, 0, 0, 15});
            if (round) for (float k : {-1.f, 1.f}) bar(of(board(), "gate brace", kBark), V3{q.x, 72, q.z} + s * (11 * k), V3{q.x, 110, q.z} + s * (15 * k), d, 13, 7, 0.01f, 0.2f);
        }
        if (round) {
            const V3 from = V3{a.x, 93, a.z} - d * 42, to = V3{b.x, 93, b.z} + d * 42;
            std::vector<V3> at;
            std::vector<float> rs;
            for (int i = 0; i <= 24; i++) { const float t = float(i) / 24; at.push_back(mix(from, to, t) + V3{0, 1.4f * std::sin(t * 7), 0} + s * (1.2f * std::sin(t * 9))), rs.push_back(10.5f - 0.8f * t + 0.25f * std::sin(t * 31)); }
            pole(of(board(), "gate beam", kBark), at, rs, 20, 0, 0, true);
            return;
        }
        bar(of(board(), "gate beam", kBark), V3{a.x, 95, a.z} - d * 58, V3{b.x, 95, b.z} + d * 58, {0, 1, 0}, 17, 22, 0.006f, 0.15f);
    }
};
