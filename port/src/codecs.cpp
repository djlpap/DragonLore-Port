#include "codecs.h"

namespace dl {

bool hsqHeaderOk(Span s, size_t o) {
    if (o > s.n || s.n - o < 6) return false;
    unsigned sum = 0;
    for (int i = 0; i < 6; i++) sum += s.p[o + i];
    return (sum & 0xFF) == 0xAB;
}

static void copyBack(Bytes& out, long dist, int n, bool zeroWindow) {
    // dist is negative: copy byte-by-byte so overlapping runs repeat.
    long src = long(out.size()) + dist;
    if (src < 0 && !zeroWindow) throw FormatError("back-reference before start of output");
    for (int i = 0; i < n; i++) out.push_back(src + i < 0 ? 0 : out[size_t(src + i)]);
}

Bytes unhsq(Span s, size_t o) {
    size_t outSize = s.u8(o) | s.u8(o + 1) << 8 | s.u8(o + 2) << 16;
    size_t p = o + 6;
    Bytes out;
    out.reserve(outSize);
    uint32_t q = 1;  // bit queue, LSB-first, with a sentinel bit
    auto bit = [&]() -> int {
        if (q == 1) { q = s.u16(p) | 0x10000u; p += 2; }
        int r = q & 1;
        q >>= 1;
        return r;
    };
    for (;;) {
        if (bit()) { out.push_back(s.u8(p++)); continue; }
        int n;
        long off;
        if (bit()) {
            unsigned w = s.u16(p); p += 2;
            n = w & 7;
            off = long(w >> 3) - 8192;
            if (n == 0) {
                n = s.u8(p++);
                if (n == 0) break;
            }
            n += 2;
        } else {
            int hi = bit();
            int lo = bit();
            n = (hi << 1 | lo) + 2;
            off = long(s.u8(p++)) - 256;
        }
        // Some data refers to bytes before the start of the output: the
        // encoder's window was zero-filled (checked against TALES.EXE).
        copyBack(out, off, n, true);
    }
    // The engine ignores the header size (0x24c1d stops at the end code): a few blobs
    // decode to more than it says (callers only use width*height bytes), and at least one
    // view (FEG1 115) to less, leaving the rest of the engine's buffer as it was.
    (void)outSize;
    return out;
}

Bytes unpackRleLz(Span s, size_t o) {
    size_t outSize = s.u16(o), litSize = s.u16(o + 2);
    unsigned flags = s.u8(o + 4);
    size_t p = o + 6;
    Bytes out;
    if (!(flags & 4)) {
        s.need(p, 4);
        out.insert(out.end(), s.p + p, s.p + p + 4);
        p += 4;
    }
    size_t end = out.size() + outSize;
    out.reserve(end + 64);

    // Stage 1 (0x24ee8): literal stream. Back-references alternate between two
    // forms that share one "nibble byte"; K is patched into the code at runtime.
    const unsigned K = (flags & 0x40) ? 0x80 : 0;
    Bytes lit;
    lit.reserve(litSize);
    unsigned dl = 0;
    bool second = false;
    while (lit.size() < litSize) {
        unsigned c = s.u8(p);
        if (c < 0x80) {
            lit.push_back(uint8_t(c == 0 ? 0 : (c + K) & 0xFF));
            p++;
            continue;
        }
        unsigned off;
        int n;
        if (!second) {
            dl = s.u8(p + 1);
            off = ((c << 1) & 0xFF) + ((dl >> 4) & 1);
            n = int(dl >> 5) + 2;
            p += 2;
        } else {
            off = ((c << 1) & 0xFF) + (dl & 1);
            n = int((dl & 0xF) >> 1) + 2;
            p += 1;
        }
        second = !second;
        copyBack(lit, -long(off) - 1, n, false);
    }

    // Stage 2: MSB-first control bits from 16-bit words (sentinel refill),
    // sharing the byte pointer with inline count bytes.
    uint32_t q = 0x8000;
    auto bit = [&]() -> int {
        q = (q << 1) & 0x1FFFF;
        if ((q & 0xFFFF) == 0) {
            q = (uint32_t(s.u16(p)) << 1) | 1;
            p += 2;
        }
        int r = int(q >> 16);
        q &= 0xFFFF;
        return r;
    };
    size_t li = 0;
    unsigned pend = 0;
    auto nextLit = [&]() -> uint8_t { return li < lit.size() ? lit[li++] : (li++, 0); };
    auto run = [&](uint8_t v, size_t n) { out.insert(out.end(), n, v); };
    auto longRun = [&](uint8_t v) {
        size_t n;
        if (pend > 4) { n = pend; pend = 0; }
        else if (pend == 4) { n = s.u8(p) + 0x14u; p += 1; pend = 0; }
        else {
            unsigned c = s.u8(p);
            if (c >> 4) { n = (c >> 4) + 4; p += 1; }
            else { n = s.u8(p + 1) + 0x14u; p += 2; }
            pend = (c & 0xF) + 4;
        }
        run(v, n);
    };
    const bool variantB = flags & 0x80;
    for (;;) {
        if (out.size() > end + 0x10000) throw FormatError("RLE/LZ: runaway output");
        if (!bit()) {
            if (li >= lit.size()) throw FormatError("RLE/LZ: literals exhausted");
            out.push_back(lit[li++]);
            continue;
        }
        uint8_t v = nextLit();
        if (!variantB) {
            if (!bit()) { run(v, 2); continue; }
            if (!bit()) { run(v, 3); continue; }
            if (!bit()) { run(v, 4); continue; }
            if (out.size() >= end) break;
            longRun(v);
        } else {
            if (!bit()) { longRun(v); continue; }
            if (!bit()) { run(v, 2); continue; }
            if (!bit()) { run(v, 3); continue; }
            if (out.size() >= end) break;
            run(v, 4);
        }
    }
    return out;
}

Bytes decodePacked(Span s, size_t o) { return hsqHeaderOk(s, o) ? unhsq(s, o) : unpackRleLz(s, o); }

void unhlz(Span s, size_t p, Bytes& out) {
    uint32_t q = 0;
    int nbits = 0;
    auto bit = [&]() -> int {
        if (nbits == 0) { q = s.u32(p); p += 4; nbits = 32; }
        nbits--;
        return int(q >> nbits) & 1;
    };
    for (;;) {
        if (bit()) { out.push_back(s.u8(p++)); continue; }
        int n;
        long off;
        if (bit()) {
            unsigned w = s.u16(p); p += 2;
            n = w & 7;
            off = long(w >> 3) - 0x2000;
            if (n == 0) {
                n = s.u8(p++);
                if (n == 0) return;
            }
        } else {
            int hi = bit();
            int lo = bit();
            n = hi << 1 | lo;
            off = long(s.u8(p++)) - 256;
        }
        copyBack(out, off, n + 2, false);
    }
}

}  // namespace dl
