// The circle on the hill over the standing stones (DOL4.KFG): measured from its 40 views, 5 spots, eight ways to look from each. Fifteen
// tall stones stand on a ring, 827 from its middle, with a dolmen between each two but where one comes up from the way; before them, 620
// from the middle, twelve stone thrones that all face it, each with a dragon's shield on its back.
// It lies on the same ground as the way (avenue.h); all is so much lower here as the eye is higher.
#include "avenue.h"

namespace {
struct Seat { float x, z; };
constexpr Seat THRONES[] = {{33, -210}, {275, -346}, {431, -571}, {471, -842}, {409, -1112}, {212, -1309}, {-563, -1269}, {-723, -1040}, {-750, -767}, {-682, -501}, {-491, -302}, {-240, -194}};
constexpr float FOOT = UP - 97;    // the ground there

struct Circle : Stones {
    using At = std::function<V3(float, float, float)>;   // a point of the outline, and how far along

    // The triangles of an outline, that may turn in.
    static std::vector<uint32_t> ears(const std::vector<Flat>& c) {
        auto turn = [](const Flat& a, const Flat& b, const Flat& d) { return (b[0] - a[0]) * (d[1] - a[1]) - (b[1] - a[1]) * (d[0] - a[0]); };
        std::vector<uint32_t> left(c.size()), out;
        for (uint32_t i = 0; i < left.size(); i++) left[i] = i;
        while (left.size() > 2) {
            size_t best = left.size();
            float least = 1e18f;
            for (size_t i = 0; i < left.size(); i++) {
                const uint32_t a = left[(i + left.size() - 1) % left.size()], b = left[i], d = left[(i + 1) % left.size()];
                if (turn(c[a], c[b], c[d]) <= 1e-5f) continue;
                bool free = true;
                for (uint32_t k : left) free = free && (k == a || k == b || k == d || turn(c[a], c[b], c[k]) < 0 || turn(c[b], c[d], c[k]) < 0 || turn(c[d], c[a], c[k]) < 0);
                const float across = std::hypot(c[a][0] - c[d][0], c[a][1] - c[d][1]);
                if (free && across < least) least = across, best = i;
            }
            if (best == left.size()) { left.erase(left.begin()); continue; }   // (three in a line)
            out.insert(out.end(), {left[(best + left.size() - 1) % left.size()], left[best], left[(best + 1) % left.size()]});
            left.erase(left.begin() + long(best));
        }
        return out;
    }
    // Worn by the weather.
    static V3 worn(V3 p) {
        return p + V3{std::sin(p.y * 0.21f + p.z * 0.13f) + 0.5f * std::sin(p.z * 0.47f + p.y * 0.31f), std::sin(p.x * 0.17f + p.z * 0.19f) + 0.5f * std::sin(p.x * 0.43f - p.z * 0.37f), std::sin(p.y * 0.19f + p.x * 0.15f) + 0.5f * std::sin(p.x * 0.41f + p.y * 0.35f)} * 0.55f;
    }
    // A stone with this outline (anticlockwise), as long as from t0 to t1, its edges there rounded.
    void carve(const std::string& name, std::vector<Flat> c, float t0, float t1, const At& at, float detail, float edge = 1.8f) {
        // Points along it, close together; with their ways outwards, two of them at a sharp corner.
        struct Point { Flat p, n; float along; bool last; };
        std::vector<Flat> fine;
        std::vector<bool> corner;
        const size_t n = c.size();
        auto way = [&](size_t i) { const Flat &a = c[i % n], &b = c[(i + 1) % n]; const float l = std::hypot(b[0] - a[0], b[1] - a[1]); return Flat{(b[1] - a[1]) / l, (a[0] - b[0]) / l}; };
        for (size_t i = 0; i < n; i++) {
            const Flat a = c[i], b = c[(i + 1) % n], u = way(i + n - 1), v = way(i);
            const int k = std::max(1, int(std::hypot(b[0] - a[0], b[1] - a[1]) / 7));
            for (int j = 0; j < k; j++) {
                const float t = float(j) / float(k);
                fine.push_back({a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t}), corner.push_back(!j && u[0] * v[0] + u[1] * v[1] < 0.8f);
            }
        }
        const size_t m = fine.size();
        auto out = [&](size_t i, int side) {   // side: -1 of the piece before it, 1 after, 0 between
            const Flat &a = fine[(i + m - 1) % m], &b = fine[i % m], &d = fine[(i + 1) % m];
            Flat u{b[1] - a[1], a[0] - b[0]}, v{d[1] - b[1], b[0] - d[0]};
            const float l = std::hypot(u[0], u[1]), k = std::hypot(v[0], v[1]);
            u = {u[0] / l, u[1] / l}, v = {v[0] / k, v[1] / k};
            if (side < 0) return u;
            if (side > 0) return v;
            const float g = 1 + u[0] * v[0] + u[1] * v[1];
            return Flat{(u[0] + v[0]) / std::max(g, 0.4f), (u[1] + v[1]) / std::max(g, 0.4f)};
        };
        std::vector<Point> ring;
        float along = 0;
        for (size_t i = 0; i <= m; i++) {
            const size_t k = i % m;
            if (i) along += std::hypot(fine[k][0] - fine[i - 1][0], fine[k][1] - fine[i - 1][1]);
            if (corner[k]) {
                if (i) ring.push_back({fine[k], out(k, -1), along, true});
                if (i < m) ring.push_back({fine[k], out(k, 1), along, false});
            } else ring.push_back({fine[k], out(k, 0), along, false});
        }
        struct Row { float t, in, tip; };   // how far along, how far in, how much it looks to its end
        std::vector<Row> rows;
        for (int j = 0; j <= 4; j++) { const float g = PI / 2 * float(j) / 4; rows.push_back({t0 + edge * (1 - std::sin(g)), edge * (1 - std::cos(g)), -std::cos(PI / 2 - g)}); }
        std::reverse(rows.begin(), rows.end());
        std::vector<Row> all;
        for (const Row& q : rows) all.push_back(q);
        const int k = std::max(1, int((t1 - t0 - 2 * edge) / 8));
        for (int j = 1; j < k; j++) all.push_back({t0 + edge + (t1 - t0 - 2 * edge) * float(j) / float(k), 0, 0});
        for (auto q = rows.rbegin(); q != rows.rend(); ++q) all.push_back({t1 - (q->t - t0), q->in, -q->tip});
        auto put = [&](const Flat& p, const Flat& inward, float in, float t) { return worn(at(p[0] - inward[0] * in, p[1] - inward[1] * in, t)); };
        std::vector<Flat> shared;    // where each point moves when its end is rounded: alike for both of a corner
        for (size_t i = 0; i < m; i++) shared.push_back(out(i, 0));
        auto nearest = [&](const Point& q) { size_t b = 0; for (size_t i = 0; i < m; i++) if (std::fabs(fine[i][0] - q.p[0]) + std::fabs(fine[i][1] - q.p[1]) < 1e-3f) b = i; return shared[b]; };
        std::vector<Flat> inwards;
        for (const Point& q : ring) inwards.push_back(nearest(q));
        Patch& p = add(name, detail);
        const uint32_t w = uint32_t(ring.size());
        float down = 0;
        for (size_t j = 0; j < all.size(); j++) {
            if (j) down += std::max(0.05f, length(at(c[0][0], c[0][1], all[j].t) - at(c[0][0], c[0][1], all[j - 1].t)) + std::fabs(all[j].in - all[j - 1].in) * 0.6f);
            for (uint32_t i = 0; i < w; i++) {
                const Point& q = ring[i];
                const V3 here = at(q.p[0], q.p[1], all[j].t), side = unit(at(q.p[0] - q.n[1], q.p[1] + q.n[0], all[j].t) - here), end = unit(at(q.p[0], q.p[1], all[j].t + 1) - here);
                V3 o = unit(cross(side, end));
                if (dot(o, at(q.p[0] + q.n[0], q.p[1] + q.n[1], all[j].t) - here) < 0) o = o * -1;
                p.v.push_back({put(q.p, inwards[i], all[j].in, all[j].t), unit(o * std::sqrt(std::max(0.f, 1 - all[j].tip * all[j].tip)) + end * all[j].tip), q.along, down});
                if (i && j && !(q.along == ring[i - 1].along)) { const uint32_t e = uint32_t(j) * w + i; p.tri.insert(p.tri.end(), {e - w - 1, e - w, e, e - w - 1, e, e - 1}); }
            }
        }
        p.w = along, p.h = down;
        rocky(p);
        const std::vector<uint32_t> tri = ears(fine);
        float a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f;
        for (const Flat& q : fine) a0 = std::min(a0, q[0]), a1 = std::max(a1, q[0]), b0 = std::min(b0, q[1]), b1 = std::max(b1, q[1]);
        for (int e = 0; e < 2; e++) {
            Patch& f = add(name + " end", detail);
            const float t = e ? t1 : t0;
            for (size_t i = 0; i < m; i++) {
                const V3 here = at(fine[i][0], fine[i][1], t);
                f.v.push_back({put(fine[i], shared[i], edge, t), unit(at(fine[i][0], fine[i][1], t + (e ? 1.f : -1.f)) - here), fine[i][0] - a0, b1 - fine[i][1]});
            }
            f.tri = tri, f.w = a1 - a0, f.h = b1 - b0;
            rocky(f);
        }
    }

