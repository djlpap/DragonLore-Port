// Audio formats: Creative VOC (also .MUS), SND banks, GLD cue tracks, PLS lip-sync.
#pragma once
#include "bytes.h"

namespace dl {

struct Pcm {
    int rate = 0;
    Bytes samples;  // unsigned 8-bit mono
};

// Creative Voice File: block 1 (sound data), 2 (continuation), 8 (extended) and
// 9 (new format, 8-bit PCM only). Throws on compressed data.
Pcm decodeVoc(Span s);

// SD\*.SND: u16 n, n x (u32 offset, u32 size), each a VOC file.
std::vector<Bytes> readSoundBank(Span s);

// A4\*.GLD: sound cues for the HNM4 animation with the same name.
struct Cue { uint16_t frame; uint8_t sound; uint8_t volume; };  // sound is 1-based
struct CueTrack {
    int version = 0;
    uint32_t frames = 0;
    uint16_t rate = 0;  // the engine waits 200 / rate timer ticks per frame
    std::vector<std::string> names;   // 48 slots, may be empty
    std::vector<Cue> tracks[4];
    // FAB files: how each track plays (0x11df7, table 0x1c8d8a): 0 = a cue at its frame replaces
    // the track's sound (0x223ad); 1 = the cues, in the order of their numbers, are queued to
    // play one after another (0x223e2, up to 4 waiting), as music in pieces.
    uint8_t modes[4] = {0, 0, 0, 0};
};
CueTrack readCueTrack(Span s);

// LE\*.PLS: lip-sync frames for the matching voice VOC.
struct LipSync {
    uint32_t fps = 0;
    std::vector<std::pair<uint8_t, uint8_t>> frames;  // (mouth 1..6, second value)
};
LipSync readLipSync(Span s);

}  // namespace dl
