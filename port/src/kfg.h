// Locations (*.KFG): a set of pre-rendered viewpoints ("nodes").
#pragma once
#include "bytes.h"
#include <map>

namespace dl {

struct Overlay {
    int x = 0, y = 0, w = 0, h = 0;
    int depth = 0;   // draw order relative to characters
    Bytes pixels;    // 0 = transparent
};

// A sprite placed in a view: objects lying there (node field +8) and obstacle
// frames (node field +12). 0 = transparent.
struct PlacedSprite {
    int x = 0, y = 0, w = 0, h = 0;
    Bytes pixels;
};

struct View {
    Palette palette;        // entries 96..255
    Bytes background;       // 320x200
    size_t decoded = 64000; // bytes the background decoded to (fewer: the rest is the previous view's)
    std::vector<Overlay> overlays;
    // Background with all overlays drawn in depth order.
    Bytes composite() const;
    // Draws a sprite on top (objects and obstacles go over the overlays).
    static void draw(Bytes& screen, const PlacedSprite& s);
    static void drawOverlay(Bytes& screen, const Overlay& o);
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
    int cursor = kDefault;           // byte 8
    int target = 0;                  // byte 9
    uint8_t extra[8] = {};           // bytes 10..17; only 10..13 are used, 14..17 are junk
    bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }

    // How the engine treats the hotspot (TALES.EXE 0x18ae1 tries these in order).
    enum Kind {
        kVideo,    // byte10 == FF: VARIABLE.VID entry byte11
        kObject,   // bytes 9-10 == 0: VARIABLE.OBJ object byte11
        kBlock,    // byte9 == FF: obstacle, VARIABLE.BLK entry byte11 (active only if its state != 0)
        kDoor,     // byte12 == FF: VARIABLE.POR door byte9 (usable if its state == 0)
        kMove,     // bytes 11-12 == 0: view byte9, location byte10, animation byte13
        kUnknown
    };
    Kind kind() const {
        if (extra[0] == 0xFF) return kVideo;
        if (target == 0 && extra[0] == 0) return kObject;
        if (target == 0xFF) return kBlock;
        if (extra[2] == 0xFF && extra[0] == 0 && extra[1] == 0) return kDoor;
        if (extra[1] == 0 && extra[2] == 0) return kMove;
        return kUnknown;
    }
    int entry() const { return extra[1]; }        // video / object / block entry (1-based)
    int moveView() const { return target; }        // 1-based
    int moveLocation() const { return extra[0]; }  // 1-based, 0 = this location
    int moveAnimation() const { return extra[3]; } // 1-based TMP.GAM animation, 0 = none
    int door() const { return target; }            // 1-based
};
const char* hotspotKindName(Hotspot::Kind k);

// One entry of the navigation table (block g1): a camera position and facing.
struct NavNode {
    std::string name;   // e.g. "obrg0002.HNF"
    int x = 0, z = 0;   // position, in location units (see actors.h for the scale)
    int height = 0;     // camera height, used when projecting characters (0x1ca84a)
    int facing = 0;     // 0..7, 45 degree steps
    std::vector<Hotspot> hotspots;
};

class Location {
public:
    explicit Location(Bytes data);
    size_t nodeCount() const { return nodes_.size(); }
    View view(size_t node) const;  // node is 0-based
    // The view's colour table for drawing character `typeName` (its first 3 letters are
    // compared, 0x1c80b) with smoothed edges: 256 x 48 bytes, [background * 48 + pixel - 16].
    // Empty if the view has none for it (then characters are drawn plainly).
    Bytes smoothingTable(size_t node, const std::string& typeName) const;
    const std::vector<NavNode>& navigation() const { return nav_; }
    // Objects lying in the view, by object number (drawn while the object's
    // state is 3; TALES.EXE 0x1b5dc / 0x1b9f1).
    std::map<int, PlacedSprite> objectSprites(size_t node) const;
    // Obstacle frames by VARIABLE.BLK entry (drawn while the entry is active,
    // frame = BLK record byte 4; 0x1b643 / 0x1ba34). A frame may be empty (w == 0).
    std::map<int, std::vector<PlacedSprite>> obstacleSprites(size_t node) const;

    // Raw global blocks: g0 = character paths and the location scale (actors.h),
    // g1 = navigation table, g2 = 8000-byte map (not decoded).
    Span globalBlock(int i) const;

private:
    Bytes d_;
    uint32_t globals_[4] = {};
    struct Node { uint32_t view, actor, list1, list2; };
    std::vector<Node> nodes_;
    std::vector<NavNode> nav_;
};


}  // namespace dl
