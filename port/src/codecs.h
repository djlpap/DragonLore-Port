// Cryo decompressors used by Dragon Lore (verified against TALES.EXE, see FORMATS.md).
#pragma once
#include "bytes.h"

namespace dl {

// True if the 6 bytes at s[o] are an HSQ header (byte sum & 0xFF == 0xAB).
bool hsqHeaderOk(Span s, size_t o);

// HSQ (TALES.EXE 0x24c1d). s[o] = 6-byte header, then the LZ stream.
Bytes unhsq(Span s, size_t o);

// Two-stage RLE/LZ codec (0x24cd8), used when the HSQ checksum fails.
// Output includes the 4-byte x,y prefix unless header flags & 4.
Bytes unpackRleLz(Span s, size_t o);

// Picks HSQ or RLE/LZ by the header checksum, as the engine does (0x24bfb).
Bytes decodePacked(Span s, size_t o);

// HNM4 'IZ' keyframe LZ (0x21df1): like HSQ, but control bits are read
// MSB-first from 32-bit words. Appends to `out` until the end code.
void unhlz(Span s, size_t p, Bytes& out);

}  // namespace dl
