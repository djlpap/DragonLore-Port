// The dog that guards the kennel: like the farmer, a jointed figure in the shape and the skin that the game's pictures of him
// show (MO\DOGI0001.HNM: 40 of a double step, from each of eight sides). He is one smooth skin about his bones, taken in and let
// out until it fits the outlines in all the pictures, painted with them, and with a coat of real hair on it.
#pragma once
#include "farmer.h"

class Dog {
public:
    enum Bone { PELVIS, CHEST, HEAD, JAW, TAIL, TAIL2, R_ARM, R_FORE, R_PAW, L_ARM, L_FORE, L_PAW, R_THIGH, R_SHIN, R_FOOT, L_THIGH, L_SHIN, L_FOOT, MANY };   // right: his own
    struct Stance { V3 turn[MANY]; V3 at; };      // each bone's turn about its joint, and where his hips are
    using Point = Farmer::Point;
    using Place = Farmer::Place;

    // Null if his pictures aren't there. keep, again: as with the farmer.
    static std::unique_ptr<Dog> make(const dl::Resources& res, const std::string& keep, bool again);

    static Stance walking(float phase);           // 0 to 1: two steps
    static Stance standing();
    static float stride();                        // how far a double step takes him, in his own units (he is 110 high)
    std::vector<Point> pose(const Stance& s) const;   // x to his right, y up, z ahead

    std::vector<Place> places;                    // of his points, in the atlas
    std::vector<uint32_t> tri;
    Atlas atlas;
    int large = 0;                                // how many of his pictures were AI upscaled ones
    bool kept = false;

    struct Hold { uint8_t bone[4] = {}; float much[4] = {}; };   // the bones that a point goes with

private:
    std::vector<Point> rest_;                     // as he mostly stands when he walks
    std::vector<Hold> holds_;
    std::vector<uint32_t> from_;                  // which of those each point is (a face of his skin has four of its own)
    uint32_t skin_ = 0, faces_ = 0, solid_ = 0;   // of rest_: his skin; how many faces it has; the corners of all but his hair. Then come teeth, claws and hair
    void build();
    void hew(const std::vector<struct Sheet>& film);
    void add();                                   // teeth, claws, eyes, tongue
    void hair();
    void paint(const std::vector<struct Sheet>& film);
    void smooth();
    std::vector<uint8_t> pack() const;
    bool unpack(const std::vector<uint8_t>& d);
};

// What he does: he stands in the gate and growls at whoever comes near. Once he has his bone he goes away with it.
// Another like him stands on the road by the standing stones, and goes away when he hears the whistle.
class Watch {
public:
    V3 at;
    float yaw = 0;                                // where he looks: 0 along z, more to the right
    // about: how far he turns to whoever comes, where he stands
    Watch(V3 home, float homeYaw, float about = 0.35f) : at(home), yaw(homeYaw), home_(home), homeYaw_(homeYaw), about_(about) {}
    void leave(V3 to) { to_ = to, leaves_ = true; }
    // Along there, once he has heard you: he looks up for a moment first.
    void obey(const std::vector<V3>& way) { to_ = way.back(), way_.assign(way.begin(), way.end() - 1), hears_ = 1.3f, pace_ = 1.15f, leaves_ = turned_ = true; }
    void settle(V3 where) { at = to_ = where, leaves_ = turned_ = true, yaw = 0; }     // he went there before
    bool walks() const { return going_ > 0.3f; }
    bool there() const { return leaves_ && way_.empty() && going_ < 0.02f && std::fabs(at.x - to_.x) + std::fabs(at.z - to_.z) < 12; }
    bool leaves() const { return leaves_; }
    void step(float dt, V3 you);
    float anger() const { return anger_; }        // 0 to 1
    float growl = 0;                              // how loud he is just now
    std::vector<Dog::Point> now(const Dog& d, const std::function<float(float, float)>& ground);

private:
    V3 home_, to_;
    float homeYaw_ = 0, about_ = 0.35f, hears_ = 0, pace_ = 0.8f;    // (pace: double steps a second)
    std::vector<V3> way_;                         // where he goes before he goes to to_
    bool leaves_ = false, turned_ = false;
    float clock_ = 0, phase_ = 0, going_ = 0, turning_ = 0, headYaw_ = 0, headPitch_ = 0, anger_ = 0, bark_ = 0;
};