    void throne(float x, float z) {
        const V3 f = unit({CIRCLE_X - x, 0, CIRCLE_Z - z}), s{f.z, 0, -f.x};
        constexpr float DETAIL = 2.1f;
        auto to = [=](float u, float h, float d) { return V3{x, FOOT + h, z} + s * u + f * d; };
        // The sides, wider at their feet, and the arms on them, rolled in at their ends.
        for (float k : {-1.f, 1.f}) {
            carve("throne side", {{-47, -14}, {38, -14}, {35, 50}, {-22, 66}, {-47, 66}}, 0, 25, [=](float d, float h, float t) {
                const float in = 40, outer = 65 - 10 * std::clamp(h / 66, 0.f, 1.f);
                return to(k * (in + (outer - in) * t / 25), h, d);
            }, DETAIL);
            std::vector<Flat> arm = {{-24, 65}, {22, 53.5f}, {28, 49}, {28.5f, 43}};
            for (int i = 0; i <= 14; i++) { const float a = (-140 + 240 * float(i) / 14) * PI / 180; arm.push_back({35.5f + 10 * std::cos(a), 48.5f + 10 * std::sin(a)}); }
            arm.push_back({-24, 74});
            carve("throne arm", arm, 37, 66, [=](float d, float h, float t) { return to(k * t, h - 4 * (66 - t) / 29 * std::clamp((30 - d) / 54, 0.f, 1.f), d); }, DETAIL, 2.4f);
        }
        carve("throne seat", {{-28, -14}, {27, -14}, {27, 35}, {25, 37}, {-28, 39}}, -41, 41, [=](float d, float h, float t) { return to(t, h, d); }, DETAIL);
        carve("throne step", {{18, -14}, {37, -14}, {36, 9}, {18, 10}}, -41, 41, [=](float d, float h, float t) { return to(t, h, d); }, DETAIL);
        carve("throne back", {{-58, -14}, {58, -14}, {53, 64}, {51, 112}, {40, 120}, {20, 126}, {0, 128}, {-20, 126}, {-40, 120}, {-51, 112}, {-53, 64}}, -48, -27.5f, [=](float u, float h, float t) { return to(u, h, t); }, DETAIL);
        for (float k : {-1.f, 1.f}) {
            std::vector<Flat> c = {{28.5f, 34}, {52, 34}, {50.5f, 114}, {28.5f, 114}};
            if (k < 0) { for (Flat& q : c) q[0] = -q[0]; std::reverse(c.begin(), c.end()); }
            carve("throne pillar", c, -32, -17, [=](float u, float h, float t) { return to(u, h, t); }, DETAIL);
        }
        carve("throne lintel", {{-50, 111.5f}, {50, 111.5f}, {41, 119}, {20, 125}, {0, 127}, {-20, 125}, {-41, 119}}, -32, -17, [=](float u, float h, float t) { return to(u, h, t); }, DETAIL);
        // The roof over it, bent, its edges hanging down.
        std::vector<Flat> roof;
        for (int i = 0; i <= 24; i++) { const float a = (92 - 184 * float(i) / 24) * PI / 180; roof.push_back({63 * std::sin(a), 101 + 31 * std::cos(a)}); }
        for (int i = 0; i <= 20; i++) { const float a = (-80 + 160 * float(i) / 20) * PI / 180; roof.push_back({55 * std::sin(a), 101 + 22.5f * std::cos(a)}); }
        carve("throne roof", roof, -49, -15, [=](float u, float h, float t) { return to(u, h, t); }, DETAIL);
        // The shield on its back, as deep as it is dark.
        Patch& p = sheet("throne shield", 44, 58, [=](int i, int j) { return to(-29.5f + 59 * float(i) / 44, 112 - 75 * float(j) / 58, -26.5f); }, to(0, 70, -60), 3.4f);
        rocky(p), p.relief = 2.2f;
        for (float d : {-25.f, 5.f}) r.blocks.push_back({to(0, 0, d).x, to(0, 0, d).z, 0, 0, 64});
    }
};
}  // namespace

