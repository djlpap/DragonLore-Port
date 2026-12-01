// Little-endian helpers and the 6-bit VGA palette type shared by all formats.
#pragma once
#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace dl {

using Bytes = std::vector<uint8_t>;

inline uint16_t rd16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
inline uint32_t rd32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

struct FormatError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Bounds-checked view over a byte buffer.
struct Span {
    const uint8_t* p = nullptr;
    size_t n = 0;
    Span() = default;
    Span(const uint8_t* d, size_t len) : p(d), n(len) {}
    Span(const Bytes& b) : p(b.data()), n(b.size()) {}
    uint8_t u8(size_t o) const { need(o, 1); return p[o]; }
    uint16_t u16(size_t o) const { need(o, 2); return rd16(p + o); }
    uint32_t u32(size_t o) const { need(o, 4); return rd32(p + o); }
    Span sub(size_t o, size_t len) const { need(o, len); return Span(p + o, len); }
    Span from(size_t o) const { need(o, 0); return Span(p + o, n - o); }
    void need(size_t o, size_t len) const {
        if (o > n || len > n - o) throw FormatError("read past end of data");
    }
};

// 256-entry palette in 8-bit RGB, with a mask of which entries a file defined.
struct Palette {
    std::array<uint8_t, 768> rgb{};
    std::array<bool, 256> set{};
    void put(int index, uint8_t r6, uint8_t g6, uint8_t b6) {
        index &= 0xFF;
        rgb[index * 3 + 0] = uint8_t(r6 << 2 | r6 >> 4);
        rgb[index * 3 + 1] = uint8_t(g6 << 2 | g6 >> 4);
        rgb[index * 3 + 2] = uint8_t(b6 << 2 | b6 >> 4);
        set[index] = true;
    }
    // Copy only the entries `other` defines.
    void merge(const Palette& other) {
        for (int i = 0; i < 256; i++)
            if (other.set[i]) {
                for (int c = 0; c < 3; c++) rgb[i * 3 + c] = other.rgb[i * 3 + c];
                set[i] = true;
            }
    }
};

// Palette block: (u8 first, u8 count[0=256], count*RGB) ... until FF FF, then an
// optional FF pad byte to reach an even offset. Returns the offset after it.
size_t readPaletteBlock(Span s, size_t p, Palette& pal);

}  // namespace dl
