#include "cache.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <thread>

namespace fs = std::filesystem;

void Mark::add(const void* data, size_t bytes) {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    auto mix = [&](uint64_t v) { n = (n ^ v) * 0x9E3779B97F4A7C15u, n ^= n >> 32; };
    for (; bytes >= 8; bytes -= 8, p += 8) {
        uint64_t v;
        std::memcpy(&v, p, 8);
        mix(v);
    }
    uint64_t last = bytes;
    for (size_t i = 0; i < bytes; i++) last = last << 8 | p[i];
    mix(last);
}

Mark programMark() {
    Mark m;
    m.add(DL3D_PAINTER, sizeof DL3D_PAINTER);   // (CMakeLists.txt makes it from the sources)
    return m;
}

namespace {
constexpr int ROWS = 64;   // in one band; the bands are packed each by itself, side by side
struct Head { char name[8]; uint64_t mark; int32_t size, large, bands, more; };
constexpr char NAME[8] = {'D', 'L', '3', 'D', 'P', 'N', 'T', '1'};

// The colours as QOI packs them (a run, one had lately, or a small step from the last), then the alphas: steps, and
// runs of none.
std::vector<uint8_t> shrink(const uint32_t* px, size_t n) {
    std::vector<uint8_t> o;
    o.reserve(n * 2);
    uint32_t had[64] = {}, last = 0;
    int run = 0;
    auto flush = [&] { if (run) o.push_back(uint8_t(0xC0 | (run - 1))), run = 0; };
    for (size_t i = 0; i < n; i++) {
        const uint32_t c = px[i] & 0xFFFFFF;
        if (c == last) { if (++run == 62) flush(); continue; }
        flush();
        const int r = int(c & 255), g = int(c >> 8 & 255), b = int(c >> 16), at = (r * 3 + g * 5 + b * 7) & 63;
        const int dr = int8_t(r - int(last & 255)), dg = int8_t(g - int(last >> 8 & 255)), db = int8_t(b - int(last >> 16));
        auto in = [](int v, int low, int high) { return v >= low && v <= high; };
        if (had[at] == c) o.push_back(uint8_t(at));
        else if (in(dr, -2, 1) && in(dg, -2, 1) && in(db, -2, 1)) o.push_back(uint8_t(0x40 | (dr + 2) << 4 | (dg + 2) << 2 | (db + 2)));
        else if (in(dg, -32, 31) && in(dr - dg, -8, 7) && in(db - dg, -8, 7)) o.push_back(uint8_t(0x80 | (dg + 32))), o.push_back(uint8_t((dr - dg + 8) << 4 | (db - dg + 8)));
        else o.push_back(0xFE), o.push_back(uint8_t(r)), o.push_back(uint8_t(g)), o.push_back(uint8_t(b));
        had[at] = last = c;
    }
    flush();
    uint8_t alpha = 0;
    for (size_t i = 0; i < n;) {
        const uint8_t a = uint8_t(px[i] >> 24), step = uint8_t(a - alpha);
        alpha = a, i++;
        o.push_back(step);
        if (step) continue;
        size_t more = 0;
        while (more < 255 && i < n && uint8_t(px[i] >> 24) == alpha) more++, i++;
        o.push_back(uint8_t(more));
    }
    return o;
}

bool unpack(const std::vector<uint8_t>& d, uint32_t* px, size_t n) {
    uint32_t had[64] = {}, last = 0;
    size_t p = 0;
    for (size_t i = 0; i < n;) {
        if (p >= d.size()) return false;
        const int k = d[p++];
        if (k >= 0xC0 && k < 0xFE) {
            const size_t run = size_t(k & 63) + 1;
            if (run > n - i) return false;
            std::fill_n(px + i, run, last), i += run;
            continue;
        }
        int r = int(last & 255), g = int(last >> 8 & 255), b = int(last >> 16);
        if (k == 0xFE) {
            if (d.size() - p < 3) return false;
            r = d[p], g = d[p + 1], b = d[p + 2], p += 3;
        } else if (k >= 0xFE) return false;
        else if (k < 0x40) r = int(had[k] & 255), g = int(had[k] >> 8 & 255), b = int(had[k] >> 16);
        else if (k < 0x80) r += (k >> 4 & 3) - 2, g += (k >> 2 & 3) - 2, b += (k & 3) - 2;
        else {
            if (p >= d.size()) return false;
            const int dg = (k & 63) - 32, e = d[p++];
            r += dg + (e >> 4) - 8, g += dg, b += dg + (e & 15) - 8;
        }
        r &= 255, g &= 255, b &= 255;
        last = uint32_t(r) | uint32_t(g) << 8 | uint32_t(b) << 16;
        had[(r * 3 + g * 5 + b * 7) & 63] = last, px[i++] = last;
    }
    uint8_t alpha = 0;
    for (size_t i = 0; i < n;) {
        if (p >= d.size()) return false;
        const uint8_t step = d[p++];
        alpha = uint8_t(alpha + step);
        size_t many = 1;
        if (!step) {
            if (p >= d.size()) return false;
            many += d[p++];
        }
        if (many > n - i) return false;
        for (; many; many--) px[i++] |= uint32_t(alpha) << 24;
    }
    return p == d.size();
}

template <class F> void spread(size_t n, F f) {
    std::atomic<size_t> next{0};
    std::vector<std::thread> t;
    for (int i = std::clamp(int(std::thread::hardware_concurrency()), 1, 16); i > 0; i--)
        t.emplace_back([&] { for (size_t k; (k = next++) < n;) f(k); });
    for (auto& x : t) x.join();
}
}  // namespace

