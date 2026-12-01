#include "save.h"

namespace dl {

static Bytes take(Span s, size_t& p, size_t n) {
    Span r = s.sub(p, n);
    p += n;
    return Bytes(r.p, r.p + r.n);
}

static StateTable perLocation(Span s, size_t& p, size_t rec) {
    StateTable t;
    unsigned L = s.u16(p);
    p += 2;
    for (unsigned i = 0; i < L; i++) {
        unsigned k = s.u16(p);
        p += 2 + 2 * size_t(k);
        std::vector<Bytes> recs;
        for (unsigned j = 0; j < k; j++) recs.push_back(take(s, p, rec));
        t.push_back(std::move(recs));
    }
    return t;
}

SaveGame SaveGame::parse(Span s) {
    if (s.u32(0) != s.n) throw FormatError("save: size field does not match the file size");
    SaveGame g;
    size_t p = 4;
    g.inventory = take(s, p, 20);
    g.vars = take(s, p, 144);
    unsigned n = s.u16(p);
    p += 2;
    for (unsigned i = 0; i < n; i++) g.objects.push_back(take(s, p, 11));
    for (unsigned i = 0; i < n; i++) g.objectDetails.push_back(take(s, p, 41));
    g.blocks = perLocation(s, p, 5);
    g.videos = perLocation(s, p, 3);
    g.doors = perLocation(s, p, 6);
    unsigned L = s.u16(p);
    g.mon = take(s, p, 2 + 131 * size_t(L));
    n = s.u16(p);
    g.arm = take(s, p, 2 + 8 * size_t(n));
    g.man = take(s, p, 80);
    L = s.u16(p);
    g.inv = take(s, p, 2 + 2 * size_t(L));
    n = s.u16(p);
    p += 2;
    for (unsigned i = 0; i < n; i++, p += 2) g.globals.push_back(s.u16(p));
    L = s.u16(p);
    p += 2;
    for (unsigned i = 0; i < L; i++) {
        unsigned m = s.u16(p);
        p += 2;
        std::vector<Bytes> entries;
        for (unsigned j = 0; j < m; j++) entries.push_back(take(s, p, 16));
        g.locationLists.push_back(std::move(entries));
    }
    if (p != s.n) throw FormatError("save: sections do not add up to the file size");
    return g;
}

}  // namespace dl
