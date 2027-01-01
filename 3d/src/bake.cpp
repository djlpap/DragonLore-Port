#include "bake.h"
#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <numeric>
#include <thread>

bool Camera::see(V3 p, float& x, float& y, float& z) const {
    const float C = std::cos(yaw()), S = std::sin(yaw());
    const V3 d = p - eye;
    const float side = d.x * C - d.z * S;
    z = d.x * S + d.z * C;
    if (z < 2) return false;
    x = side / z * lens.fx + lens.cx, y = -d.y / z * lens.fy + lens.cy;
    return x >= 0 && x < 320 && y >= 0 && y < 200;
}

namespace { constexpr int BORDER = 8; }   // about each patch, so that it can be drawn small

float pack(Room& room, int size) {
    std::vector<Patch*> order;
    for (Patch& p : room.patches) if (p.like < 0) order.push_back(&p);
    for (float k = 1;; k *= 0.97f) {
        for (Patch* p : order) {
            p->pw = std::max(4, int(std::ceil(p->w * p->detail * k)) + 1);
            p->ph = std::max(4, int(std::ceil(p->h * p->detail * k)) + 1);
        }
        std::sort(order.begin(), order.end(), [](Patch* a, Patch* b) { return a->ph != b->ph ? a->ph > b->ph : a->pw > b->pw; });
        // Each where it lies lowest, on those laid already: `top` is how far down each column is taken (in steps of 4).
        constexpr int STEP = 4;
        const int n = size / STEP;
        std::vector<int> top(size_t(n), 0);
        bool fits = true;
        for (Patch* p : order) {
            const int w = (p->pw + 2 * BORDER + STEP - 1) / STEP, h = p->ph + 2 * BORDER;
            int at = -1, low = size;
            for (int i = 0; i + w <= n; i++) {
                int t = *std::max_element(top.begin() + i, top.begin() + i + w);
                if (t < low) low = t, at = i;
            }
            if (at < 0 || low + h > size) { fits = false; break; }
            std::fill(top.begin() + at, top.begin() + at + w, low + h);
            p->x = at * STEP + BORDER, p->y = low + BORDER;
        }
        if (!fits) continue;
        for (Patch& q : room.patches)
            for (Vertex& v : q.v) {
                const Patch& p = q.like < 0 ? q : room.patches[size_t(q.like)];
                v.u = (float(p.x) + 0.5f + v.u / std::max(p.w, 1e-3f) * float(p.pw - 1)) / float(size);
                v.v = (float(p.y) + 0.5f + v.v / std::max(p.h, 1e-3f) * float(p.ph - 1)) / float(size);
            }
        return k;
    }
}

