// Chen Lai, one of the ten knights, who walks under the stone gates: a jointed figure in the shape and the clothes that the game's
// pictures of him show (MO\ROGU0001.HNM: walking, 20 of a double step from each of eight sides; LP\ROGU0001.LIP: his face close to).
// The model they were rendered from is lost; swordsman.cpp has how its bones moved and how wide he is, measured from the pictures.
#pragma once
#include "farmer.h"
#include "sheet.h"

class Swordsman {
public:
    using Point = Farmer::Point;
    using Place = Farmer::Place;
    struct Hold { uint8_t bone[3] = {}; float much[3] = {1, 0, 0}; };      // the bones that a point goes with
    struct Stance { V3 turn[BONES]; V3 at; float jaw = 0, brow = 0, lids = 0; };     // as the farmer's; lids: 1: his eyes are shut

    // Null if his pictures aren't there. keep, again: as with the farmer.
    static std::unique_ptr<Swordsman> make(const dl::Resources& res, const std::string& keep, bool again);
    static Stance walking(float phase);      // 0 to 1: two steps
    static Stance standing(float clock);     // seconds: he breathes
    static constexpr float STRIDE = 176;     // so far a double step takes him, in his own units (he is 165 high): the sole he stands on goes back under him by 8.8 from picture to picture
    std::vector<Point> pose(const Stance& s) const;
    Farmer::Mouth mouth() const;             // as the farmer's

    std::vector<Place> places;
    std::vector<uint32_t> tri;
    Atlas atlas;
    int large = 0;
    bool kept = false;

private:
    struct Part { int first, around, along, x, y, w, h, look; bool closed; };
    std::vector<Point> rest_;
    std::vector<Hold> holds_;
    std::vector<Part> parts_;
    struct Lid { uint32_t point; V3 way; float low; };     // where it goes when his eyes close, and how late
    std::vector<Lid> lids_;
    std::vector<std::pair<uint32_t, float>> jaw_, brows_;
    void build();
    void findFace();
    void spread_();
    void paint(const struct Pictures& film);
};

// What he does: his round, slowly, with a rest here and there; and he stops and turns to whoever comes near.
class Stroll {
public:
    static constexpr float BIG = 0.62f;      // so large are his units in the place
    V3 at;
    float yaw = 0;
    bool talks = false;
    float jaw = 0, brow = 0, loud = 0;
    explicit Stroll(std::vector<V3> round) : at(round.at(0)), round_(std::move(round)) {}
    void step(float dt, V3 you, const std::function<void(V3&)>& solid = {});
    void startle() { start_ = 1; }           // one has struck at him: he wards it off
    bool startled() const { return start_ > 0; }
    float walks() const { return going_; }
    float phase() const { return phase_; }
    std::vector<Farmer::Point> now(const Swordsman& s, const std::function<float(float, float)>& ground);

private:
    std::vector<V3> round_;
    size_t to_ = 1;
    float clock_ = 0, phase_ = 0, going_ = 0, turning_ = 0, rests_ = 0, headYaw_ = 0, talk_ = 0, stress_ = 0, start_ = 0, shy_ = 0;
};