bool loadPainting(const std::string& file, uint64_t mark, Atlas& atlas, int& large, std::vector<uint8_t>* more) {
    std::ifstream in(fs::u8path(file), std::ios::binary);
    Head h{};
    if (!in.read(reinterpret_cast<char*>(&h), sizeof h) || std::memcmp(h.name, NAME, 8) || h.mark != mark) return false;
    if (h.more < 0 || h.more > 1 << 28 || h.size < 1 || h.size > 16384 || h.bands != (h.size + ROWS - 1) / ROWS) return false;
    struct Band { uint64_t bytes, sum; };
    std::vector<Band> bands(static_cast<size_t>(h.bands));
    if (!in.read(reinterpret_cast<char*>(bands.data()), std::streamsize(bands.size() * sizeof(Band)))) return false;
    std::vector<std::vector<uint8_t>> d(bands.size());
    const size_t wide = size_t(h.size);
    for (size_t i = 0; i < d.size(); i++) {
        if (bands[i].bytes > wide * ROWS * 7) return false;
        d[i].resize(size_t(bands[i].bytes));
        if (!in.read(reinterpret_cast<char*>(d[i].data()), std::streamsize(d[i].size()))) return false;
    }
    std::vector<uint8_t> rest(size_t(h.more) + 8 * (h.more > 0));
    if (h.more) {   // with its sum after it
        if (!in.read(reinterpret_cast<char*>(rest.data()), std::streamsize(rest.size()))) return false;
        Mark m;
        m.add(rest.data(), size_t(h.more));
        if (std::memcmp(&rest[size_t(h.more)], &m.n, 8)) return false;
        rest.resize(size_t(h.more));
    }
    std::vector<uint32_t> px(wide * wide);
    std::atomic<bool> good{true};
    spread(d.size(), [&](size_t i) {
        Mark m;
        m.add(d[i].data(), d[i].size());
        if (m.n != bands[i].sum || !unpack(d[i], &px[i * ROWS * wide], std::min(size_t(ROWS), wide - i * ROWS) * wide)) good = false;
    });
    if (!good) return false;
    atlas.size = h.size, atlas.px = std::move(px), large = h.large;
    if (more) *more = std::move(rest);
    return true;
}

bool savePainting(const std::string& file, uint64_t mark, const Atlas& atlas, int large, const std::vector<uint8_t>& more) {
    const size_t wide = size_t(atlas.size);
    Head h{};
    std::memcpy(h.name, NAME, 8);
    h.mark = mark, h.size = atlas.size, h.large = large, h.bands = (atlas.size + ROWS - 1) / ROWS, h.more = int32_t(more.size());
    std::vector<std::vector<uint8_t>> d(static_cast<size_t>(h.bands));
    std::vector<uint64_t> table(d.size() * 2);
    spread(d.size(), [&](size_t i) {
        d[i] = shrink(&atlas.px[i * ROWS * wide], std::min(size_t(ROWS), wide - i * ROWS) * wide);
        Mark m;
        m.add(d[i].data(), d[i].size());
        table[i * 2] = d[i].size(), table[i * 2 + 1] = m.n;
    });
    // Under another name until it is whole.
    const fs::path to = fs::u8path(file), part = fs::u8path(file + "." + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count() % 1000000007) + ".part");
    std::error_code ec;
    {
        std::ofstream out(part, std::ios::binary);
        out.write(reinterpret_cast<const char*>(&h), sizeof h);
        out.write(reinterpret_cast<const char*>(table.data()), std::streamsize(table.size() * 8));
        for (const auto& b : d) out.write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
        if (!more.empty()) {
            Mark m;
            m.add(more.data(), more.size());
            out.write(reinterpret_cast<const char*>(more.data()), std::streamsize(more.size()));
            out.write(reinterpret_cast<const char*>(&m.n), 8);
        }
        out.close();
        if (!out) { fs::remove(part, ec); return false; }
    }
    fs::rename(part, to, ec);
    if (!ec) return true;
    fs::remove(part, ec);
    return false;
}
