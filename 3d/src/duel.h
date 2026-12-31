// Whoever fights you: when he lifts his weapon, when it comes down, and when he leaves himself open.
#pragma once
#include <algorithm>
#include <cstdint>

class Duel {
public:
    static constexpr float LIFTS = 0.55f, HITS = 0.68f, OVER = 1.35f;     // of a blow, in seconds
    // reaches: whether you are near enough, and before him.
    void step(float dt, bool reaches) {
        hurt_ = std::max(0.f, hurt_ - dt), steady_ = std::max(0.f, steady_ - dt), pause_ = std::max(0.f, pause_ - dt);
        if (at_ >= 0) { if ((at_ += dt) > OVER) at_ = -1, pause_ = 0.7f + 0.9f * roll(); }
        else if (reaches && hurt_ <= 0 && pause_ <= 0) at_ = 0, hit_ = false, blows_++;
    }
    bool lands() { if (at_ < HITS || hit_) return false; hit_ = true; return true; }   // once in each blow: whoever still stands there is hit
    bool strikes() const { return at_ >= 0; }
    bool hurt() const { return hurt_ > 0; }
    bool open() const { return at_ >= 0.12f; }                              // he can't parry while he strikes
    int blows() const { return blows_; }
    // He was hit. It stops his blow, if the last time is long enough ago.
    void flinch() {
        if (steady_ > 0) return;
        hurt_ = 0.45f, steady_ = 2, pause_ = std::max(pause_, 0.5f);
        if (at_ < HITS) at_ = -1;
    }
    // How far the weapon is lifted for the blow, and then how far it has come down; 0 to 1.
    float lifted() const { return at_ < 0 ? 0 : smooth(at_ / (LIFTS * 0.8f)) * (1 - down()); }
    float down() const { return at_ < LIFTS ? 0 : at_ < 0.90f ? smooth((at_ - LIFTS) / (HITS + 0.04f - LIFTS)) : 1 - smooth((at_ - 0.90f) / (OVER - 0.90f)); }
    float reels() const { return hurt_ / 0.45f; }

private:
    static float smooth(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
    float roll() { dice_ = dice_ * 1103515245u + 12345u; return float(dice_ >> 16 & 1023) / 1023; }
    float at_ = -1, pause_ = 0.6f, hurt_ = 0, steady_ = 0;
    bool hit_ = false;
    int blows_ = 0;
    uint32_t dice_ = 777;
};
