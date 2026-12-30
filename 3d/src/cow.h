// The farmer's cow. The game has no film of her that she walks in: she only stands by the road (RDOG.KFG) and in the pasture
// (PAT1.KFG), in one and the same stance, seen from some forty spots. Her shape is measured from those pictures, hewn to their
// outlines and painted with them, like the dog's; how she walks and grazes is made up.
#pragma once
#include "farmer.h"
#include <deque>

class Cow {
public:
    enum Bone { PELVIS, CHEST, NECK, HEAD, JAW, LID, R_EAR, L_EAR, TAIL, TAIL2,
                R_ARM, R_FORE, R_SHANK, R_HOOF, L_ARM, L_FORE, L_SHANK, L_HOOF,
                R_THIGH, R_SHIN, R_HOCK, R_FOOT, L_THIGH, L_SHIN, L_HOCK, L_FOOT, MANY };   // right: her own
    struct Stance { V3 turn[MANY]; V3 at; };      // each bone's turn about its joint, and how far she is moved: nothing, as in the pictures
    using Point = Farmer::Point;
    using Place = Farmer::Place;

    // Null if neither place is there. keep, again: as with the farmer.
    static std::unique_ptr<Cow> make(const dl::Resources& res, const std::string& keep, bool again);

    // phase: 0 to 1, two steps of each pair; far: how long her steps are, 0 to 1.
    static Stance walking(float phase, float far);
    static constexpr float STRIDE = 98;          // how far such a double step takes her at the most
    static constexpr float FRONT = 77, REAR = -80;    // where her feet are, from her middle
    std::vector<Point> pose(const Stance& s) const;   // x to her right, y up, z ahead; without the rope's own points
    static V3 neck(const Stance& s);              // where the rope is tied to her

    // The rope: the last ROPE points. Hung from a to b; pull: 0 (slack) to 1.
    static constexpr int ALONG = 40, ROUND = 7, ROPE = (ALONG + 1) * (ROUND + 1);
    // post: b is the middle of something so thick, and the rope goes round it.
    static void rope(std::vector<Point>& p, V3 a, V3 b, float slack, float floor, float post = 0);
    static void noRope(std::vector<Point>& p);

    std::vector<Place> places;                    // of her points, in the atlas
    std::vector<uint32_t> tri;
    Atlas atlas;
    int large = 0;
    bool kept = false;

    struct Hold { uint8_t bone[4] = {}; float much[4] = {}; };
    struct Shown;                                 // a picture of her, and where it was taken from

private:
    std::vector<Point> rest_;
    std::vector<Hold> holds_;
    std::vector<uint32_t> from_;                  // which of those each point is (a face of her skin has four of its own)
    uint32_t skin_ = 0, faces_ = 0, solid_ = 0;
    void build();
    void hew(const std::vector<Shown>& shown);
    void add();                                   // horns, ears, eyes, teats
    void hair();
    void paint(const std::vector<Shown>& shown);
    void smooth();
    std::vector<uint8_t> pack() const;
    bool unpack(const std::vector<uint8_t>& d);
};

// What she does: she stands and grazes; on a rope she comes along; tied to something she stays there.
class Herd {
public:
    V3 at;                                        // her middle, on the ground
    float yaw = 0;                                // where she looks: 0 along z, more to the right
    enum Does { STANDS, LED, TIED };
    Does does = STANDS;
    void put(V3 where, float way);
    // solid: moves a place out of whatever stands there. post: what she is tied to.
    void step(float dt, V3 you, float yourYaw, const std::function<void(V3&)>& solid);
    void tie(V3 post, float thick) { does = TIED, post_ = post, thick_ = thick; }
    // How fast one gets on that leads her, 0 to 1: she isn't pulled off her feet.
    float lets(V3 you, V3 way) const;
    bool walks() const { return going_ > 0.2f; }
    static constexpr float LOWS = 1.7f;           // seconds
    void low() { calls_ = LOWS; }
    // Whoever walks into her is moved out of the way.
    void keepOff(V3& p, float body) const;
    V3 head() const { return front_ + unit(front_ - rear_) * 95.f; }
    std::vector<Cow::Point> now(const Cow& cow, const std::function<float(float, float)>& ground, V3 hand) const;

private:
    V3 front_, rear_, was_, post_, goal_;
    std::deque<V3> trail_;                        // where you walked since she was there: she can always go that way
    float calls_ = 0, stuck_ = 0, late_ = 0, near_ = 0, thick_ = 0, clock_ = 0, phase_ = 0, going_ = 0, speed_ = 0, graze_ = 0, headYaw_ = 0, headPitch_ = 0;
    bool through_ = false;
    bool wants_ = false;                          // to graze
    double until_ = 6;
};
