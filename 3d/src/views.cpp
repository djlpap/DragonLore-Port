#include "views.h"
#include "bigview.h"
#include "kfg.h"

std::vector<Shot> views(const dl::Resources& res, const std::string& place, const Room& room, int& large) {
    const dl::Location here(res.load(place + ".KFG"));
    bigview::Pack packs[2];
    packs[0].read(res.findBeside(bigview::kPack2, false, {"."}));
    packs[1].read(res.findBeside(bigview::kPack, false, {"."}));
    std::vector<Shot> out;
    large = 0;
    const auto& nav = here.navigation();
    int spot = -1;
    for (size_t i = 0; i < here.nodeCount() && i < nav.size(); i++) {
        if (!i || nav[i].x != nav[i - 1].x || nav[i].z != nav[i - 1].z) spot++;
        const V3 at = spot < int(room.spots.size()) ? room.spots[size_t(spot)] : V3{float(nav[i].x), 0, float(nav[i].z)};
        if ((!room.spots.empty() && spot >= int(room.spots.size())) || (room.other && room.other(at))) continue;
        const dl::View v = here.view(i);
        const dl::Bytes px = v.composite();
        Shot s;
        s.camera.eye = at, s.camera.facing = nav[i].facing & 7, s.camera.lens = room.lens, s.number = int(i) + 1;
        s.picture = {320, 200, std::vector<uint32_t>(64000)};
        for (size_t k = 0; k < 64000; k++) {
            const uint8_t* c = &v.palette.rgb[size_t(px[k]) * 3];
            s.picture.px[k] = 0xFF000000u | uint32_t(c[0]) << 16 | uint32_t(c[1]) << 8 | c[2];
        }
        for (const bigview::Pack& p : packs) {
            const bigview::Place at = p.find(place, i);
            if (at.file.empty()) continue;
            std::vector<uint32_t> big = bigview::load(at, s.picture.px);
            if (big.empty()) continue;
            s.picture = {bigview::kBigW, bigview::kBigH, std::move(big)};
            large++;
            break;
        }
        out.push_back(std::move(s));
    }
    return out;
}
