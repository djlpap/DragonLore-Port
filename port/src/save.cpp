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

static void put16(Bytes& b, unsigned v) { b.push_back(uint8_t(v)); b.push_back(uint8_t(v >> 8)); }

static void putPerLocation(Bytes& b, const StateTable& t, size_t rec) {
    put16(b, unsigned(t.size()));
    for (auto& recs : t) {
        size_t k = recs.size();
        put16(b, unsigned(k));
        for (size_t j = 0; j < k; j++) put16(b, unsigned(2 + 2 * k + rec * j));
        for (auto& r : recs) {
            Bytes x = r;
            x.resize(rec, 0);
            b.insert(b.end(), x.begin(), x.end());
        }
    }
}

Bytes SaveGame::serialize() const {
    Bytes b(4, 0);
    auto raw = [&](const Bytes& x, size_t n) {
        Bytes y = x;
        y.resize(n, 0);
        b.insert(b.end(), y.begin(), y.end());
    };
    raw(inventory, 20);
    raw(vars, 144);
    put16(b, unsigned(objects.size()));
    for (auto& o : objects) raw(o, 11);
    for (auto& d : objectDetails) raw(d, 41);
    putPerLocation(b, blocks, 5);
    putPerLocation(b, videos, 3);
    putPerLocation(b, doors, 6);
    b.insert(b.end(), mon.begin(), mon.end());
    b.insert(b.end(), arm.begin(), arm.end());
    raw(man, 80);
    b.insert(b.end(), inv.begin(), inv.end());
    put16(b, unsigned(globals.size()));
    for (uint16_t g : globals) put16(b, g);
    put16(b, unsigned(locationLists.size()));
    for (auto& l : locationLists) {
        put16(b, unsigned(l.size()));
        for (auto& e : l) raw(e, 16);
    }
    uint32_t n = uint32_t(b.size());
    for (int i = 0; i < 4; i++) b[size_t(i)] = uint8_t(n >> (8 * i));
    return b;
}

SaveGame SaveGame::newGame(const Resources& res) {
    SaveGame g;
    g.inventory.assign(20, 0);
    g.vars.assign(144, 0);
    auto file = [&](const char* name) { auto d = res.tryLoad(name); return d ? *d : Bytes(); };
    Bytes obj = file("VARIABLE.OBJ");
    if (obj.size() >= 2) {
        Span s(obj);
        unsigned n = s.u16(0);
        for (unsigned i = 0; i < n; i++) { Span r = s.sub(2 + 11 * size_t(i), 11); g.objects.emplace_back(r.p, r.p + r.n); }
        for (unsigned i = 0; i < n; i++) {
            Span r = s.sub(2 + 11 * size_t(n) + 41 * size_t(i), 41);
            g.objectDetails.emplace_back(r.p, r.p + r.n);
        }
    }
    if (Bytes b = file("VARIABLE.BLK"); !b.empty()) g.blocks = readStateTable(b, 5);
    if (Bytes b = file("VARIABLE.VID"); !b.empty()) g.videos = readStateTable(b, 3);
    if (Bytes b = file("VARIABLE.POR"); !b.empty()) g.doors = readStateTable(b, 6);
    Bytes mon = file("VARIABLE.MON");   // 45-byte records, 131 in memory and in saves
    if (mon.size() >= 2) {
        Span s(mon);
        unsigned L = s.u16(0);
        put16(g.mon, L);
        for (unsigned i = 0; i < L; i++) {
            Span r = s.sub(2 + 45 * size_t(i), 45);
            g.mon.insert(g.mon.end(), r.p, r.p + r.n);
            g.mon.resize(g.mon.size() + 86, 0);
        }
    }
    g.arm = file("VARIABLE.ARM");
    g.man = file("VARIABLE.MAN");
    g.man.resize(80, 0);   // the save keeps the first 80 bytes
    g.inv = file("VARIABLE.INV");
    g.globals.assign(42, 0);
    g.locationLists.assign(124, {});
    return g;
}

}  // namespace dl