std::vector<float> depths(const Room& room, const Camera& c, int w, int h, std::vector<int>* which, float swell) {
    std::vector<float> inverse(size_t(w) * h, 0.f);   // 1 / z, which goes evenly over the picture
    if (which) which->assign(size_t(w) * h, -1);
    const float C = std::cos(c.yaw()), S = std::sin(c.yaw());
    const float kx = float(w) / 320, ky = float(h) / 200, NEAR = 3;
    for (size_t n = 0; n < room.patches.size(); n++) {
        const Patch& p = room.patches[n];
        if (p.loose) continue;
        for (size_t t = 0; t + 2 < p.tri.size(); t += 3) {
            V3 in[3], out[4];
            for (int i = 0; i < 3; i++) {
                const Vertex& q = p.v[p.tri[t + size_t(i)]];
                V3 d = q.p + q.n * (p.material == kGlass || p.material == kWax ? swell : 0) - c.eye;
                in[i] = {d.x * C - d.z * S, d.y, d.x * S + d.z * C};
            }
            int m = 0;   // cut off at NEAR
            for (int i = 0; i < 3; i++) {
                V3 a = in[i], b = in[(i + 1) % 3];
                if (a.z >= NEAR) out[m++] = a;
                if ((a.z >= NEAR) != (b.z >= NEAR)) out[m++] = mix(a, b, (NEAR - a.z) / (b.z - a.z));
            }
            for (int f = 1; f + 1 < m; f++) {
                float x[3], y[3], q[3];
                const V3 v[3] = {out[0], out[f], out[f + 1]};
                for (int i = 0; i < 3; i++) {
                    x[i] = (v[i].x / v[i].z * c.lens.fx + c.lens.cx) * kx, y[i] = (-v[i].y / v[i].z * c.lens.fy + c.lens.cy) * ky;
                    q[i] = 1 / v[i].z;
                }
                float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
                if (std::fabs(area) < 1e-6f) continue;
                auto low = [](float a, float b, float e) { return std::min({a, b, e}); };
                auto high = [](float a, float b, float e) { return std::max({a, b, e}); };
                int x0 = int(std::max(0.f, low(x[0], x[1], x[2]) - 1)), x1 = int(std::min(float(w - 1), high(x[0], x[1], x[2]) + 1));
                int y0 = int(std::max(0.f, low(y[0], y[1], y[2]) - 1)), y1 = int(std::min(float(h - 1), high(y[0], y[1], y[2]) + 1));
                for (int j = y0; j <= y1; j++)
                    for (int i = x0; i <= x1; i++) {
                        float px = float(i) + 0.5f, py = float(j) + 0.5f;
                        float b1 = ((px - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (py - y[0])) / area;
                        float b2 = ((x[1] - x[0]) * (py - y[0]) - (px - x[0]) * (y[1] - y[0])) / area;
                        if (b1 < -1e-4f || b2 < -1e-4f || b1 + b2 > 1.0001f) continue;
                        float z = q[0] + (q[1] - q[0]) * b1 + (q[2] - q[0]) * b2;
                        float& o = inverse[size_t(j) * w + i];
                        if (z > o) { o = z; if (which) (*which)[size_t(j) * w + i] = int(n); }
                    }
            }
        }
    }
    for (float& f : inverse) f = f > 0 ? 1 / f : 1e9f;
    return inverse;
}

namespace {
constexpr int REACH = 3;   // how near an edge is too near, in the depth pictures

struct Texel { float r = 0, g = 0, b = 0, w = 0; };

V3 sample(const Picture& p, float x, float y) {   // x, y: 0 to 320, 0 to 200
    x = x * float(p.w) / 320 - 0.5f, y = y * float(p.h) / 200 - 0.5f;
    x = std::clamp(x, 0.f, float(p.w - 1) - 0.001f), y = std::clamp(y, 0.f, float(p.h - 1) - 0.001f);
    int i = int(x), j = int(y);
    float a = x - float(i), b = y - float(j);
    const uint32_t* q = &p.px[size_t(j) * p.w + i];
    const uint32_t c[4] = {q[0], q[1], q[p.w], q[p.w + 1]};
    const float k[4] = {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b};
    V3 o;
    for (int n = 0; n < 4; n++) o = o + V3{float(c[n] >> 16 & 255), float(c[n] >> 8 & 255), float(c[n] & 255)} * k[n];
    return o;
}

// Fills the texels with w = 0 from those about them: halved again and again, then back up.
void fill(std::vector<Texel>& t, int w, int h) {
    if (w <= 1 && h <= 1) return;
    int hw = (w + 1) / 2, hh = (h + 1) / 2;
    std::vector<Texel> half(size_t(hw) * hh);
    for (int y = 0; y < hh; y++)
        for (int x = 0; x < hw; x++) {
            Texel s;
            for (int j = 0; j < 2; j++)
                for (int i = 0; i < 2; i++) {
                    if (2 * x + i >= w || 2 * y + j >= h) continue;
                    const Texel& q = t[size_t(2 * y + j) * w + 2 * x + i];
                    s.r += q.r * q.w, s.g += q.g * q.w, s.b += q.b * q.w, s.w += q.w;
                }
            if (s.w > 0) s.r /= s.w, s.g /= s.w, s.b /= s.w, s.w = std::min(1.f, s.w);
            half[size_t(y) * hw + x] = s;
        }
    fill(half, hw, hh);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            Texel& q = t[size_t(y) * w + x];
            if (q.w >= 1) continue;
            float fx = std::clamp((float(x) - 0.5f) / 2, 0.f, float(hw - 1)), fy = std::clamp((float(y) - 0.5f) / 2, 0.f, float(hh - 1));
            int i = std::min(int(fx), std::max(0, hw - 2)), j = std::min(int(fy), std::max(0, hh - 2));
            float a = fx - float(i), b = fy - float(j);
            Texel s;
            for (int n = 0; n < 4; n++) {
                const Texel& c = half[size_t(std::min(j + n / 2, hh - 1)) * hw + std::min(i + n % 2, hw - 1)];
                float k = (n % 2 ? a : 1 - a) * (n / 2 ? b : 1 - b);
                s.r += c.r * k, s.g += c.g * k, s.b += c.b * k;
            }
            q.r += (s.r - q.r) * (1 - q.w), q.g += (s.g - q.g) * (1 - q.w), q.b += (s.b - q.b) * (1 - q.w);
            q.w = 1;
        }
}
// What each stuff is like: the pieces taken of it, along its grain and across, in units.
// And its colour in the dark: where the game painted no more than black, so that a light brought there shows what it is.
struct Kind { float along, across; V3 dark; };
constexpr Kind KIND[STUFFS] = {{0, 0, {}}, {24, 20, {16, 6.5f, 4}}, {16, 11, {16, 6.5f, 4}}, {44, 13, {15, 9, 5}}, {30, 13, {15, 7, 4}}, {24, 24, {16, 13.5f, 9}},
                               {34, 34, {15, 12, 7.5f}}, {40, 40, {14, 12, 8}}, {0, 0, {}}, {0, 0, {}},
                               {60, 44, {9, 7, 4}}, {60, 60, {9, 8, 4}}, {90, 90, {1, 1, 1}}, {60, 44, {9, 7, 4}}, {34, 34, {8, 7.5f, 5.5f}}, {20, 20, {9, 8, 4}}, {0, 0, {}}, {50, 44, {8, 9, 7.5f}}, {0, 0, {}}, {50, 50, {10, 7, 4}}, {60, 44, {16, 17, 15}}, {90, 80, {18, 19, 16}}, {270, 270, {3, 3, 2}}, {44, 40, {15, 12.5f, 8.5f}}};   // (none of clay, iron, cloth and whitened wood: they are smooth)

// Whether a view's colour can be this stuff's own (0 to 255).
bool own(Stuff s, V3 c, bool misty = false) {
    const float r = std::max(c.x, 1.f), g = c.y / r, b = c.z / std::max(c.y, 1.f);
    if (misty && (s == kGrass || s == kCrag)) return b > 0.60f && b < (r > 70 ? 0.87f : 0.92f) && g > 0.90f && c.y < 142;     // (no stone, no sky; nor the mist itself)
    if (s == kGrass && r < 26 && c.y < 30) return false;            // (it has no black: shadows before it)
    if (r < 14 && c.y < 14) return s != kClay && s != kLime && s != kLimeWood && s != kMarble;       // too dark to say
    const bool green = c.y > c.x * 1.03f;
    switch (s) {
    case kPlaster: return !green && g > 0.68f && b < 0.92f;
    case kPaving: return !green && !(g < 0.46f && r > 34);
    case kWood: case kEdge: return !green && (g < 0.66f || (b > 0.80f && g < 0.88f));   // (its shine is pale, but no yellow)
    case kTimber: case kBoard: return !green && (g < 0.70f || r < 24);
    case kClay: return !green && r > 60 && g > 0.70f && b < 0.86f;
    case kStone: return r < 48 ? !(g > 1.08f && b < 0.6f) : c.y <= c.x * 1.05f && g > 0.68f && b < 0.96f && b > 0.44f && r < 165;   // (its joints are of any dark colour)
    case kThatch: case kReed: return b < (r > 60 ? 0.62f : 0.80f) && g > 0.72f && r < 200;
    case kLime: case kLimeWood: return g > 1.035f && g < 1.30f && b > 0.62f && b < 0.98f;           // (white wash in a green light; its holes are dark)
    case kStraw: return g < 0.92f && g > 0.55f && b > 0.40f && r < 200;
    case kDryStone: return g > (r < 40 ? 0.70f : 0.72f) && b < (r < 45 ? 1.05f : 0.90f);
    case kCloth: return !green && g < 0.74f;
    case kEarth: return g > 0.82f && b > 0.52f;
    case kMenhir: return c.y < c.x * 1.055f + 4 && b > 0.76f;        // (no grass, no moss, no mist)
    case kFlag: return r < 95 ? g > 0.90f && g < 1.35f && b > 0.60f : g > 0.94f && g < 1.17f && b > 0.74f;    // (moss in its joints)
    case kGrass: return b > 0.66f && g > 0.80f;                     // (no leaf before it, no wood)
    case kMarble: return r > 32 && r < 178 && !green;           // (it has no black but where no light falls; nor its shine)
    case kIron: return !green && !(r > 48 && b < 0.84f);
    default: return true;
    }
}

// The colour a thing has without the mist before it, of which `through` is left.
V3 unmist(V3 c, const Mist& m, float through) {
    const V3 f = m.colour * 255;
    c = f + (c - f) * (1 / std::max(through, 0.2f));
    const float low = std::max(3.f, 0.25f * c.x + 0.4f * c.y + 0.1f * c.z);      // (no wild colours where little is left)
    return {std::clamp(c.x, low, 255.f), std::clamp(c.y, low, 255.f), std::clamp(c.z, low, 255.f)};
}

float light(const Texel& t) { return 0.35f * t.r + 0.5f * t.g + 0.15f * t.b + 1; }

// The mean over (2 rx + 1) x (2 ry + 1) texels about each.
std::vector<Texel> blur(const std::vector<Texel>& t, int w, int h, int rx, int ry) {
    std::vector<Texel> a(t.size()), o(t.size());
    for (int pass = 0; pass < 2; pass++) {
        const std::vector<Texel>& from = pass ? a : t;
        std::vector<Texel>& to = pass ? o : a;
        const int n = pass ? h : w, other = pass ? w : h, r = std::min(pass ? ry : rx, n);
        const size_t step = pass ? size_t(w) : 1, line = pass ? 1 : size_t(w);
        for (int k = 0; k < other; k++) {
            const Texel* f = &from[line * size_t(k)];
            Texel* q = &to[line * size_t(k)];
            double s[4] = {};
            auto add = [&](int i, double by) { const Texel& c = f[step * size_t(i)]; s[0] += c.r * by, s[1] += c.g * by, s[2] += c.b * by, s[3] += c.w * by; };
            for (int i = 0; i < std::min(r, n); i++) add(i, 1);
            for (int i = 0; i < n; i++) {
                if (i + r < n) add(i + r, 1);
                if (i - r - 1 >= 0) add(i - r - 1, -1);
                const float m = 1 / float(std::min(n - 1, i + r) - std::max(0, i - r) + 1);
                q[step * size_t(i)] = {float(s[0]) * m, float(s[1]) * m, float(s[2]) * m, float(s[3]) * m};
            }
        }
    }
    return o;
}

// A piece of some stuff that a view shows well, its grain along x, in shares of its colour round about.
struct Sample {
    int w = 0, h = 0;
    float detail = 1, worth = 0;   // texels a unit; how much there is to see in it
    std::vector<V3> t;
    V3 at(float x, float y) const {   // in units
        x = std::clamp(x * detail, 0.f, float(w - 1) - 0.01f), y = std::clamp(y * detail, 0.f, float(h - 1) - 0.01f);
        const int i = int(x), j = int(y);
        const float a = x - float(i), b = y - float(j);
        const V3* q = &t[size_t(j) * w + i];
        return mix(mix(q[0], q[1], a), mix(q[w], q[w + 1], a), b);
    }
};

// What a stuff's pieces are like where things are `small` as large as elsewhere.
Kind kind(Stuff s, float small) { Kind k = KIND[s]; return k.along *= small, k.across *= small, k; }

// The best pieces of a patch.
void gather(const Patch& p, const std::vector<Texel>& t, const std::vector<uint8_t>& seen, std::vector<Sample>& out, float small, bool scarce = false) {
    const Kind k = kind(p.stuff, small);
    const float d = float(p.pw - 1) / p.w;
    const int lx = int((p.along ? k.along : k.across) * 2.3f * d), ly = int((p.along ? k.across : k.along) * 2.3f * d);
    if (lx < 12 || ly < 12 || lx > p.pw || ly > p.ph) return;
    std::vector<Texel> s(t.size());
    for (size_t i = 0; i < t.size(); i++) s[i] = {light(t[i]), 0, 0, float(seen[i]) / 255};
    const std::vector<Texel> near = blur(s, p.pw, p.ph, 2, 2), wide = blur(s, p.pw, p.ph, lx / 4, ly / 4);
    uint32_t dice = 777;
    auto roll = [&](int n) { dice = dice * 1664525u + 1013904223u; return int((dice >> 8) % uint32_t(std::max(1, n))); };
    std::vector<std::pair<float, std::pair<int, int>>> found;
    // Where little is seen well it is looked for there only, and what is seen fairly well will do.
    const bool rare = small < 1 || scarce;
    std::vector<uint32_t> good;
    if (rare) for (size_t i = 0; i < s.size(); i += 7) if (s[i].w > 0.8f) good.push_back(uint32_t(i));
    if (rare && good.empty()) return;
    for (int n = 0; n < (rare ? 4000 : 500); n++) {
        int x, y;
        if (rare) {
            const uint32_t q = good[size_t(roll(int(good.size())))];
            x = std::clamp(int(q % uint32_t(p.pw)) - lx / 2, 0, p.pw - lx), y = std::clamp(int(q / uint32_t(p.pw)) - ly / 2, 0, p.ph - ly);
        } else x = roll(p.pw - lx + 1), y = roll(p.ph - ly + 1);
        float sum = 0, fine = 0, low = 1e9f, high = 0;
        int many = 0, lost = 0;
        for (int j = 0; j < ly; j += 3)
            for (int i = 0; i < lx; i += 3) {
                const size_t q = size_t(y + j) * p.pw + size_t(x + i);
                lost += rare && t[q].w <= 0 ? 1000 : s[q].w < (rare ? 0.45f : 0.9f);   // (never what no view shows)
                sum += wide[q].r, fine += std::fabs(near[q].r - wide[q].r) + std::fabs(s[q].r - near[q].r), many++;
                low = std::min(low, wide[q].r), high = std::max(high, wide[q].r);
            }
        if (lost * (rare ? 12 : 50) > many) continue;
        const float mean = sum / float(many);
        found.push_back({(fine / float(many) / mean - 0.12f * (high / low - 1)) * std::min(1.f, mean / 30), {x, y}});
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<Texel> whole;             // (with what no view shows filled smoothly: a piece must have no holes)
    if (!rare && !found.empty()) whole = t, fill(whole, p.pw, p.ph);
    std::vector<std::pair<int, int>> had;
    for (const auto& f : found) {
        const int x = f.second.first, y = f.second.second;
        bool apart = f.first > 0;
        for (auto q : had) apart = apart && (std::abs(q.first - x) > lx / 2 || std::abs(q.second - y) > ly / 2);
        if (!apart) continue;
        had.push_back({x, y});
        Sample o;
        o.w = p.along ? lx : ly, o.h = p.along ? ly : lx, o.detail = d, o.worth = f.first;
        for (int j = 0; j < o.h; j++)
            for (int i = 0; i < o.w; i++) {
                const size_t q = size_t(y + (p.along ? j : i)) * p.pw + size_t(x + (p.along ? i : j));
                const float m = wide[q].r;
                // (its own colour, against the mean brightness round about: the mean colour is taken off below)
                const Texel& c = rare && t[q].w <= 0 ? t[size_t(y + ly / 2) * p.pw + size_t(x + lx / 2)] : rare ? t[q] : whole[q];
                o.t.push_back(V3{c.r + 1, c.g + 1, c.b + 1} * (1 / m));
            }
        V3 mean;
        for (V3 q : o.t) mean = mean + q * (1 / float(o.t.size()));
        for (V3& q : o.t) q = {q.x / mean.x, q.y / mean.y, q.z / mean.z};
        out.push_back(std::move(o));
        if (had.size() >= 6) break;
    }
}

// What no view shows well was filled smoothly. This lays pieces of the same stuff over it, each such that it goes
// on from what is there already, as light and of such a colour as the smooth filling.
void weave(std::vector<Texel>& t, std::vector<uint8_t> seen, const Patch& p, const std::vector<Sample>& from, float small) {
    if (from.empty() || p.stuff == kNone) return;
    const int w = p.pw, h = p.ph;
    const Kind k = kind(p.stuff, small);
    const float d = float(p.pw - 1) / p.w;
    const float ux = p.along ? k.along : k.across, uy = p.along ? k.across : k.along;
    const int rx = std::max(4, int(ux * d / 2)), ry = std::max(4, int(uy * d / 2));   // half a piece's distance to the next
    // How light it is there: by what is near where a view shows it at all, however badly; else by all round about.
    std::vector<Texel> base = blur(t, w, h, rx, ry);
    {
        const int r = std::max(2, int((p.robust ? 11.f : 3.5f) * d));
        std::vector<Texel> s = t;
        for (size_t i = 0; i < t.size(); i++) s[i].w = seen[i] ? 1 : 0;
        s = blur(s, w, h, r, r);
        for (size_t i = 0; i < t.size(); i++) {
            const float a = std::clamp(s[i].w * 2 - 0.8f, 0.f, 1.f);
            base[i].r += (s[i].r - base[i].r) * a, base[i].g += (s[i].g - base[i].g) * a, base[i].b += (s[i].b - base[i].b) * a;
        }
    }
    for (size_t i = 0; i < t.size(); i++) {
        const float dark = std::max({base[i].r / k.dark.x, base[i].g / k.dark.y, base[i].b / k.dark.z});
        if (dark >= 1) continue;
        seen[i] = uint8_t(float(seen[i]) * std::clamp((dark - 0.6f) * 2.5f, 0.f, 1.f));
        const V3 to = p.dark.x > 0 ? mix(k.dark, p.dark, std::clamp((1 - dark) * 2, 0.f, 1.f)) : k.dark;
        base[i].r = std::max(base[i].r, to.x), base[i].g = std::max(base[i].g, to.y), base[i].b = std::max(base[i].b, to.z);
    }
    // What is there, in shares of what is round about.
    std::vector<V3> laid(size_t(w) * h);
    std::vector<float> sure(size_t(w) * h, 0.f);
    auto share = [&](size_t i) { return V3{(t[i].r + 1) / (base[i].r + 1), (t[i].g + 1) / (base[i].g + 1), (t[i].b + 1) / (base[i].b + 1)}; };
    for (size_t i = 0; i < laid.size(); i++) if (seen[i] > 200) laid[i] = share(i), sure[i] = 1;
    uint32_t dice = uint32_t(p.x * 7919 + p.y * 104729 + 1);
    auto roll = [&](float n) { dice = dice * 1664525u + 1013904223u; return float(dice >> 8) / 16777216.f * n; };
    const int STEP = std::max(1, std::min(rx, ry) / 6);
    for (int cy = 0; cy < h + ry; cy += 2 * ry)
        for (int cx = 0; cx < w + rx; cx += 2 * rx) {
            const int x0 = std::max(0, cx - 2 * rx), x1 = std::min(w, cx + 2 * rx), y0 = std::max(0, cy - 2 * ry), y1 = std::min(h, cy + 2 * ry);
            bool wanted = false;
            for (int y = y0; y < y1 && !wanted; y += 2)
                for (int x = x0; x < x1; x += 2) if (seen[size_t(y) * w + x] < 250) { wanted = true; break; }
            if (!wanted) continue;
            const Sample* best = nullptr;
            float bx = 0, by = 0, least = 1e9f;
            bool bf = false;
            for (int n = 0; n < 40; n++) {
                const Sample& s = from[std::min(from.size() - 1, size_t(roll(float(from.size()))))];
                const float sw = float(s.w) / s.detail, sh = float(s.h) / s.detail;
                const float ox = roll(std::max(0.f, sw - 2 * k.along)), oy = roll(std::max(0.f, sh - 2 * k.across));
                const bool flip = roll(1) < 0.5f && p.stuff != kEdge;   // (an edge has its light from above)
                float off = 0, many = 0.01f;
                for (int y = y0; y < y1; y += STEP)
                    for (int x = x0; x < x1; x += STEP) {
                        const size_t i = size_t(y) * w + x;
                        if (sure[i] <= 0) continue;
                        float a = float(x - cx + 2 * rx) / d, b = float(y - cy + 2 * ry) / d;
                        if (!p.along) std::swap(a, b);
                        if (flip) a = 2 * k.along - a;
                        const V3 q = s.at(ox + a, oy + b) - laid[i];
                        off += dot(q, q), many++;
                    }
                off = off / many + 0.02f * roll(1);
                if (off < least) least = off, best = &s, bx = ox, by = oy, bf = flip;
            }
            for (int y = y0; y < y1; y++)
                for (int x = x0; x < x1; x++) {
                    const size_t i = size_t(y) * w + x;
                    if (seen[i] > 200) continue;
                    float a = float(x - cx + 2 * rx) / d, b = float(y - cy + 2 * ry) / d;
                    if (!p.along) std::swap(a, b);
                    if (bf) a = 2 * k.along - a;
                    const V3 q = best->at(bx + a, by + b);
                    const float ex = 1 - std::fabs(float(x - cx)) / float(2 * rx), ey = 1 - std::fabs(float(y - cy)) / float(2 * ry);
                    float f = std::max(0.001f, std::min(1.f, std::min(ex, ey) * 5));   // over the last fifth it goes over into its neighbours
                    if (sure[i] <= 0) f = 1;
                    laid[i] = mix(laid[i], q, f), sure[i] = 1;
                }
        }
    // Where well seen and filled meet they go over into each other.
    std::vector<Texel> s(t.size());
    for (size_t i = 0; i < t.size(); i++) s[i].w = float(seen[i]) / 255;
    s = blur(s, w, h, 2, 2);
    for (size_t i = 0; i < t.size(); i++) {
        const float keep = std::min(float(seen[i]) / 255, std::clamp(s[i].w * 1.6f - 0.6f, 0.f, 1.f));
        if (keep >= 1 || sure[i] <= 0) continue;
        const V3 q{std::clamp(laid[i].x, 0.1f, 2.2f), std::clamp(laid[i].y, 0.1f, 2.2f), std::clamp(laid[i].z, 0.1f, 2.2f)};
        t[i].r = t[i].r * keep + base[i].r * q.x * (1 - keep);
        t[i].g = t[i].g * keep + base[i].g * q.y * (1 - keep);
        t[i].b = t[i].b * keep + base[i].b * q.z * (1 - keep);
    }
}
// Round a thing: from where the views show it best, to and fro, for all the rest.
void mirror(std::vector<Texel>& t, std::vector<uint8_t>& seen, int w, int h) {
    std::vector<int> many(size_t(w), 0);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) many[size_t(x)] += seen[size_t(y) * w + x] > 60;
    const int enough = std::max(1, *std::max_element(many.begin(), many.end()) * 3 / 4);
    int at = 0, n = 0;
    for (int x = 0, run = 0; x < 2 * w; x++) {
        run = many[size_t(x % w)] >= enough ? run + 1 : 0;
        if (run > n && run <= w) n = run, at = x - run + 1;
    }
    if (n < 8 || n >= w) return;
    const int less = std::min(w / 40 + 1, n / 6);   // (its rims are seen from far aside)
    at += less, n -= 2 * less;
    const std::vector<Texel> was = t;
    const std::vector<uint8_t> had = seen;
    for (int k = n; k < w; k++) {   // (half of it on from each end, so that they meet at the back)
        const int off = k < n + (w - n) / 2 ? k - n + 1 : w - k, in = (off - 1) % (2 * n), from = in < n ? in : 2 * n - 1 - in;
        const int x = (at + k) % w, q = (at + (k < n + (w - n) / 2 ? n - 1 - from : from)) % w;
        for (int y = 0; y < h; y++) {
            const size_t i = size_t(y) * w + x, j = size_t(y) * w + q;
            if (had[j]) t[i] = was[j], seen[i] = had[j];
        }
    }
}

// The sky and the hills go on to the sides as they are on the same height where a view shows them.
void sky(std::vector<Texel>& t, const std::vector<uint8_t>& seen, int w, int h) {
    std::vector<Texel> row(size_t(h), Texel{});
    int first = -1, last = -1;
    for (int y = 0; y < h; y++) {
        Texel& r = row[size_t(y)];
        for (int x = 0; x < w; x++)
            if (seen[size_t(y) * w + x]) {
                const Texel& q = t[size_t(y) * w + x];
                r.r += q.r, r.g += q.g, r.b += q.b, r.w++;
            }
        if (r.w < float(w) / 50) { r.w = 0; continue; }
        r.r /= r.w, r.g /= r.w, r.b /= r.w;
        if (first < 0) first = y;
        last = y;
    }
    if (first < 0) return;
    for (int y = 0; y < h; y++) {
        int from = std::clamp(y, first, last);
        while (row[size_t(from)].w <= 0) from--;
        const Texel& r = row[size_t(from)];
        for (int x = 0; x < w; x++) {
            Texel& q = t[size_t(y) * w + x];
            if (!seen[size_t(y) * w + x]) q.r = (q.r + 3 * r.r) / 4, q.g = (q.g + 3 * r.g) / 4, q.b = (q.b + 3 * r.b) / 4;
        }
    }
}

// What one picture shows through an opening goes on beyond that, to the sides and down, as in a mirror.
void beyond(std::vector<Texel>& t, std::vector<uint8_t>& seen, int w, int h) {
    std::vector<int> across(size_t(w), 0), down(size_t(h), 0);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) if (seen[size_t(y) * w + x] > 60) across[size_t(x)]++, down[size_t(y)]++;
    auto ends = [](const std::vector<int>& n) {
        const int half = *std::max_element(n.begin(), n.end()) / 2;
        int a = 0, b = int(n.size()) - 1;
        while (a < b && n[size_t(a)] <= half) a++;
        while (b > a && n[size_t(b)] <= half) b--;
        return std::make_pair(a + 4, b - 4);   // (its rim is half the opening's)
    };
    const auto [x0, x1] = ends(across);
    const auto [y0, y1] = ends(down);
    if (x1 - x0 < 16 || y1 - y0 < 16) return;
    auto turned = [](int q, int a, int b) {
        const int n = b - a, k = std::abs(q - a) % (2 * n);
        return a + (k <= n ? k : 2 * n - k);
    };
    const std::vector<Texel> was = t;
    const std::vector<uint8_t> had = seen;
    for (int y = y0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const size_t i = size_t(y) * w + x, j = size_t(turned(y, y0, y1)) * w + turned(x, x0, x1);
            if (i != j && had[j] > 60) t[i] = was[j], seen[i] = 255;
        }
}

