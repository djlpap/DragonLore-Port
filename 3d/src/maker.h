// What the places are built with: flat pieces, walls, rounded blocks, turned things, cloth and timber.
#pragma once
#include "room.h"
#include <algorithm>
#include <functional>

constexpr float PI = 3.14159265f;
using Flat = std::array<float, 2>;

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

    // A timber from a to b, `wide` across along s and `thick` the other way, painted from the views.
    Patch& stick(const std::string& name, V3 a, V3 b, V3 s, float wide, float thick, float detail = 2.4f, float round = 2.2f, Stuff stuff = kTimber) {
        const V3 d = unit(b - a);
        s = unit(s - d * dot(s, d));
        const V3 o = cross(d, s);
        round = std::min(round, std::min(wide, thick) * 0.4f);
        std::vector<Flat> c;
        for (int k = 0; k < 4; k++)
            for (int i = 0; i <= 3; i++) {
                const float t = PI / 2 * (float(k) + float(i) / 3), x = k == 0 || k == 3 ? 1.f : -1.f, y = k < 2 ? 1.f : -1.f;
                c.push_back({x * (wide / 2 - round) + round * std::cos(t), y * (thick / 2 - round) + round * std::sin(t)});
            }
        const int n = int(c.size()), rows = std::max(2, int(length(b - a) / 14) + 1);
        Patch& p = rings(name, rows, n, [&](int j, int i) { const Flat q = c[size_t(i % n)]; return mix(a, b, float(j) / float(rows - 1)) + s * q[0] + o * q[1]; }, detail);
        for (Vertex& v : p.v) {   // (out from its middle line)
            const V3 out = v.p - a - d * dot(v.p - a, d);
            if (dot(v.n, out) < 0) v.n = v.n * -1;
        }
        p.solid = true;
        made(p, stuff, stuff != kNone, false);
        for (int end = 0; end < 2; end++) {
            std::vector<V3> q;
            for (const Flat& e : {Flat{-1, 1}, Flat{1, 1}, Flat{1, -1}, Flat{-1, -1}}) q.push_back((end ? b : a) + s * (e[0] * (wide / 2 - round / 2)) + o * (e[1] * (thick / 2 - round / 2)));
            Patch& e = flat(name + " end", q, detail);
            solid(e, (a + b) * 0.5f), made(e, stuff, stuff != kNone);
        }
        return r.patches[r.patches.size() - 3];
    }
    // Any surface at(i, j), i of 0 to n along and j of 0 to m down, that looks away from `mid`.
    Patch& sheet(const std::string& name, int n, int m, const std::function<V3(int, int)>& at, V3 mid, float detail) {
        Patch& p = add(name, detail);
        std::vector<float> u(size_t(n) + 1, 0.f), v(size_t(m) + 1, 0.f);
        for (int i = 1; i <= n; i++) for (int j : {0, m / 2, m}) u[size_t(i)] = std::max(u[size_t(i)], u[size_t(i) - 1] + length(at(i, j) - at(i - 1, j)));
        for (int j = 1; j <= m; j++) for (int i : {0, n / 2, n}) v[size_t(j)] = std::max(v[size_t(j)], v[size_t(j) - 1] + length(at(i, j) - at(i, j - 1)));
        for (int j = 0; j <= m; j++)
            for (int i = 0; i <= n; i++) {
                V3 q = unit(cross(at(std::min(i + 1, n), j) - at(std::max(i - 1, 0), j), at(i, std::min(j + 1, m)) - at(i, std::max(j - 1, 0))));
                p.v.push_back({at(i, j), q, u[size_t(i)], v[size_t(j)]});
                const uint32_t k = uint32_t(j * (n + 1) + i), w = uint32_t(n) + 1;
                if (i && j) p.tri.insert(p.tri.end(), {k - w - 1, k - w, k, k - w - 1, k, k - 1});
            }
        p.w = u.back(), p.h = v.back();
        solid(p, mid);
        return p;
    }

    // ---- how far a point is from a shape, for those carved out of such
    static float soft(float a, float b, float k) { const float h = std::clamp(0.5f + 0.5f * (b - a) / k, 0.f, 1.f); return b + (a - b) * h - k * h * (1 - h); }
    static float egg(V3 p, V3 c, V3 s) {
        const V3 q{(p.x - c.x) / s.x, (p.y - c.y) / s.y, (p.z - c.z) / s.z};
        const float l = length(q);
        const V3 g{q.x / s.x, q.y / s.y, q.z / s.z};
        return l < 1e-3f ? -std::min({s.x, s.y, s.z}) : l * (l - 1) / length(g);
    }
    static float bone(V3 p, V3 a, V3 b, float ra, float rb) {
        const V3 d = b - a;
        const float t = std::clamp(dot(p - a, d) / dot(d, d), 0.f, 1.f);
        return length(p - a - d * t) - (ra + (rb - ra) * t);
    }

    // ---- made of pieces cut out of the views
    uint32_t dice = 4711;
    float shade = 1;      // of what is made next
    bool whole = false;   // bars: a piece is one board, and lies whole on each wide side
    float roll() { dice = dice * 1664525u + 1013904223u; return float(dice >> 8) / 16777216.f; }
    float roll(float a, float b) { return a + (b - a) * roll(); }
    // A piece of a view for others to be made of, w x h units, its corners from the top left round.
    int piece(const std::string& name, int view, std::array<float, 8> quad, float w, float h, float detail) {
        Patch& p = add(name, detail);
        p.from = view, p.w = w, p.h = h;
        std::copy(quad.begin(), quad.end(), p.quad);
        return int(r.patches.size()) - 1;
    }
    Patch& of(int which, const std::string& name, Material m) {
        Patch& p = add(name, 1);
        p.like = which, p.material = m;
        return p;
    }
    // To and fro over the piece, so that no seam shows.
    static float fold(float a, float w) { a = std::fmod(std::fabs(a), 2 * w); return a < w ? a : 2 * w - a; }

    // A bar from a to b: `wide` across along s, `thick` the other way, its long edges rounded, its ends cut straight. Rough: how uneven.
    void bar(Patch& p, V3 a, V3 b, V3 s, float wide, float thick, float rough = 0, float round = 0.25f) {
        const Patch& q = r.patches[size_t(p.like)];
        const V3 d = unit(b - a);
        s = unit(s - d * dot(s, d));
        const V3 o = cross(d, s);
        const float L = length(b - a), from = roll(0, q.w), step = std::max(8.f, q.w / 5), shift = roll(0, q.h);
        const int n = std::max(1, int(std::ceil(L / step)));
        const float e = std::min(wide, thick) * round;
        std::vector<Flat> c;   // its cut, clockwise
        for (int k = 0; k < 4; k++) {
            const float sx = k == 0 || k == 3 ? 1.f : -1.f, sy = k < 2 ? 1.f : -1.f, t0 = float(k) * PI / 2;
            for (int i = 0; i <= 3; i++) {
                const float t = t0 + PI / 2 * float(i) / 3;
                c.push_back({sx * (wide / 2 - e) + e * std::cos(t), sy * (thick / 2 - e) + e * std::sin(t)});
            }
        }
        const uint32_t base = uint32_t(p.v.size()), m = uint32_t(c.size()) + 1;
        const float own = shade * roll(0.82f, 1.12f), w1 = roll(0, 6), w2 = roll(0, 6);
        for (int j = 0; j <= n; j++) {
            const float t = L * float(j) / float(n), g = 1 + rough * (std::sin(t * 0.05f + w1) + 0.6f * std::sin(t * 0.13f + w2));
            const V3 at = a + d * t + s * (rough * wide * 0.7f * std::sin(t * 0.021f + w2));
            float along = 0;
            const float lies = std::min(q.h, wide) * 0.98f, begins = w1 / 6 * (q.h - lies), over = w2 < 3 ? 1.f : -1.f;
            for (uint32_t i = 0; i < m; i++) {
                const Flat f = c[i % c.size()], was = c[(i + c.size() - 1) % c.size()], next = c[(i + 1) % c.size()];
                if (i) along += std::hypot(f[0] - was[0], f[1] - was[1]);
                const V3 way = s * (next[1] - was[1]) - o * (next[0] - was[0]);
                p.v.push_back({at + s * (f[0] * g) + o * (f[1] * g), unit(way), fold(from + t, q.w), whole ? begins + lies * (0.5f + over * f[0] / wide) : fold(shift + along, q.h), 0, own});
                if (j && i) { const uint32_t k = base + uint32_t(j) * m + i; p.tri.insert(p.tri.end(), {k - m - 1, k - m, k, k - m - 1, k, k - 1}); }
            }
        }
        for (int end = 0; end < 2; end++) {
            const uint32_t k = uint32_t(p.v.size()), ring = base + (end ? uint32_t(n) * m : 0);
            const float u0 = roll(0, q.w * 0.6f), v0 = roll(0, q.h * 0.4f);
            for (uint32_t i = 0; i + 1 < m; i++) {
                const Flat f = c[i];
                p.v.push_back({p.v[ring + i].p, d * (end ? 1.f : -1.f), std::min(q.w, u0 + (f[0] + wide / 2) * 0.4f), std::min(q.h, v0 + (f[1] + thick / 2) * 0.6f), 0, own * 0.9f});
                if (i > 1) p.tri.insert(p.tri.end(), {k, k + i - 1, k + i});
            }
        }
    }
    // A round pole or a branch through points, each with its radius.
    void pole(Patch& p, const std::vector<V3>& at, const std::vector<float>& rad, int sides, float sway0 = 0, float sway1 = 0, bool caps = false) {
        const Patch& q = r.patches[size_t(p.like)];
        const int folds = std::max(1, int(std::lround(rad[0] * PI / q.h)));   // (round it goes up and down the piece so often)
        sides = std::max(sides, folds * 4) / (folds * 2) * (folds * 2);
        const uint32_t base = uint32_t(p.v.size()), m = uint32_t(sides) + 1;
        V3 s = std::fabs(unit(at[1] - at[0]).y) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0};
        float down = roll(0, q.w);
        const float own = shade * roll(0.88f, 1.08f);
        for (size_t j = 0; j < at.size(); j++) {
            if (j) down += length(at[j] - at[j - 1]);
            const V3 d = unit(at[std::min(j + 1, at.size() - 1)] - at[j ? j - 1 : 0]);
            s = unit(s - d * dot(s, d));
            const V3 o = cross(d, s);
            const float t = float(j) / float(at.size() - 1), sw = sway0 + (sway1 - sway0) * t;
            for (uint32_t i = 0; i < m; i++) {
                const float a = 2 * PI * float(i) / float(sides);
                const V3 n = s * std::cos(a) + o * std::sin(a);
                p.v.push_back({at[j] + n * rad[j], n, fold(down, q.w), fold(float(i) / float(sides) * 2 * float(folds) * q.h, q.h), sw, own});
                if (j && i) { const uint32_t k = base + uint32_t(j) * m + i; p.tri.insert(p.tri.end(), {k - m - 1, k - m, k, k - m - 1, k, k - 1}); }
            }
        }
        for (int end = 0; end < 2 && caps; end++) {
            const size_t j = end ? at.size() - 1 : 0;
            const V3 n = unit(at[j] - at[end ? j - 1 : 1]);
            const uint32_t k = uint32_t(p.v.size()), ring = base + uint32_t(j) * m;
            for (uint32_t i = 0; i + 1 < m; i++) {
                const float a = 2 * PI * float(i) / float(sides);
                p.v.push_back({p.v[ring + i].p, n, q.w * (0.5f + 0.3f * std::cos(a)), q.h * (0.5f + 0.4f * std::sin(a)), 0, own});
                if (i > 1) p.tri.insert(p.tri.end(), {k, k + i - 1, k + i});
            }
        }
    }
    // A pile of logs, their ends to the front, thick ones and thin ones: each laid where it comes to lie lowest.
    // z: where their ends are, and back: where they lie against the wall; thick and thin: how much so; share: how many are thick.
    void pile(float x0, float x1, float floor, const std::function<float(float)>& top, float z, float back, Flat thick, Flat thin, float share, int logSide, int logEnd, Material m_) {
        const float mid = (x0 + x1) / 2, half = (x1 - x0) / 2, s = z > back ? 1.f : -1.f;
        struct Log { float x, y, r; };
        std::vector<Log> had;
        for (int fails = 0; fails < 60;) {
            const float rad = roll() < share ? roll(thick[0], thick[1]) : roll(thin[0], thin[1]);
            Log best{0, 1e9f, rad};
            for (int k = 0; k < 90; k++) {
                const float x = mid + roll(-half, half);
                float y = floor + rad;
                for (const Log& l : had) {
                    const float need = l.r + rad + 1.3f, dx = std::fabs(l.x - x);
                    if (dx < need) y = std::max(y, l.y + std::sqrt(need * need - dx * dx));
                }
                if (y + rad * 0.6f < top(x) && y < best.y) best = {x, y, rad};
            }
            if (best.y > 1e8f) { fails++; continue; }
            had.push_back(best);
        }
        Patch& side = of(logSide, "log", m_);
        std::vector<size_t> at;   // where each begins in the patch
        for (const Log& l : had) {
            at.push_back(side.v.size());
            const float out = roll(-6, 4), a = roll(-2, 2), own = shade;
            pole(side, {{l.x, l.y, z + out * s}, {l.x + a * 0.4f, l.y, mix({0, 0, z}, {0, 0, back}, 0.35f).z}, {l.x + a, l.y, back}}, {l.r, l.r, l.r}, 14);
            shade = own;
        }
        Patch& ends = of(logEnd, "log end", m_);
        const Patch& q = r.patches[size_t(logEnd)];
        at.push_back(side.v.size());
        for (size_t n = 0; n + 1 < at.size(); n++) {   // on the first ring of each
            const uint32_t ring = uint32_t(at[n]), k = uint32_t(ends.v.size()), m = uint32_t(at[n + 1] - at[n]) / 3 - 1;
            const float turn = roll(0, 2 * PI), own = shade * roll(0.75f, 1.35f), much = roll(0.40f, 0.48f);
            const V3 c = side.v[ring].p * 0.5f + side.v[ring + m / 2].p * 0.5f;
            ends.v.push_back({c + V3{0, 0, 0.8f * s}, {0, 0, s}, q.w / 2, q.h / 2, 0, own});
            for (uint32_t i = 0; i <= m; i++) {
                const float t = 2 * PI * float(i) / float(m) + turn;
                ends.v.push_back({side.v[ring + i % m].p, unit(V3{0, 0, s} + unit(side.v[ring + i % m].p - c) * 0.25f), q.w * (0.5f + much * std::cos(t)), q.h * (0.5f + much * std::sin(t)), 0, own});
                if (i) ends.tri.insert(ends.tri.end(), {k, k + i, k + i + 1});
            }
        }
        // The dark between them.
        Patch& dark = of(logSide, "log dark", m_);
        std::vector<Flat> line;
        for (int i = 0; i <= 24; i++) { const float x = mid - half + 8 + (2 * half - 16) * float(i) / 24; line.push_back({x, std::max(floor, top(x) - 14)}); }
        for (const Flat& p : line) dark.v.push_back({{p[0], p[1], z - 16 * s}, {0, 0, s}, 1, 1, 0, 0.06f}), dark.v.push_back({{p[0], floor - 4, z - 16 * s}, {0, 0, s}, 1, 1, 0, 0.06f});
        for (uint32_t i = 2; i < dark.v.size(); i += 2) dark.tri.insert(dark.tri.end(), {i - 2, i, i + 1, i - 2, i + 1, i - 1});
    }
};
