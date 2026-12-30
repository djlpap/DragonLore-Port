// The farm (CAB1.KFG), where the game begins, measured from its 176 views out of doors: 22 spots, eight ways to look
// from each. What stands on the ground is where the lines of sight from two or more spots cross; the trees and plants
// grow here anew, on the places where the pictures have them. The eye is 136.3 above the ground.
#include "maker.h"

namespace {
constexpr float GROUND = -136.3f, WATER = -141;
constexpr float WEST = -545, EAST = 1010, FRONT = -1165, REAR = -1970, RIDGE = -1560;   // the house's walls
constexpr float X0 = -3700, X1 = 4000, Z0 = -3150, Z1 = 1050, OUT = 9000;               // the ground near by; how far off the mountains stand
const V3 MIDDLE{200, 0, -1100};

using Flat = std::array<float, 2>;
// The pond's shore, and the posts of the fence from the gate round to it again.
const std::vector<Flat> SHORE = {{1150, -850}, {1200, -600}, {1330, -300}, {1550, -20}, {1900, 10}, {2250, -60}, {2550, -300}, {2800, -500}, {3000, -780}, {3100, -1100},
                                 {3000, -1400}, {2700, -1500}, {2600, -1400}, {2600, -1200}, {2550, -1050}, {2300, -960}, {1900, -1000}, {1650, -1130}, {1400, -1080}, {1200, -950}};
const std::vector<Flat> POSTS = {{375, 392}, {701, 403}, {1199, 392}, {1684, 400}, {2170, 280}, {2654, 182}, {2989, -199}, {3313, -562}, {3312, -1071}, {3312, -1560}, {2927, -1889},
                                 {2559, -2208}, {2075, -2430}, {1590, -2640}, {1102, -2600}, {617, -2660}, {125, -2650}, {-380, -2650}, {-850, -2640}, {-1360, -2640}, {-1845, -2420},
                                 {-2329, -2195}, {-2693, -1872}, {-3076, -1545}, {-3081, -1056}, {-3085, -545}, {-2762, -182}, {-2420, 194}, {-1955, 290}, {-1460, 400}, {-970, 400}, {-440, 400}, {-105, 392}};

// A smooth closed line through the shore's points.
std::vector<Flat> smooth(const std::vector<Flat>& c, int each) {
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
float inside(const std::vector<Flat>& c, float x, float z) {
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
bool onPath(float x, float z, float more) {
    const float t = (z + 1160) / 1580;   // 0 at the door, 1 at the gate
    return t > -0.02f && t < 1.05f && x > -75 + 40 * t - more && x < 95 + 145 * t + more;
}
// The ground's own rise and fall; none where one looks for it flat. (The same in grass.vert.)
float rise(float x, float z) {
    return 3.2f * std::sin(x * 0.0131f + 1.3f) * std::sin(z * 0.0117f) + 1.7f * std::sin(x * 0.031f + z * 0.022f) * std::sin(z * 0.037f - x * 0.012f + 2);
}

struct Farm : Maker {
    uint32_t dice = 4711;
    float shade = 1;      // of what is made next
    float roll() { dice = dice * 1664525u + 1013904223u; return float(dice >> 8) / 16777216.f; }
    float roll(float a, float b) { return a + (b - a) * roll(); }
    std::vector<Flat> shore = smooth(SHORE, 8);
    int bark = 0, fine = 0, plank = 0, blade = 0, straw = 0, logEnd = 0, logSide = 0, rock = 0;

    float ground(float x, float z) const {
        const float in = inside(shore, x, z), flat = std::clamp(std::max({(std::fabs(x - 232) - 900) / 200, (std::fabs(z + 1500) - 480) / 200, 0.f}), 0.f, 1.f);
        const float dip = in > -30 ? std::clamp((in + 30) / 160, 0.f, 1.f) : 0;
        return GROUND + rise(x, z) * flat * (1 - std::min(1.f, dip * 4)) - 45 * dip * dip * (3 - 2 * dip);
    }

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
            for (uint32_t i = 0; i < m; i++) {
                const Flat f = c[i % c.size()], was = c[(i + c.size() - 1) % c.size()], next = c[(i + 1) % c.size()];
                if (i) along += std::hypot(f[0] - was[0], f[1] - was[1]);
                const V3 way = s * (next[1] - was[1]) - o * (next[0] - was[0]);
                p.v.push_back({at + s * (f[0] * g) + o * (f[1] * g), unit(way), fold(from + t, q.w), fold(shift + along, q.h), 0, own});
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
        const int n = limb ? std::max(12, int(len / (rad * 0.55f))) : std::max(3, int(len / 32));
        const float to = left ? 0.66f : 0.25f;
        V3 bend{roll(-1, 1), 0, roll(-1, 1)};
        for (int i = 1; i <= n; i++) {
            way = unit(way + bend * (0.05f + 0.05f * roll()) + V3{0, 0.03f, 0} * (left > 1 ? 1.f : -0.9f) + V3{roll(-1, 1), roll(-1, 1), roll(-1, 1)} * 0.05f);
            if (limb && i <= 8) way = unit(mix({0, 1, 0}, out, 0.125f * float(i)));
            at = at + way * (len / float(n));
            pts.push_back(at), rs.push_back(rad * (1 + (to - 1) * float(i) / float(n)) * (limb && i < 7 ? 0.75f + 0.42f * std::sin(PI / 8.4f * float(i)) : 1.f));
        }
        const float s0 = std::clamp((pts[0].y - base) / tall, 0.f, 1.f), s1 = std::clamp((at.y - base) / tall, 0.f, 1.f);
        pole(r.patches[wood], pts, rs, rad > 14 ? 20 : rad > 5 ? 10 : 6, s0 * s0 * 0.5f, s1 * s1 * 0.5f);
        if (!left || left == 1)
            for (int i = 0; i < (left ? 10 : 20); i++) {   // leaves about its end
                const float t = roll(left ? 0.4f : 0.15f, 1);
                const size_t j = std::min(pts.size() - 2, size_t(t * float(pts.size() - 1)));
                const V3 q = mix(pts[j], pts[j + 1], t * float(pts.size() - 1) - float(j));
                const V3 d = unit(way * 0.7f + V3{roll(-1, 1), roll(-0.35f, 0.5f), roll(-1, 1)});
                const float big = roll(0.7f, 1.35f);
                leaf(r.patches[green], q, d, {roll(-0.5f, 0.5f), 1, roll(-0.5f, 0.5f)}, 19 * big, 10 * big, std::min(0.99f, s1 * s1 * 0.5f + 0.18f + 0.1f * roll()));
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
        of(thick > 30 ? bark : fine, "tree wood", kBark).loose = true;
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
        pole(r.patches[wood], pts, rs, thick > 30 ? 28 : 16);
        const int limbs = thick > 30 ? 3 : 2 + (roll() < 0.5f), levels = tall > 560 ? 4 : 3;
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
        r.veils.push_back({{x, at.y + 20 * big, z}, 185 * big, 130 * big});
        for (int i = 0; i < 120; i++) {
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
        const int nx = int((X1 - X0) / CELL), nz = int((Z1 - Z0) / CELL);
        Patch& p = add("ground", 0.62f);
        for (int j = 0; j <= nz; j++)
            for (int i = 0; i <= nx; i++) {
                const float x = X0 + (X1 - X0) * float(i) / float(nx), z = Z0 + (Z1 - Z0) * float(j) / float(nz);
                p.v.push_back({{x, ground(x, z), z}, {}, x - X0, z - Z0});
            }
        const uint32_t w = uint32_t(nx) + 1;
        for (uint32_t j = 0; j <= uint32_t(nz); j++)
            for (uint32_t i = 0; i < w; i++) {
                const uint32_t k = j * w + i;
                const V3 a = p.v[i + 1 < w ? k + 1 : k].p - p.v[i ? k - 1 : k].p, b = p.v[j < uint32_t(nz) ? k + w : k].p - p.v[j ? k - w : k].p;
                p.v[k].n = unit(cross(b, a));
                if (i && j) p.tri.insert(p.tri.end(), {k - w - 1, k - w, k, k - w - 1, k, k - 1});
            }
        p.w = X1 - X0, p.h = Z1 - Z0;
        p.material = kGround, p.robust = p.strict = true, p.stuff = kGrass;
        const float O = OUT + 60;
        Patch& far = wall("far ground", cut({MIDDLE.x - O, MIDDLE.z - O, MIDDLE.x + O, MIDDLE.z + O}, {{X0 + 8, Z0 + 8, X1 - 8, Z1 - 8}}, 420),
                          [](float x, float z) { return V3{x, GROUND - 1.5f, z}; }, {0, 1, 0}, 0.085f);
        far.material = kGround, far.robust = far.strict = true, far.stuff = kGrass;
        // The mountains and the sky's foot, as the pictures have them; and the sky over it, which the shader makes.
        constexpr int N = 256, ROWS = 12;
        const float top = 2650, foot = GROUND - 40;
        Patch& m = add("mountains", 5400 / (2 * PI * OUT));
        for (int j = 0; j <= ROWS; j++)
            for (int i = 0; i <= N; i++) {
                const float a = 2 * PI * float(i) / N + PI, t = float(j) / ROWS, y = top + (foot - top) * t;   // (its seam is behind the house)
                m.v.push_back({{MIDDLE.x + OUT * std::sin(a), y, MIDDLE.z + OUT * std::cos(a)}, {-std::sin(a), 0, -std::cos(a)}, 2 * PI * OUT * float(i) / N, (top - foot) * t});
                if (i && j) { const uint32_t k = uint32_t(j * (N + 1) + i); m.tri.insert(m.tri.end(), {k - N - 2, k - N - 1, k, k - N - 2, k, k - 1}); }
            }
        m.w = 2 * PI * OUT, m.h = top - foot;
        m.material = kFar, m.plain = MIDDLE;
        Patch& d = add("sky", 0.0001f);
        for (int j = 0; j <= 16; j++)
            for (int i = 0; i <= 64; i++) {
                const float a = 2 * PI * float(i) / 64, e = PI / 2 * float(j) / 16;
                const V3 n{std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e)};
                d.v.push_back({V3{MIDDLE.x, top - 120, MIDDLE.z} + n * (OUT + 30), n * -1, 0, 0});
                if (i && j) { const uint32_t k = uint32_t(j * 65 + i); d.tri.insert(d.tri.end(), {k - 66, k - 65, k, k - 66, k, k - 1}); }
            }
        d.w = d.h = 1, d.material = kDome;
    }
    void pond() {
        r.water = WATER;
        constexpr float CELL = 25;
        float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
        for (const Flat& q : shore) x0 = std::min(x0, q[0]), x1 = std::max(x1, q[0]), z0 = std::min(z0, q[1]), z1 = std::max(z1, q[1]);
        x0 -= 30, x1 += 30, z0 -= 30, z1 += 30;
        const int nx = int((x1 - x0) / CELL), nz = int((z1 - z0) / CELL);
        Patch& p = add("water", 0.4f);
        std::vector<int> id(size_t(nx + 1) * size_t(nz + 1), -1);
        auto at = [&](int i, int j) {
            int& k = id[size_t(j) * size_t(nx + 1) + size_t(i)];
            if (k < 0) {
                const float x = x0 + float(i) * CELL, z = z0 + float(j) * CELL;
                k = int(p.v.size()), p.v.push_back({{x, WATER, z}, {0, 1, 0}, x - x0, z - z0, std::clamp((WATER - ground(x, z)) / 42, 0.f, 0.99f)});
            }
            return uint32_t(k);
        };
        for (int j = 0; j < nz; j++)
            for (int i = 0; i < nx; i++) {
                if (inside(shore, x0 + (float(i) + 0.5f) * CELL, z0 + (float(j) + 0.5f) * CELL) < -30) continue;
                const uint32_t a = at(i, j), b = at(i + 1, j), c = at(i + 1, j + 1), d = at(i, j + 1);
                p.tri.insert(p.tri.end(), {a, b, c, a, c, d});
            }
        p.w = float(nx) * CELL, p.h = float(nz) * CELL, p.material = kWater, p.robust = true;
        for (size_t i = 0; i < shore.size(); i++) {
            const Flat &a = shore[i], &b = shore[(i + 1) % shore.size()];
            line(a[0], a[1], b[0], b[1], 12);
        }
    }
    void line(float ax, float az, float bx, float bz, float rad) {   // one cannot step over it
        const int n = std::max(1, int(std::hypot(bx - ax, bz - az) / 22));
        for (int i = 0; i < n; i++) r.blocks.push_back({ax + (bx - ax) * float(i) / float(n), az + (bz - az) * float(i) / float(n), 0, 0, rad});
    }

    // ---- the fence and its gate
    void fence() {
        dice = 99, shade = 0.56f;
        for (size_t i = 0; i < POSTS.size(); i++) {
            const Flat q = POSTS[i], n = POSTS[std::min(i + 1, POSTS.size() - 1)], b = POSTS[i ? i - 1 : 0];
            const V3 way = unit({n[0] - b[0], 0, n[1] - b[1]});
            const bool gate = !i || i + 1 == POSTS.size();
            const float g = ground(q[0], q[1]);
            if (!gate) {
                Patch& p = of(plank, "fence post", kBark);
                const V3 lean{roll(-3, 3), 0, roll(-3, 3)};
                bar(p, {q[0], g - 12, q[1]}, V3{q[0], roll(-12, -6), q[1]} + lean, way, 34, 31, 0.012f, 0.18f);
            }
            if (i + 1 == POSTS.size()) break;
            const V3 d = unit({n[0] - q[0], 0, n[1] - q[1]}), s{d.z, 0, -d.x};
            const float over0 = i ? 34.f : -8.f, over1 = i + 2 < POSTS.size() ? 34.f : -8.f, g1 = ground(n[0], n[1]);
            for (int k = 0; k < 3; k++) {   // three rails, on one side of the post and the other in turn
                Patch& p = of(plank, "fence rail", kBark);
                const float up = 103 - 37 * float(k), out = ((int(i) + k) % 2 ? 1.f : -1.f) * 6;
                bar(p, V3{q[0], g + up + roll(-3, 3), q[1]} - d * (over0 + roll(-4, 4)) + s * out, V3{n[0], g1 + up + roll(-3, 3), n[1]} + d * (over1 + roll(-4, 4)) + s * out, {0, 1, 0}, 21, 13, 0.02f, 0.3f);
            }
            line(q[0], q[1], n[0], n[1], 18);
        }
        line(-105, 392, 375, 392, 18);
        // The gate: two tall posts with a beam across, shorter ones beside them, and two wings.
        dice = 5;
        auto upright = [&](float x, float z, float top, float rad) {
            Patch& p = of(plank, "gate post", kBark);
            std::vector<V3> pts;
            std::vector<float> rs;
            for (int i = 0; i <= 14; i++) {
                const float t = float(i) / 14;
                pts.push_back({x + 2 * std::sin(t * 5 + x), GROUND - 14 + (top - GROUND + 14) * t, z}), rs.push_back(rad * (1.06f - 0.1f * t));
            }
            pole(p, pts, rs, 20, 0, 0, true);
        };
        for (float x : {-87.f, 357.f}) {
            upright(x, 389, 160, 17);
            const float in = x < 0 ? 1.f : -1.f;
            upright(x + in * 34, 398, 78, 12);
            Patch& p = of(plank, "gate brace", kBark);   // the fork at its top
            for (float s : {-1.f, 1.f}) pole(p, {{x, 118, 389}, {x + s * 14, 140, 389}, {x + s * 26, 168, 389}}, {8, 8, 7}, 10, 0, 0, true);
        }
        Patch& beam = of(plank, "gate beam", kBark);
        std::vector<V3> pts;
        std::vector<float> rs;
        for (int i = 0; i <= 24; i++) {
            const float t = float(i) / 24;
            pts.push_back({-165 + 600 * t, 176 + 3 * std::sin(t * 7), 389 + 2 * std::sin(t * 9)}), rs.push_back(14.5f - 1.5f * t);
        }
        pole(beam, pts, rs, 18, 0, 0, true);
        for (int wing = 0; wing < 2; wing++) {
            const float a = wing ? 142.f : -48.f, b = wing ? 318.f : 129.f;
            Patch& p = of(plank, "gate wing", kBark);
            for (int k = 0; k < 6; k++) bar(p, {a, GROUND + 12 + 22 * float(k), 411}, {b, GROUND + 12 + 22 * float(k) + roll(-2, 2), 411}, {0, 1, 0}, 9, 6, 0.02f);
            bar(p, {wing ? 146.f : 125.f, GROUND + 3, 416}, {wing ? 146.f : 125.f, 4, 416}, {1, 0, 0}, 15, 9, 0.01f);
            bar(p, {wing ? 238.f : 28.f, GROUND + 3, 416}, {wing ? 238.f : 28.f, 44, 416}, {1, 0, 0}, 14, 9, 0.01f);
        }
    }

    // ---- the house
    static float roofAt(float z) { return 385 - std::fabs(z - RIDGE) * 0.61f; }   // its upper side
    void house() {
        const V3 mid{(WEST + EAST) / 2, 0, RIDGE};
        auto stone = [&](Patch& p) -> Patch& { solid(p, mid); made(p, kStone, true); p.robust = true, p.relief = 5; return p; };
        const Box2 door{-52, GROUND - 6, 91, 37}, wins[2] = {{-370, -34, -255, 41}, {780, -34, 906, 41}};
        const float cell = 7;
        stone(wall("house front", cut({WEST, GROUND - 6, EAST, roofAt(FRONT) - 12}, {door, wins[0], wins[1]}, cell), [](float x, float y) { return V3{x, y, FRONT}; }, {0, 0, 1}, 1.5f));
        stone(wall("house rear", cut({WEST, GROUND - 6, EAST, roofAt(REAR) - 12}, {}, 10), [](float x, float y) { return V3{x, y, REAR}; }, {0, 0, -1}, 1.1f));
        for (float x : {WEST, EAST})   // the gables go up under the roof (what of them is over it, it hides: they are cut off there)
            stone(wall("house gable", cut({REAR, GROUND - 6, FRONT, 372}, {}, cell), [x](float z, float y) { return V3{x, std::min(y, roofAt(z) - 9), z}; }, {x < 0 ? -1.f : 1.f, 0, 0}, 1.25f));
        // Door and windows, set back in the wall, and their timbers.
        auto hole = [&](const std::string& name, Box2 b, float deep) {
            const float z = FRONT - deep;
            Patch& back = flat(name, {{b.a1, b.b1, z}, {b.a0, b.b1, z}, {b.a0, b.b0, z}, {b.a1, b.b0, z}}, 2);
            for (Vertex& v : back.v) v.n = {0, 0, 1};
            back.solid = true, back.robust = true;
            const V3 c[4] = {{b.a0, b.b0, 0}, {b.a0, b.b1, 0}, {b.a1, b.b1, 0}, {b.a1, b.b0, 0}};
            for (int i = 0; i < 4; i++) {
                V3 p = c[i], q = c[(i + 1) % 4];
                Patch& s = flat(name + " reveal", {{p.x, p.y, FRONT + 1}, {q.x, q.y, FRONT + 1}, {q.x, q.y, z}, {p.x, p.y, z}}, 1.2f);
                solid(s, {p.x * 2 - (b.a0 + b.a1) / 2, p.y * 2 - (b.b0 + b.b1) / 2, z}), made(s, kStone, true);
            }
        };
        hole("door", door, 13), hole("window", wins[0], 18), hole("window", wins[1], 18);
        const V3 n{0, 0, 1};
        auto beam = [&](V3 a, V3 b, float wide, float out) { timber("house beam", a, b, wide, n, out, 2, 1.6f); r.patches.back().robust = true; };
        beam({122, 56, FRONT}, {-92, 56, FRONT}, 30, 11);
        beam({99, GROUND - 4, FRONT}, {99, 41, FRONT}, 16, 9), beam({-64, GROUND - 4, FRONT}, {-64, 41, FRONT}, 16, 9);
        for (const Box2& w : wins) beam({w.a1 + 15, 52, FRONT}, {w.a0 - 14, 52, FRONT}, 20, 10), beam({w.a1 + 15, -44, FRONT}, {w.a0 - 14, -44, FRONT}, 21, 13);
        for (float x : {WEST + 14, EAST - 14}) beam({x, GROUND - 4, FRONT}, {x, roofAt(FRONT) - 14, FRONT}, 29, 8);
        for (float x : {WEST, EAST}) {
            const V3 o{x < 0 ? -1.f : 1.f, 0, 0};
            timber("house beam", {x, 142, RIDGE + 352}, {x, 142, RIDGE - 352}, 26, o, 9, 2, 1.4f), r.patches.back().robust = true;
        }
        roof();
        chimney();
        shed();
        r.blocks.push_back({WEST, REAR, EAST, FRONT, 0});
    }
    // Old thatch, with moss: a thick hide over the rafters, uneven, and boards along its gable edges.
    void roof() {
        shade = 0.30f;
        const float a0 = WEST - 27, a1 = EAST + 30, reach = 458, thick = 17;
        auto rough = [](float x, float d) { return 1.8f * std::sin(x * 0.043f + d * 0.02f) * std::sin(d * 0.057f + 1) + 1.3f * std::sin(x * 0.11f + 2 * std::sin(d * 0.05f)); };
        for (float side : {1.f, -1.f}) {
            const float CELL = side > 0 ? 9.f : 13.f;
            const int nx = int((a1 - a0) / CELL), nd = int(reach / CELL);
            Patch& p = add("roof", side > 0 ? 1.15f : 1.f);
            const V3 n = unit({0, 1, 0.61f * side});
            for (int j = 0; j <= nd; j++)
                for (int i = 0; i <= nx; i++) {
                    const float x = a0 + (a1 - a0) * float(i) / float(nx), d = reach * float(j) / float(nd);
                    const float edge = std::min(1.f, float(std::min({i, nx - i, nd - j})) / 3), sag = 5 * std::sin(PI * float(i) / float(nx)) * (j ? 1.f : 0.6f);
                    p.v.push_back({V3{x, roofAt(RIDGE + d * side) - sag - 6 * (1 - edge) * (1 - edge), RIDGE + d * side} + n * (rough(x, d * side) * edge * (j ? 1.f : 0.f)), n, x - a0, d * 1.171f});
                    if (i && j) { const uint32_t k = uint32_t(j * (nx + 1) + i); p.tri.insert(p.tri.end(), {k - uint32_t(nx) - 2, k - uint32_t(nx) - 1, k, k - uint32_t(nx) - 2, k, k - 1}); }
                }
            p.w = a1 - a0, p.h = reach * 1.171f, p.solid = true, p.relief = 3;
            made(p, kThatch, true, false), p.robust = true;
            // Its under side, and the lower edge.
            const float ze = RIDGE + reach * side, ye = roofAt(ze);
            Patch& low = flat("roof under", {{a0, ye - thick, ze}, {a1, ye - thick, ze}, {a1, 385 - thick, RIDGE}, {a0, 385 - thick, RIDGE}}, 0.6f);
            for (Vertex& v : low.v) v.n = n * -1;
            low.solid = true, low.plain = {0.09f, 0.075f, 0.045f};
            shade = 0.55f;
            Patch& edge = of(straw, "eaves", kBark);
            bar(edge, {a0 + 2, ye - 9, ze - 6 * side}, {a1 - 2, ye - 9, ze - 6 * side}, {0, 1, 0}, 18, 14, 0.03f, 0.45f);
            for (float x : {a0 + 4, a1 - 4}) {   // the hide's rim over the gables, a dark rail against the wall, and the boards between
                const float in = x < a0 + 9 ? 1.f : -1.f;
                shade = 0.5f;
                Patch& b = of(straw, "gable rim", kBark);
                bar(b, {x, 385 - 8, RIDGE - 3 * side}, {x, ye - 9, ze}, {0, 1, 0}, 19, 9, 0.03f, 0.4f);
                shade = 0.22f;
                Patch& c = of(plank, "gable rail", kBark);
                bar(c, {x + in * 24, 385 - 30, RIDGE}, {x + in * 24, ye - 31, ze - 4 * side}, {0, 1, 0}, 16, 6, 0.01f);
                Patch& d = of(logSide, "gable boards", kBark);
                for (float t = 6; t < reach - 8; t += 13.5f) {
                    shade = roll(0.35f, 1.0f);
                    const float z = RIDGE + t * side, y = roofAt(z) - thick - 4;
                    bar(d, {x, y, z}, {x + in * 24, y, z}, {0, -0.61f * side, 1}, 14.5f, 3, 0, 0.15f);
                }
            }
        }
        shade = 0.30f;
        Patch& ridge = of(plank, "ridge pole", kBark);
        std::vector<V3> pts;
        std::vector<float> rs;
        for (int i = 0; i <= 40; i++) {
            const float t = float(i) / 40;
            pts.push_back({a0 - 22 + (a1 - a0 + 44) * t, 383 - 3 * std::sin(PI * t), RIDGE + 2 * std::sin(t * 9)}), rs.push_back(8);
        }
        pole(ridge, pts, rs, 14, 0, 0, true);
        for (float x : {a0 - 6, a1 + 6}) {   // where the boards cross
            Patch& b = of(plank, "finial", kBark);
            for (float s : {-1.f, 1.f}) bar(b, {x, 360, RIDGE - 22 * s}, {x, 412, RIDGE + 17 * s}, {0, 1, 0.6f * s}, 13, 5, 0.01f);
        }
    }
    void chimney() {
        const float x0 = 408, x1 = 584, z0 = -1292, z1 = -1202, top = 338;
        const V3 mid{(x0 + x1) / 2, 200, (z0 + z1) / 2};
        auto stone = [&](Patch& p) { solid(p, mid); made(p, kStone, true); p.one = true, p.relief = 4; for (Vertex& v : p.v) v.shade = 0.7f; };
        stone(wall("chimney", cut({x0, 120, x1, top}, {}, 6), [&](float x, float y) { return V3{x, y, z1}; }, {0, 0, 1}, 1.6f));
        stone(wall("chimney", cut({x0, 160, x1, top}, {}, 8), [&](float x, float y) { return V3{x, y, z0}; }, {0, 0, -1}, 1.3f));
        for (float x : {x0, x1}) stone(wall("chimney", cut({z0, 120, z1, top}, {}, 6), [x](float z, float y) { return V3{x, y, z}; }, {x < mid.x ? -1.f : 1.f, 0, 0}, 1.6f));
        // Its open top: a rim, and the dark inside.
        Patch& rim = wall("chimney top", cut({x0, z0, x1, z1}, {{x0 + 22, z0 + 22, x1 - 22, z1 - 22}}), [&](float x, float z) { return V3{x, top, z}; }, {0, 1, 0}, 1);
        made(rim, kStone);
        const V3 c[4] = {{x0 + 22, 0, z0 + 22}, {x0 + 22, 0, z1 - 22}, {x1 - 22, 0, z1 - 22}, {x1 - 22, 0, z0 + 22}};
        for (int i = 0; i < 4; i++) {
            const V3 a = c[i], b = c[(i + 1) % 4];
            flat("flue", {{a.x, top, a.z}, {b.x, top, b.z}, {b.x, top - 90, b.z}, {a.x, top - 90, a.z}}, 0.3f).plain = {0.02f, 0.018f, 0.015f};
        }
        flat("flue", {{c[0].x, top - 90, c[0].z}, {c[1].x, top - 90, c[1].z}, {c[2].x, top - 90, c[2].z}, {c[3].x, top - 90, c[3].z}}, 0.3f).plain = {0.005f, 0.005f, 0.005f};
    }
    // The lean-to: a roof of planks on two posts, and the wood for the winter under it.
    void shed() {
        dice = 77, shade = 0.15f;
        const V3 back{0, 172, -1206}, front{0, 60, -886};
        for (float x = 334; x < 766; x += 19.6f) {
            Patch& p = of(plank, "shed plank", kBark);
            const float a = roll(-3, 3), b = roll(-7, 7);
            bar(p, {x + 9.8f, back.y + roll(-1.5f, 1.5f), back.z}, {x + 9.8f + a, front.y + roll(-1.5f, 1.5f), front.z + b}, {1, 0, 0}, 18.8f, 5, 0.008f, 0.3f);
        }
        shade = 0.2f;
        for (float x : {355.f, 744.f}) {
            Patch& p = of(plank, "shed post", kBark);
            bar(p, {x, GROUND - 10, -908}, {x, 50, -908}, {1, 0, 0}, 25, 25, 0.01f, 0.3f);
            bar(p, {x, 44, -900}, {x, 146, FRONT - 10}, {0, 1, 0}, 16, 13, 0.01f);
            bar(p, {x, 30, -900}, {x, 34, FRONT}, {0, 1, 0}, 15, 13, 0.01f);
            r.blocks.push_back({x, -908, 0, 0, 14});
            r.veils.push_back({{x, -40, -908}, 30, 190});   // (close before a spot: a little beside its place it hides much)
        }
        Patch& along = of(plank, "shed beam", kBark);
        bar(along, {338, 38, -908}, {762, 38, -908}, {0, 1, 0}, 17, 15, 0.01f);
        logs();
        r.blocks.push_back({306, FRONT, 722, -1062, 0});
    }

    // Logs, their ends to the front, thick ones and thin ones: each laid where it comes to lie lowest.
    void logs() {
        dice = 21, shade = 0.75f;
        const float mid = 514, half = 205, z = -1066;
        auto top = [&](float x) { return GROUND + 104 * std::pow(std::max(0.f, 1 - std::pow(std::fabs(x - mid) / half, 2.2f)), 0.62f); };
        struct Log { float x, y, r; };
        std::vector<Log> had;
        for (int fails = 0; fails < 60;) {
            const float rad = roll() < 0.42f ? roll(9.5f, 13) : roll(4.2f, 7.5f);
            Log best{0, 1e9f, rad};
            for (int k = 0; k < 90; k++) {
                const float x = mid + roll(-half, half);
                float y = GROUND + rad;
                for (const Log& l : had) {
                    const float need = l.r + rad + 1.3f, dx = std::fabs(l.x - x);
                    if (dx < need) y = std::max(y, l.y + std::sqrt(need * need - dx * dx));
                }
                if (y + rad * 0.6f < top(x) && y < best.y) best = {x, y, rad};
            }
            if (best.y > 1e8f) { fails++; continue; }
            had.push_back(best);
        }
        Patch& side = of(logSide, "log", kBark);
        std::vector<size_t> at;   // where each begins in the patch
        for (const Log& l : had) {
            at.push_back(side.v.size());
            const float out = roll(-6, 4), a = roll(-2, 2), own = shade;
            pole(side, {{l.x, l.y, z + out}, {l.x + a * 0.4f, l.y, z - 34}, {l.x + a, l.y, FRONT + 2}}, {l.r, l.r, l.r}, 14);
            shade = own;
        }
        Patch& ends = of(logEnd, "log end", kBark);
        const Patch& q = r.patches[size_t(logEnd)];
        at.push_back(side.v.size());
        for (size_t n = 0; n + 1 < at.size(); n++) {   // on the first ring of each
            const uint32_t ring = uint32_t(at[n]), k = uint32_t(ends.v.size()), m = uint32_t(at[n + 1] - at[n]) / 3 - 1;
            const float turn = roll(0, 2 * PI), own = shade * roll(0.75f, 1.35f), much = roll(0.40f, 0.48f);
            const V3 c = side.v[ring].p * 0.5f + side.v[ring + m / 2].p * 0.5f;
            ends.v.push_back({c + V3{0, 0, 0.8f}, {0, 0, 1}, q.w / 2, q.h / 2, 0, own});
            for (uint32_t i = 0; i <= m; i++) {
                const float t = 2 * PI * float(i) / float(m) + turn;
                ends.v.push_back({side.v[ring + i % m].p, unit(V3{0, 0, 1} + unit(side.v[ring + i % m].p - c) * 0.25f), q.w * (0.5f + much * std::cos(t)), q.h * (0.5f + much * std::sin(t)), 0, own});
                if (i) ends.tri.insert(ends.tri.end(), {k, k + i, k + i + 1});
            }
        }
        // The dark between them.
        Patch& dark = of(logSide, "log dark", kBark);
        std::vector<Flat> line;
        for (int i = 0; i <= 24; i++) { const float x = mid - half + 8 + (2 * half - 16) * float(i) / 24; line.push_back({x, std::max(GROUND, top(x) - 14)}); }
        for (const Flat& p : line) dark.v.push_back({{p[0], p[1], z - 16}, {0, 0, 1}, 1, 1, 0, 0.06f}), dark.v.push_back({{p[0], GROUND - 4, z - 16}, {0, 0, 1}, 1, 1, 0, 0.06f});
        for (uint32_t i = 2; i < dark.v.size(); i += 2) dark.tri.insert(dark.tri.end(), {i - 2, i, i + 1, i - 2, i + 1, i - 1});
        // Two that lie across, on top.
        for (const V3& c : {V3{470, 0, -1112}, V3{560, 0, -1118}}) {
            const float y = top(c.x) + 6;
            Patch& p = of(logSide, "log across", kBark);
            pole(p, {{c.x - 46, y, c.z}, {c.x, y + 1, c.z + 2}, {c.x + 44, y, c.z + 3}}, {9.5f, 10, 9.5f}, 14, 0, 0, true);
        }
    }

    // ---- the cart by the gate: two wheels, a floor of boards, two sides that lean out, and shafts tied together at their end
    void cart() {
        dice = 31, shade = 0.92f;
        const V3 f0{1063, -97, -79}, f1{1156, -96, -192}, b0{1172, -34, 14}, b1{1262, -36, -96};   // the floor: front and back, on the two sides
        const V3 t0{1003, -28, -83}, t1{1116, -31, -224}, u0{1159, 34, 53}, u1{1265, 32, -81};      // the sides' upper edges
        const V3 out = unit(f1 - f0), up{0, 1, 0};
        for (int i = 0; i < 11; i++) {
            const float t = (float(i) + 0.5f) / 11;
            Patch& p = of(plank, "cart floor", kBark);
            bar(p, mix(f0, b0, t) - out * 4, mix(f1, b1, t) + out * 4, b0 - f0, length(b0 - f0) / 11.6f, 5, 0.01f);
        }
        for (int s = 0; s < 2; s++) {
            const V3 a = s ? f1 : f0, b = s ? b1 : b0, c = s ? t1 : t0, d = s ? u1 : u0;
            for (int i = 0; i < 13; i++) {
                const float t = (float(i) + 0.5f) / 13;
                Patch& p = of(plank, "cart side", kBark);
                bar(p, mix(a, b, t), mix(c, d, t) + unit(mix(c, d, t) - mix(a, b, t)) * roll(-4, 6), d - c, length(d - c) / 13.8f, 5, 0.01f);
            }
            for (float t : {0.25f, 0.8f}) {
                Patch& p = of(plank, "cart rail", kBark);
                bar(p, mix(a, c, t) + out * (s ? 5.f : -5.f), mix(b, d, t) + out * (s ? 5.f : -5.f), c - a, 11, 6, 0.01f);
            }
            wheel(s ? V3{1214, -80, -146} : V3{1082, -80, 9}, out * (s ? 1.f : -1.f), 56);
            Patch& p = of(plank, "cart shaft", kBark);   // down, then along to where they meet
            const V3 tip = V3{960, -122, -212} + out * (s ? 7.f : -7.f);
            std::vector<V3> pts;
            std::vector<float> rs;
            for (int i = 0; i <= 16; i++) {
                const float t = float(i) / 16;
                const V3 q = mix(mix(a, a + V3{-34, -14, -30}, t), mix(a + V3{-34, -14, -30} + out * (s ? 6.f : -6.f), tip, t), t);
                pts.push_back(q), rs.push_back(7.5f - 2.6f * t);
            }
            pole(p, pts, rs, 10, 0, 0, true);
        }
        Patch& axle = of(plank, "cart axle", kBark);
        pole(axle, {{1068, -80, 26}, {1148, -80, -69}, {1228, -80, -163}}, {6, 7, 6}, 10, 0, 0, true);
        Patch& rope = of(blade, "cart rope", kBark);
        for (int i = 0; i < 5; i++) {
            std::vector<V3> pts;
            const V3 c = V3{972, -120, -202} + V3{-0.65f, 0, -0.62f} * (float(i) * 4.5f - 9);
            for (int k = 0; k <= 12; k++) { const float a = 2 * PI * float(k) / 12; pts.push_back(c + out * (std::cos(a) * 14) + up * (std::sin(a) * 8)); }
            pole(rope, pts, std::vector<float>(13, 2.3f), 6);
        }
        line(1000, -150, 1090, -10, 45), line(1090, -10, 1215, 0, 45), line(1000, -150, 1215, -140, 45), line(1215, -140, 1215, 0, 45), line(960, -212, 1010, -160, 14);
    }
    void wheel(V3 c, V3 axis, float rad) {
        axis = unit(axis);
        const V3 a = unit(cross(axis, {0, 1, 0})), b = cross(a, axis);
        Patch& p = of(plank, "cart wheel", kBark);
        constexpr int N = 40;
        std::vector<V3> pts;
        for (int k = 0; k < N; k++) {   // its rim, of bars end to end
            const float t0 = 2 * PI * float(k) / N, t1 = 2 * PI * float(k + 1) / N, m = rad - 6;
            const V3 q0 = c + a * (std::cos(t0) * m) + b * (std::sin(t0) * m), q1 = c + a * (std::cos(t1) * m) + b * (std::sin(t1) * m);
            bar(p, q0, q1, axis, 13, 12.5f);
        }
        for (int k = 0; k < 10; k++) {
            const float t = 2 * PI * float(k) / 10;
            const V3 d = a * std::cos(t) + b * std::sin(t);
            bar(p, c + d * 8, c + d * (rad - 8), axis, 7, 8);
        }
        pole(p, {c - axis * 10, c, c + axis * 14}, {13, 14, 9}, 16, 0, 0, true);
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
                p.v.push_back({{x + a * rx * C + b * rz * S, GROUND - 10 + high * d * jag, z - a * rx * S + b * rz * C}, {}, fold((a + 1) * rx, q.w), fold((b + 1) * rz, q.h), 0, 0.85f});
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
}  // namespace

Room farm() {
    Farm m;
    Room& r = m.r;
    r.x0 = -3000, r.x1 = 3250, r.z0 = -2600, r.z1 = 380, r.floor = GROUND;
    r.lens = {235.75f, 282.9f, 160, 93, 0.65f * PI / 180};
    r.other = [](V3 p) { return p.x > -100 && p.x < 600 && p.z < -1300 && p.z > -1800; };   // (in the house)
    r.outdoors = true, r.eye = 136.3f, r.high = 640;
    r.start = {110, 0, 215}, r.startYaw = 181, r.startPitch = 2;
    r.round = {{110, 0, 215}, {30, 0, -1100}, {-300, 0, -1080}, {-700, 0, -1300}, {-700, 0, -2100}, {300, 0, -2150}, {1300, 0, -2100}, {2350, 0, -1900}, {2300, 0, -1300}, {1500, 0, -1500},
               {1120, 0, -1150}, {1080, 0, -700}, {700, 0, -700}, {700, 0, 300}, {-900, 0, 250}, {-2000, 0, 0}, {-2200, 0, -900}, {-1200, 0, -900}, {110, 0, -100}};
    r.grows = [shore = m.shore](float x, float z) {
        if (x > WEST - 6 && x < EAST + 6 && z > REAR - 6 && z < FRONT + 6) return false;
        if (x > 320 && x < 730 && z > -1170 && z < -1050) return false;
        return !onPath(x, z, 4) && inside(shore, x, z) < -34;
    };

    // Bark, planks and leaves out of the pictures that have them largest.
    m.bark = m.piece("bark", 45, {76, 62, 67, 145, 115, 145, 117, 62}, 160, 92, 2.2f);     // (its grain along u: from top to foot)
    m.fine = m.piece("fine bark", 63, {85, 100, 84, 180, 68, 180, 67, 100}, 120, 26, 2.6f);
    m.plank = m.piece("plank", 175, {1, 125.5f, 206, 122.8f, 206, 132.6f, 1, 136.8f}, 365, 21, 2.3f);
    m.blade = m.piece("blade", 133, {112, 94, 192, 142, 192, 166, 112, 118}, 150, 34, 2);

    m.straw = m.piece("straw", 24, {200, 34, 248, 20, 248, 40, 205, 54}, 190, 74, 1.4f);
    m.rock = m.piece("rock", 45, {132, 66, 206, 66, 206, 95, 132, 95}, 420, 165, 0.8f);
    m.logEnd = m.piece("log end", 78, {106, 137, 129, 137, 129, 163, 106, 163}, 24, 24, 4);
    m.logSide = m.piece("log side", 72, {129, 116, 156, 112, 160, 119, 133, 125}, 100, 24, 2);

    m.land();
    m.pond();
    m.house();
    m.fence();
    m.cart();
    m.hill(3150, 930, 420, 300, 210, 0.75f);

    // Trees: where they stand, how thick, how high.
    const float trees[][4] = {{2608, -116, 46, 720}, {3089, -609, 24, 560}, {-2510, -1712, 50, 760}, {-1577, -2052, 17, 560}, {-841, -977, 21, 600}, {-562, 14, 17, 580}, {-784, -2266, 13, 480},
                              {-680, -3230, 14, 520}, {1303, -3625, 17, 600}, {1690, -2760, 48, 740}, {-1043, 1535, 26, 640}, {550, 1607, 34, 700}, {1735, 900, 20, 600}, {-3174, 609, 24, 620},
                              {-4286, -1466, 26, 640}, {-2026, -4628, 22, 640}, {-126, -4340, 24, 660}, {2528, -5179, 28, 700}, {4584, -54, 26, 660}, {4775, -2475, 26, 660}, {-2296, 2723, 28, 700},
                              {-923, 2995, 26, 660}, {1070, 2553, 28, 700}, {-5936, 917, 30, 740}};
    uint32_t n = 1;
    for (const auto& t : trees) m.tree(t[0], t[1], t[2], t[3], n++);
    for (const auto& t : {std::array<float, 3>{1575, 150, 0.85f}, {1236, -524, 1.05f}, {1356, -1123, 1}, {1801, -1753, 1.7f}, {2676, -1640, 1}, {1164, 1247, 1.1f}, {-2080, 712, 1.1f}, {-476, 1553, 1.1f}, {3700, -1300, 1}, {-3600, -800, 1}})
        m.agave(t[0], t[1], t[2], n++);
    for (const auto& t : {std::array<float, 3>{-426, -962, 220}, {1800, 212, 250}, {-2310, 98, 225}, {-1248, 570, 230}, {-195, 1310, 230}}) m.bamboo(t[0], t[1], t[2], n++);
    m.dice = 808;
    Patch& ferns = m.of(m.blade, "ferns", kBlade);
    ferns.loose = true;
    for (float x : {-2840.f, -2400.f, -2110.f, -1710.f})
        for (float z = -1240; z < -200; z += 245) {
            if (x < -2700 && z > -400) continue;
            m.fern(ferns, x + m.roll(-25, 25), z + m.roll(-25, 25), m.roll(0.9f, 1.2f));
        }
    return std::move(m.r);
}
