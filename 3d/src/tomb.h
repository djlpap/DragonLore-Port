// What the burial chamber and the catacombs have in common: iron frames with a curved and pointed edge, skulls set into the walls,
// chains and boulders.
#pragma once
#include "maker.h"

// A smooth line through points, `n` pieces between two.
inline std::vector<Flat> smooth(const std::vector<Flat>& c, int n) {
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
inline std::vector<Flat> smooth(const std::vector<std::vector<Flat>>& parts, int n) {
    std::vector<Flat> o;
    for (const auto& p : parts) for (const Flat& q : smooth(p, n)) o.push_back(q);
    return o;
}
inline float height(const std::vector<Flat>& line, float r) {   // of a line whose first number goes down
    for (size_t i = 0; i + 1 < line.size(); i++) if (r >= line[i + 1][0]) return line[i][1] + (line[i + 1][1] - line[i][1]) * std::clamp((r - line[i][0]) / (line[i + 1][0] - line[i][0]), 0.f, 1.f);
    return line.back()[1];
}

struct Tomb : Maker {
    int iron = 0, old = 0, rock = 0;     // the pieces that these are made of
    int around = 88, down = 60;          // of how many pieces a skull is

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
        const int N = around, M = down;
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

    // ---- a boulder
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
};
