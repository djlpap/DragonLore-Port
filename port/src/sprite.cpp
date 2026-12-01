#include "sprite.h"

namespace dl {

SpriteBank::SpriteBank(Span s) {
    size_t hs = s.u16(0);
    readPaletteBlock(s, 2, palette_);
    size_t n = s.u16(hs) / 2;
    for (size_t k = 0; k < n; k++) {
        size_t q = hs + s.u16(hs + 2 * k);
        Sprite sp;
        sp.w = s.u16(q);
        sp.h = s.u8(q + 2);
        Span px = s.sub(q + 4, size_t(sp.w) * sp.h);
        sp.pixels.assign(px.p, px.p + px.n);
        sprites_.push_back(std::move(sp));
    }
}

std::vector<SpriteBank> SpriteBank::loadCollection(const Bytes& data) {
    Span s(data);
    std::vector<SpriteBank> banks;
    unsigned n = s.u16(0);
    for (unsigned k = 0; k < n; k++) banks.emplace_back(s.sub(s.u32(2 + 8 * k), s.u32(6 + 8 * k)));
    return banks;
}

}  // namespace dl
