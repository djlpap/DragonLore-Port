// What the Dragon Knight does: he goes round his coffin and talks to whoever comes near; and he fights whoever strikes him, as his
// pictures in the game have it: he spits a ball of fire, throws two from his hands, or strikes with a blade of it; he rears up when he
// is hit, leaps out of a blow's way, and falls on his side in the end.
#pragma once
#include "dragon.h"
#include "gpu.h"
#include <deque>

// His balls of fire, on their way.
class Fires {
public:
    void fly(V3 from, V3 to, float speed, float size, int blow);
    // stops: whether something stands there; hits: you were hit, by that blow.
    void step(float dt, V3 you, const std::function<bool(V3)>& stops, const std::function<void(int)>& hits);
    void show(std::vector<Gpu::Flare>& flares, std::vector<Gpu::Glow>& lights) const;
    bool none() const { return balls_.empty(); }
    void clear() { balls_.clear(); }

private:
    struct Ball { V3 at, way; float size, age = 0, gone = -1; int blow = 0, own = 0; };      // gone: how long ago it burst
    std::vector<Ball> balls_;
    int made_ = 0;
};

class Watcher {
public:
    V3 at;
    float yaw = 0;
    float speaks = -1;                            // how far his mouth is open as he talks; less than 0: he doesn't
    explicit Watcher(std::vector<V3> round) : at(round[0]), round_(std::move(round)) {}
    // solid: moves a place out of whatever stands there; clear: whether nothing stands between you and him.
    void step(float dt, V3 you, bool talks, const std::function<void(V3&)>& solid, bool clear = true);
    void roar() { roars_ = 1.9f; }
    bool roaring() const { return roars_ > 0; }
    bool walks() const { return going_ > 0.3f; }
    V3 head(float floor) const;                   // where his head is
    std::vector<Dragon::Point> now(const Dragon& d, float floor) const;

    // ---- fighting
    enum Act { NOTHING, SPITS, THROWS, SLASHES, HURT, LEAPS };
    bool fights() const { return angry_; }
    bool dead() const { return dead_; }
    void rouse() { if (!angry_ && !dead_) angry_ = true, pause_ = 0.9f, roar(); }
    void calm() { angry_ = false, act_ = NOTHING, trail_.clear(); }
    bool open() const { return act_ >= SPITS && act_ <= SLASHES && t_ > 0.15f; }        // he can't get out of the way while he strikes
    void flinch();                                // he was hit
    void leap() { if (act_ == NOTHING) begin(LEAPS); }
    void fall(const std::function<void(V3&)>& solid);         // he is dead (solid: as below, and out of you); fallen: that was long ago
    void fallen(const std::function<void(V3&)>& solid) { fall(solid), yaw += turnBy_, turnBy_ = 0, t_ = 9; }
    void begin(Act a);
    Act act() const { return act_; }
    int blow() const { return blow_; }            // which of his blows this is
    bool lands() { const bool l = lands_; lands_ = false; return l; }      // once in each: his blade comes to where you may stand
    static constexpr float REACH = 330;           // so far that goes
    // What he has thrown since the last time flies; what he holds is shown.
    void launch(Fires& f, V3 you, V3 goes, float floor);
    void show(std::vector<Gpu::Flare>& flares, std::vector<Gpu::Glow>& lights, float floor, V3 eye) const;
    std::vector<V3> lies() const;                 // the places that his body takes up, each about 30 wide

private:
    std::vector<V3> round_;
    size_t to_ = 1;
    float clock_ = 0, phase_ = 0, going_ = 0, turning_ = 0, near_ = 0, headYaw_ = 0, headPitch_ = 0, jaw_ = 0, roars_ = 0, rear_ = 0;
    Act act_ = NOTHING, last_ = NOTHING;
    float t_ = 0, pause_ = 0, steady_ = 0, side_ = 1, turnBy_ = 0;       // since when he does that; and until he strikes again, or can be thrown back
    bool angry_ = false, dead_ = false, lands_ = false, done_ = false;
    int blow_ = 0, thrown_ = 0;
    uint32_t dice_ = 4711;
    float roll() { dice_ = dice_ * 1103515245u + 12345u; return float(dice_ >> 16 & 1023) / 1023; }
    struct Edge { V3 from, to; float age; };
    mutable std::deque<Edge> trail_;              // where his blade was
    float along(V3 p) const;                      // on his round
    V3 on(float s) const;
    Dragon::Stance stance() const;
    V3 world(V3 p, float floor) const;
    void blade(float floor, V3& from, V3& to) const;
};
