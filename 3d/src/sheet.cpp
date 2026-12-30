#include "sheet.h"

namespace {
// How far each pixel is from the nearest one that is `in`: first along the columns, then the rows.
std::vector<float> distance(const std::vector<uint8_t>& in, int w, int h) {
    std::vector<float> d(in.size(), 1e6f), o(in.size());
    for (int x = 0; x < w; x++) {
        float last = 1e3f;
        for (int y = 0; y < h; y++) last = in[size_t(y * w + x)] ? 0 : last + 1, d[size_t(y * w + x)] = last;
        last = 1e3f;
        for (int y = h; y-- > 0;) last = in[size_t(y * w + x)] ? 0 : last + 1, d[size_t(y * w + x)] = std::min(d[size_t(y * w + x)], last);
    }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float best = 1e9f;
            for (int k = 0; k < w && float(k * k) < best; k++)
                for (int i : {x - k, x + k})
                    if (i >= 0 && i < w) { const float v = d[size_t(y * w + i)]; best = std::min(best, v * v + float(k * k)); }
            o[size_t(y * w + x)] = std::sqrt(best);
        }
    return o;
}

}  // namespace

namespace {
// Where it is on the screen, and how far each of the screen's pixels is from it.
Sheet placed(int x0, int y0, int w, int h, const dl::Bytes& pixels) {
    Sheet s;
    s.w = w, s.h = h, s.x = x0, s.y = y0;
    if (!w) return s;
    s.px.resize(size_t(w) * size_t(h) * 64);
    std::vector<uint8_t> in(320 * 200);
    for (int y = 0; y < s.h; y++)
        for (int x = 0; x < s.w; x++)
            if (const int sx = x + s.x, sy = y + s.y; pixels[size_t(y * s.w + x)] && sx >= 0 && sx < 320 && sy >= 0 && sy < 200) in[size_t(sy * 320 + sx)] = 1;
    s.off = distance(in, 320, 200);
    for (uint8_t& v : in) v = !v;
    const std::vector<float> other = distance(in, 320, 200);
    for (size_t i = 0; i < s.off.size(); i++) s.off[i] -= other[i] - (other[i] > 0 ? 1.f : 0.f);
    return s;
}
// As it is: the colours carried on beyond the outline, then made larger smoothly.
void enlarge(Sheet& s, const dl::Bytes& pixels, const dl::Palette& palette) {
    const size_t W = size_t(s.w) * 4, H = size_t(s.h) * 4;
    const int w = s.w, h = s.h;
    std::vector<V3> c(pixels.size());
    std::vector<uint8_t> is(pixels.size());
    for (size_t i = 0; i < c.size(); i++)
        if (pixels[i]) {
            const uint8_t* q = &palette.rgb[pixels[i] * 3u];
            c[i] = {float(q[0]), float(q[1]), float(q[2])}, is[i] = 1;
        }
    std::vector<float> a(is.begin(), is.end());
    for (int again = 0; again < 6; again++) {
        std::vector<uint8_t> now = is;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                if (is[size_t(y * w + x)]) continue;
                V3 sum;
                float n_ = 0;
                for (int j = std::max(0, y - 1); j <= std::min(h - 1, y + 1); j++)
                    for (int i = std::max(0, x - 1); i <= std::min(w - 1, x + 1); i++)
                        if (is[size_t(j * w + i)]) sum = sum + c[size_t(j * w + i)], n_++;
                if (n_ > 0) c[size_t(y * w + x)] = sum * (1 / n_), now[size_t(y * w + x)] = 1;
            }
        is = now;
    }
    auto cubic = [](float t, float k[4]) {
        k[0] = -0.5f * t + t * t - 0.5f * t * t * t, k[1] = 1 - 2.5f * t * t + 1.5f * t * t * t, k[2] = 0.5f * t + 2 * t * t - 1.5f * t * t * t, k[3] = -0.5f * t * t + 0.5f * t * t * t;
    };
    for (size_t y = 0; y < H; y++)
        for (size_t x = 0; x < W; x++) {
            const float fx = (float(x) + 0.5f) / 4 - 0.5f, fy = (float(y) + 0.5f) / 4 - 0.5f;
            const int ix = int(std::floor(fx)), iy = int(std::floor(fy));
            float kx[4], ky[4], in_ = 0;
            cubic(fx - float(ix), kx), cubic(fy - float(iy), ky);
            V3 sum;
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) {
                    const size_t k = size_t(std::clamp(iy + j - 1, 0, h - 1) * w + std::clamp(ix + i - 1, 0, w - 1));
                    sum = sum + c[k] * (kx[i] * ky[j]), in_ += a[k] * kx[i] * ky[j];
                }
            uint8_t* o = &s.px[(y * W + x) * 4];
            const float v[4] = {sum.x, sum.y, sum.z, in_ * 255};
            for (int i = 0; i < 4; i++) o[i] = uint8_t(std::clamp(v[i], 0.f, 255.f));
        }
}
}  // namespace

Sheet readSheet(const dl::Hnm& film, size_t n, const std::string& name, const bigview::Pack (&packs)[2], int& large) {
    const dl::Image f = film.frame(n);
    Sheet s = placed(int16_t(f.x), int16_t(f.y), f.w, f.h, f.pixels);
    if (!s.w) return s;
    const size_t W = size_t(s.w) * 4, H = size_t(s.h) * 4;
    for (const bigview::Pack& p : packs) {
        const bigview::Place at = p.find(name, n);
        if (at.file.empty()) continue;
        int w = 0, h = 0;
        const std::vector<uint8_t> d = bigview::read(at, w, h);
        if (size_t(w) != W || size_t(h) != H * 2) continue;
        // Of this picture? Another release's may differ.
        double differ = 0, many = 0;
        for (size_t i = 0; i < f.pixels.size(); i++)
            if (f.pixels[i]) {
                const size_t k = ((i / size_t(s.w) * 4 + 2) * W + i % size_t(s.w) * 4 + 2) * 3;
                for (size_t c = 0; c < 3; c++) differ += std::abs(int(d[k + c]) - int(film.palette().rgb[f.pixels[i] * 3u + c]));
                many += 3;
            }
        if (many == 0 || differ > 30 * many) continue;
        for (size_t i = 0; i < W * H; i++) {
            for (size_t c = 0; c < 3; c++) s.px[i * 4 + c] = d[i * 3 + c];
            s.px[i * 4 + 3] = d[(W * H + i) * 3];
        }
        large++;
        return s;
    }
    enlarge(s, f.pixels, film.palette());
    return s;
}

Sheet readSheet(const dl::PlacedSprite& f, const dl::Palette& palette) {
    Sheet s = placed(f.x, f.y, f.w, f.h, f.pixels);
    if (s.w) enlarge(s, f.pixels, palette);
    return s;
}
