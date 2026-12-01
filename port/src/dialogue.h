// Dialogue: DRAGENG.BIN (and DRAGFRA/DRAGGER/DRAGSPA). TALES.EXE: loader
// 0x1f848, parsers 0x166b9 / 0x166e3, text layout 0x1638c, voice 0x125a3,
// lip-sync 0x12792.
#pragma once
#include "bytes.h"
#include <string>
#include <vector>

namespace dl {

struct DialogueLine {
    std::string text;   // cp437
    int voice = 0;      // 1-based index into World::voices (0 = none)
};

// [character - 1][line - 1]. Characters are numbered as the TMP.GAM heads.
std::vector<std::vector<DialogueLine>> parseDialogue(Span s);

// A talking head (TMP.GAM 41-byte record): LP\ file and lip-sync frame table.
struct Head {
    std::string lip;                 // "FARM0001.LIP"
    uint16_t first[6] = {}, count[6] = {};  // at +0x11: (u16 first frame, u16 frames) per mouth group
};

// LIP frame (0-based) for one .PLS frame value (byte 0 mouth, byte 1 variant),
// updating `counter` as 0x12792 does. Returns -1 to keep the previous frame.
int lipFrame(const Head& h, uint32_t plsValue, int& counter);

}  // namespace dl
