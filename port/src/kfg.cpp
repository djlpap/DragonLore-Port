#include "kfg.h"
#include "codecs.h"
#include <algorithm>

namespace dl {

Location::Location(Bytes data) : d_(std::move(data)) {
    Span s(d_);
    size_t hs = s.u16(0);
    std::vector<uint32_t> t;
    for (size_t p = 2; p + 4 <= hs; p += 4) t.push_back(s.u32(p));
    if (t.size() < 4) throw FormatError("KFG header too short");
    for (int i = 0; i < 4; i++) globals_[i] = t[size_t(i)];
    for (size_t k = 4; k + 3 < t.size(); k += 4) {
        if (t[k] == 0 || t[k] >= t[0]) break;
        nodes_.push_back(Node{t[k], t[k + 1], t[k + 2], t[k + 3]});
    }
}

Span Location::globalBlock(int i) const {
    Span s(d_);
    uint32_t o = globals_[i];
    if (o == 0) return {};
    return s.sub(o + 4, s.u32(o));
}

View Location::view(size_t node) const {
    Span s(d_);
    uint32_t a = nodes_.at(node).view;
    Span buf = s.sub(a + 4, s.u32(a));
    View v;
    for (int i = 0; i < 160; i++) v.palette.put(96 + i, buf.u8(2 + 3 * i), buf.u8(3 + 3 * i), buf.u8(4 + 3 * i));
    v.background = decodePacked(buf, 482);
    v.background.resize(64000);
    size_t tab = buf.u16(0);
    size_t base = tab + buf.u16(tab);
    unsigned n = buf.u16(tab + 2);
    for (unsigned k = 0; k < n; k++) {
        Span e = buf.sub(tab + 4 + 16 * k, 16);
        Overlay o;
        o.x = e.u16(0);
        o.y = e.u8(2);
        o.w = e.u16(4);
        o.h = e.u8(6);
        o.depth = e.u16(8);
        o.pixels = decodePacked(buf, base + e.u16(0xC));
        o.pixels.resize(size_t(o.w) * o.h);
        v.overlays.push_back(std::move(o));
    }
    std::stable_sort(v.overlays.begin(), v.overlays.end(),
                     [](const Overlay& l, const Overlay& r) { return l.depth < r.depth; });
    return v;
}

Bytes View::composite() const {
    Bytes scr = background;
    for (auto& o : overlays)
        for (int r = 0; r < o.h; r++) {
            int y = o.y + r;
            if (y < 0 || y >= 200) continue;
            for (int c = 0; c < o.w; c++) {
                int x = o.x + c;
                uint8_t px = o.pixels[size_t(r) * o.w + c];
                if (px && x >= 0 && x < 320) scr[size_t(y) * 320 + x] = px;
            }
        }
    return scr;
}

}  // namespace dl
