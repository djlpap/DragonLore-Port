// Sprite banks (SP\*.SPR, MN\*.SPR, FONT.SPR, entries of CURSOR.BIN).
#pragma once
#include "bytes.h"

namespace dl {

struct Sprite {
    int w = 0, h = 0;
    Bytes pixels;  // 0 = transparent
};

class SpriteBank {
public:
    explicit SpriteBank(Span data);
    size_t size() const { return sprites_.size(); }
    const Sprite& operator[](size_t i) const { return sprites_.at(i); }
    const Palette& palette() const { return palette_; }

    // CURSOR.BIN: u16 n, n x (u32 offset, u32 size), each a complete bank.
    static std::vector<SpriteBank> loadCollection(const Bytes& data);

private:
    Palette palette_;
    std::vector<Sprite> sprites_;
};

}  // namespace dl
