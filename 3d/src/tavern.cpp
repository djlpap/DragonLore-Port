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
    Patch& wall(const std::string& name, const std::vector<Box2>& parts, std::function<V3(float, float)> at, V3 n, float detail, bool flip = false) {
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
        if (flip) for (Vertex& q : p.v) q.u = p.w - q.u;
        return p;
    }
    // A wall with holes in it, cut into rectangles, none larger than `cell` if that is given.
    static std::vector<Box2> cut(Box2 all, const std::vector<Box2>& holes, float cell = 0) {
        std::vector<float> a = {all.a0, all.a1}, b = {all.b0, all.b1};
        for (const Box2& h : holes) a.insert(a.end(), {h.a0, h.a1}), b.insert(b.end(), {h.b0, h.b1});
        std::sort(a.begin(), a.end()), std::sort(b.begin(), b.end());
        for (auto* q : {&a, &b}) {
            const std::vector<float> from = *q;
            for (size_t i = 0; i + 1 < from.size() && cell > 0; i++) {
                const int n = int(std::ceil((from[i + 1] - from[i]) / cell));
                for (int k = 1; k < n; k++) q->push_back(from[i] + (from[i + 1] - from[i]) * float(k) / float(n));
            }
            std::sort(q->begin(), q->end());
        }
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
    // A corner of an outline, rounded: points on an arc about its middle, `r` of `full` out.
    static void corner(std::vector<V3>& out, V3 before, V3 at, V3 after, float full, float r, float turn) {
        constexpr int N = 5;
        V3 a = unit(at - before), b = unit(after - at), na = V3{-a.z, 0, a.x} * turn, nb = V3{-b.z, 0, b.x} * turn;   // outwards
        V3 m = (na + nb) * (1 / (1 + dot(na, nb)));   // where the two edges moved out by 1 meet
        const bool round = dot(cross(a, b), {0, 1, 0}) * turn < 0;
        for (int i = 0; i <= N; i++) {
            V3 n = round ? unit(mix(na, nb, float(i) / N)) : m;
            out.push_back(at - m * full + n * r);
        }
    }
    static std::vector<V3> outline(const std::vector<V3>& c, float full, float r) {
        float area = 0;
        for (size_t i = 0; i < c.size(); i++) area += c[i].x * c[(i + 1) % c.size()].z - c[(i + 1) % c.size()].x * c[i].z;
        std::vector<V3> out;
        for (size_t i = 0; i < c.size(); i++) corner(out, c[(i + c.size() - 1) % c.size()], c[i], c[(i + 1) % c.size()], full, r, area > 0 ? -1.f : 1.f);
        return out;
    }
    // An upright block on any outline, its edges rounded. Returns the outline of its top.
    std::vector<V3> block(const std::string& name, const std::vector<V3>& c, float y0, float y1, float detail, Stuff stuff, float round, bool top = true, bool bottom = true) {
        V3 mid{0, (y0 + y1) / 2, 0};
        for (V3 q : c) mid.x += q.x / float(c.size()), mid.z += q.z / float(c.size());
        std::vector<std::vector<V3>> row;
        constexpr int N = 5;
        for (int j = 0; j <= N; j++) {
            const float t = PI / 2 * float(j) / N;
            row.push_back(outline(c, round, round * std::sin(t)));
            for (V3& q : row.back()) q.y = y1 - round + round * std::cos(t);
        }
        for (int j = bottom ? 0 : N; j <= N; j++) {
            const float t = PI / 2 * float(N - (bottom ? j : 0)) / N;
            row.push_back(outline(c, round, round * std::sin(t)));
            for (V3& q : row.back()) q.y = bottom ? y0 + round - round * std::cos(t) : y0;
        }
        const int n = int(row[0].size());
        Patch& side = rings(name + " side", int(row.size()), n, [&](int j, int i) { return row[size_t(j)][size_t(i % n)]; }, detail);
        outwards(side, row), made(side, stuff, true);
        for (int over = 0; over < 2; over++) {
            if (!(over ? bottom : top)) continue;
            std::vector<V3> t;   // the corners' middles
            for (int i = 0; i < n; i += N + 1) t.push_back(over ? row.back()[size_t(i)] : row[0][size_t(i)]);
            Patch& p = flat(name + (over ? " under" : " top"), t, over ? detail / 2 : detail);
            solid(p, mid), made(p, stuff, true);
        }
        std::vector<V3> in;
        for (int i = 0; i < n; i += N + 1) in.push_back(row[0][size_t(i)]);
        return in;
    }
    // A ring patch's normals: away from the middle line of its rows.
    static void outwards(Patch& p, const std::vector<std::vector<V3>>& row) {
        V3 a = row[1][1] - row[1][0];
        for (size_t i = 0; length(a) < 0.5f && i + 1 < row[1].size(); i++) a = row[1][i + 1] - row[1][i];
        float s = 0;
        const size_t n = row[0].size() + 1, j = row.size() / 2;
        V3 mid;
        for (V3 q : row[j]) mid = mid + q * (1 / float(row[j].size()));
        for (size_t i = 0; i < n; i++) s += dot(p.v[j * n + i].n, p.v[j * n + i].p - mid);
        if (s < 0) for (Vertex& v : p.v) v.n = v.n * -1;
        p.solid = true;
    }
    static Patch& made(Patch& p, Stuff stuff, bool strict = false, bool along = true) {
        p.stuff = stuff, p.strict = strict, p.along = along;
        return p;
    }
    // A timber on a wall, from a to b along its middle, standing `out` proud of it along n, its two edges rounded.
    void timber(const std::string& name, V3 a, V3 b, float wide, V3 n, float out, float round = 1.6f, float detail = 2.8f) {
        const V3 side = unit(cross(n, b - a)) * (wide / 2);
        const V3 s1 = unit(side);
        std::vector<V3> cut = {side * -1.f};
        for (int i = 0; i <= 5; i++) cut.push_back(side * -1.f + s1 * (round * (1 - std::cos(PI / 2 * float(i) / 5))) + n * (out - round + round * std::sin(PI / 2 * float(i) / 5)));
        for (int i = 5; i >= 0; i--) cut.push_back(side - s1 * (round * (1 - std::cos(PI / 2 * float(i) / 5))) + n * (out - round + round * std::sin(PI / 2 * float(i) / 5)));
        cut.push_back(side);
        Patch& p = add(name, detail);
        float down = 0;
        for (size_t j = 0; j < cut.size(); j++) {
            if (j) down += length(cut[j] - cut[j - 1]);
            V3 d = cut[std::min(j + 1, cut.size() - 1)] - cut[j ? j - 1 : 0], m = unit(cross(b - a, d));
            if (dot(m, n * out + cut[j] * 0.2f) < 0) m = m * -1;
            p.v.push_back({a + cut[j], m, 0, down}), p.v.push_back({b + cut[j], m, length(b - a), down});
            const uint32_t k = uint32_t(j * 2);
            if (j) p.tri.insert(p.tri.end(), {k - 2, k - 1, k + 1, k - 2, k + 1, k});
        }
        p.w = length(b - a), p.h = down, p.solid = true;
        made(p, kTimber, true);
    }
    // A surface of rows of points, from the top down, each `at(j)` along the same corners, cut into pieces of about `cell`.
    Patch& hung(const std::string& name, const std::vector<std::vector<V3>>& at, float cell, float detail) {
        Patch& p = add(name, detail);
        std::vector<int> many;
        const std::vector<V3>& top = at.front();
        for (size_t i = 0; i + 1 < top.size(); i++) many.push_back(std::max(1, int(std::ceil(length(at.back()[i + 1] - at.back()[i]) / cell))));
        std::vector<std::vector<V3>> row;
        for (size_t j = 0; j < at.size(); j++) {
            const int n = j ? std::max(1, int(std::ceil(std::fabs(at[j][1].y - at[j - 1][1].y) / cell))) : 1;
            for (int k = 1; k <= n; k++) {
                row.emplace_back();
                for (size_t i = 0; i + 1 < top.size(); i++)
                    for (int e = i ? 1 : 0; e <= many[i]; e++) {
                        const float f = float(e) / float(many[i]);
                        const V3 q = mix(at[j][i], at[j][i + 1], f);
                        row.back().push_back(j ? mix(mix(at[j - 1][i], at[j - 1][i + 1], f), q, float(k) / float(n)) : q);
                    }
            }
        }
        const size_t n = row[0].size();
        std::vector<float> u(n, 0.f);
        for (size_t i = 1; i < n; i++) u[i] = u[i - 1] + length(row.back()[i] - row.back()[i - 1]);
        float down = 0;
        for (size_t j = 0; j < row.size(); j++) {
            if (j) down += length(row[j][n / 2] - row[j - 1][n / 2]);
            for (size_t i = 0; i < n; i++) {
                const V3 a = row[j][std::min(i + 1, n - 1)] - row[j][i ? i - 1 : 0], d = row[std::min(j + 1, row.size() - 1)][i] - row[j ? j - 1 : 0][i];
                p.v.push_back({row[j][i], unit(cross(a, d)), u[i], down});
                const uint32_t k = uint32_t(j * n + i), o = uint32_t(n);
                if (j && i) p.tri.insert(p.tri.end(), {k - o - 1, k - o, k, k - o - 1, k, k - 1});
            }
        }
        p.w = u.back(), p.h = down;
        return p;
    }
    void box(const std::string& name, V3 a, V3 b, float detail, Stuff stuff, float round, bool top = true, bool bottom = true) {
        block(name, {{a.x, 0, a.z}, {a.x, 0, b.z}, {b.x, 0, b.z}, {b.x, 0, a.z}}, a.y, b.y, detail, stuff, round, top, bottom);
    }
    // A band of quads between rings of points: ring(j, i) for i = 0..n (the last is the first again).
    Patch& rings(const std::string& name, int rows, int n, std::function<V3(int, int)> ring, float detail) {
        Patch& p = add(name, detail);
        std::vector<float> down(size_t(rows), 0.f);
        float wide = 0;
        std::vector<float> along;   // how far round each point is, on the widest ring
        for (int j = 0; j < rows; j++) {
            std::vector<float> round = {0};
            for (int i = 0; i < n; i++) round.push_back(round.back() + length(ring(j, i + 1) - ring(j, i)));
            if (round.back() > wide) wide = round.back(), along = round;
            if (j) down[size_t(j)] = down[size_t(j - 1)] + std::max(0.05f, length(ring(j, 0) - ring(j - 1, 0)));
        }
        for (int j = 0; j < rows; j++)
            for (int i = 0; i <= n; i++) {
                V3 a = ring(j, (i + 1) % n) - ring(j, (i + n - 1) % n), b = ring(std::min(j + 1, rows - 1), i) - ring(std::max(j - 1, 0), i);
                p.v.push_back({ring(j, i), unit(cross(b, a)), along[size_t(i)], down[size_t(j)]});
            }
        for (int j = 0; j + 1 < rows; j++)
            for (int i = 0; i < n; i++) {
                uint32_t a = uint32_t(j * (n + 1) + i), b = a + uint32_t(n + 1);
                p.tri.insert(p.tri.end(), {a, a + 1, b + 1, a, b + 1, b});
            }
        p.w = wide, p.h = down.back();
        return p;
    }
    // Something turned: radius and height, from the top down; drawn as a smooth curve through them.
    Patch& turned(const std::string& name, V3 c, std::vector<std::pair<float, float>> prof, int n, float detail, bool curve = true) {
        if (curve) {
            std::vector<std::pair<float, float>> fine;
            const int last = int(prof.size()) - 1;
            for (int i = 0; i < last; i++)
                for (int k = 0; k < 4; k++) {
                    const auto a = prof[size_t(std::max(i - 1, 0))], b = prof[size_t(i)], d = prof[size_t(i + 1)], e = prof[size_t(std::min(i + 2, last))];
                    const float t = float(k) / 4;
                    auto way = [t](float a, float b, float d, float e) {   // no further out than the points are
                        const float q = b + 0.5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a)));
                        return std::clamp(q, std::min(b, d) - 0.15f, std::max(b, d) + 0.15f);
                    };
                    fine.push_back({std::max(0.05f, way(a.first, b.first, d.first, e.first)), way(a.second, b.second, d.second, e.second)});
                }
            fine.push_back(prof.back());
            prof = fine;
        }
        Patch& p = rings(name, int(prof.size()), n, [&](int j, int i) {
            float t = 2 * PI * float(i % n) / float(n);
            return V3{c.x + std::sin(t) * prof[size_t(j)].first, c.y + prof[size_t(j)].second, c.z + std::cos(t) * prof[size_t(j)].first};
        }, detail);
        float s = 0;   // outwards is to the left of the way down
        for (size_t j = 0; j + 1 < prof.size(); j++) {
            const float dr = prof[j + 1].first - prof[j].first, dy = prof[j + 1].second - prof[j].second;
            const V3 m = p.v[(j + 1) * size_t(n + 1)].n;   // (there x is 0 and z is outwards)
            s += -dy * m.z + dr * m.y;
        }
        if (s < 0) for (Vertex& v : p.v) v.n = v.n * -1;
        p.solid = true;
        return p;
    }
    void goblet(float x, float y, float z) {
        turned("goblet", {x, y, z}, {{5.2f, 22}, {6.0f, 17}, {5.6f, 13}, {3.4f, 9.6f}, {0.9f, 8.2f}, {0.7f, 2}, {2, 0.9f}, {6.6f, 0.3f}}, 40, 1).material = kGlass;
    }
    void plate(float x, float y, float z) {
        turned("plate", {x, y, z}, {{0.1f, 0.8f}, {10, 0.8f}, {12.5f, 1.2f}, {18.6f, 2.5f}, {19.7f, 2.3f}, {18.8f, 1.6f}, {12, 0.1f}}, 64, 4);
        made(r.patches.back(), kClay, true);
    }
    // A knife lying from (x0, z0), the end of its handle, to its point.
    void knife(float x0, float z0, float x1, float z1, float y) {
        const V3 from{x0, 0, z0}, d = V3{x1, 0, z1} - from, o = unit({-d.z, 0, d.x});
        const float shape[][3] = {{0, -1.7f, 1.7f}, {0.02f, -2, 2}, {0.36f, -1.8f, 1.8f}, {0.38f, -2.6f, 2.4f}, {0.7f, -2.7f, 2.3f}, {0.85f, -1.9f, 2.0f}, {0.95f, -0.4f, 1.3f}, {1, 0.5f, 0.7f}};
        Patch& p = add("knife", 4);
        const float L = length(d);
        for (int i = 0; i < 8; i++) {
            const float t = shape[i][0], h = i < 3 ? 1.7f : 0.9f;
            const V3 at = from + d * t;
            const float w[4] = {shape[i][1] - 0.4f, shape[i][1], shape[i][2], shape[i][2] + 0.4f};
            for (int k = 0; k < 4; k++)
                p.v.push_back({at + o * w[k] + V3{0, y + (k == 1 || k == 2 ? h : 0), 0}, unit(o * (k == 0 ? -0.8f : k == 3 ? 0.8f : k == 1 ? -0.3f : 0.3f) + V3{0, 1, 0}), t * L, w[k] + 3.4f});
            for (int k = 0; k < 3 && i; k++) {
                const uint32_t q = uint32_t(i * 4 + k);
                p.tri.insert(p.tri.end(), {q - 4, q - 3, q + 1, q - 4, q + 1, q});
            }
        }
        p.w = L, p.h = 6.8f;
    }
    void candle(float x, float y, float z, float tall, bool dish) {
        if (dish) turned("dish", {x, y, z}, {{0.1f, 2.6f}, {2.2f, 2.2f}, {6.0f, 1.2f}, {8.2f, 3.0f}, {8.8f, 2.6f}, {6.4f, 0.1f}}, 40, 3);
        turned("candle", {x, y, z}, {{0.05f, tall}, {1.5f, tall - 0.2f}, {1.7f, 0}}, 24, 1, false).material = kWax;
        r.candles.push_back({{x, y + tall + 2.6f, z}, 1});
    }
    // A slab of tree trunk: its top, and a rough edge that swells out.
    void slab(const std::string& name, const std::vector<V3>& top, V3 mid, float out, float thick, float detail) {
        std::vector<V3> c = top;
        const V3 core = mid + V3{0, top[0].y - thick / 2 - mid.y, 0};
        Patch& top_ = flat(name + " top", c, detail);
        solid(top_, core), made(top_, kWood, true);
        constexpr int ROWS = 14;
        const float swells[6] = {0, 0.55f, 0.95f, 1.0f, 0.7f, -0.2f}, downs[6] = {0, 0.08f, 0.3f, 0.55f, 0.82f, 1};
        std::vector<float> swell, down;
        for (int j = 0; j < ROWS; j++) {
            const float f = 5 * float(j) / (ROWS - 1);
            const int i = std::min(4, int(f));
            const float t = f - float(i), s = t * t * (3 - 2 * t) * 0.5f + t * 0.5f;
            swell.push_back(swells[i] + (swells[i + 1] - swells[i]) * s), down.push_back(downs[i] + (downs[i + 1] - downs[i]) * t);
        }
        int n = int(c.size());
        Patch& edge = rings(name + " edge", ROWS, n, [=](int j, int i) {
            V3 q = c[size_t(((n - i) % n + n) % n)];
            V3 a = c[size_t(((n - i + 1) % n + n) % n)] - c[size_t(((n - i - 1) % n + n) % n)];
            V3 o = unit({-a.z, 0, a.x});
            if (dot(o, q - mid) < 0) o = o * -1;
            const float g = float((n - i) % n) / float(n) * 2 * PI;   // it was never quite even
            const float rough = 1 + (0.10f * std::sin(g * 7) + 0.07f * std::sin(g * 17 + 1) + 0.05f * std::sin(g * 31 + float(j) * 0.4f)) * std::min(1.f, float(j) / 3);
            return q + o * (out * swell[size_t(j)] * rough) - V3{0, thick * down[size_t(j)], 0};
        }, detail);
        solid(edge, core), made(edge, kEdge, true);
        std::vector<V3> under;
        for (auto i = c.rbegin(); i != c.rend(); ++i) under.push_back(*i - V3{0, thick, 0});
        Patch& low = flat(name + " under", under, 1);
        solid(low, core), made(low, kWood, true);
    }
    void stool(float x, float z) {
        std::vector<V3> c;
        for (int i = 0; i < 64; i++) c.push_back({x + 21.5f * std::sin(2 * PI * float(i) / 64), -64, z + 21.5f * std::cos(2 * PI * float(i) / 64)});
        slab("stool", c, {x, 0, z}, 2, 10.5f, 3);
        turned("stool leg", {x, -100, z}, {{9, 27}, {7, 14}, {8, 6}, {13, 0}, {13.2f, -3}}, 32, 2).stuff = kTimber;
        r.blocks.push_back({x, z, 0, 0, 25});
    }
    void bench(float x0, float x1) {
        box("bench", {x0, -75, 145}, {x1, -68, 366}, 3, kWood, 1.2f);
        for (float z : {172.f, 330.f}) box("bench leg", {x0 + 14, -103, z}, {x1 - 14, -75, z + 14}, 1.5f, kTimber, 1, false, false);
        r.blocks.push_back({x0, 145, x1, 366, 0});
    }
    void longTable(float x0, float x1) {
        x0 += 6, x1 -= 6;
        float m = (x0 + x1) / 2, h = (x1 - x0) / 2, z0 = 82, z1 = 400;
        const float END = 100;   // the ends are drawn out, not round
        std::vector<V3> c;
        for (int i = 0; i <= 48; i++) c.push_back({m - h * std::cos(PI * float(i) / 48), -50.4f, z1 - END + END * std::sin(PI * float(i) / 48)});
        for (int i = 0; i <= 48; i++) c.push_back({m + h * std::cos(PI * float(i) / 48), -50.4f, z0 + END - END * std::sin(PI * float(i) / 48)});
        slab("long table", c, {m, 0, (z0 + z1) / 2}, 6, 11, 4);
        for (float z : {138.f, 312.f}) box("table leg", {m - 20, -103, z}, {m + 20, -69, z + 26}, 1.5f, kTimber, 1.5f, false, false);
        r.blocks.push_back({x0, z0 + 20, x1, z1 - 20, 0});
        r.blocks.push_back({m, z0 + h, 0, 0, h}), r.blocks.push_back({m, z1 - h, 0, 0, h});
    }
    void roundTable(float x, float z) {
        std::vector<V3> c;
        for (int i = 0; i < 128; i++) c.push_back({x + 70 * std::sin(2 * PI * float(i) / 128), -45, z + 70 * std::cos(2 * PI * float(i) / 128)});
        slab("round table", c, {x, 0, z}, 8, 15.5f, 4);
        turned("table foot", {x, -100, z}, {{16, 35}, {12, 24}, {13, 10}, {22, 0}, {22.3f, -3}}, 48, 1.5f).stuff = kTimber;
        r.blocks.push_back({x, z, 0, 0, 84});
    }
};

}  // namespace