Room circle() {
    Circle m;
    Room& r = m.r;
    m.lay = {GROUND, {-150, MID_Z, 8000, 330}, {}};
    m.west = -4400, m.east = 5400, m.south = -5000, m.north = 1500, m.middle = {CIRCLE_X, 0, CIRCLE_Z}, m.size = SIZE;
    r.lens = {225.3f, 265.8f, 159.3f, 101.0f, 0};
    r.mist = {0.00075f, 18, {0.632f, 0.710f, 0.630f}, -UP};
    r.endless = true, r.sun = {0.80f, 0.42f, 0.42f};
    r.outdoors = true, r.eye = 85, r.high = 380, r.flat = m.lay.house;
    r.x0 = CIRCLE_X - 1000, r.x1 = CIRCLE_X + 1000, r.z0 = -1960, r.z1 = CIRCLE_Z + 1000, r.floor = GROUND - UP;
    r.grows = [](float x, float z) { return !paved(x, z); };
    // Beside the stones the views have the sky and the mist, and those are greener.
    r.wrong = [](V3, V3 p, V3 c) {
        const float d = std::hypot(p.x - CIRCLE_X, p.z - CIRCLE_Z);
        return d > 520 && d < 930 && p.y > GROUND + mound(p.x, p.z) - UP + 8 && c.y > c.x + 1.8f && c.x > 45;
    };
    r.start = {-150, 0, -1700}, r.startYaw = 0;
    r.doors = {{-330, -1960, 30, -1850, {0, 0, -1}, "stones", -2240, -150, 180}};
    r.round = {{-150, 0, -1700}, {-150, 0, -1384}, {-140, 0, -859}, {253, 0, -894}, {330, 0, -700}, {-158, 0, -421}, {-543, 0, -859}, {-600, 0, -640}, {-300, 0, -400}, {100, 0, -350}, {300, 0, -1000}, {-150, 0, -1384}, {-150, 0, -1700}};

    m.avenue(true);
    for (Patch& p : r.patches) {   // what lies far below needs to be no finer than one sees it from here
        if (p.name == "hill" || p.name == "sky" || p.name == "mountains" || p.name == "far rocks" || p.name == "far ground") continue;
        bool near = false;
        for (const Vertex& v : p.v) near = near || std::hypot(v.p.x - CIRCLE_X, v.p.z - CIRCLE_Z) < 1000;
        if (!near || p.name == "ground") p.detail *= 0.4f;
    }
    for (const Seat& q : THRONES) m.throne(q.x, q.z);

    // One stays up on the hill.
    r.blocks.erase(std::remove_if(r.blocks.begin(), r.blocks.end(), [](const Block& b) { return std::hypot(b.x0 - CIRCLE_X, b.z0 - CIRCLE_Z) > 1400; }), r.blocks.end());
    for (int i = 0; i < 160; i++) {
        const float a = 2 * PI * float(i) / 160, x = CIRCLE_X + 985 * std::sin(a), z = CIRCLE_Z + 985 * std::cos(a);
        if (z > CIRCLE_Z - 940 || x < -330 || x > 30) r.blocks.push_back({x, z, 0, 0, 26});
    }
    // Lower by so much as the eye is higher.
    for (Patch& p : r.patches) for (Vertex& v : p.v) v.p.y -= UP;
    for (Veil& v : r.veils) v.at.y -= UP;
    r.ground = [lay = m.lay](float x, float z) { return lay.at(x, z) + std::max(0.f, mound(x, z) - 4) - UP; };
    r.climb = [ground = r.ground](float x, float z) { return std::clamp(ground(x, z) + 98, -60.f, 0.f); };
    return std::move(m.r);
}
