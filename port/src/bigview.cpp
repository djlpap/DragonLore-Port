#include "bigview.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <thread>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_FAILURE_STRINGS
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-value"
#endif
#include "../third_party/stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace bigview {
namespace {
inline uint32_t mix(uint32_t p, uint32_t q, int w) {   // w of q, 0..256
    uint32_t v = uint32_t(256 - w), u = uint32_t(w);
    uint32_t rb = (((q & 0xFF00FF) * u + (p & 0xFF00FF) * v) >> 8) & 0xFF00FF;
    uint32_t g = (((q >> 8 & 0xFF) * u + (p >> 8 & 0xFF) * v) >> 8) << 8;
    return 0xFF000000u | rb | g;
}
}  // namespace

Place inFolder(const std::string& folder, const std::string& location, size_t node) {
    char name[16];
    std::snprintf(name, sizeof name, "%03u.jpg", unsigned(node + 1));
    return {folder + "/" + location.substr(0, location.find('.')) + "/" + name, 0, 0};
}

void Pack::read(const std::string& path) {
    file = path;
    pictures.clear();
    std::ifstream in(path, std::ios::binary);
    constexpr size_t kHead = 16, kEntry = 24;
    std::vector<uint8_t> d(kHead);
    if (!in.read(reinterpret_cast<char*>(d.data()), std::streamsize(kHead))) return;
    const bool people = !std::memcmp(d.data(), "DLUPSCALED P\0\0\0", kHead);
    if (!people && std::memcmp(d.data(), "DLUPSCALED 1\0\0\0", kHead)) return;
    d.resize(kHead + (people ? 65536 : 16384) * kEntry);
    if (!in.read(reinterpret_cast<char*>(d.data() + kHead), std::streamsize(d.size() - kHead))) return;
    auto number = [&](size_t p, int bytes) {
        uint64_t v = 0;
        for (int i = bytes; i-- > 0;) v = v << 8 | d[p + size_t(i)];
        return v;
    };
    for (size_t p = kHead; p < d.size() && d[p]; p += kEntry) {
        std::string name = !people ? "" : number(p + 10, 2) ? "LP\\" : "MO\\";
        for (size_t i = 0; i < 8 && d[p + i]; i++) name += char(d[p + i]);
        pictures[{name, int(number(p + 8, 2))}] = {path, number(p + 16, 8), uint32_t(number(p + 12, 4))};
    }
}

Place Pack::find(const std::string& location, size_t node) const {
    auto it = pictures.find({location.substr(0, location.find('.')), int(node) + 1});
    return it == pictures.end() ? Place() : it->second;
}

std::vector<uint8_t> read(const Place& place, int& w, int& h) {
    std::ifstream in(place.file, std::ios::binary);
    if (!in) return {};
    std::vector<uint8_t> d;
    if (place.size) {
        if (place.size > 16u << 20) return {};
        d.resize(place.size);
        in.seekg(std::streamoff(place.at));
        if (!in.read(reinterpret_cast<char*>(d.data()), std::streamsize(d.size()))) return {};
    } else d.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    int n = 0;
    std::unique_ptr<stbi_uc, void (*)(void*)> px(stbi_load_from_memory(d.data(), int(d.size()), &w, &h, &n, 3), stbi_image_free);
    if (!px) return {};
    return std::vector<uint8_t>(px.get(), px.get() + size_t(w) * size_t(h) * 3);
}

std::vector<uint32_t> load(const Place& place, const std::vector<uint32_t>& small) {
    if (small.size() != size_t(kW * kH)) return {};
    int w = 0, h = 0;
    const std::vector<uint8_t> px = read(place, w, h);
    if (px.empty() || w != kFileW || h != kFileH) return {};
    // Of this view? Seen small it must look like it: another release's files may have another view here.
    long off = 0;
    for (int y = 0; y < kH; y++)
        for (int x = 0; x < kW; x++) {
            int sum[3] = {0, 0, 0};
            for (int j = 0; j < N; j++) {
                const stbi_uc* p = px.data() + (size_t(y * N + j) * kFileW + size_t(x * N)) * 3;
                for (int i = 0; i < N * 3; i++) sum[i % 3] += p[i];
            }
            uint32_t s = small[size_t(y * kW + x)];
            for (int c = 0; c < 3; c++) off += std::abs(sum[c] / (N * N) - int(s >> (16 - 8 * c) & 255));
        }
    if (off > 5L * 3 * kW * kH) return {};
    // Stretched to 4:3: bicubic (Catmull-Rom), rows only.
    std::vector<uint32_t> out(size_t(kBigW) * kBigH);
    for (int y = 0; y < kBigH; y++) {
        double v = (y + 0.5) * kFileH / kBigH - 0.5;
        int v0 = int(std::floor(v));
        double f = v - v0;
        const int w0 = int(std::lround(1024 * (-0.5 * f + f * f - 0.5 * f * f * f)));
        const int w2 = int(std::lround(1024 * (0.5 * f + 2 * f * f - 1.5 * f * f * f)));
        const int w3 = int(std::lround(1024 * (-0.5 * f * f + 0.5 * f * f * f)));
        const int w1 = 1024 - w0 - w2 - w3;
        const stbi_uc* r[4];
        for (int k = 0; k < 4; k++) r[k] = px.data() + size_t(std::clamp(v0 - 1 + k, 0, kFileH - 1)) * kFileW * 3;
        uint32_t* o = &out[size_t(y) * kBigW];
        for (int x = 0; x < kBigW; x++) {
            int c[3];
            for (int k = 0; k < 3; k++)
                c[k] = std::clamp((r[0][3 * x + k] * w0 + r[1][3 * x + k] * w1 + r[2][3 * x + k] * w2 + r[3][3 * x + k] * w3 + 512) >> 10, 0, 255);
            o[x] = 0xFF000000u | uint32_t(c[0]) << 16 | uint32_t(c[1]) << 8 | uint32_t(c[2]);
        }
    }
    return out;
}

