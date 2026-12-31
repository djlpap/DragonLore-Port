// The Dragon Knight, who watches over his own tomb: a dragon on two legs. The game has him as pictures (MO\DRAS0001.HNM), rendered
// from a model that is lost: walking, from each of eight sides, and more. Where his bones are is measured from those; he is one smooth
// skin about them, painted with the pictures and with scales of its own, and his torn wings are cut out of them as they are.
#pragma once
#include "farmer.h"
#include "sheet.h"
#include <array>

class Dragon {
public:
    enum Bone { BODY, NECK, NECK2, HEAD, JAW, PELVIS, TAIL, TAIL2, TAIL3, R_THIGH, R_SHIN, R_FOOT, L_THIGH, L_SHIN, L_FOOT,
                R_ARM, R_FORE, R_HAND, L_ARM, L_FORE, L_HAND, R_WING, R_WING2, R_WING3, L_WING, L_WING2, L_WING3, MANY };   // right: his own
    using Point = Farmer::Point;
    using Place = Farmer::Place;
    struct Hold { uint8_t bone[4] = {}; float much[4] = {}; };      // the bones that a point goes with

    // Null if his pictures aren't there. keep, again: as with the farmer.
    static std::unique_ptr<Dragon> make(const dl::Resources& res, const std::string& keep, bool again);

    // phase: of a double step; walk: how much of one, 0 (he stands) to 1; head: turned to the right and up; jaw: how far open;
    // rear: how far he rears up; flap: his wings up; clock: seconds, for his breath.
    struct Stance { float walk = 0, phase = 0, headYaw = 0, headPitch = 0, jaw = 0, rear = 0, flap = 0, tail = 0, clock = 0; };
    static constexpr float STRIDE = 66, TALL = 1.25f, WIDE = 1.04f;     // how far a double step takes him, in his own units; how high and how wide those are (the pictures' pixels aren't square)
    static constexpr float HEAD_ON = 88, HEAD_HIGH = 98;             // where his head is as he stands: ahead of his middle, and over the ground
    std::vector<Point> pose(const Stance& s) const;                  // x to his right, y up from the ground, z ahead

    std::vector<Place> places;
    std::vector<uint32_t> tri;
    Atlas atlas;
    int large = 0;
    bool kept = false;

private:
    std::vector<Point> rest_;
    std::vector<Hold> holds_;
    std::vector<uint32_t> from_;                  // which of those each point is (a face of his skin has four of its own)
    uint32_t skin_ = 0, faces_ = 0;
    void build();
    void add();                                   // horns, spines, teeth, claws, eyes
    void wings(const Sheet& side);
    void paint(const std::vector<Sheet>& film);
    std::vector<uint8_t> pack() const;
    bool unpack(const std::vector<uint8_t>& d);
};

// What he does: he goes round his coffin; when somebody comes near he stops, and turns to them.
class Watcher {
public:
    V3 at;
    float yaw = 0;
    float speaks = -1;                            // how far his mouth is open as he talks; less than 0: he doesn't
    explicit Watcher(std::vector<V3> round) : at(round[0]), round_(std::move(round)) {}
    // solid: moves a place out of whatever stands there.
    void step(float dt, V3 you, bool talks, const std::function<void(V3&)>& solid);
    void roar() { roars_ = 1.9f; }
    bool roaring() const { return roars_ > 0; }
    bool walks() const { return going_ > 0.3f; }
    V3 head(float floor) const;                   // where his head is
    std::vector<Dragon::Point> now(const Dragon& d, float floor) const;

private:
    std::vector<V3> round_;
    size_t to_ = 1;
    float clock_ = 0, phase_ = 0, going_ = 0, turning_ = 0, near_ = 0, headYaw_ = 0, headPitch_ = 0, jaw_ = 0, roars_ = 0, rear_ = 0;
};
