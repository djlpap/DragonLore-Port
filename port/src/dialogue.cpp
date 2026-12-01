#include "dialogue.h"

namespace dl {

std::vector<std::vector<DialogueLine>> parseDialogue(Span s) {
    std::vector<std::vector<DialogueLine>> out;
    unsigned n = s.u16(0);
    size_t p = 2;
    for (unsigned c = 0; c < n; c++) {
        std::vector<DialogueLine> lines;
        unsigned k = s.u16(p);
        p += 2;
        for (unsigned i = 0; i < k; i++) {
            unsigned len = s.u16(p);
            Span t = s.sub(p + 2, len);
            lines.push_back(DialogueLine{std::string(reinterpret_cast<const char*>(t.p), t.n), 0});
            p += 2 + len;
        }
        unsigned m = s.u16(p);
        p += 2;
        if (m != k) throw FormatError("dialogue: lines and nodes differ in number");
        for (unsigned i = 0; i < m; i++) {
            unsigned kk = s.u16(p);
            lines[i].voice = s.u16(p + 2);
            s.need(p, 12 + 4 * size_t(kk));
            p += 12 + 4 * size_t(kk);
        }
        out.push_back(std::move(lines));
    }
    if (p != s.n) throw FormatError("dialogue: trailing data");
    return out;
}

int lipFrame(const Head& h, uint32_t v, int& counter) {
    int mouth = int(v & 0xFF);
    if (mouth == 0) return -1;
    if (mouth > 3) mouth = 1;
    int first = h.first[mouth - 1], count = h.count[mouth - 1];
    int variant = int((v >> 8) & 0xFF);
    int frame = first + (variant ? count * (variant - 1) : 0);
    counter++;
    if (counter >= count) counter = 0;
    if (mouth == 2) counter = 0;
    return frame + counter - 1;
}

}  // namespace dl
