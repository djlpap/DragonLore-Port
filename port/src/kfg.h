// Locations (*.KFG): a set of pre-rendered viewpoints ("nodes").
#pragma once
#include "bytes.h"

namespace dl {

struct Overlay {
    int x = 0, y = 0, w = 0, h = 0;
    int depth = 0;   // draw order relative to characters
    Bytes pixels;    // 0 = transparent
};

struct View {
    Palette palette;        // entries 96..255
    Bytes background;       // 320x200
    std::vector<Overlay> overlays;
    // Background with all overlays drawn in depth order.
    Bytes composite() const;
};

// Hotspot cursor numbers (TALES.EXE pointer table 0x1c4583).
enum Cursor : uint8_t {
    kLook = 0, kTalk, kTake, kForward, kTurnRight, kTurnLeft, kUse, kBack,
    kDefault, kPull, kSword, kSatchel, kCursorCount
};
const char* cursorName(int c);
// Sprite bank for each cursor; turn right uses the turn-left bank mirrored.
const char* cursorSpriteFile(int c);
inline bool cursorMirrored(int c) { return c == kTurnRight; }

struct Hotspot {
    int x = 0, y = 0, w = 0, h = 0;   // screen rectangle
    int cursor = kDefault;
    int target = 0;                  // node number (1-based), or kLeaveLocation
    uint8_t extra[8] = {};
    bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
    // For target == kLeaveLocation:
    int exitLocation() const { return extra[0] | extra[1] << 8; }  // 1-based, TMP.GAM order
    int exitX() const { return int16_t(extra[4] | extra[5] << 8); }
    int exitZ() const { return int16_t(extra[6] | extra[7] << 8); }
};
constexpr int kLeaveLocation = 101;

// One entry of the navigation table (block g1): a camera position and facing.
struct NavNode {
    std::string name;   // e.g. "obrg0002.HNF"
    int x = 0, z = 0;   // position
    int angle = 0;      // u16, 0 in all views seen so far
    int facing = 0;     // 0..7, 45 degree steps
    std::vector<Hotspot> hotspots;
};

class Location {
public:
    explicit Location(Bytes data);
    size_t nodeCount() const { return nodes_.size(); }
    View view(size_t node) const;  // node is 0-based
    const std::vector<NavNode>& navigation() const { return nav_; }

    // Raw global blocks (still being decoded): g0 = probably the node graph,
    // g1 = per-node parameters, g2 = 8000-byte map.
    Span globalBlock(int i) const;

private:
    Bytes d_;
    uint32_t globals_[4] = {};
    struct Node { uint32_t view, actor, list1, list2; };
    std::vector<Node> nodes_;
    std::vector<NavNode> nav_;
};

// TMP.GAM: location names in game order (1-based numbers), e.g. "OBRG.VUE".
std::vector<std::string> readLocationNames(Span s);

}  // namespace dl
