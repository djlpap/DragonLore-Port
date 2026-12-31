// The skeleton that keeps watch in the catacombs. The game has him as pictures (MO\SQUE0001.HNM), rendered from a model that is lost:
// walking, from each of eight sides, fighting, and falling to pieces. Here he is made anew, bone by bone, after those pictures, and
// each of the stuffs he is of gets its colours from them.
#pragma once
#include "duel.h"
#include "farmer.h"
#include "sheet.h"
#include <array>

class Skeleton {
public:
    enum Bone { PELVIS, BELT, CLOTH, CHEST, HEAD, R_ARM, R_FORE, L_ARM, L_FORE, AXE, R_THIGH, R_SHIN, R_FOOT, L_THIGH, L_SHIN, L_FOOT, MANY };   // right: his own
    using Point = Farmer::Point;
    using Place = Farmer::Place;
    struct Frame { Turn t; V3 at; };             // where a bone is: its joint, and how it is turned
    using Frames = std::array<Frame, MANY>;

    // Null if his pictures aren't there.
    static std::unique_ptr<Skeleton> make(const dl::Resources& res);

    // walk: how much of a step, 0 (he stands) to 1; phase: of a double step; up: whether he has his axe up; strike: it comes down,
    // 0 to 1 (less than 0: further back for it); head: turned to the right and up; clock: seconds, for his swaying.
    struct Stance { float walk = 0, phase = 0, up = 0, strike = 0, headYaw = 0, headPitch = 0, clock = 0; };
    static Frames frames(const Stance& s);        // x to his right, y up from the ground, z ahead
    static constexpr float STRIDE = 104;          // how far a double step takes him
    std::vector<Point> pose(const Frames& f, bool whole = true) const;      // whole: his legs push the cloth before them

    std::vector<Place> places;
    std::vector<uint32_t> tri;
    Atlas atlas;
    std::array<std::vector<V3>, MANY> ends;       // of each bone, some points that stick out furthest

private:
    std::vector<Point> rest_;                     // each from its bone's joint
    std::vector<uint8_t> bone_;
    friend struct Mason;
};

// What he does: he goes his round, stops when somebody comes near, fights whoever has roused him, and falls to pieces for good.
class Guard {
public:
    V3 at;
    float yaw = 0;
    Duel duel;
    Guard(std::vector<V3> round, int from);
    // you: whoever is there; sees: whether nothing is between them; solid: moves a place out of whatever stands there.
    void step(float dt, V3 you, bool sees, const std::function<void(V3&)>& solid);
    void put(V3 where, size_t to) { at = where, to_ = to % round_.size(); }
    void rouse() { angry_ = 25; }                 // he comes for you, and lifts his axe
    void keep(std::vector<V3> round) { round_ = std::move(round), to_ = 0; }        // another round from now on
    void burst(V3 push);                          // something runs into him
    void lie(const Skeleton& s, float floor);     // as if that had been long ago
    bool dead() const { return dead_; }
    bool fights() const { return !dead_ && angry_ > 0; }
    bool walks() const { return going_ > 0.3f; }
    bool snarls() const { return !dead_ && (angry_ > 0 || near_ > 0.5f) && close_; }
    std::vector<Skeleton::Point> now(const Skeleton& s, float floor, float dt);

private:
    std::vector<V3> round_;
    size_t to_;
    struct Piece { Skeleton::Frame f; V3 v, spin; bool rests = false; };
    std::array<Piece, Skeleton::MANY> pieces_;
    V3 push_;
    float clock_ = 0, phase_ = 0, going_ = 0, turning_ = 0, near_ = 0, angry_ = 0, up_ = 0, headYaw_ = 0, headPitch_ = 0;
    bool dead_ = false, thrown_ = false, close_ = false;
    void fall(const Skeleton& s, float floor, float dt);
};
