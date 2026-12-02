#include "hnm.h"
#include "codecs.h"
#include <cstring>

namespace dl {

// ---------------------------------------------------------------- old HNM
Hnm::Hnm(Bytes data) : d_(std::move(data)) {
    Span s(d_);
    headerSize_ = s.u16(0);
    size_t p = readPaletteBlock(s, 2, palette_);
    for (; p + 4 <= headerSize_; p += 4) {
        uint32_t o = s.u32(p);
        if (headerSize_ + o + 6 <= d_.size()) offsets_.push_back(o);  // last entry = end marker
    }
}

Image Hnm::frame(size_t i) const {
    Span s(d_);
    size_t o = headerSize_ + offsets_.at(i);
    Span f = s.sub(o, s.u16(o));
    unsigned wf = f.u16(2);
    Image img;
    img.w = wf & 0x1FF;
    img.h = f.u8(4);
    img.fullScreen = wf & 0x400;
    img.opaque = f.u8(5) == 0xFE;
    if (img.w == 0 || img.h == 0) { img.w = img.h = 0; return img; }
    Bytes u = decodePacked(f, 6);
    size_t n = size_t(img.w) * img.h;
    if (!img.fullScreen && u.size() >= n + 4) {
        img.x = rd16(&u[0]);
        img.y = rd16(&u[2]);
        img.pixels.assign(u.begin() + 4, u.begin() + 4 + long(n));
    } else if (u.size() >= n) {
        img.pixels.assign(u.begin(), u.begin() + long(n));
    } else {
        throw FormatError("HNM frame smaller than its size");
    }
    return img;
}

// ---------------------------------------------------------------- HNM4
Hnm4::Hnm4(Bytes data) : d_(std::move(data)) {
    if (!detect(d_)) throw FormatError("not an HNM4 file");
    Span s(d_);
    w_ = s.u16(8);
    h_ = s.u16(10);
    nframes_ = s.u32(16);
    if (w_ <= 0 || h_ <= 0 || w_ > 1024 || h_ > 1024 || (h_ & 1)) throw FormatError("bad HNM4 size");
    rewind();
}

void Hnm4::rewind() {
    pos_ = 64;
    frame_ = 0;
    buf_[0].assign(size_t(w_) * h_, 0);
    buf_[1].assign(size_t(w_) * h_, 0);
    image_.assign(size_t(w_) * h_, 0);
    palette_ = Palette();
    linear_ = false;
}

bool Hnm4::next() {
    Span s(d_);
    if (pos_ + 4 > d_.size()) return false;
    size_t fsize = s.u32(pos_) & 0xFFFFFF;
    if (fsize < 4 || pos_ + fsize > d_.size()) return false;
    frame_++;
    Bytes& cur = buf_[frame_ & 1];
    Bytes& prev = buf_[(frame_ + 1) & 1];
    size_t q = pos_ + 4, end = pos_ + fsize;
    while (q + 8 <= end) {
        size_t cs = s.u32(q) & 0xFFFFFF;
        char tag[2] = {char(s.u8(q + 4)), char(s.u8(q + 5))};
        unsigned flags = s.u16(q + 6);
        size_t body = q + 8;
        if (tag[0] == 'P' && tag[1] == 'L') {
            readPaletteBlock(s, body, palette_);
        } else if (tag[0] == 'I' && tag[1] == 'Z') {
            Bytes out;
            out.reserve(cur.size());
            unhlz(s, body + 4, out);
            std::memcpy(cur.data(), out.data(), std::min(out.size(), cur.size()));
            prev = cur;
            linear_ = flags & 1;
        } else if (tag[0] == 'I' && tag[1] == 'U') {
            linear_ = flags & 1;
            if (linear_) decodeIULines(body, cur, prev);
            else decodeIU(body, cur, prev);
        } else if (tag[0] == 'I' && tag[1] == 'B') {
            // Raw image, converted to the row-pair layout (0x2199b).
            size_t r = body;
            for (int y = 0; y + 1 < h_ && r + 2 * size_t(w_) <= end; y += 2, r += 2 * size_t(w_))
                for (int x = 0; x < w_; x++) {
                    cur[size_t(y) * w_ + 2 * x] = s.u8(r + x);
                    cur[size_t(y) * w_ + 2 * x + 1] = s.u8(r + w_ + x);
                }
            linear_ = false;
        }
        if (cs < 8) break;
        q += cs;
    }
    pos_ = end;

    if (linear_) {
        image_ = cur;
    } else {
        // De-interleave: buf[2x] = row y, buf[2x+1] = row y+1.
        for (int y = 0; y < h_; y += 2) {
            const uint8_t* row = &cur[size_t(y) * w_];
            uint8_t* a = &image_[size_t(y) * w_];
            uint8_t* b = a + w_;
            for (int x = 0; x < w_; x++) { a[x] = row[2 * x]; b[x] = row[2 * x + 1]; }
        }
    }
    return true;
}

// IU, chunk flags bit 0 clear (0x21a8c). Works on the row-pair layout.
void Hnm4::decodeIU(size_t p, Bytes& cur, const Bytes& prev) {
    Span s(d_);
    const long n = long(cur.size());
    const long D = -2L * w_;
    long pos = 0;
    // The game does not check these: a reference or write past the buffer reads or writes the
    // memory next to it (INTRO.HNM does this around frame 638). Here such reads give 0 and such
    // writes are dropped, so the video plays on; outOfRange_ counts them.
    auto at = [&](const Bytes& b, long i) -> uint8_t {
        if (i < 0 || i >= n) { outOfRange_++; return 0; }
        return b[size_t(i)];
    };
    auto put = [&](uint8_t top, uint8_t bot) {
        if (pos < 0 || pos + 1 >= n) outOfRange_++;
        else {
            cur[size_t(pos)] = top;
            cur[size_t(pos) + 1] = bot;
        }
        pos += 2;
    };
    for (;;) {
        uint32_t cmd = s.u8(p) | s.u8(p + 1) << 8 | s.u8(p + 2) << 16;
        unsigned cnt = cmd & 0x1F;
        if (cnt) {
            unsigned op = (cmd >> 5) & 0xF;
            long off = (cmd >> 9) & 0x7FFF;
            p += 3;
            const Bytes& src = (op & 1) ? prev : cur;
            long sp = pos + 2 * off - 0x8000;
            for (unsigned i = 0; i < cnt; i++) {
                uint8_t top, bot;
                if (op & 2) { top = at(src, sp + D + 1); bot = at(src, sp); }
                else { top = at(src, sp); bot = at(src, sp + 1); }
                if (op & 8) std::swap(top, bot);
                put(top, bot);
                sp += (op & 4) ? -2 : 2;
            }
            continue;
        }
        unsigned a = s.u8(p);
        if (a < 0x20) { put(s.u8(p + 1), s.u8(p + 2)); p += 3; }
        else if (a == 0x20) { pos += 2L * s.u8(p + 1); p += 2; }
        else if (a < 0x60) { pos += 2L * s.u16(p + 1); p += 3; }
        else if (a == 0x60) {
            unsigned k = s.u8(p + 1);
            uint8_t v = s.u8(p + 2);
            for (unsigned i = 0; i < k; i++) put(v, v);
            p += 3;
        } else {
            return;
        }
    }
}

// IU, chunk flags bit 0 set (0x21d32). Linear layout, 2-row strips. Not yet
// seen in a real file, so treat as unverified.
void Hnm4::decodeIULines(size_t p, Bytes& cur, const Bytes& prev) {
    Span s(d_);
    const long n = long(cur.size()), w = w_;
    long pos = 0;
    for (;;) {
        unsigned a = s.u8(p++);
        unsigned cnt = a & 0x3F;
        if (cnt == 0) {
            if (a == 0x40) {
                if (pos < 0 || pos + w >= n) throw FormatError("HNM4 IU2: write out of range");
                cur[size_t(pos)] = s.u8(p);
                cur[size_t(pos + w)] = s.u8(p + 1);
                pos++;
                p += 2;
            } else if (a < 0x40) {
                pos += s.u8(p++);
            } else {
                pos += w;
                if (a != 0x80) return;
            }
            continue;
        }
        long off = s.u16(p);
        p += 2;
        if (a & 0x80) off -= 0x10000;
        const Bytes& src = (a & 0x40) ? prev : cur;
        long sp = pos + off;
        for (unsigned i = 0; i < cnt; i++, sp++, pos++) {
            if (sp < 0 || sp + w >= n || pos < 0 || pos + w >= n) throw FormatError("HNM4 IU2: out of range");
            cur[size_t(pos + w)] = src[size_t(sp + w)];
            cur[size_t(pos)] = src[size_t(sp)];
        }
    }
}

}  // namespace dl