Room tavern() {
    Maker m;
    Room& r = m.r;
    r.x0 = L, r.x1 = R, r.z0 = BACK, r.z1 = DOOR, r.floor = FLOOR;

    {
        Patch& p = m.wall("floor", Maker::cut({L, BACK, R, DOOR}, {}, 3), [](float a, float b) { return V3{a, FLOOR, b}; }, {0, 1, 0}, 2.4f);
        Maker::made(p, kPaving, true).relief = 2.3f;
    }

    // The side walls. Three windows each: a sill, and beyond the wall the eaves, hanging down to 88.
    constexpr float DEEP = 34, OUT = 82;
    const std::vector<Maker::Box2> left = {{-368, 36, -270, 126}, {-55, 36, 38, 126}, {245, 36, 344, 126}};
    const std::vector<Maker::Box2> right = {{-352, 36, -254, 126}, {-46, 36, 50, 126}, {256, 36, 355, 126}};
    for (const auto& h : left) r.windows.push_back({h.a0 + 3, h.a1 - 3, 38, 62});   // (higher up the eaves are before the sun)
    for (int s = 0; s < 2; s++) {
        const auto& holes = s ? right : left;
        const float x = s ? R : L, o = s ? 1.f : -1.f;
        // `a` runs the way it is read from inside: towards the door on the left, away from it on the right.
        auto parts = Maker::cut({BACK, FLOOR, DOOR, EAVES + 18}, holes, 4);
        Patch& w = m.wall(s ? "right wall" : "left wall", parts, [=](float a, float b) { return V3{x, b, a}; }, {-o, 0, 0}, 2.8f, s == 1);
        Maker::made(w, kPlaster, true).relief = 1.3f;
        // Its timbers, all as wide as each other.
        const V3 in{-o, 0, 0};
        const std::vector<float> up = s ? std::vector<float>{-373, -233.5f, -75, 68.5f, 232.7f, 376.6f} : std::vector<float>{-391, -246, -82, 61, 225, 367.5f};
        for (float z : up) m.timber("timber", {x, FLOOR - 3, z}, {x, 128, z}, 41, in, 2.6f);
        m.timber("timber", {x, 141.5f, BACK}, {x, 141.5f, DOOR}, 31, in, 3.4f);
        for (size_t i = 0; i < 3; i++) m.timber("timber", {x, 18.8f, up[i * 2] + 20.5f}, {x, 18.8f, up[i * 2 + 1] - 20.5f}, 29.5f, in, 2.2f);
        for (const auto& h : holes) {
            const float x2 = x + o * DEEP;
            auto q = [&](const char* name, V3 a, V3 b, V3 c, V3 d) { (s ? m.flat(name, {b, a, d, c}, 2.5f) : m.flat(name, {a, b, c, d}, 2.5f)).stuff = kPlaster; };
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
        (s ? m.flat("roof", {e, f, g, h}, 1.2f) : m.flat("roof", {f, e, h, g}, 1.2f)).stuff = kTimber;
        for (float z : {503.f, 325.f, 172.f, 25.f, -135.f, -335.f, -515.f}) {
            const V3 from{x, EAVES + UP, z}, to{MID, roofAt(MID) + UP, z};
            m.timber("rafter", from, to, 28, unit(V3{-o * SLOPE, -1, 0}), UP * 0.777f, 1.8f, 2);
            m.r.patches.back().strict = false;
        }
        // Hills and sky, far off.
        const float X = x + o * 3000;
        m.flat("outside", {{X, 1000, -5000}, {X, 1000, 5000}, {X, -700, 5000}, {X, -700, -5000}}, 0.12f).material = kSky;
    }
    m.flat("outside", {{-3000, 2600, DOOR + 3000}, {3000, 2600, DOOR + 3000}, {3000, 600, DOOR + 3000}, {-3000, 600, DOOR + 3000}}, 0.15f).material = kSky;

    // The two ends. That with the door has four windows, two of them high up with the sky in them.
    const std::vector<Maker::Box2> ends = {{-172, 172, -105, 217}, {103, 172, 170, 217}};
    const V3 in{0, 0, -1};
    auto high = Maker::cut({L, 125, R, EAVES + 80}, ends);
    m.wall("door wall high", high, [](float a, float b) { return V3{a, b, DOOR}; }, in, 2.8f).stuff = kPlaster;
    const std::vector<Maker::Box2> set = {{-61, FLOOR, 62, 109}, {-188, 18, -102, 112}, {104, 18, 188, 112}};   // the door, and what holds the ironwork
    auto low = Maker::cut({L, FLOOR, R, 125}, set, 4);
    Maker::made(m.wall("door wall", low, [](float a, float b) { return V3{a, b, DOOR}; }, in, 2.8f), kPlaster, true).relief = 1.3f;
    for (size_t i = 0; i < 3; i++) {
        Patch& p = m.wall(i ? "ironwork" : "door", Maker::cut(set[i], {}, i ? 0 : 3), [](float a, float b) { return V3{a, b, DOOR}; }, in, 3.2f);
        if (!i) Maker::made(p, kTimber, false, false).relief = 1.2f;
    }
    for (float x : {-208.3f, -81.8f, 83.2f, 208.2f}) m.timber("timber", {x, FLOOR - 3, DOOR}, {x, 113, DOOR}, 42.8f, in, 2.6f);
    m.timber("timber", {L, 125.2f, DOOR}, {R, 125.2f, DOOR}, 30.8f, in, 3.4f);
    m.timber("timber", {L, 4.8f, DOOR}, {-102, 4.8f, DOOR}, 30.6f, in, 2.2f);
    m.timber("timber", {104, 4.8f, DOOR}, {R, 4.8f, DOOR}, 30.6f, in, 2.2f);
    // Above that the gable narrows.
    m.flat("door gable", {{L, EAVES + 80, DOOR}, {MID, roofAt(MID) + 80, DOOR}, {R, EAVES + 80, DOOR}}, 1);
    for (const auto& h : ends) {
        const float z = DOOR + DEEP;
        m.flat("high sill", {{h.a0, h.b0, z}, {h.a1, h.b0, z}, {h.a1, h.b0, DOOR}, {h.a0, h.b0, DOOR}}, 2);
        m.flat("high side", {{h.a0, h.b1, DOOR}, {h.a0, h.b1, z}, {h.a0, h.b0, z}, {h.a0, h.b0, DOOR}}, 2);
        m.flat("high side", {{h.a1, h.b1, z}, {h.a1, h.b1, DOOR}, {h.a1, h.b0, DOOR}, {h.a1, h.b0, z}}, 2);
        m.flat("high lintel", {{h.a0, h.b1, DOOR}, {h.a1, h.b1, DOOR}, {h.a1, h.b1, z}, {h.a0, h.b1, z}}, 2);
    }
    m.flat("back wall", {{R, EAVES + 18, BACK}, {L, EAVES + 18, BACK}, {L, FLOOR, BACK}, {R, FLOOR, BACK}}, 2.4f).stuff = kPlaster;
    m.flat("back gable", {{MID, roofAt(MID) + 19, BACK}, {L, EAVES + 18, BACK}, {R, EAVES + 18, BACK}}, 2).stuff = kPlaster;

    // The hearth.
    m.box("hearth", {-140, FLOOR, BACK}, {152, -87, -370}, 3, kPlaster, 2.5f, true, false);
    m.box("mantel", {-140, 18, BACK}, {153, 49, -372}, 3.5f, kTimber, 2);
    // Three sides of something that stands against a wall, its two edges rounded: corners at right back, right front, left front, left back.
    auto sides = [](V3 a, V3 b, V3 c, V3 d, float round) {
        std::vector<V3> o = {a};
        const V3 in[2] = {unit(a - b), unit(c - b)}, on[2] = {unit(b - c), unit(d - c)};
        for (int i = 0; i <= 4; i++) {
            const float t = PI / 2 * float(i) / 4;
            o.push_back(b + in[0] * (round * (1 - std::sin(t))) + in[1] * (round * (1 - std::cos(t))));
        }
        for (int i = 0; i <= 4; i++) {
            const float t = PI / 2 * float(i) / 4;
            o.push_back(c + on[0] * (round * (1 - std::sin(t))) + on[1] * (round * (1 - std::cos(t))));
        }
        o.push_back(d);
        return o;
    };
    for (int s = 0; s < 2; s++) {   // stone pillars, that come forward under the mantel: height, inner edge, front, outer edge
        const float P[][4] = {{18, -66, -392, -108}, {16, -67, -395, -109}, {11.8f, -70, -408, -111}, {1.9f, -75, -430, -115}, {-10.9f, -79, -463, -118}, {-21, -80, -474, -119},
                              {-54, -80, -474, -119}, {-58, -80, -465, -120}, {-70, -80, -454, -120}, {-88, -80.5f, -447, -120}};
        auto x = [s](float v) { return s ? v : 19.8f - v; };
        std::vector<std::vector<V3>> at;
        for (const auto& q : P) at.push_back(sides({x(q[1]), q[0], BACK}, {x(q[1]), q[0], q[2]}, {x(q[3]), q[0], q[2]}, {x(q[3]), q[0], BACK}, 3));
        Patch& p = m.hung("pillar", at, 3, 3.5f);
        Maker::solid(p, {x(-100), -35, -500});
        Maker::made(p, kRubble).relief = 2.0f;
    }
    {   // the chimney: straight, then drawn in with a curve
        const float P[][4] = {{460, -70, 90, -442}, {300, -71, 91, -436}, {156, -75, 90, -426}, {140, -80, 93, -420}, {126, -87, 99, -414}, {114, -96, 107, -407},
                              {106, -106, 116, -400}, {101, -116, 126, -394}, {49, -118, 126, -392}};
        std::vector<std::vector<V3>> at;
        for (const auto& q : P) at.push_back(sides({q[2], q[0], BACK}, {q[2], q[0], q[3]}, {q[1], q[0], q[3]}, {q[1], q[0], BACK}, 4));
        Patch& p = m.hung("chimney", at, 3, 2.8f);
        Maker::solid(p, {4, 200, -530});
        Maker::made(p, kRubble).relief = 3.0f, p.front = true;
    }
    m.turned("pot", {4, -87, -470}, {{0.1f, 50}, {24, 50}, {29, 55}, {31, 57}, {30, 52}, {29, 49}, {36, 42}, {41, 32}, {42, 23}, {38, 11}, {28, 3}, {10, 0}}, 80, 4);
    Maker::made(r.patches.back(), kIron, true);
    m.turned("barrel", {-304, FLOOR, -497}, {{0.1f, 45}, {22, 45}, {23, 47}, {25, 47}, {29, 37}, {30.5f, 25}, {29, 10}, {25, 0}}, 64, 3);
    Maker::made(r.patches.back(), kTimber, true, false);
    r.blocks.push_back({-304, -497, 0, 0, 33});
    m.candle(78, 49, -362, 15, false);
    m.candle(-49, 49, -362, 15, false);
    r.blocks.push_back({-140, BACK, 153, -370, 0});
    r.hearth = {4, -80, -428};

    // The bar and the cupboard over it, both a little askew.
    const std::vector<V3> bar = {{251, 0, -85}, {224, 0, -404}, {169, 0, -409}, {172, 0, BACK}, {216, 0, BACK}, {216, 0, -454}, {262, 0, -450}, {296, 0, -85}};
    {
        // A board on top, a little wider than what is under it.
        m.block("bar", bar, FLOOR - 3, -17, 3.2f, kBoard, 1, false, false);
        std::vector<V3> lip;
        for (V3 q : Maker::outline(bar, 0, 2)) lip.push_back(q);
        std::vector<V3> wide;
        for (size_t i = 0; i < lip.size(); i += 6) wide.push_back(lip[i + 2]);
        const std::vector<V3> t = m.block("bar board", wide, -18, -13, 3.2f, kBoard, 1.4f, false, false);
        for (auto q : {std::array<size_t, 4>{0, 7, 6, 1}, {1, 6, 5, 2}, {2, 5, 4, 3}})
            Maker::made(m.flat("bar top", {t[q[0]], t[q[1]], t[q[2]], t[q[3]]}, 2.5f), kBoard, true);
    }
    r.blocks.push_back({224, BACK, R, -85, 0}), r.blocks.push_back({169, BACK, 224, -404, 0});
    {
        const std::vector<V3> c = {{R, 0, -106}, {R, 0, BACK}, {165, 0, BACK}, {165, 0, -410}, {223, 0, -403}, {255, 0, -119}};
        for (size_t i = 1; i < c.size(); i++) {
            V3 a = c[i], b = c[(i + 1) % c.size()];
            Maker::solid(Maker::made(m.flat("cupboard side", {{b.x, 151, b.z}, {a.x, 151, a.z}, {a.x, 74, a.z}, {b.x, 74, b.z}}, 3.2f), kBoard, true), {300, 110, -470});
        }
        m.flat("cupboard under", {{R, 74, -106}, {255, 74, -119}, {223, 74, -403}, {R, 74, -403}}, 1).stuff = kBoard;
        m.flat("cupboard under", {{R, 74, -403}, {165, 74, -410}, {165, 74, BACK}, {R, 74, BACK}}, 1).stuff = kBoard;
        m.flat("cupboard top", {{255, 151, -119}, {R, 151, -106}, {R, 151, -403}, {223, 151, -403}}, 1).stuff = kBoard;
        m.flat("cupboard top", {{165, 151, -410}, {R, 151, -403}, {R, 151, BACK}, {165, 151, BACK}}, 1).stuff = kBoard;
    }

    // Tables and seats.
    m.longTable(-270, -132), m.longTable(98, 238);
    m.bench(-144, -89), m.bench(44, 99), m.bench(-338, -283), m.bench(262, 317);
    m.roundTable(-229, -189), m.roundTable(137, -47);
    for (auto s : {std::pair<float, float>{-160, -101}, {-150, -265}, {-307, -111}, {-307, -267}, {40, -67}, {112, 48}, {252, -28}, {180, -155}}) m.stool(s.first, s.second);

    // Plates and knives (its handle's end, then its point).
    for (auto p : {std::pair<float, float>{-192.3f, 321.5f}, {-191.6f, 252.6f}, {-191.1f, 182}, {-253.4f, 320.6f}, {-252.6f, 252.2f}, {-252.1f, 181.5f},
                   {151.7f, 325.1f}, {152.2f, 256.2f}, {152.9f, 186.2f}, {213.3f, 323.9f}, {212.6f, 254.6f}, {213.1f, 184.9f}}) m.plate(p.first, -50.4f, p.second);
    for (auto p : {std::pair<float, float>{-198.3f, -220.3f}, {-203.6f, -151}, {-273.6f, -155.9f}, {-268.9f, -225.3f}, {158.9f, -92.6f}, {96.3f, -57.5f}, {131.8f, 1.8f}, {194.1f, -32.6f}})
        m.plate(p.first, -45, p.second);
    for (const auto& k : {std::array<float, 4>{-163.2f, 275.1f, -205.5f, 274.3f}, {-161.7f, 210, -205, 208.9f}, {-209.1f, 129.3f, -251.4f, 128.4f},
                          {124.3f, 298.2f, 166.4f, 300}, {124.5f, 233.5f, 167.4f, 235.5f}, {125.1f, 164.9f, 168, 166.6f}, {224.6f, 348.4f, 185.5f, 344.8f}, {230.9f, 278.9f, 185.7f, 277.4f}, {230.3f, 210.6f, 187.9f, 208.8f}})
        m.knife(k[0], k[1], k[2], k[3], -50.4f);
    for (const auto& k : {std::array<float, 4>{-257, -255.9f, -228, -223.7f}, {-162.9f, -215.9f, -192.7f, -188.7f}, {-206.6f, -122.6f, -229.9f, -155.6f},
                          {80.2f, -84.2f, 120.8f, -71.9f}, {100.8f, 11.2f, 108.2f, -33.6f}, {196.5f, -5.2f, 157, -14.1f}, {186.7f, -110, 171.4f, -71}})
        m.knife(k[0], k[1], k[2], k[3], -45);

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
        m.turned("jug", {318, 56, z}, {{6, 20}, {7, 17}, {10, 12}, {10.5f, 7}, {7, 1}, {0.1f, 0}}, 40, 3);
    for (Patch& p : r.patches)
        if (p.stuff == kNone && p.name.find("gable") != std::string::npos) p.stuff = kPlaster;
    return std::move(m.r);
}