void compose(Layer& layer, int e, const Middle& m, const std::vector<widescreen::Pic>& pics, double F, double yaw, bool seams) {
    using widescreen::Pic;
    const double D = std::acos(-1.0) / 180;
    const int W = (kW + 2 * e) * N, left = e * N, band = 16;
    layer.W = kW + 2 * e;
    layer.big.assign(size_t(W) * kBigH, 0);
    // Where a column of the frame comes from: column c of a picture, whose rows are k times as far
    // from the middle, and dy rows lower.
    struct From { const uint32_t* px = nullptr; int c = 0; double k = 1, dy = 0; };
    struct Column { From p, q, side; bool none = false; int w = 0, ws = 0; };   // w of q, then ws of side
    std::vector<Column> cols(static_cast<size_t>(W));
    auto bigColumn = [](double da, double f) { return int(std::floor((160 + f * std::tan(da)) * N)); };
    // The picture beside the view that looks most nearly along `ray`.
    auto beside = [&](double ray, double rowK, int which, bool& missing) {
        From best;
        double bestD = 1e9;
        for (const Pic& p : pics) {
            double rel = p.ang - yaw, da = ray - p.ang * D;
            if (which && (which > 0 ? rel < 20 : rel > -20)) continue;
            if (std::abs(da) >= 80 * D || std::abs(da) >= bestD) continue;
            int c = bigColumn(da, F);
            if (c < 0 || c >= kBigW) continue;
            best = {p.px, c, rowK / std::cos(da), p.dy * kBigH / kH};
            bestD = std::abs(da);
            missing = !p.px;
        }
        return best;
    };
    for (int X = 0; X < W; X++) {
        Column& o = cols[size_t(X)];
        const double x = (X + 0.5) / N - 0.5 - e;   // in the picture's columns
        if (X < left || X >= left + kBigW) {
            double rowK = 1, off = widescreen::sideRay(x, F, rowK);
            bool missing = false;
            o.p = beside(yaw * D + off, rowK, 0, missing);
            if (!o.p.px) o.none = true;
            continue;
        }
        if (!m.from) o.p = {m.to, X - left, 1, 0};
        else {   // Turner::frame, column by column
            const double half = std::atan(160 / m.F), feather = std::min(10 * D, 0.2 * half);
            const double off = std::atan((x - 159.5) / m.F), dF = m.a * m.step * D * m.dir + off, dT = dF - m.step * D * m.dir;
            double t = std::clamp((m.a - 0.25) / 0.5, 0.0, 1.0);
            t = t * t * (3 - 2 * t);
            double eF = std::clamp((half - std::abs(dF)) / feather, 0.0, 1.0), eT = std::clamp((half - std::abs(dT)) / feather, 0.0, 1.0);
            double wF = (1 - t) * eF, wT = t * eT;
            o.w = wF + wT > 0 ? int(256 * wT / (wF + wT)) : (eT > eF ? 256 : 0);
            int cF = bigColumn(dF, m.F), cT = bigColumn(dT, m.F);
            o.p = {m.from, cF, std::cos(off) / std::cos(dF), 0};
            o.q = {m.to, cT, std::cos(off) / std::cos(dT), 0};
        }
        const int in = X - left, i = in < kBigW / 2 ? band * N - 1 - in : in - (kBigW - band * N);
        if (seams && i >= 0) {
            double off = widescreen::rayOff(x, F);
            bool missing = false;
            o.side = beside(off + yaw * D, std::cos(off), in < kBigW / 2 ? -1 : 1, missing);
            if (missing) o.none = true;
            double t = (i + 1.0) / (band * N);
            o.ws = int(256 * t * t * (3 - 2 * t));
        }
    }
    inRows(kBigH, [&](int from, int to) {
        for (int Y = from; Y < to; Y++) {
            uint32_t* out = &layer.big[size_t(Y) * size_t(W)];
            const double y = Y + 0.5 - kBigH / 2;
            auto row = [&](const From& f) { return int(std::floor(kBigH / 2 + y * f.k + f.dy)); };
            for (int X = 0; X < W; X++) {
                const Column& o = cols[size_t(X)];
                if (o.none) continue;
                uint32_t c = 0;
                int r = row(o.p);
                if (X < left || X >= left + kBigW) {
                    if (r >= 0 && r < kBigH) out[X] = o.p.px[size_t(r) * kBigW + size_t(o.p.c)];
                    continue;
                }
                if (!o.q.px) c = o.p.px[size_t(r) * kBigW + size_t(o.p.c)];
                else {
                    int s = row(o.q);
                    bool hasP = o.p.c >= 0 && o.p.c < kBigW && r >= 0 && r < kBigH, hasQ = o.q.c >= 0 && o.q.c < kBigW && s >= 0 && s < kBigH;
                    int w = hasP == hasQ ? o.w : hasQ ? 256 : 0;
                    auto at = [](const From& f, int rr) {
                        return f.px[size_t(std::clamp(rr, 0, kBigH - 1)) * kBigW + size_t(std::clamp(f.c, 0, kBigW - 1))];
                    };
                    c = w <= 0 ? at(o.p, r) : w >= 256 ? at(o.q, s) : mix(at(o.p, r), at(o.q, s), w);
                }
                if (o.side.px)
                    if (int s = row(o.side); s >= 0 && s < kBigH) c = mix(c, o.side.px[size_t(s) * kBigW + size_t(o.side.c)], o.ws);
                out[X] = c;
            }
        }
    });
}

