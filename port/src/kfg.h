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

class Location {
public:
    explicit Location(Bytes data);
    size_t nodeCount() const { return nodes_.size(); }
    View view(size_t node) const;  // node is 0-based

    // Raw global blocks (still being decoded): g0 = probably the node graph,
    // g1 = per-node parameters, g2 = 8000-byte map.
    Span globalBlock(int i) const;

private:
    Bytes d_;
    uint32_t globals_[4] = {};
    struct Node { uint32_t view, actor, list1, list2; };
    std::vector<Node> nodes_;
};

}  // namespace dl
