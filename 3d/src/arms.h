// What one fights with, and the arm that holds it: the curved sword from the cart, the war hammer from behind the house and the
// farmer's knife. The game has them as pictures of every swing (AR\EPEE0001.HNM, MART0001.HNM, COUT0001.HNM); here they are made anew after those, in colours taken from
// them.
#pragma once
#include "farmer.h"
#include "sheet.h"

class Arms {
public:
    enum Which { NONE, SWORD, HAMMER, KNIFE };
    enum { SWORD_IS = 5, HAMMER_IS = 16, KNIFE_IS = 48 };  // their numbers in the game
    static Which which(int object) { return object == SWORD_IS ? SWORD : object == HAMMER_IS ? HAMMER : object == KNIFE_IS ? KNIFE : NONE; }
    static std::unique_ptr<Arms> make(const dl::Resources& res);

    // Where a weapon is: its grip, and how it is turned (y: along it, x: across its guard or its head).
    struct Held { bool there = false; V3 at; Turn t{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; float size = 1; };
    // All of them as they are now. elbow: of the arm that holds the one at `hand`; none: null.
    std::vector<Farmer::Point> pose(const Held& sword, const Held& hammer, const Held& knife, const V3* elbow, const Held& hand) const;

    std::vector<Farmer::Place> places;
    std::vector<uint32_t> tri;
    Atlas atlas;

private:
    enum Part : uint8_t { BLADE, MALLET, DAGGER, FIST, SLEEVE };
    std::vector<Farmer::Point> rest_;
    std::vector<Part> part_;
    friend struct Smith;
};

// One's right arm: at rest the weapon points ahead from the lower right; then the blows, one after the other.
class Swing {
public:
    void step(float dt);
    // Lifts it for a blow; if one is under way, for the next.
    void strike() { if (at_ < 0) begin(); else if (at_ > 0.45f) again_ = true; }
    bool lands();                                          // once in each blow: now it hits what is before one
    void show(bool there) { wanted_ = there; }             // whether it is in one's hand
    void quick(float q) { quick_ = q; }                    // how fast its blows are, 1: the sword's
    bool busy() const { return at_ >= 0; }
    bool away() const { return out_ < 0.02f; }
    void shaken() { shaken_ = 1; }                         // it hit something
    // Before the eye: x to the right, y up, z ahead; walked: how far, for its swaying.
    void now(float walked, float moves, float seconds, Arms::Held& hand, V3& elbow) const;

private:
    void begin() { at_ = 0, kind_ = (kind_ + 1) % 3, hit_ = again_ = false; }
    float at_ = -1, out_ = 0, shaken_ = 0;
    int kind_ = 2;
    bool hit_ = false, again_ = false, wanted_ = false;
    float quick_ = 1;
};
