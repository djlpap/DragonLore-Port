// The game's pictures of its people and animals, made ready to hew a figure out of them and to paint it.
#pragma once
#include "bigview.h"
#include "hnm.h"
#include "kfg.h"
#include "math3.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

struct Turn { V3 x, y, z; };                // a rotation's columns
inline V3 operator*(const Turn& t, V3 v) { return t.x * v.x + t.y * v.y + t.z * v.z; }
inline Turn operator*(const Turn& a, const Turn& b) { return {a * b.x, a * b.y, a * b.z}; }
inline Turn turned(V3 w) {
    const float a = length(w);
    if (a < 1e-6f) return {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const V3 k = w * (1 / a);
    const float c = std::cos(a), s = std::sin(a), d = 1 - c;
    return {{c + d * k.x * k.x, s * k.z + d * k.x * k.y, -s * k.y + d * k.x * k.z}, {-s * k.z + d * k.x * k.y, c + d * k.y * k.y, s * k.x + d * k.y * k.z}, {s * k.y + d * k.x * k.z, -s * k.x + d * k.y * k.z, c + d * k.z * k.z}};
}
struct Seen { float x, y, z; };

template <class F> void spread(size_t n, F f) {
    std::atomic<size_t> next{0};
    std::vector<std::thread> t;
    for (int i = std::clamp(int(std::min(size_t(std::thread::hardware_concurrency()), n)), 1, 16); i > 0; i--)
        t.emplace_back([&] { for (size_t k; (k = next++) < n;) f(k); });
    for (auto& x : t) x.join();
}

// One picture of somebody, 4 times as large; its colours go on beyond the outline.
struct Sheet {
    int x = 0, y = 0, w = 0, h = 0;                // where it is on the screen (320 x 200)
    std::vector<uint8_t> px;                       // R G B, and 255 where somebody is
    std::vector<float> off;                        // of each of the screen's pixels: how far outside of it (inside: less than 0)
    // Its colour at a place of the screen, and how much of it is there.
    float at(float sx, float sy, V3& c) const {
        const float fx = (sx - float(x)) * 4 - 0.5f, fy = (sy - float(y)) * 4 - 0.5f;
        const int W = w * 4, H = h * 4, ix = int(std::floor(fx)), iy = int(std::floor(fy));
        if (ix < 0 || iy < 0 || ix + 1 >= W || iy + 1 >= H) return 0;
        const float a = fx - float(ix), b = fy - float(iy), k[4] = {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b};
        const uint8_t* p = &px[(size_t(iy) * size_t(W) + size_t(ix)) * 4];
        const uint8_t* q[4] = {p, p + 4, p + W * 4, p + W * 4 + 4};
        float o[4] = {};
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) o[j] += k[i] * float(q[i][j]);
        c = {o[0], o[1], o[2]};
        return o[3] / 255;
    }
};
// The n-th picture of a film; from one of the packs, if it is there AI upscaled (`large` counts those).
Sheet readSheet(const dl::Hnm& film, size_t n, const std::string& name, const bigview::Pack (&packs)[2], int& large);

// One that stands in a view of a place.
Sheet readSheet(const dl::PlacedSprite& s, const dl::Palette& palette);

// Triangles on a picture w x h whose pixels are `scale` to one of the screen's: put(pixel, z, the shares of the three corners).
template <class F> void lay(const std::vector<Seen>& p, const std::vector<uint32_t>& tri, size_t from, size_t to, float scale, int w, int h, F put) {
    for (size_t t = from; t < to; t += 3) {
        const Seen &a = p[tri[t]], &b = p[tri[t + 1]], &c = p[tri[t + 2]];
        const float ax = a.x * scale, ay = a.y * scale, bx = b.x * scale, by = b.y * scale, cx = c.x * scale, cy = c.y * scale;
        const float area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
        if (std::fabs(area) < 1e-6f) continue;
        const int x0 = std::max(0, int(std::floor(std::min({ax, bx, cx}) - 0.5f))), x1 = std::min(w - 1, int(std::ceil(std::max({ax, bx, cx}))));
        const int y0 = std::max(0, int(std::floor(std::min({ay, by, cy}) - 0.5f))), y1 = std::min(h - 1, int(std::ceil(std::max({ay, by, cy}))));
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                const float kb = ((px - ax) * (cy - ay) - (cx - ax) * (py - ay)) / area, kc = ((bx - ax) * (py - ay) - (px - ax) * (by - ay)) / area, ka = 1 - kb - kc;
                if (ka < -1e-4f || kb < -1e-4f || kc < -1e-4f) continue;
                put(size_t(y) * size_t(w) + size_t(x), ka * a.z + kb * b.z + kc * c.z, ka, kb, kc);
            }
    }
}
