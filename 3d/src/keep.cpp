#include "keep.h"
#include "cache.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;

namespace {
constexpr char NAME[8] = {'D', 'L', '3', 'D', 'S', 'A', 'V', '1'};
constexpr size_t PLACE = 16, HEAD = 8 + PLACE + 7 * 4;    // then the story, and the sum of it all
}

Kept Keeper::load(Progress& p) {
    std::error_code ec;
    if (!on() || !fs::exists(fs::u8path(file_), ec)) return Kept::NONE;
    std::ifstream in(fs::u8path(file_), std::ios::binary);
    const dl::Bytes b{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (b.size() < HEAD + 8 || std::memcmp(b.data(), NAME, 8)) return Kept::DAMAGED;
    Mark m;
    m.add(b.data(), b.size() - 8);
    if (std::memcmp(&b[b.size() - 8], &m.n, 8)) return Kept::DAMAGED;
    float at[7];
    std::memcpy(at, &b[8 + PLACE], sizeof at);
    for (float f : at) if (!std::isfinite(f)) return Kept::DAMAGED;
    const char* name = reinterpret_cast<const char*>(&b[8]);
    p.place.assign(name, std::find(name, name + PLACE, '\0'));
    p.x = at[0], p.z = at[1], p.yaw = at[2], p.pitch = at[3], p.cowX = at[4], p.cowZ = at[5], p.cowYaw = at[6];
    p.story.assign(b.begin() + HEAD, b.end() - 8);
    return Kept::WHOLE;
}

bool Keeper::save(const Progress& p) {
    if (!on()) return true;
    dl::Bytes b(HEAD, 0);
    std::memcpy(b.data(), NAME, 8);
    std::memcpy(&b[8], p.place.data(), std::min(p.place.size(), PLACE));
    const float at[7] = {p.x, p.z, p.yaw, p.pitch, p.cowX, p.cowZ, p.cowYaw};
    std::memcpy(&b[8 + PLACE], at, sizeof at);
    b.insert(b.end(), p.story.begin(), p.story.end());
    if (b == last_) return true;
    Mark m;
    m.add(b.data(), b.size());
    // Under another name until it is whole: whatever happens meanwhile, there is always one that is good.
    const fs::path to = fs::u8path(file_), part = fs::u8path(file_ + ".part");
    std::error_code ec;
    {
        std::ofstream out(part, std::ios::binary);
        out.write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
        out.write(reinterpret_cast<const char*>(&m.n), 8);
        out.close();
        if (!out) { fs::remove(part, ec); return false; }
    }
    fs::rename(part, to, ec);
    if (ec) { fs::remove(part, ec); return false; }
    last_ = std::move(b);
    return true;
}

bool Keeper::aside(const char* ending) {
    std::error_code ec;
    last_.clear();
    if (!on() || !fs::exists(fs::u8path(file_), ec)) return true;
    fs::rename(fs::u8path(file_), fs::u8path(file_ + ending), ec);
    return !ec;
}
