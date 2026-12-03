#include "sound.h"
#include <cstring>

namespace dl {

Pcm decodeVoc(Span s) {
    if (s.n < 26 || std::memcmp(s.p, "Creative Voice File\x1a", 20) != 0) throw FormatError("not a VOC file");
    size_t p = s.u16(20);
    Pcm out;
    int pendingRate = 0;
    while (p < s.n) {
        unsigned type = s.u8(p);
        if (type == 0) break;
        size_t len = s.u8(p + 1) | s.u8(p + 2) << 8 | s.u8(p + 3) << 16;
        size_t body = p + 4;
        s.need(body, len);
        if (type == 1) {
            unsigned div = s.u8(body), codec = s.u8(body + 1);
            if (codec != 0) throw FormatError("compressed VOC data is not supported");
            out.rate = pendingRate ? pendingRate : int(1000000 / (256 - div));
            out.samples.insert(out.samples.end(), s.p + body + 2, s.p + body + len);
        } else if (type == 2) {
            out.samples.insert(out.samples.end(), s.p + body, s.p + body + len);
        } else if (type == 8) {
            unsigned tc = s.u16(body);
            pendingRate = int(256000000L / (65536L - tc));
            if (s.u8(body + 3)) pendingRate /= 2;  // stereo flag
        } else if (type == 9) {
            out.rate = int(s.u32(body));
            if (s.u8(body + 4) != 8 || s.u8(body + 5) != 1 || s.u16(body + 6) != 0)
                throw FormatError("unsupported VOC block 9 format");
            out.samples.insert(out.samples.end(), s.p + body + 12, s.p + body + len);
        }
        p = body + len;
    }
    return out;
}

std::vector<Bytes> readSoundBank(Span s) {
    std::vector<Bytes> r;
    unsigned n = s.u16(0);
    for (unsigned k = 0; k < n; k++) {
        Span e = s.sub(s.u32(2 + 8 * k), s.u32(6 + 8 * k));
        r.emplace_back(e.p, e.p + e.n);
    }
    return r;
}

CueTrack readCueTrack(Span s) {
    CueTrack t;
    size_t p = 0;
    if (s.n >= 4 && std::memcmp(s.p, "FAB", 3) == 0) {
        t.version = s.u8(3) - '0';
        p = 4;
    }
    t.frames = s.u32(p);
    t.rate = s.u16(p + 4);
    p += 6;
    if (t.version) {
        for (int k = 0; k < 4; k++) t.modes[k] = s.u8(p + size_t(k));
        p += 4;
        if (t.version != 1) p += 4;
        if (t.version == 3) p += 4;
    }
    for (int i = 0; i < 48; i++) {
        size_t e = p;
        while (s.u8(e) != 0) e++;
        t.names.emplace_back(reinterpret_cast<const char*>(s.p + p), e - p);
        p = e + 1;
    }
    for (auto& track : t.tracks) {
        uint32_t n = s.u32(p);
        p += 4;
        for (uint32_t k = 0; k < n; k++, p += 4) track.push_back(Cue{s.u16(p), s.u8(p + 2), s.u8(p + 3)});
    }
    return t;
}

LipSync readLipSync(Span s) {
    LipSync l;
    l.fps = s.u32(0);
    uint32_t n = s.u32(4);
    for (uint32_t k = 0; k < n; k++) l.frames.emplace_back(s.u8(8 + 4 * k), s.u8(9 + 4 * k));
    return l;
}

}  // namespace dl
