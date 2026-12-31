// The farmer: a jointed figure in the shape and the skin that the game's pictures of him show.
//
// The game has him as pictures: walking, 17 of a double step, from each of eight sides (MO\FARM0001.HNM), and his face close to, when he
// talks (LP\FARM0001.LIP). They were rendered from a 3D model that is lost, with one camera; farmer.cpp has how that model's
// bones moved, measured from the pictures. His body is then hewn out of the outlines of all 136, and painted with them.
#pragma once
#include "bake.h"
#include "duel.h"
#include "resources.h"
#include <functional>
#include <memory>

constexpr int BONES = 16;
// Every bone's turn about its joint (the axis, as long as the angle in radians), where the hips are, and how the kilt swings.
// wood: whether he has the stick that he carves (0 to 1); jaw: how far his mouth is open;
    // brow: how far his brows are up (less than 0: down);
    // sink: how far his shoulders hang; bare: whether his knife is gone (0 to 1);
    // drape: how far his kilt has sunk on to his legs, as he lies on his back.
struct Stance { V3 turn[BONES]; V3 at; float swingX = 0, swingZ = 0, wood = 0, jaw = 0, brow = 0, sink = 0, bare = 0, drape = 0; };
Stance blend(const Stance& a, const Stance& b, float k);

class Farmer {
public:
    // Null if his pictures aren't there. keep: where what is made is kept ("": nowhere); again: made anew all the same.
    static std::unique_ptr<Farmer> make(const dl::Resources& res, const std::string& keep, bool again);

    static Stance walking(float phase);    // 0 to 1: two steps
    static Stance carving(float phase);    // standing with knife and wood
    static float stride();                 // how far a double step takes him, in his own units (he is 167 high)

    struct Point { V3 p, n; };
    // Where every point of him is: x to his right, y up from the ground, z ahead.
    std::vector<Point> pose(const Stance& s) const;

    struct Place { float u, v; };
    std::vector<Place> places;             // of his points, in the atlas
    std::vector<uint32_t> tri;
    Atlas atlas;
    int large = 0;                         // how many of his pictures were AI upscaled ones
    bool kept = false;

    // His skin about the mouth, from closed (0) to open: dark between the lips. The atlas has to be there still, and may go then.
    struct Mouth { int x = 0, y = 0, w = 0, h = 0; std::vector<std::vector<uint32_t>> px; };
    Mouth mouth() const;

    struct Bone { int a, b; float w; int to[2]; float much[2]; };    // w: how much it goes with b; much: with others that its part runs over into

private:
    struct Part { int first, around, along, x, y, w, h; };
    std::vector<Point> rest_;
    std::vector<Bone> bones_;
    std::vector<Part> parts_;
    std::vector<std::pair<uint32_t, float>> jaw_, brows_;     // the points that go with his jaw and his brows, and how much
    void findFace();
    void build();
    void hew(const struct Film& film);
    void paint(const struct Film& film);
    void smooth();
    void fuse();
    std::vector<uint8_t> pack() const;     // what was hewn, to keep it
    bool unpack(const std::vector<uint8_t>& d);
    std::vector<Point> posed(const Stance& s, float neck = 0) const;
};

// What he does when nobody plays with him: he stands and carves, walks a few steps now and then, and turns to whoever comes near.
class Life {
public:
    V3 at;                                 // where he stands, y the ground
    float yaw = 0;                         // where he looks: 0 along z, more to the right
    Life(V3 home, float homeYaw, V3 other) : at(home), yaw(homeYaw), spots_{home, other}, yaws_{homeYaw, homeYaw} {}
    // solid: moves a place out of whatever stands there.
    void step(float dt, V3 you, const std::function<void(V3&)>& solid = {});
    // Whoever strikes him has him to fight; and he can be killed. fallen: as if that had been long ago; bare: his knife is gone.
    Duel duel;
    bool bare = false;
    void rouse() { angry_ = !dead_; }
    void calm() { angry_ = false; }
    void fall() { dead_ = true, angry_ = false, talks = false; }
    void fallen() { fall(), down_ = 1; }
    bool fights() const { return angry_; }
    bool dead() const { return dead_; }
    bool walks() const { return going_ > 0.3f; }
    // While he talks: he stops his work and turns to you. How far his mouth is open, his brows and how loud he is now.
    bool talks = false;
    float jaw = 0, brow = 0, loud = 0;
    // His points, in the room.
    std::vector<Farmer::Point> now(const Farmer& f, const std::function<float(float, float)>& ground);

private:
    V3 spots_[2];
    float yaws_[2];
    int to_ = 0;
    float clock_ = 0, waited_ = 0, phase_ = 0, going_ = 0, turning_ = 0, headYaw_ = 0, headPitch_ = 0, talk_ = 0, work_ = 0, stress_ = 0, fight_ = 0, down_ = 0;
    bool angry_ = false, dead_ = false;
};
