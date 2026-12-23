#include "kfg.h"
#include "codecs.h"
#include <algorithm>
#include <cstring>

namespace dl {

namespace {
// Four views on the released (second) version's disks have 16 bytes scrambled:
// four 4-byte words shuffled, leaving a stripe of garbage in the picture. The
// first version's .KF files hold the same views intact. Each entry names the
// node, its view block's size, the offset within the view data, the damaged
// bytes and the correct ones; a view is repaired only when all of these match,
// so any other copy of the files is left alone.
struct ViewFix {
    unsigned node;
    uint32_t size, at;
    uint8_t bad[16], good[16];
};
const ViewFix kViewFixes[] = {
    {113, 50652, 1879,  // FAA2.KFG view 113
     {0x12,0x40,0x5a,0x98,0x12,0x40,0x5a,0x98,0x08,0xe2,0xd3,0xe7,0xc1,0x43,0xce,0xe7},
     {0x08,0xe2,0xd3,0xe7,0xc1,0x43,0xce,0xe7,0x07,0xd8,0xcf,0xcf,0xc9,0xac,0xcf,0xbd}},
    {114, 48777, 4608,  // FEG1.KFG view 114
     {0xaf,0xf9,0xd7,0xf7,0x33,0x05,0x55,0xed,0xf6,0x2d,0x01,0xe2,0x60,0xf7,0xff,0x00},
     {0x33,0x05,0x55,0xed,0xaf,0xf9,0xd7,0xf7,0x60,0xf7,0xff,0x00,0xf6,0x2d,0x01,0xe2}},
    {8, 43156, 14172,  // FEG1.KFG view 8
     {0x03,0xff,0xff,0x38,0x11,0x55,0xf9,0xff,0x9c,0x03,0xdb,0x00,0xfd,0x14,0x39,0xf5},
     {0x11,0x55,0xf9,0xff,0x9c,0x03,0xdb,0x00,0xfd,0x14,0x39,0xf5,0x54,0x09,0x14,0x23}},
    {53, 29332, 11127,  // MAGU.KFG view 53
     {0x03,0xff,0xff,0x78,0x6a,0xe3,0x2a,0x98,0xb3,0xec,0x79,0xe2,0xfd,0xf6,0xe8,0x79},
     {0x6a,0xe3,0x2a,0x98,0xb3,0xec,0x79,0xe2,0xfd,0xf6,0xe8,0x79,0xdc,0xee,0x54,0x5d}},
};

uint32_t rd32(const Bytes& d, size_t p) {
    return uint32_t(d[p]) | uint32_t(d[p + 1]) << 8 | uint32_t(d[p + 2]) << 16 | uint32_t(d[p + 3]) << 24;
}

void repairViews(Bytes& d) {
    if (d.size() < 2) return;
    size_t hs = size_t(d[0]) | size_t(d[1]) << 8;
    for (const ViewFix& f : kViewFixes) {
        size_t ti = 2 + 4 * (4 + 4 * size_t(f.node - 1));  // node's view entry in the header table
        if (ti + 4 > hs || ti + 4 > d.size()) continue;
        size_t off = rd32(d, ti);
        if (off + 4 > d.size() || rd32(d, off) != f.size) continue;
        size_t p = off + 4 + f.at;
        if (p + 16 > d.size() || std::memcmp(&d[p], f.bad, 16) != 0) continue;
        std::memcpy(&d[p], f.good, 16);
    }
}
}  // namespace

Location::Location(Bytes data) : d_(std::move(data)) {
    repairViews(d_);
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
    // Navigation table: u16 n, n x u16 offset; entry = char name[13], u16 hotspot
    // count, s16 x, s16 z, s16 camera height, u8 facing, then 18-byte hotspots.
    Span g = globalBlock(1);
    if (g.n >= 2) {
        unsigned n = g.u16(0);
        for (unsigned i = 0; i < n; i++) {
            size_t p = g.u16(2 + 2 * i);
            NavNode nn;
            Span nm = g.sub(p, 13);
            nn.name.assign(reinterpret_cast<const char*>(nm.p), strnlen(reinterpret_cast<const char*>(nm.p), 13));
            unsigned hc = g.u16(p + 13);
            nn.x = int16_t(g.u16(p + 15));
            nn.z = int16_t(g.u16(p + 17));
            nn.height = int16_t(g.u16(p + 19));
            nn.facing = g.u8(p + 21);
            for (unsigned k = 0; k < hc; k++) {
                Span e = g.sub(p + 22 + 18 * k, 18);
                Hotspot hs;
                hs.x = e.u16(0); hs.y = e.u16(2); hs.w = e.u16(4); hs.h = e.u16(6);
                hs.cursor = e.u8(8);
                hs.target = e.u8(9);
                std::memcpy(hs.extra, e.p + 10, 8);
                nn.hotspots.push_back(hs);
            }
            nav_.push_back(std::move(nn));
        }
    }
}

const char* cursorName(int c) {
    static const char* names[] = {"look", "talk", "take", "forward", "turn right", "turn left",
                                  "use", "back", "default", "pull", "sword", "satchel"};
    return c >= 0 && c < kCursorCount ? names[c] : "?";
}

const char* cursorSpriteFile(int c) {
    static const char* files[] = {"SP\\VOIR.SPR", "SP\\PARLER.SPR", "SP\\PREND.SPR", "SP\\TDROIT.SPR",
                                  "SP\\GAUCHE.SPR", "SP\\GAUCHE.SPR", "SP\\USE.SPR", "SP\\BACK.SPR",
                                  "SP\\BASE.SPR", "SP\\TIRER.SPR", "SP\\EPEE.SPR", "SP\\SACOCHE.SPR"};
    return c >= 0 && c < kCursorCount ? files[c] : files[kDefault];
}

const char* hotspotKindName(Hotspot::Kind k) {
    static const char* names[] = {"video", "object", "obstacle", "door", "move", "unknown"};
    return names[k];
}

Span Location::globalBlock(int i) const {
    Span s(d_);
    uint32_t o = globals_[i];
    if (o == 0) return {};
    return s.sub(o + 4, s.u32(o));
}

Bytes Location::smoothingTable(size_t node, const std::string& name) const {
    // Node +4 (0x1c8b0): {u16 size, char name[4]} x 2, then the two tables.
    Span s(d_);
    if (node >= nodes_.size()) return {};
    size_t a = nodes_[node].actor;
    if (a == 0 || a + 12 > s.n) return {};
    auto same = [&](size_t o) {   // repz cmpsb, 3 bytes, then jcxz
        int c = 3;
        for (size_t i = 0; i < 3 && c; i++) {
            c--;
            char x = i < name.size() ? name[i] : 0;
            if (char(s.u8(o + i)) != x) break;
        }
        return c == 0;
    };
    size_t n1 = s.u16(a), n2 = s.u16(a + 6);
    if (n1 && same(a + 2)) return a + 12 + n1 <= s.n ? Bytes(s.p + a + 12, s.p + a + 12 + n1) : Bytes();
    if (n2 && same(a + 8)) return a + 12 + n1 + n2 <= s.n ? Bytes(s.p + a + 12 + n1, s.p + a + 12 + n1 + n2) : Bytes();
    return {};
}

View Location::view(size_t node) const {
    Span s(d_);
    uint32_t a = nodes_.at(node).view;
    Span buf = s.sub(a + 4, s.u32(a));
    View v;
    for (int i = 0; i < 160; i++) v.palette.put(96 + i, buf.u8(2 + 3 * i), buf.u8(3 + 3 * i), buf.u8(4 + 3 * i));
    v.background = decodePacked(buf, 482);
    v.decoded = std::min<size_t>(v.background.size(), 64000);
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
        size_t at = base + e.u16(0xC);
        o.pixels = decodePacked(buf, at);
        // HELE.KFG view 64 on the CD: an HSQ picture whose header is blank, so it
        // was taken for the other codec and left a black hole.
        if (o.pixels.size() < size_t(o.w) * o.h && !buf.u8(at) && !buf.u8(at + 1) && !buf.u8(at + 2))
            o.pixels = unhsq(buf, at);
        o.pixels.resize(size_t(o.w) * o.h);
        v.overlays.push_back(std::move(o));
    }
    std::stable_sort(v.overlays.begin(), v.overlays.end(),
                     [](const Overlay& l, const Overlay& r) { return l.depth < r.depth; });
    return v;
}

