#include "views.h"
#include "cache.h"
#include <algorithm>
#include <atomic>
#include <exception>
#include <mutex>

Views::Views(const dl::Resources& res, const std::string& place, const Room& room)  {
    files_.push_back(std::make_unique<File>(place, res.load(place + ".KFG"), 0));
    if (!room.also.empty())
        if (auto b = res.tryLoad(room.also + ".KFG")) files_.push_back(std::make_unique<File>(room.also, std::move(*b), files_[0]->here.nodeCount()));
    packs_[0].read(res.findBeside(bigview::kPack2, false, {"."}));
    packs_[1].read(res.findBeside(bigview::kPack, false, {"."}));
    const auto& nav = files_[0]->here.navigation();
    int spot = -1;
    for (size_t i = 0; i < files_[0]->here.nodeCount() && i < nav.size(); i++) {
        if (!i || nav[i].x != nav[i - 1].x || nav[i].z != nav[i - 1].z) spot++;
        const V3 at = spot < int(room.spots.size()) ? room.spots[size_t(spot)] : V3{float(nav[i].x), 0, float(nav[i].z)};
        if ((!room.spots.empty() && spot >= int(room.spots.size())) || (room.uses && !room.uses(at, nav[i].facing & 7))) continue;
        Shot s;
        s.camera.eye = at, s.camera.facing = nav[i].facing & 7, s.camera.lens = room.lens, s.number = int(i) + 1, s.aside = room.uses && room.uses(at, nav[i].facing & 7) == 2;
        shots.push_back(std::move(s));
    }
    if (files_.size() < 2) return;
    const File& f = *files_[1];
    for (size_t i = 0; i < f.here.nodeCount() && i < f.here.navigation().size(); i++) {
        Shot s;
        s.camera.eye = room.alsoAll ? V3{float(f.here.navigation()[i].x), 0, float(f.here.navigation()[i].z)} : room.alsoAt, s.camera.facing = f.here.navigation()[i].facing & 7, s.camera.lens = room.lens, s.number = int(f.first + i) + 1;
        shots.push_back(std::move(s));
    }
}

Picture Views::picture(size_t shot, bool* large) const {
    const File& f = of(shots[shot].number);
    const size_t i = size_t(shots[shot].number - 1) - f.first;
    const dl::View v = f.here.view(i);
    const dl::Bytes px = v.composite();
    Picture small{320, 200, std::vector<uint32_t>(64000)};
    for (size_t k = 0; k < 64000; k++) {
        const uint8_t* c = &v.palette.rgb[size_t(px[k]) * 3];
        small.px[k] = 0xFF000000u | uint32_t(c[0]) << 16 | uint32_t(c[1]) << 8 | c[2];
    }
    if (large) *large = false;
    for (const bigview::Pack& p : packs_) {
        const bigview::Place at = p.find(f.place, i);
        if (at.file.empty()) continue;
        std::vector<uint32_t> big = bigview::load(at, small.px);
        if (big.empty()) continue;
        if (large) *large = true;
        return {bigview::kBigW, bigview::kBigH, std::move(big)};
    }
    return small;
}

int Views::readAll() {
    std::atomic<size_t> next{0};
    std::atomic<int> many{0};
    std::exception_ptr wrong;
    std::mutex one;
    std::vector<std::thread> t;
    for (int n = std::clamp(int(std::thread::hardware_concurrency()), 1, 16); n > 0; n--)
        t.emplace_back([&] {
            try {
                for (size_t k; (k = next++) < shots.size();) {
                    bool large = false;
                    shots[k].picture = picture(k, &large);
                    many += large;
                }
            } catch (...) {
                std::lock_guard<std::mutex> l(one);
                wrong = std::current_exception();
            }
        });
    for (auto& x : t) x.join();
    if (wrong) std::rethrow_exception(wrong);
    return many;
}

std::vector<Shot> Views::things(const Room& room) const {
    std::vector<Shot> all;
    for (const Patch& p : room.patches) {
        if (!p.object || p.from < 1 || size_t(p.from) > files_[0]->here.nodeCount()) continue;
        if (std::any_of(all.begin(), all.end(), [&](const Shot& s) { return s.number == p.from && s.object == p.object; })) continue;
        const size_t i = size_t(p.from - 1);
        const dl::View v = files_[0]->here.view(i);
        dl::Bytes px = v.composite();
        const auto lying = files_[0]->here.objectSprites(i);
        if (const auto s = lying.find(p.object); s != lying.end()) dl::View::draw(px, s->second);
        if (p.object > 1000) for (const auto& [n, sprites] : files_[0]->here.obstacleSprites(i)) if (n == p.object - 1000 && !sprites.empty()) dl::View::draw(px, sprites[0]);
        Shot s;
        s.number = p.from, s.object = p.object, s.picture = {320, 200, std::vector<uint32_t>(64000)};
        for (size_t k = 0; k < 64000; k++) {
            const uint8_t* c = &v.palette.rgb[size_t(px[k]) * 3];
            s.picture.px[k] = 0xFF000000u | uint32_t(c[0]) << 16 | uint32_t(c[1]) << 8 | c[2];
        }
        all.push_back(std::move(s));
    }
    return all;
}

void Views::forget() { for (Shot& s : shots) s.picture = {}; }

void Views::mark(Mark& m) const {
    for (const auto& f : files_) m.add(f->bytes.data(), f->bytes.size());
    for (const bigview::Pack& p : packs_)
        for (const Shot& s : shots) {
            const bigview::Place at = p.find(of(s.number).place, size_t(s.number - 1) - of(s.number).first);
            m.add(at.at), m.add(at.size);
        }
}