// The mountains, all round: of each direction, the spot whose picture is most like what most spots show there, so that
// what stands before them (trees, the house) is left out, and nothing is mixed. The patch goes all the way round.
std::vector<Texel> backdrop(const Room& room, const Patch& p, const std::vector<Shot>& shots, const std::vector<std::vector<float>>& nearest, int DW, int DH, const std::vector<std::vector<float>>& treed, int VW, int VH,
                            const std::function<void(size_t, const std::function<void(size_t)>&)>& spread) {
    const int w = p.pw, h = p.ph;
    const V3 a = p.v.front().p, b = p.v.back().p;   // the seam at its top, and at its foot
    const V3 mid = p.plain;
    const float from = std::atan2(a.x - mid.x, a.z - mid.z), R = std::sqrt((a.x - mid.x) * (a.x - mid.x) + (a.z - mid.z) * (a.z - mid.z));
    const bool behind = room.mountains && p.name == "hills";   // behind near mountains: only what is seen over them
    std::vector<std::vector<Texel>> spot;
    std::vector<size_t> first;   // each spot's first view
    for (size_t s = 0; s < shots.size(); s++)
        if (!s || length(shots[s].camera.eye - shots[s - 1].camera.eye) > 1) first.push_back(s), spot.emplace_back(size_t(w) * h);
    spread(first.size(), [&](size_t f) {
    // How high near mountains stand from here in each direction, and how far off.
    constexpr int ROUND = 1440;
    std::vector<std::array<float, 2>> over(behind ? size_t(ROUND) : 0, {-1.f, 1e9f});
    const V3 here = shots[first[f]].camera.eye;
    auto direction = [](float x, float z) { return size_t(std::atan2(x, z) / 6.2831853f * ROUND + ROUND * 2) % ROUND; };
    for (int k = 0; k < ROUND * 8 && behind; k++) {
        const float A = 6.2831853f * float(k) / (ROUND * 8), up = room.skyline(A) + 30, far = room.mountains(A, up), x = mid.x + far * std::sin(A) - here.x, z = mid.z + far * std::cos(A) - here.z, d = std::sqrt(x * x + z * z);
        auto& o = over[direction(x, z)];
        o = {std::max(o[0], up / d), std::min(o[1], d)};
    }
    for (size_t s = first[f]; s < (f + 1 < first.size() ? first[f + 1] : shots.size()); s++) {
        std::vector<Texel>& t = spot[f];
        for (int i = 0; i < w; i++) {
            const float A = from + 6.2831853f * float(i) / float(w - 1);
            for (int j = 0; j < h; j++) {
                float x, y, z;
                const float up = a.y + (b.y - a.y) * float(j) / float(h - 1), far = room.mountains && !behind ? room.mountains(A, up) : R;
                const V3 from_ = room.endless && !room.dome.r ? here : mid;
                V3 there{from_.x + far * std::sin(A), up, from_.z + far * std::cos(A)};
                if (room.dome.r) {     // where the way there from the middle comes to the dome
                    const V3 eye{mid.x, 0, mid.z}, way = unit(there - eye), o = eye - room.dome.mid;
                    const float k = dot(o, way);
                    there = eye + way * (std::sqrt(std::max(0.f, k * k - dot(o, o) + room.dome.r * room.dome.r)) - k);
                }
                if (!shots[s].camera.see(there, x, y, z)) continue;
                float least = room.mountains ? z * 0.97f - 40 : room.endless ? z * 0.92f : z * 0.5f;
                if (behind) {
                    const V3 d = there - here;
                    const float L = std::sqrt(d.x * d.x + d.z * d.z);
                    const auto& o = over[direction(d.x, d.z)];
                    if (up / L < o[0]) continue;
                    least = z / L * o[1] * 0.9f - 60;
                }
                float rim = std::min({x, 320 - x, y, 200 - y});
                if (rim >= 1 && !treed.empty() && treed[s][size_t(y * float(VH) / 200) * size_t(VW) + size_t(x * float(VW) / 320)] < z) rim = std::max(1.f, rim * 0.01f);   // (a tree is there: only if nothing else shows it)
                Texel& q = t[size_t(j) * w + i];
                if (rim < 1 || rim <= q.w) continue;
                auto before = [&](float px, float py) { return nearest[s][size_t(std::clamp(int(py * float(DH) / 200), 0, DH - 1)) * DW + size_t(std::clamp(int(px * float(DW) / 320), 0, DW - 1))] < least; };
                if (before(x, y)) continue;
                if (room.mist.top < 0 && (before(x - 6, y) || before(x + 6, y) || before(x, y + 6) || before(x, y + 11) || before(x - 4, y + 4) || before(x + 4, y + 4))) continue;   // (just beside a stone it may be that)
                if (room.dome.r && (before(x - 13, y) || before(x + 13, y) || before(x, y + 7) || before(x, y - 7) || before(x - 7, y - 6) || before(x + 7, y - 6) || before(x - 7, y + 6) || before(x + 7, y + 6))) continue;
                const V3 c = sample(shots[s].picture, x, y);
                if (room.endless && c.y > c.x * 1.03f && c.z < c.y * 0.87f) continue;      // (rocks: they stand nearer)
                if ((c.z < 0.74f * c.y && c.x < 120) || (room.mountains && c.y < 0.84f * c.x)) continue;   // (a branch, or leaves, or a fence)
                q = {c.x, c.y, c.z, rim};
            }
        }
    }
    });
    std::vector<Texel> mean(size_t(w) * h);
    spread(size_t(h), [&](size_t row) {
    std::vector<float> l;
    for (size_t i = row * size_t(w); i < (row + 1) * size_t(w); i++)
        for (int c = 0; c < 3; c++) {
            l.clear();
            for (const auto& t : spot) if (t[i].w > 1.6f) l.push_back(c == 0 ? t[i].r : c == 1 ? t[i].g : t[i].b);
            if (l.size() < 2) {
                l.clear();
                for (const auto& t : spot) if (t[i].w > 0) l.push_back(c == 0 ? t[i].r : c == 1 ? t[i].g : t[i].b);
            }
            if (l.size() < 2) continue;
            std::nth_element(l.begin(), l.begin() + long(l.size() / 2), l.end());
            (c == 0 ? mean[i].r : c == 1 ? mean[i].g : mean[i].b) = l[l.size() / 2], mean[i].w = 1;
        }
    });
    if (room.endless)   // what only one spot has before the sky isn't far off
        for (size_t i = 0; i < mean.size(); i++) {
            int many = 0;
            for (const auto& t : spot) many += t[i].w > 1.6f;
            if (many > 2) for (auto& t : spot) if (t[i].g > mean[i].g + 25 && t[i].b > 0.84f * t[i].g) t[i] = {};   // (a stone, or bone; clouds are yellow)
        }
    // How far each is off, round about; and the least.
    std::vector<uint8_t> best(mean.size(), 255);
    std::vector<float> least(mean.size(), 1e9f);
    std::vector<std::vector<Texel>> local(spot.size());
    std::vector<std::vector<float>> whole(spot.size(), std::vector<float>(size_t(w)));
    spread(spot.size(), [&](size_t s) {
        std::vector<Texel> off(mean.size());
        for (size_t i = 0; i < off.size(); i++) {
            const Texel &q = spot[s][i], &m = mean[i];
            off[i].r = q.w > 0 && m.w > 0 ? std::fabs(q.r - m.r) + std::fabs(q.g - m.g) + std::fabs(q.b - m.b) + (q.w > 1.6f ? 0 : 50) : 200;
        }
        off = blur(off, w, h, 14, 14);
        for (int i = 0; i < w; i++) {
            float sum = 0;
            for (int j = h / 4; j < h; j++) sum += off[size_t(j) * w + i].r;
            whole[s][size_t(i)] = sum / float(h - h / 4);
        }
        local[s] = std::move(off);
    });
    // Along the ring one spot serves as long as it does well: every change is dear.
    std::vector<uint8_t> main(static_cast<size_t>(w));
    {
        const size_t n = spot.size();
        constexpr float CHANGE = 2200;
        std::vector<float> cost(n, 0.f);
        std::vector<std::vector<uint8_t>> came(static_cast<size_t>(w), std::vector<uint8_t>(n));
        for (int i = 0; i < w; i++) {
            const size_t cheap = size_t(std::min_element(cost.begin(), cost.end()) - cost.begin());
            const float with = cost[cheap] + CHANGE;
            for (size_t s = 0; s < n; s++) {
                came[size_t(i)][s] = uint8_t(cost[s] <= with ? s : cheap);
                cost[s] = std::min(cost[s], with) + whole[s][size_t(i)];
            }
        }
        size_t s = size_t(std::min_element(cost.begin(), cost.end()) - cost.begin());
        for (int i = w - 1; i >= 0; i--) main[size_t(i)] = uint8_t(s), s = came[size_t(i)][s];
    }
    for (size_t s = 0; s < spot.size(); s++) {
        std::vector<Texel>& off = local[s];
        for (size_t i = 0; i < off.size(); i++) if (main[i % size_t(w)] != s) off[i].r += 24;
        for (size_t i = 0; i < off.size(); i++) if (spot[s][i].w > 0 && off[i].r < least[i]) least[i] = off[i].r, best[i] = uint8_t(s);
    }
    std::vector<Texel> out(mean.size());
    for (size_t s = 0; s < spot.size(); s++) {   // each goes over into its neighbours
        std::vector<Texel> k(mean.size());
        for (size_t i = 0; i < k.size(); i++) k[i].w = best[i] == s;
        k = blur(k, w, h, 5, 5);
        for (size_t i = 0; i < k.size(); i++) {
            const Texel& q = spot[s][i];
            if (q.w <= 0 || k[i].w <= 0) continue;
            Texel& o = out[i];
            o.r += q.r * k[i].w, o.g += q.g * k[i].w, o.b += q.b * k[i].w, o.w += k[i].w;
        }
    }
    for (Texel& o : out) if (o.w > 0) o.r /= o.w, o.g /= o.w, o.b /= o.w, o.w = 1;
    if (behind) {     // specks much darker than all round them are what stood before the sky there
        std::vector<Texel> round(out.size());
        for (size_t i = 0; i < out.size(); i++) if (out[i].w > 0) round[i] = {out[i].r + out[i].g + out[i].b, 0, 0, 1};
        round = blur(round, w, h, 30, 12);
        std::vector<Texel> bad(out.size());
        for (size_t i = 0; i < out.size(); i++) bad[i].w = out[i].w > 0 && (out[i].r + out[i].g + out[i].b) * round[i].w < 0.80f * round[i].r;
        bad = blur(bad, w, h, 3, 3);
        for (size_t i = 0; i < out.size(); i++) if (bad[i].w > 0.02f) out[i] = {};
    }
    return out;
}
// Where near mountains end and what is behind them begins, for each column of their ring: the sharpest edge near the
// height the place gives for it, going on from column to column. As the alpha: 255 on them, 0 over them.
std::vector<uint8_t> crest(const Room& room, const Patch& p, std::vector<Texel>& t) {
    const int w = p.pw, h = p.ph;
    const V3 a = p.v.front().p, b = p.v.back().p;
    const float from = std::atan2(a.x - p.plain.x, a.z - p.plain.z), each = (a.y - b.y) / float(h - 1);
    const int half = int(120 / each), rows = 2 * half + 1, steep = 9;
    auto top = [&](int i) { return int((a.y - room.skyline(from + 6.2831853f * float(i) / float(w - 1)) + 15) / each) - half; };
    std::vector<std::vector<int8_t>> came(static_cast<size_t>(w), std::vector<int8_t>(static_cast<size_t>(rows)));
    std::vector<float> cost(static_cast<size_t>(rows), 0.f), next(cost);
    int was = top(0);
    std::vector<int> first(static_cast<size_t>(w));
    for (int i = 0; i < w; i++) {
        const int y0 = first[size_t(i)] = top(i);
        for (int k = 0; k < rows; k++) {
            V3 up, low;
            float wrong = 0;     // rock over it, or what is no rock under it: that is greenish, the hills and the sky aren't
            auto rock = [](const Texel& c) { return c.b < 0.93f * c.g && c.g > 0.95f * c.r && c.g < 150; };
            for (int n = 2; n <= 26; n += 4) wrong += float(rock(t[size_t(std::clamp(y0 + k - n, 0, h - 1)) * w + i])) + float(!rock(t[size_t(std::clamp(y0 + k + n, 0, h - 1)) * w + i]));
            for (int n = 1; n <= 5; n++) {
                const Texel &q = t[size_t(std::clamp(y0 + k - n, 0, h - 1)) * w + i], &o = t[size_t(std::clamp(y0 + k + n - 1, 0, h - 1)) * w + i];
                up = up + V3{q.r, q.g, q.b} * 0.2f, low = low + V3{o.r, o.g, o.b} * 0.2f;
            }
            const float own_ = 24 - std::min(40.f, length(up - low)) + 9 * wrong + 14 * std::fabs(float(k - half)) / float(half);
            float least = 1e18f;
            int by = 0;
            for (int d = -steep; d <= steep; d++) {
                const int q = k + y0 + d - was;
                if (q < 0 || q >= rows) continue;
                if (const float c = cost[size_t(q)] + 2.2f * float(std::abs(d)); c < least) least = c, by = d;
            }
            if (least > 1e17f) least = *std::min_element(cost.begin(), cost.end()) + 60, by = 0;
            next[size_t(k)] = least + own_, came[size_t(i)][size_t(k)] = int8_t(by);
        }
        cost.swap(next), was = y0;
    }
    std::vector<uint8_t> out(t.size(), 255);
    int y = first.back() + int(std::min_element(cost.begin(), cost.end()) - cost.begin());
    for (int i = w - 1; i >= 0; i--) {
        const int k = std::clamp(y - first[size_t(i)], 0, rows - 1), edge = std::clamp(first[size_t(i)] + k + 1, 0, h - 1);
        const Texel under = t[size_t(std::min(h - 1, edge + 1)) * w + i];
        for (int j = 0; j < edge; j++) out[size_t(j) * w + i] = uint8_t(j == edge - 1 ? 90 : 0), t[size_t(j) * w + i] = under;   // (no rim of the sky's colour)
        y = first[size_t(i)] + k + came[size_t(i)][size_t(k)];
    }
    return out;
}
}  // namespace