std::map<int, PlacedSprite> Location::objectSprites(size_t node) const {
    // u16 count, count x {u16 id, u32 file offset, u16 size}; data: u16 size,
    // u16 x, u8 y, u8 -, u16 w, u8 h, u8 -, w*h raw pixels.
    Span s(d_);
    size_t o = nodes_.at(node).list1;
    std::map<int, PlacedSprite> out;
    unsigned n = s.u16(o);
    for (unsigned i = 0; i < n; i++) {
        size_t e = o + 2 + 8 * size_t(i);
        size_t p = s.u32(e + 2);
        PlacedSprite sp;
        sp.x = s.u16(p + 2);
        sp.y = s.u8(p + 4);
        sp.w = s.u16(p + 6);
        sp.h = s.u8(p + 8);
        Span px = s.sub(p + 10, size_t(sp.w) * sp.h);
        sp.pixels.assign(px.p, px.p + px.n);
        out[s.u16(e)] = std::move(sp);
    }
    return out;
}

std::map<int, std::vector<PlacedSprite>> Location::obstacleSprites(size_t node) const {
    // u16 count, count x {u16 id, u32 file offset, u16 size}; data: u16 frames,
    // frames x {u16 offset, u16 ?}; frame: u16 size, u16 x, u8 y, u8 -, u16 w,
    // u8 h, u8 -, packed image.
    Span s(d_);
    size_t o = nodes_.at(node).list2;
    std::map<int, std::vector<PlacedSprite>> out;
    unsigned n = s.u16(o);
    for (unsigned i = 0; i < n; i++) {
        size_t e = o + 2 + 8 * size_t(i);
        size_t b = s.u32(e + 2);
        std::vector<PlacedSprite> frames;
        unsigned fc = s.u16(b);
        for (unsigned f = 0; f < fc; f++) {
            size_t p = b + s.u16(b + 2 + 4 * size_t(f));
            PlacedSprite sp;
            sp.w = s.u16(p + 6);
            sp.h = s.u8(p + 8);
            if (sp.w && sp.h) {
                sp.x = s.u16(p + 2);
                sp.y = s.u8(p + 4);
                sp.pixels = decodePacked(s, p + 10);
                if (sp.pixels.size() < size_t(sp.w) * sp.h) throw FormatError("obstacle frame too small");
                sp.pixels.resize(size_t(sp.w) * sp.h);
            } else {
                sp.w = sp.h = 0;
            }
            frames.push_back(std::move(sp));
        }
        out[s.u16(e)] = std::move(frames);
    }
    return out;
}

void View::draw(Bytes& scr, const PlacedSprite& o) {
    for (int r = 0; r < o.h; r++) {
        int y = o.y + r;
        if (y < 0 || y >= 200) continue;
        for (int c = 0; c < o.w; c++) {
            int x = o.x + c;
            uint8_t px = o.pixels[size_t(r) * o.w + c];
            if (px && x >= 0 && x < 320) scr[size_t(y) * 320 + x] = px;
        }
    }
}

void View::drawOverlay(Bytes& scr, const Overlay& o) {
    for (int r = 0; r < o.h; r++) {
        int y = o.y + r;
        if (y < 0 || y >= 200) continue;
        for (int c = 0; c < o.w; c++) {
            int x = o.x + c;
            uint8_t px = o.pixels[size_t(r) * o.w + c];
            if (px && x >= 0 && x < 320) scr[size_t(y) * 320 + x] = px;
        }
    }
}

Bytes View::composite() const {
    Bytes scr = background;
    for (auto& o : overlays) drawOverlay(scr, o);
    return scr;
}

}  // namespace dl
