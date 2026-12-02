// Prints an FNV-1a hash of every decoded image in the given files, in the same
// format as tools/verify/hash_frames.py, so the C++ port can be checked against
// the Python reference decoders (which are checked against TALES.EXE).
// usage: decode_test FILE...
#include "hnm.h"
#include "kfg.h"
#include "sprite.h"
#include "sound.h"
#include "save.h"
#include "script.h"
#include "dialogue.h"
#include "resources.h"
#include "world.h"
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace dl;

static uint32_t fnv(const Bytes& b) {
    uint32_t h = 2166136261u;
    for (uint8_t c : b) { h ^= c; h *= 16777619u; }
    return h;
}

static std::string upperExt(const std::string& path) {
    auto dot = path.rfind('.');
    std::string e = dot == std::string::npos ? "" : path.substr(dot + 1);
    for (char& c : e) c = char(toupper(static_cast<unsigned char>(c)));
    return e;
}

int main(int argc, char** argv) {
    int failures = 0;
    for (int a = 1; a < argc; a++) {
        std::string path = argv[a];
        std::ifstream in(path, std::ios::binary);
        Bytes data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string name = path.substr(path.find_last_of("/\\") + 1);
        std::string ext = upperExt(path);
        try {
            std::string upname = name;
            for (char& ch : upname) ch = char(toupper(static_cast<unsigned char>(ch)));
            if (upname.rfind("DRAG", 0) == 0 && ext == "BIN") {
                auto chars = parseDialogue(data);
                for (size_t c = 0; c < chars.size(); c++)
                    for (size_t l = 0; l < chars[c].size(); l++) {
                        Bytes t(chars[c][l].text.begin(), chars[c][l].text.end());
                        std::printf("%s %zu %zu voice %d %08x\n", name.c_str(), c + 1, l + 1, chars[c][l].voice, fnv(t));
                    }
            } else if (upname == "TMP.GAM") {
                Resources r;
                r.addDirectory(path.substr(0, path.find_last_of("/\\")));
                World w = World::load(r);
                std::string all;
                for (auto& v : w.voices) all += v + ",";
                std::printf("%s voices %zu %08x\n", name.c_str(), w.voices.size(), fnv(Bytes(all.begin(), all.end())));
                for (auto& h : w.heads) {
                    std::printf("%s head %s", name.c_str(), h.lip.c_str());
                    for (int j = 0; j < 6; j++) std::printf(" %d/%d", h.first[j], h.count[j]);
                    std::printf("\n");
                }
            } else if (upname.rfind("COND", 0) == 0) {
                std::vector<std::string> warn;
                auto scripts = parseScripts(data, &warn);
                for (auto& w : warn) std::printf("%s warning %s\n", name.c_str(), w.c_str());
                for (size_t i = 0; i < scripts.size(); i++) {
                    std::printf("%s script %zu", name.c_str(), i + 1);
                    for (auto& r : scripts[i]) {
                        std::printf(" | %d", r.cond.op);
                        for (auto a : r.cond.args) std::printf(" %d", a);
                        for (auto& a : r.actions) {
                            std::printf(" ; %d", a.op);
                            for (auto x : a.args) std::printf(" %d", x);
                        }
                    }
                    std::printf("\n");
                }
            } else if ((ext == "HNM" || ext == "LIP") && Hnm4::detect(data)) {
                Hnm4 v(data);
                for (uint32_t i = 0; v.next(); i++) std::printf("%s %u %08x\n", name.c_str(), i, fnv(v.image()));
            } else if (ext == "HNM" || ext == "LIP") {
                Hnm h(data);
                for (size_t i = 0; i < h.frameCount(); i++) {
                    Image im = h.frame(i);
                    std::printf("%s %zu %d %d %d %d %08x\n", name.c_str(), i, im.x, im.y, im.w, im.h, fnv(im.pixels));
                }
            } else if (ext == "KFG") {
                Location loc(data);
                for (size_t i = 0; i < loc.nodeCount(); i++) std::printf("%s %zu %08x\n", name.c_str(), i, fnv(loc.view(i).composite()));
                for (size_t i = 0; i < loc.nodeCount(); i++) {
                    for (auto& [id, sp] : loc.objectSprites(i))
                        std::printf("%s %zu obj %d %d %d %d %d %08x\n", name.c_str(), i, id, sp.x, sp.y, sp.w, sp.h, fnv(sp.pixels));
                    for (auto& [id, frames] : loc.obstacleSprites(i))
                        for (size_t f = 0; f < frames.size(); f++)
                            std::printf("%s %zu blk %d %zu %d %d %d %d %08x\n", name.c_str(), i, id, f, frames[f].x, frames[f].y,
                                        frames[f].w, frames[f].h, fnv(frames[f].pixels));
                }
                for (auto& n : loc.navigation()) {
                    std::printf("%s nav %s %d %d %d %d", name.c_str(), n.name.c_str(), n.x, n.z, n.height, n.facing);
                    for (auto& h : n.hotspots) {
                        std::printf(" [%d %d %d %d %d %d ", h.x, h.y, h.w, h.h, h.cursor, h.target);
                        for (uint8_t b : h.extra) std::printf("%02x", b);
                        std::printf("]");
                    }
                    std::printf("\n");
                }
            } else if (ext == "SPR") {
                SpriteBank b(data);
                for (size_t i = 0; i < b.size(); i++) std::printf("%s %zu %08x\n", name.c_str(), i, fnv(b[i].pixels));
            } else if (ext.size() == 2 && ext[0] == 'S' && isdigit(static_cast<unsigned char>(ext[1]))) {
                SaveGame g = SaveGame::parse(data);
                std::printf("%s save loc %d view %d weapon %d %d %d objects %zu globals %zu", name.c_str(), g.location(),
                            g.view(), g.weapon(), g.weaponValue(), g.weaponClass(), g.objects.size(), g.globals.size());
                std::printf(" inv");
                for (uint8_t x : g.inventory) std::printf(" %d", x);
                for (auto& o : g.objects) std::printf(" %d", o[0]);
                std::printf("\n");
                // Writing: the save rebuilt from its sections, and after a pass through World
                // (applySave + storeInto), must be the same bytes.
                bool same = g.serialize() == data;
                World w;
                w.applySave(g);
                SaveGame h = g;
                w.storeInto(h);
                bool viaWorld = h.serialize() == data;
                std::printf("%s save rewrite %s\n", name.c_str(), same ? "same" : "differs");
                if (!same || !viaWorld) {
                    std::fprintf(stderr, "%s: rewrite %s, via World %s\n", name.c_str(), same ? "same" : "differs",
                                 viaWorld ? "same" : "differs");
                    failures++;
                }
            } else if (ext == "VOC" || ext == "MUS") {
                Pcm p = decodeVoc(data);
                std::printf("%s 0 %d %zu %08x\n", name.c_str(), p.rate, p.samples.size(), fnv(p.samples));
            }
        } catch (std::exception& e) {
            std::printf("%s ERROR %s\n", name.c_str(), e.what());
            failures++;
        }
    }
    return failures ? 1 : 0;
}