Atlas bake(const Room& room, const std::vector<Shot>& shots, const std::vector<Shot>& things, int size, const std::function<void(float)>& progress) {
    // (with a great many views, coarser: they take their room)
    const int DW = shots.size() > 60 ? 640 : 960, DH = shots.size() > 60 ? 400 : 600;
    const int workers = std::clamp(int(std::thread::hardware_concurrency()), 1, 16);
    auto spread = [&](size_t n, const std::function<void(size_t)>& f) {
        std::atomic<size_t> next{0};
        std::vector<std::thread> t;
        for (int i = 0; i < workers; i++)
            t.emplace_back([&] { for (size_t k; (k = next++) < n;) f(k); });
        for (auto& x : t) x.join();
    };
    // How far off things are in each view, and the nearest within a few pixels of it.
    std::vector<std::vector<float>> nearest(shots.size());
    spread(shots.size(), [&](size_t s) {
        std::vector<float> d = depths(room, shots[s].camera, DW, DH, nullptr, 2.2f), a(d.size());
        for (int y = 0; y < DH; y++)
            for (int x = 0; x < DW; x++) {
                float m = 1e9f;
                for (int i = std::max(0, x - REACH); i <= std::min(DW - 1, x + REACH); i++) m = std::min(m, d[size_t(y) * DW + i]);
                a[size_t(y) * DW + x] = m;
            }
        for (int y = 0; y < DH; y++)
            for (int x = 0; x < DW; x++) {
                float m = 1e9f;
                for (int j = std::max(0, y - REACH); j <= std::min(DH - 1, y + REACH); j++) m = std::min(m, a[size_t(j) * DW + x]);
                d[size_t(y) * DW + x] = m;
            }
        nearest[s] = std::move(d);
    });
    if (progress) progress(0.1f);
    // From where on a plant that the model has elsewhere than leaf by leaf stands before things.
    constexpr int VW = 160, VH = 100;
    std::vector<std::vector<float>> veiled(room.veils.empty() ? 0 : shots.size()), treed(veiled.size());   // (treed: trees too)
    spread(veiled.size(), [&](size_t s) {
        const Camera& c = shots[s].camera;
        veiled[s].assign(size_t(VW) * VH, 1e9f), treed[s] = veiled[s];
        const float S = std::sin(c.yaw()), C = std::cos(c.yaw());
        for (const Veil& q : room.veils) {
            const V3 e = c.eye - q.at, o{e.x / q.wide, e.y / q.high, e.z / q.wide};
            for (int y = 0; y < VH; y++)
                for (int x = 0; x < VW; x++) {
                    const float a = ((float(x) + 0.5f) * 320 / VW - c.lens.cx) / c.lens.fx, b = -((float(y) + 0.5f) * 200 / VH - c.lens.cy) / c.lens.fy;
                    const V3 d{(a * C + S) / q.wide, b / q.high, (C - a * S) / q.wide};   // (one unit of z a step)
                    const float A = dot(d, d), B = dot(o, d), D = B * B - A * (dot(o, o) - 1);
                    if (D <= 0) continue;
                    const float in = (-B - std::sqrt(D)) / A, out = (-B + std::sqrt(D)) / A;
                    if (out <= 0) continue;
                    const size_t i = size_t(y) * VW + size_t(x);
                    treed[s][i] = std::min(treed[s][i], std::max(in, 0.f));
                    if (!q.tree) veiled[s][i] = std::min(veiled[s][i], std::max(in, 0.f));
                }
        }
    });

    Atlas out;
    out.size = size;
    out.px.assign(size_t(size) * size, 0xFF000000u);
    std::vector<size_t> order(room.patches.size());
    std::iota(order.begin(), order.end(), size_t(0));
    auto area = [&](size_t i) { return room.patches[i].like >= 0 ? 0 : room.patches[i].pw * room.patches[i].ph; };
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return area(a) > area(b); });
    double all = 0;
    for (size_t i : order) all += area(i);
    std::atomic<long long> done{0};
    std::mutex telling;
    // Whether grass grows at a texel of the ground: asked once for each few of them, as there are a great many.
    constexpr int FEW = 3;
    std::vector<std::vector<uint8_t>> grown(room.patches.size());
    for (size_t n = 0; n < grown.size() && room.grows; n++) {
        const Patch& p = room.patches[n];
        if (p.material != kGround) continue;
        const int w = p.pw / FEW + 1, h = p.ph / FEW + 1;
        grown[n].resize(size_t(w) * size_t(h));
        spread(size_t(h), [&](size_t y) {
            for (int x = 0; x < w; x++)
                grown[n][y * size_t(w) + size_t(x)] = room.grows(p.v[0].p.x + (p.v.back().p.x - p.v[0].p.x) * (float(x * FEW) + 1) / float(p.pw - 1), p.v[0].p.z + (p.v.back().p.z - p.v[0].p.z) * (float(y * FEW) + 1) / float(p.ph - 1));
        });
    }
    auto grassy = [&](const Patch& p, int x, int y) {
        const std::vector<uint8_t>& g = grown[size_t(&p - room.patches.data())];
        return g.empty() || g[size_t(y / FEW) * size_t(p.pw / FEW + 1) + size_t(x / FEW)];
    };
    // Where all is smaller than on the farm a view has to be nearer to show as much.
    const float small = room.outdoors ? room.eye / 136.3f : 1, finer = 1 / small;
    // First all that views show; of that the best pieces of each stuff; then the rest is made of those.
    std::vector<V3> mean(room.patches.size(), V3{-1, 0, 0});
    std::vector<std::vector<uint32_t>> raw(room.patches.size());   // R G B, and how well it is seen
    std::vector<Sample> from[STUFFS];
    std::mutex adding;
    bool gaps[2] = {false, false};   // of grass, of path: no good pieces; so they are only put where no view shows it at all
    for (int filling = 0; filling < 2; filling++) {
        for (auto& f : from) {   // the best of all patches
            std::sort(f.begin(), f.end(), [](const Sample& a, const Sample& b) { return a.worth > b.worth; });
            if (f.size() > 8) f.resize(8);
        }
        spread(order.size(), [&](size_t k) {
        const Patch& p = room.patches[order[k]];
        if (p.like >= 0) return;
        std::vector<Texel> t(size_t(p.pw) * p.ph);
        std::vector<uint8_t> well(t.size(), 0), alien(t.size(), 0);
        float seen = 0;
        size_t only = shots.size();
        if (p.one && !filling) {
            std::vector<double> worth(shots.size(), 0.0);
            for (size_t q = 0; q + 2 < p.tri.size(); q += 3) {
                const Vertex &a = p.v[p.tri[q]], &b = p.v[p.tri[q + 1]], &c = p.v[p.tri[q + 2]];
                const V3 at = (a.p + b.p + c.p) * (1 / 3.f);
                for (size_t s = 0; s < shots.size(); s++) {
                    float px, py, z;
                    if (!shots[s].camera.see(at, px, py, z)) continue;
                    const V3 d = shots[s].camera.eye - at;
                    const float far = length(d), slant = dot(a.n, d) / far;
                    if (slant < 0.1f || nearest[s][size_t(py * float(DH) / 200) * size_t(DW) + size_t(px * float(DW) / 320)] < z * 0.96f - 8) continue;
                    if (own(p.stuff, sample(shots[s].picture, px, py))) worth[s] += length(cross(b.p - a.p, c.p - a.p)) * slant / (far * far) * 1e4f;
                }
            }
            only = size_t(std::max_element(worth.begin(), worth.end()) - worth.begin());
        }
        auto paint = [&](int top, int foot) {   // its rows from top to before foot
        size_t many = 0;
        std::vector<size_t> able;
        struct Vote { V3 c; float w, sharp; };
        std::vector<Vote> votes;
        for (size_t q = 0; q + 2 < p.tri.size() && (p.material == kPainted || p.material == kPolish || p.material == kSky || p.material == kGround || p.material == kWater); q += 3) {
            const Vertex* v[3];
            float x[3], y[3];
            for (int i = 0; i < 3; i++) {
                v[i] = &p.v[p.tri[q + size_t(i)]];
                x[i] = v[i]->u * float(size) - float(p.x) - 0.5f, y[i] = v[i]->v * float(size) - float(p.y) - 0.5f;
            }
            float whole = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
            if (std::fabs(whole) < 1e-6f) continue;
            V3 across = unit(cross(v[1]->p - v[0]->p, v[2]->p - v[0]->p));
            if (dot(across, v[0]->n + v[1]->n + v[2]->n) < 0) across = across * -1;
            if (p.front && std::fabs(across.x) > 0.6f) continue;
            // (a pixel over its edges, so that no line is left between two)
            int x0 = std::max(0, int(std::floor(std::min({x[0], x[1], x[2]})))), x1 = std::min(p.pw - 1, int(std::ceil(std::max({x[0], x[1], x[2]}))));
            int y0 = std::max(top, int(std::floor(std::min({y[0], y[1], y[2]})))), y1 = std::min(foot - 1, int(std::ceil(std::max({y[0], y[1], y[2]}))));
            if (y0 > y1) continue;
            const float edge = 1.0f / std::sqrt(std::fabs(whole));
            // The views that can show any of it at all.
            const V3 middle = (v[0]->p + v[1]->p + v[2]->p) * (1 / 3.f);
            const float about = std::max({length(v[0]->p - middle), length(v[1]->p - middle), length(v[2]->p - middle)});
            able.clear();
            for (size_t s = 0; s < shots.size(); s++) {
                if (only < shots.size() && s != only) continue;
                const Camera& c = shots[s].camera;
                const V3 d = middle - c.eye;
                const float S = std::sin(c.yaw()), C = std::cos(c.yaw()), side = d.x * C - d.z * S, z = d.x * S + d.z * C;
                if (z > -about && std::fabs(side) < 0.75f * std::max(z, 0.f) + 1.3f * about) able.push_back(s);
            }
            for (int j = y0; j <= y1; j++)
                for (int i = x0; i <= x1; i++) {
                    Texel& o = t[size_t(j) * p.pw + i];
                    if (o.w > 0) continue;
                    float b1 = ((float(i) - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (float(j) - y[0])) / whole;
                    float b2 = ((x[1] - x[0]) * (float(j) - y[0]) - (float(i) - x[0]) * (y[1] - y[0])) / whole;
                    if (b1 < -edge || b2 < -edge || b1 + b2 > 1 + edge) continue;
                    const V3 at = v[0]->p + (v[1]->p - v[0]->p) * b1 + (v[2]->p - v[0]->p) * b2;
                    float sharp = 0, refused = 0;
                    votes.clear();
                    for (size_t s : able) {
                        float px, py, z;
                        if (!shots[s].camera.see(at, px, py, z)) continue;
                        const V3 d = shots[s].camera.eye - at;
                        float far = length(d), slant = dot(across, d) / far;
                        if (!p.solid) slant = std::fabs(slant);
                        if (slant < (p.solid ? 0.10f : 0.03f) && p.material != kSky) continue;
                        const int dx = std::min(DW - 1, int(px * DW / 320)), dy = std::min(DH - 1, int(py * DH / 200));
                        const float slack = 1.2f + 0.004f * z + (REACH + 1) * z / (shots[s].camera.lens.fx * float(DW) / 320) * std::min(6.f, 1 / slant);
                        if (nearest[s][size_t(dy) * DW + dx] < z - slack) continue;
                        // Its edges count little, so that two views go over into each other.
                        const float rim = std::min({px, 320 - px, py, 200 - py}) / 14;
                        float w = p.material == kSky ? 1 : slant / (far * far) * 1e4f;
                        w = w * w * w * std::clamp(rim, 0.02f, 1.f);
                        const bool behind = p.robust && !veiled.empty() && veiled[s][size_t(py * VH / 200) * VW + size_t(px * VW / 320)] < z;
                        if (behind) w *= 0.002f;
                        V3 c = sample(shots[s].picture, px, py);
                        if (room.wrong && room.wrong(shots[s].camera.eye, at, c)) continue;
                        if (room.mist.thick > 0) {
                            const float through = room.mist.clear(shots[s].camera.eye, at);
                            c = unmist(c, room.mist, through), w *= through * through * through;
                        }
                        if (c.x < 70 && p.material == kGround && (behind || far > 700) && !grassy(p, i, j)) continue;   // (leaves or rails before the path)
                        if (p.strict && (!own(p.stuff, c, room.mist.thick > 0) || (small < 1 && p.material == kGround && ((c.y < c.x * 0.86f && c.x > 16) || (far > 600 && c.x < 64 && c.y < c.x * 1.02f))))) { refused += w; continue; }
                        // (a view's pixel drawn out over many units shows nothing any more)
                        const float clear = p.stuff == kCrag ? 1 : std::clamp((shots[s].camera.lens.fx / far * slant - 0.07f * finer) / (0.08f * finer), 0.f, 1.f) * (p.robust && p.solid && p.stuff != kFlag ? std::clamp((slant - (p.stuff == kStone || p.stuff == kLime || p.stuff == kLimeWood ? 0.32f : 0.2f)) / 0.2f, 0.f, 1.f) : 1.f);   // (nor one from far aside)
                        if (p.robust) { votes.push_back({c, w, behind ? 0 : clear}); continue; }
                        sharp = std::max(sharp, clear);
                        o.r += c.x * w, o.g += c.y * w, o.b += c.z * w, o.w += w;
                    }
                    if (votes.size() > 24) std::nth_element(votes.begin(), votes.begin() + 24, votes.end(), [](const Vote& a, const Vote& b) { return a.w > b.w; }), votes.resize(24);
                    if (!votes.empty()) {   // the one the others are most like, and those like it
                        float least = 1e18f, most = 0;
                        V3 mid;
                        for (const Vote& a : votes) most = std::max(most, a.w);
                        for (const Vote& a : votes) {
                            float off = 0;
                            for (const Vote& b : votes) off += std::cbrt(b.w) * std::min(90.f, length(a.c - b.c));
                            if (off < least) least = off, mid = a.c;
                        }
                        for (const Vote& a : votes) {
                            const float k = a.w * (a.w / most) * std::clamp(1.6f - length(a.c - mid) / 45, 0.f, 1.f);
                            if (k <= 0) continue;
                            o.r += a.c.x * k, o.g += a.c.y * k, o.b += a.c.z * k, o.w += k, sharp = std::max(sharp, a.sharp);
                        }
                    }
                    alien[size_t(j) * p.pw + i] = refused > o.w * 4;
                    if (o.w > 0) o.r /= o.w, o.g /= o.w, o.b /= o.w, o.w = 1, many++, well[size_t(j) * p.pw + i] = uint8_t(sharp * 255);
                }
        }
        return many;
        };
        if (!filling) {
            const int bands = size_t(p.pw) * size_t(p.ph) > 400000 ? workers * 4 : 1;   // (a large one: by all together)
            std::atomic<size_t> many{0};
            if (bands == 1) many = paint(0, p.ph);
            else spread(size_t(bands), [&](size_t b) { many += paint(int(p.ph * long(b) / bands), int(p.ph * long(b + 1) / bands)); });
            seen = float(many);
        }
        if (p.from && !filling)   // a piece out of a view
            for (const Shot& s : p.object ? things : shots)
                if (s.number == p.from && s.object == p.object)
                    for (int j = 0; j < p.ph; j++)
                        for (int i = 0; i < p.pw; i++) {
                            const float a = float(i) / float(p.pw - 1), b = float(j) / float(p.ph - 1), *q = p.quad;
                            auto at = [&](int n) { return (q[n] * (1 - a) + q[2 + n] * a) * (1 - b) + (q[6 + n] * (1 - a) + q[4 + n] * a) * b; };
                            const V3 c = sample(s.picture, at(0), at(1));
                            t[size_t(j) * p.pw + i] = {c.x, c.y, c.z, 1}, well[size_t(j) * p.pw + i] = 255, seen++;
                        }
        if (p.material == kFar && !filling) {
            t = backdrop(room, p, shots, nearest, DW, DH, treed, VW, VH, spread);
            for (size_t i = 0; i < t.size(); i++) if (t[i].w > 0) well[i] = 255, seen++;
        }
        if (p.strict && !filling) {   // the rims of what was refused have some of its colour
            std::vector<Texel> a(t.size());
            for (size_t i = 0; i < t.size(); i++) a[i].w = alien[i];
            const int rim = std::max(1, int(1.1f * float(p.pw - 1) / p.w));
            a = blur(a, p.pw, p.ph, rim, rim);
            for (size_t i = 0; i < t.size(); i++)
                if (a[i].w > 0.15f && t[i].w > 0) t[i] = {}, well[i] = 0, seen--;
        }
        auto byte = [](float f) { return uint32_t(std::clamp(f + 0.5f, 0.f, 255.f)); };
        std::vector<uint32_t>& kept = raw[order[k]];
        if (!filling) {
            if (seen >= 4) {
                V3 sum;
                for (const Texel& q : t) if (q.w > 0) sum = sum + V3{q.r, q.g, q.b};
                mean[order[k]] = sum * (1 / seen);
            }
            if (p.stuff != kNone && seen >= 4) {
                const bool paths = p.material == kGround && room.grows;
                for (int path = 0; path <= int(paths); path++) {
                    Patch q;   // (without its surface)
                    q.stuff = path ? kEarth : p.stuff, q.w = p.w, q.h = p.h, q.pw = p.pw, q.ph = p.ph, q.along = p.along;
                    std::vector<uint8_t> own = well;
                    for (int y = 0; y < p.ph && paths; y++)
                        for (int x = 0; x < p.pw; x++) if (grassy(p, x, y) == (path == 1)) own[size_t(y) * p.pw + x] = 0;
                    if (path) {   // only where nothing lies on it or hangs over it: it would come again and again
                        double sum = 0, many = 0;
                        for (size_t i = 0; i < own.size(); i++) if (own[i] && t[i].w > 0) sum += light(t[i]), many++;
                        const float dark = float(sum / std::max(1., many)) * 0.74f;
                        for (size_t i = 0; i < own.size(); i++) if (own[i] && (light(t[i]) < dark || t[i].g > t[i].r * 1.05f)) own[i] = 0;
                    }
                    std::vector<Sample> best;
                    gather(q, t, own, best, small, p.stuff == kFlag);   // (from each spot one sees but a ring of the paving well)
                    const bool none = paths && best.empty();   // no whole piece at random: then where it is to be seen, and only for the gaps
                    if (none) gather(q, t, own, best, small, true);
                    std::lock_guard<std::mutex> one(adding);
                    if (p.name == "hill")   // crags far off are as a hill's side is, three times as large
                        for (Sample s : best) s.detail /= 3, from[kCrag].push_back(std::move(s));
                    for (Sample& s : best) from[q.stuff].push_back(std::move(s));
                    if (none) gaps[path] = true;
                }
            }
            kept.resize(t.size());   // (in bytes: there are a great many)
            for (size_t i = 0; i < t.size(); i++)
                kept[i] = t[i].w > 0 ? std::max(1u, uint32_t(well[i])) << 24 | byte(t[i].b) << 16 | byte(t[i].g) << 8 | byte(t[i].r) : 0;
            return;
        }
        std::vector<uint8_t> was(t.size());
        for (size_t i = 0; i < t.size(); i++) {
            const uint32_t q = kept[i];
            was[i] = uint8_t(q >> 24);
            if (was[i]) t[i] = {float(q & 255), float(q >> 8 & 255), float(q >> 16 & 255), 1};
        }
        std::vector<uint32_t>().swap(kept);
        if (p.fold)
            for (int y = p.ph / 2; y < p.ph; y++)
                for (int x = 0; x < p.pw; x++) {
                    const size_t i = size_t(y) * p.pw + x, j = size_t(p.ph - 1 - y) * p.pw + x;
                    if (was[i] < 80 && was[j] > was[i]) t[i] = t[j], was[i] = was[j];
                }
        if (p.around) mirror(t, was, p.pw, p.ph);
        if (p.material == kSky && room.windowsBehind) beyond(t, was, p.pw, p.ph);
        std::vector<Texel> way;
        if (mean[order[k]].x < 0) {   // none shows it: in the colour of the thing it belongs to, darker
            const std::string kind = p.name.substr(0, p.name.rfind(' '));
            V3 c = p.plain * 255;
            for (size_t far = 1; far < 8; far++)
                for (size_t n : {order[k] - far, order[k] + far})
                    if (n < mean.size() && mean[n].x >= 0 && room.patches[n].name.compare(0, kind.size(), kind) == 0) { c = mean[n] * 0.6f, far = 8; break; }
            for (Texel& q : t) q = {c.x, c.y, c.z, 1};
        } else {
            if (p.material == kGround && room.grows) {   // (the path takes no colour from the grass)
                way = t;
                for (int y = 0; y < p.ph; y++)
                    for (int x = 0; x < p.pw; x++) (grassy(p, x, y) ? way : t)[size_t(y) * p.pw + x] = {};
                fill(way, p.pw, p.ph);
            }
            fill(t, p.pw, p.ph);
            if (p.material == kSky) sky(t, was, p.pw, p.ph);
        }
        if (!way.empty()) {   // the path of pieces of the path, the rest of pieces of grass
            std::vector<uint8_t> grass = was, path = was;
            for (int y = 0; y < p.ph; y++)
                for (int x = 0; x < p.pw; x++) (grassy(p, x, y) ? path : grass)[size_t(y) * p.pw + x] = 255;
            for (size_t i = 0; i < was.size(); i++) {
                if (gaps[0]) grass[i] = grass[i] ? 255 : 0;
                if (gaps[1]) path[i] = path[i] ? 255 : 0;
            }
            weave(t, grass, p, from[p.stuff], small);
            Patch q = p;
            q.stuff = kEarth;
            weave(way, path, q, from[kEarth], small);
            for (int y = 0; y < p.ph; y++)
                for (int x = 0; x < p.pw; x++) if (!grassy(p, x, y)) t[size_t(y) * p.pw + x] = way[size_t(y) * p.pw + x];
        } else {
            weave(t, was, p, from[p.stuff], small);
        }
        std::vector<uint8_t> cut;
        if (p.material == kFar && room.skyline && p.name == "mountains") cut = crest(room, p, t);
        // Out of doors: where grass grows.
        auto green = [&](int x, int y) {
            const Texel& q = t[size_t(y) * p.pw + x];
            const float X = p.v[0].p.x + (p.v.back().p.x - p.v[0].p.x) * float(x) / float(p.pw - 1), Z = p.v[0].p.z + (p.v.back().p.z - p.v[0].p.z) * float(y) / float(p.ph - 1);
            return room.grows && room.grows(X, Z) ? std::clamp((q.g - q.r + 4) / 24, 0.f, 1.f) * 255 : 0.f;
        };
        // How bright it is round about, for the alpha: what the painted light is there.
        std::vector<Texel> light(size_t((p.pw + 7) / 8) * ((p.ph + 7) / 8));
        const int lw = (p.pw + 7) / 8, lh = (p.ph + 7) / 8;
        for (int y = 0; y < p.ph; y++)
            for (int x = 0; x < p.pw; x++) {
                const Texel& q = t[size_t(y) * p.pw + x];
                Texel& l = light[size_t(y / 8) * lw + x / 8];
                l.r += std::max({q.r, q.g, q.b}), l.w++;
            }
        for (Texel& l : light) l.r /= std::max(1.f, l.w);
        for (int pass = 0; pass < 2; pass++) {
            std::vector<Texel> from = light;
            for (int y = 0; y < lh; y++)
                for (int x = 0; x < lw; x++) {
                    float s = 0, n = 0;
                    for (int j = std::max(0, y - 1); j <= std::min(lh - 1, y + 1); j++)
                        for (int i = std::max(0, x - 1); i <= std::min(lw - 1, x + 1); i++) s += from[size_t(j) * lw + i].r, n++;
                    light[size_t(y) * lw + x].r = s / n;
                }
        }
        auto about = [&](int x, int y) {
            float fx = std::clamp((float(x) - 3.5f) / 8, 0.f, float(lw - 1)), fy = std::clamp((float(y) - 3.5f) / 8, 0.f, float(lh - 1));
            int i = int(fx), j = int(fy), i1 = std::min(i + 1, lw - 1), j1 = std::min(j + 1, lh - 1);
            float a = fx - float(i), b = fy - float(j);
            return (light[size_t(j) * lw + i].r * (1 - a) + light[size_t(j) * lw + i1].r * a) * (1 - b) +
                   (light[size_t(j1) * lw + i].r * (1 - a) + light[size_t(j1) * lw + i1].r * a) * b;
        };
        for (int j = -BORDER; j < p.ph + BORDER; j++)
            for (int i = -BORDER; i < p.pw + BORDER; i++) {
                int X = p.x + i, Y = p.y + j;
                if (X < 0 || Y < 0 || X >= size || Y >= size) continue;
                size_t n = size_t(std::clamp(j, 0, p.ph - 1)) * p.pw + size_t(std::clamp(i, 0, p.pw - 1));
                const Texel& q = t[n];
                out.px[size_t(Y) * size + X] = byte(!cut.empty() ? float(cut[n]) : p.material == kGround ? green(std::clamp(i, 0, p.pw - 1), std::clamp(j, 0, p.ph - 1)) : about(std::clamp(i, 0, p.pw - 1), std::clamp(j, 0, p.ph - 1))) << 24 | byte(q.b) << 16 | byte(q.g) << 8 | byte(q.r);
            }
        done += area(order[k]);
        if (progress) {
            std::lock_guard<std::mutex> one(telling);
            progress(0.1f + 0.9f * float(double(done) / all));
        }
        });
    }
    return out;
}