std::vector<uint8_t> covering(const Layer& l, const uint32_t* frame) {
    const int W = l.W;
    std::vector<uint8_t> d(size_t(W * kH));
    for (size_t i = 0; i < d.size(); i++) d[i] = frame[i] != l.ref[i];
    // A pixel in a character that happens to have the view's colour belongs to the character.
    std::vector<uint8_t> o = d;
    for (int y = 1; y < kH - 1; y++)
        for (int x = 1; x < W - 1; x++) {
            size_t i = size_t(y * W + x), w = size_t(W);
            if (!d[i] && d[i - 1] + d[i + 1] + d[i - w] + d[i + w] + d[i - w - 1] + d[i - w + 1] + d[i + w - 1] + d[i + w + 1] >= 5) o[i] = 1;
        }
    return o;
}

std::vector<uint8_t> rowsLeft(const Layer& l, const std::vector<uint8_t>& over) {
    std::vector<uint8_t> any(static_cast<size_t>(kH)), out(static_cast<size_t>(kBigH));
    for (int y = 0; y < kH; y++)
        any[size_t(y)] = std::any_of(over.begin() + y * l.W, over.begin() + (y + 1) * l.W, [](uint8_t v) { return v != 0; });
    for (int Y = 0; Y < kBigH; Y++) {
        int y = Y * kH / kBigH;
        for (int k = std::max(y - 1, 0); k <= std::min(y + 1, kH - 1); k++) out[size_t(Y)] |= any[size_t(k)];
        const uint32_t* b = &l.big[size_t(Y) * size_t(l.W * N)];
        if (!out[size_t(Y)]) out[size_t(Y)] = std::any_of(b, b + l.W * N, [](uint32_t v) { return !v; });
    }
    return out;
}

void put(const Layer& l, const std::vector<uint8_t>& over, uint32_t* out) {
    const int W = l.W;
    inRows(kBigH, [&](int from, int to) {
        std::vector<int> row(static_cast<size_t>(W));
        for (int Y = from; Y < to; Y++) {
            double v = std::clamp((Y + 0.5) * kH / kBigH - 0.5, 0.0, kH - 1.0);
            int y0 = int(v), y1 = std::min(y0 + 1, kH - 1), f = int((v - y0) * 64);
            for (int x = 0; x < W; x++) row[size_t(x)] = over[size_t(y0 * W + x)] * (64 - f) + over[size_t(y1 * W + x)] * f;   // 0..64
            const uint32_t* b = &l.big[size_t(Y) * size_t(W * N)];
            uint32_t* o = out + size_t(Y) * size_t(W * N);
            for (int x = 0; x < W; x++) {
                int c = row[size_t(x)], p = x ? row[size_t(x - 1)] : c, n = x + 1 < W ? row[size_t(x + 1)] : c;
                for (int i = 0; i < N; i++) {
                    uint32_t q = b[x * N + i];
                    if (!q) continue;
                    // How much of the frame shows here. Twice the share of it nearby: the frame
                    // enlarged is already mixed with the view along an edge.
                    int s = i < N / 2 ? p * (3 - 2 * i) + c * (5 + 2 * i) : n * (2 * i - 3) + c * (11 - 2 * i);   // 0..512
                    int w = std::max(0, 256 - s);
                    if (w >= 256) o[x * N + i] = q;
                    else if (w > 0) o[x * N + i] = mix(o[x * N + i], q, w);
                }
            }
        }
    });
}
}  // namespace bigview
