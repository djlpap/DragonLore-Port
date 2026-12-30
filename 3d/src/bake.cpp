#include "bake.h"
#include <algorithm>
#include <atomic>
#include <mutex>
#include <numeric>
#include <thread>

bool Camera::see(V3 p, float& x, float& y, float& z) const {
    static const float K = 0.70710678f, C[8] = {1, K, 0, -K, -1, -K, 0, K}, S[8] = {0, K, 1, K, 0, -K, -1, -K};
    const V3 d = p - eye;
    const float side = d.x * C[facing] - d.z * S[facing];
    z = d.x * S[facing] + d.z * C[facing];
    if (z < 2) return false;
    x = side / z * FX + CX, y = -d.y / z * FY + CY;
    return x >= 0 && x < 320 && y >= 0 && y < 200;
}

namespace { constexpr int BORDER = 8; }   // about each patch, so that it can be drawn small

float pack(Room& room, int size) {
    std::vector<Patch*> order;
    for (Patch& p : room.patches) order.push_back(&p);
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
        for (Patch& p : room.patches)
            for (Vertex& v : p.v) {
                v.u = (float(p.x) + 0.5f + v.u / std::max(p.w, 1e-3f) * float(p.pw - 1)) / float(size);
                v.v = (float(p.y) + 0.5f + v.v / std::max(p.h, 1e-3f) * float(p.ph - 1)) / float(size);
            }
        return k;
    }
}