void relieve(Room& room, const Atlas& atlas) {
    const float size = float(atlas.size);
    for (Patch& p : room.patches) {
        if (p.relief <= 0) continue;
        // How deep each point lies: by how much darker it is than round about.
        const float cell = std::max(1.f, float(p.pw - 1) / p.w * 1.1f);
        auto low = [&](float u, float v) {
            float s = 0;
            for (int j = -2; j <= 2; j++)
                for (int i = -2; i <= 2; i++) {
                    const int x = std::clamp(int(u * size + float(i) * cell / 2), p.x, p.x + p.pw - 1), y = std::clamp(int(v * size + float(j) * cell / 2), p.y, p.y + p.ph - 1);
                    const uint32_t q = atlas.px[size_t(y) * atlas.size + x];
                    const float c = float(std::max({q & 255, q >> 8 & 255, q >> 16 & 255}));
                    s += std::clamp((c + 4) / (float(q >> 24) + 4), 0.f, 1.15f);
                }
            return std::clamp((s / 25 - 0.95f) * 2, -1.f, 0.25f) * p.relief;
        };
        // Its rim stays, so that nothing comes apart: the edges that only one triangle has. (Pieces of a wall share places, not points.)
        std::map<std::pair<long, long>, uint32_t> place;
        std::vector<uint32_t> same(p.v.size());
        auto key = [&](const Vertex& v) { return std::make_pair(std::lround(v.u * size * 8), std::lround(v.v * size * 8)); };
        for (uint32_t i = 0; i < p.v.size(); i++) same[i] = place.emplace(key(p.v[i]), i).first->second;
        std::map<std::pair<uint32_t, uint32_t>, int> edge;
        for (size_t t = 0; t + 2 < p.tri.size(); t += 3)
            for (size_t k = 0; k < 3; k++) {
                const uint32_t a = same[p.tri[t + k]], b = same[p.tri[t + (k + 1) % 3]];
                edge[{std::min(a, b), std::max(a, b)}]++;
            }
        std::vector<uint8_t> rim(p.v.size(), 0);
        for (const auto& e : edge) if (e.second == 1) rim[e.first.first] = rim[e.first.second] = 1;
        std::vector<V3> n(p.v.size());
        for (uint32_t i = 0; i < p.v.size(); i++)
            if (same[i] == i && !rim[i]) p.v[i].p = p.v[i].p + p.v[i].n * low(p.v[i].u, p.v[i].v);
        for (uint32_t i = 0; i < p.v.size(); i++) p.v[i].p = p.v[same[i]].p;
        for (size_t t = 0; t + 2 < p.tri.size(); t += 3) {
            const uint32_t a = same[p.tri[t]], b = same[p.tri[t + 1]], c = same[p.tri[t + 2]];
            V3 q = cross(p.v[b].p - p.v[a].p, p.v[c].p - p.v[a].p);
            if (dot(q, p.v[a].n) < 0) q = q * -1;
            for (uint32_t k : {a, b, c}) n[k] = n[k] + q;
        }
        for (uint32_t i = 0; i < p.v.size(); i++) p.v[i].n = unit(n[same[i]]);
    }
}
