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
    // For a fight: lunge: his neck thrown ahead, or drawn back (less than 0); twist: his trunk turned to the right; hop: how high he
    // leaps; lie: how far he has fallen over, to his left (side 1) or to his right (-1); hand: where he holds his right and his left
    // one, from his chest, and how much they do that.
    struct Stance {
        float walk = 0, phase = 0, headYaw = 0, headPitch = 0, jaw = 0, rear = 0, flap = 0, tail = 0, clock = 0;
        float lunge = 0, twist = 0, hop = 0, lie = 0, side = 1, grip[2] = {0, 0};
        V3 hand[2];
    };
    static V3 spot(const Stance& s, Bone b, V3 rest);                // where a place on that bone is now; rest: where the model has it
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