std::vector<float> depths(const Room& room, const Camera& c, int w, int h, std::vector<int>* which, float swell) {
    std::vector<float> inverse(size_t(w) * h, 0.f);   // 1 / z, which goes evenly over the picture
    if (which) which->assign(size_t(w) * h, -1);
    static const float K = 0.70710678f, C[8] = {1, K, 0, -K, -1, -K, 0, K}, S[8] = {0, K, 1, K, 0, -K, -1, -K};
    const float kx = float(w) / 320, ky = float(h) / 200, NEAR = 3;
    for (size_t n = 0; n < room.patches.size(); n++) {
        const Patch& p = room.patches[n];
        for (size_t t = 0; t + 2 < p.tri.size(); t += 3) {
            V3 in[3], out[4];
            for (int i = 0; i < 3; i++) {
                const Vertex& q = p.v[p.tri[t + size_t(i)]];
                V3 d = q.p + q.n * (p.material == kGlass || p.material == kWax ? swell : 0) - c.eye;
                in[i] = {d.x * C[c.facing] - d.z * S[c.facing], d.y, d.x * S[c.facing] + d.z * C[c.facing]};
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
                    x[i] = (v[i].x / v[i].z * Camera::FX + Camera::CX) * kx, y[i] = (-v[i].y / v[i].z * Camera::FY + Camera::CY) * ky;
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
constexpr int DW = 960, DH = 600, REACH = 3;   // the depth pictures; and how near an edge is too near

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
// What was filled is smooth. This lays on it what is seen elsewhere on the same surface: pieces of
// `cell` texels, each from some place all seen, with soft edges, as bright as the smooth filling.
void clone(std::vector<Texel>& t, const std::vector<uint8_t>& seen, int w, int h, int cell, Patch::Clone how) {
    if (w < cell * 3 || h < cell) return;
    // How much is seen, and how bright it is, over any rectangle.
    std::vector<double> many(size_t(w + 1) * (h + 1)), light(many.size());
    auto at = [w](int x, int y) { return size_t(y) * (w + 1) + x; };
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const size_t i = size_t(y) * w + x;
            const double l = t[i].r + t[i].g + t[i].b + 3;
            many[at(x + 1, y + 1)] = many[at(x, y + 1)] + many[at(x + 1, y)] - many[at(x, y)] + seen[i];
            light[at(x + 1, y + 1)] = light[at(x, y + 1)] + light[at(x + 1, y)] - light[at(x, y)] + l;
        }
    auto over = [&](const std::vector<double>& s, int x0, int y0, int x1, int y1) {
        x0 = std::clamp(x0, 0, w), x1 = std::clamp(x1, 0, w), y0 = std::clamp(y0, 0, h), y1 = std::clamp(y1, 0, h);
        return (s[at(x1, y1)] - s[at(x0, y1)] - s[at(x1, y0)] + s[at(x0, y0)]) / std::max(1, (x1 - x0) * (y1 - y0));
    };
    const std::vector<Texel> was = t;
    std::vector<Texel> sum(t.size());
    uint32_t dice = 12345;
    auto roll = [&](int n) { dice = dice * 1664525u + 1013904223u; return int((dice >> 8) % uint32_t(std::max(1, n))); };
    const int R = cell;   // a piece is 2R wide and high, and they lie R apart
    double typical = 0;
    for (size_t i = 0; i < t.size(); i++) if (seen[i]) typical += t[i].r + t[i].g + t[i].b + 3;
    typical /= std::max(1.0, many.back());
    for (int cy = 0; cy <= h + R; cy += R)
        for (int cx = 0; cx <= w + R; cx += R) {
            if (over(many, cx - R, cy - R, cx + R, cy + R) > 0.999) continue;
            int bx = -1, by = 0;
            double best = 1e9;
            for (int k = 0; k < 90; k++) {
                int x = R + roll(w - 2 * R), y = R + roll(h - 2 * R);
                if (how == Patch::kColumn) x = std::clamp(cx, R, std::max(R, w - R));
                const double whole = over(many, x - R, y - R, x + R, y + R);
                if (whole < 0.97) continue;
                double off = std::fabs(std::log(over(light, x - R, y - R, x + R, y + R) / (typical * 1.15)));   // not one in deep shade
                if (off < best) best = off, bx = x, by = y;
                if (best < 0.12) break;
            }
            if (bx < 0) continue;
            const double there = over(light, bx - R, by - R, bx + R, by + R);
            for (int y = std::max(0, cy - R); y < std::min(h, cy + R); y++)
                for (int x = std::max(0, cx - R); x < std::min(w, cx + R); x++) {
                    const int sx = std::clamp(bx + x - cx, 0, w - 1), sy = std::clamp(by + y - cy, 0, h - 1);
                    const Texel& q = was[size_t(sy) * w + sx];
                    const Texel& o = was[size_t(y) * w + x];
                    const float a = 1 - std::fabs(float(x - cx) + 0.5f) / float(R), b = 1 - std::fabs(float(y - cy) + 0.5f) / float(R);
                    float k = a * b;
                    k = k * k + 1e-5f;
                    const float bright = std::clamp(float((o.r + o.g + o.b + 3) / there), 0.12f, 1.5f);
                    Texel& s = sum[size_t(y) * w + x];
                    s.r += q.r * bright * k, s.g += q.g * bright * k, s.b += q.b * bright * k, s.w += k;
                }
        }
    // Over the edge of what is seen the two are mixed.
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const size_t i = size_t(y) * w + x;
            if (seen[i] || sum[i].w <= 0) continue;
            t[i] = {sum[i].r / sum[i].w, sum[i].g / sum[i].w, sum[i].b / sum[i].w, 1};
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
}  // namespace

Atlas bake(const Room& room, const std::vector<Shot>& shots, int size, const std::function<void(float)>& progress) {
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

    Atlas out;
    out.size = size;
    out.px.assign(size_t(size) * size, 0xFF000000u);
    std::vector<size_t> order(room.patches.size());
    std::iota(order.begin(), order.end(), size_t(0));
    auto area = [&](size_t i) { return room.patches[i].pw * room.patches[i].ph; };
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return area(a) > area(b); });
    double all = 0;
    for (size_t i : order) all += area(i);
    std::atomic<long long> done{0};
    std::mutex telling;
    // First all that views show; then what none does, in the colour of the thing it belongs to, darker.
    std::vector<V3> mean(room.patches.size(), V3{-1, 0, 0});
    for (int hidden = 0; hidden < 2; hidden++) spread(order.size(), [&](size_t k) {
        if (hidden && mean[order[k]].x >= 0) return;
        const Patch& p = room.patches[order[k]];
        std::vector<Texel> t(size_t(p.pw) * p.ph);
        float seen = 0;
        for (size_t q = 0; q + 2 < p.tri.size() && !hidden && (p.material == kPainted || p.material == kSky); q += 3) {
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
            // (a pixel over its edges, so that no line is left between two)
            int x0 = std::max(0, int(std::floor(std::min({x[0], x[1], x[2]})))), x1 = std::min(p.pw - 1, int(std::ceil(std::max({x[0], x[1], x[2]}))));
            int y0 = std::max(0, int(std::floor(std::min({y[0], y[1], y[2]})))), y1 = std::min(p.ph - 1, int(std::ceil(std::max({y[0], y[1], y[2]}))));
            const float edge = 1.0f / std::sqrt(std::fabs(whole));
            for (int j = y0; j <= y1; j++)
                for (int i = x0; i <= x1; i++) {
                    Texel& o = t[size_t(j) * p.pw + i];
                    if (o.w > 0) continue;
                    float b1 = ((float(i) - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (float(j) - y[0])) / whole;
                    float b2 = ((x[1] - x[0]) * (float(j) - y[0]) - (float(i) - x[0]) * (y[1] - y[0])) / whole;
                    if (b1 < -edge || b2 < -edge || b1 + b2 > 1 + edge) continue;
                    const V3 at = v[0]->p + (v[1]->p - v[0]->p) * b1 + (v[2]->p - v[0]->p) * b2;
                    for (size_t s = 0; s < shots.size(); s++) {
                        float px, py, z;
                        if (!shots[s].camera.see(at, px, py, z)) continue;
                        const V3 d = shots[s].camera.eye - at;
                        float far = length(d), slant = dot(across, d) / far;
                        if (!p.solid) slant = std::fabs(slant);
                        if (slant < (p.solid ? 0.10f : 0.03f) && p.material != kSky) continue;
                        const int dx = std::min(DW - 1, int(px * DW / 320)), dy = std::min(DH - 1, int(py * DH / 200));
                        const float slack = 1.2f + 0.004f * z + (REACH + 1) * z / (Camera::FX * DW / 320) * std::min(6.f, 1 / slant);
                        if (nearest[s][size_t(dy) * DW + dx] < z - slack) continue;
                        // Its edges count little, so that two views go over into each other.
                        const float rim = std::min({px, 320 - px, py, 200 - py}) / 14;
                        float w = p.material == kSky ? 1 : slant / (far * far) * 1e4f;
                        w = w * w * w * std::clamp(rim, 0.02f, 1.f);
                        const V3 c = sample(shots[s].picture, px, py);
                        o.r += c.x * w, o.g += c.y * w, o.b += c.z * w, o.w += w;
                    }
                    if (o.w > 0) o.r /= o.w, o.g /= o.w, o.b /= o.w, o.w = 1, seen++;
                }
        }
        std::vector<uint8_t> was(t.size());
        for (size_t i = 0; i < t.size(); i++) was[i] = t[i].w > 0;
        if (seen < 4) {
            if (!hidden) return;
            const std::string kind = p.name.substr(0, p.name.rfind(' '));
            V3 c = p.plain * 255;
            for (size_t far = 1; far < 8; far++)
                for (size_t n : {order[k] - far, order[k] + far})
                    if (n < mean.size() && mean[n].x >= 0 && room.patches[n].name.compare(0, kind.size(), kind) == 0) { c = mean[n] * 0.6f, far = 8; break; }
            for (Texel& q : t) q = {c.x, c.y, c.z, 1};
        } else {
            V3 sum;
            for (size_t i = 0; i < t.size(); i++) if (was[i]) sum = sum + V3{t[i].r, t[i].g, t[i].b};
            mean[order[k]] = sum * (1 / seen);
            fill(t, p.pw, p.ph);
            if (p.material == kSky) sky(t, was, p.pw, p.ph);
            else if (p.clone > 0) clone(t, was, p.pw, p.ph, std::max(6, int(p.clone * float(p.pw) / p.w)), p.how);
        }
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
                auto byte = [](float f) { return uint32_t(std::clamp(f + 0.5f, 0.f, 255.f)); };
                out.px[size_t(Y) * size + X] = byte(about(std::clamp(i, 0, p.pw - 1), std::clamp(j, 0, p.ph - 1))) << 24 | byte(q.b) << 16 | byte(q.g) << 8 | byte(q.r);
            }
        done += area(order[k]);
        if (progress) {
            std::lock_guard<std::mutex> one(telling);
            progress(0.1f + 0.9f * float(double(done) / all));
        }
    });
    return out;
}
