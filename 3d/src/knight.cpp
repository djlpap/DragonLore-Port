#include "knight.h"
#include <algorithm>

namespace {
constexpr float PI = 3.14159265f;
float ease(float v, float a, float b) { const float q = std::clamp((v - a) / (b - a), 0.f, 1.f); return q * q * (3 - 2 * q); }
float turnTo(float from, float to) { return std::remainder(to - from, 2 * PI); }
// How long each of it takes, and when the fire leaves him or the blade comes down: as the game's pictures have it, 25 a second.
constexpr float LONG[] = {0, 1.6f, 1.8f, 1.6f, 0.8f, 1.15f}, SPIT = 1.02f, THROW = 1.24f, THROW2 = 1.36f, SLASH = 1.10f;
const V3 MOUTH{0, 91.5f, 111}, FIST[2] = {{4, 24, 41}, {-15.5f, 22, 56}};         // where the fire is, on his bones (right, left)
}  // namespace

// ---------------------------------------------------------------- his fire

void Fires::fly(V3 from, V3 to, float speed, float size, int blow) { balls_.push_back({from, unit(to - from) * speed, size, 0, -1, blow, made_++}); }

void Fires::step(float dt, V3 you, const std::function<bool(V3)>& stops, const std::function<void(int)>& hits) {
    for (Ball& b : balls_) {
        b.age += dt;
        if (b.gone >= 0) { b.gone += dt; continue; }
        for (int i = 0; i < 4 && b.gone < 0; i++) {      // (in small steps: it goes through nothing)
            b.at = b.at + b.way * (dt / 4);
            const float x = b.at.x - you.x, z = b.at.z - you.z;
            if (std::hypot(x, z) < 34 + b.size * 0.6f && std::fabs(b.at.y - you.y) < 75) { b.gone = 0, b.at = b.at - unit(b.way) * 25; hits(b.blow); }
            else if (b.age > 0.12f && stops(b.at)) b.gone = 0;
        }
        if (b.age > 4) b.gone = 0;
    }
    balls_.erase(std::remove_if(balls_.begin(), balls_.end(), [](const Ball& b) { return b.gone > 0.55f; }), balls_.end());
}

void Fires::show(std::vector<Gpu::Flare>& flares, std::vector<Gpu::Glow>& lights) const {
    using F = Gpu::Flare;
    for (const Ball& b : balls_) {
        const V3 back = unit(b.way) * -1.f, side = unit(cross(back, {0, 1, 0})), up = cross(side, back);
        if (b.gone < 0) {
            flares.push_back({F::BALL, b.at, b.size * 2, b.size * 2, b.own, 1, {}});
            for (int i = 1; i < 6; i++) {        // its tail
                const float k = float(i) / 6, big = b.size * (1 - k * 0.75f) * 2, w = b.age * 11 + float(i) * 2;
                if (float(i) * 0.03f > b.age) break;
                flares.push_back({F::BALL, b.at + back * (b.size * 0.75f * float(i)) + (side * std::sin(w) + up * std::cos(w * 1.3f)) * (b.size * 0.16f * k), big, big, b.own + i, 0.5f * (1 - k), {}});
            }
            for (int i = 0; i < 9; i++) {
                const float a = std::fmod(b.age * 1.7f + float(i) * 0.37f, 1.f), w = float(i) * 2.4f;
                flares.push_back({F::SPARK, b.at + back * (b.size * 5.5f * a) + (side * std::cos(w) + up * std::sin(w)) * (b.size * (0.5f + 0.9f * a)) - V3{0, 26 * a * a, 0}, 2.8f, 2.8f, i, 1 - a, {}});
            }
            lights.push_back({b.at, V3{9, 4.2f, 1.2f} * (b.size / 20), 900});
        } else {
            const float k = b.gone / 0.55f, out = 1 - (1 - k) * (1 - k);
            for (int i = 0; i < 3; i++) {
                const float w = float(i) * 2.1f + float(b.own), big = b.size * (2 + 3.4f * out);
                flares.push_back({F::BALL, b.at + (side * std::cos(w) + up * std::sin(w)) * (b.size * 0.9f * out), big, big, b.own + 7 * i, 0.85f * (1 - k) * (1 - k), {}});
            }
            for (int i = 0; i < 18; i++) {
                const float w = float(i) * 2.4f, h = 0.25f + 0.75f * std::fmod(float(i) * 0.618f, 1.f);
                flares.push_back({F::SPARK, b.at + (side * std::cos(w) + up * std::sin(w) + back * (0.9f - 0.5f * h)) * (b.size * 6.5f * h * out) - V3{0, 75 * k * k, 0}, 3, 3, i, 1 - k, {}});
            }
            lights.push_back({b.at + back * 20, V3{15, 7, 2} * (b.size / 20 * (1 - k) * (1 - k)), 1000});
        }
    }
}

// ---------------------------------------------------------------- what he does

float Watcher::along(V3 p) const {
    float best = 1e9f, s = 0, o = 0;
    for (size_t i = 0; i < round_.size(); i++) {
        const V3 a = round_[i], d = round_[(i + 1) % round_.size()] - a;
        const float l = std::hypot(d.x, d.z), t = std::clamp(((p.x - a.x) * d.x + (p.z - a.z) * d.z) / (l * l), 0.f, 1.f), far = std::hypot(p.x - a.x - d.x * t, p.z - a.z - d.z * t);
        if (far < best) best = far, o = s + t * l;
        s += l;
    }
    return o;
}
V3 Watcher::on(float s) const {
    float all = 0;
    for (size_t i = 0; i < round_.size(); i++) all += length(round_[(i + 1) % round_.size()] - round_[i]);
    s -= std::floor(s / all) * all;
    for (size_t i = 0;; i = (i + 1) % round_.size()) {
        const V3 a = round_[i], d = round_[(i + 1) % round_.size()] - a;
        if (s <= length(d)) return a + unit(d) * s;
        s -= length(d);
    }
}

void Watcher::begin(Act a) {
    act_ = a, t_ = 0, done_ = lands_ = false, thrown_ = 0;
    if (a >= SPITS && a <= SLASHES) blow_++, last_ = a;
}
void Watcher::flinch() {
    if (steady_ > 0) return;                      // (not again and again)
    begin(HURT), steady_ = 2.6f, pause_ = std::max(pause_, 0.35f), trail_.clear();
}
std::vector<V3> Watcher::lies() const {
    std::vector<V3> o;
    const float to = yaw + turnBy_ * (1 - ease(t_, 0.55f, 1.25f));       // (as he will lie, from the first)
    const V3 f{std::sin(to), 0, std::cos(to)}, r{f.z, 0, -f.x};
    for (float z : {-100.f, -60.f, -15.f, 30.f, 75.f, 112.f}) o.push_back(at + f * z - r * (side_ * 30));
    return o;
}
void Watcher::fall(const std::function<void(V3&)>& solid) {
    dead_ = true, angry_ = false, act_ = NOTHING, t_ = 0, speaks = -1, trail_.clear();
    // To which side, and how he turns as he falls: to where there is room for him.
    const float was = yaw;
    turnBy_ = 0;
    float best = 1e9f, bestYaw = yaw, side = 1;
    for (float turn : {1.1f, -1.1f, 0.7f, -0.7f, 1.5f, -1.5f, 0.3f, -0.3f, 2.1f, -2.1f})
        for (float s : {1.f, -1.f}) {
            yaw = was + turn, side_ = s;
            float bad = 3 * std::fabs(std::fabs(turn) - 1.1f) + (s * turn > 0 ? 0.f : 4.f);
            for (V3 p : lies()) for (float w : {-26.f, 26.f}) { const V3 a = p + V3{std::cos(yaw), 0, -std::sin(yaw)} * w; V3 q = a; solid(q), bad += length(q - a); }
            if (bad < best) best = bad, bestYaw = yaw, side = s;
        }
    yaw = was, turnBy_ = turnTo(was, bestYaw), side_ = side;
}

void Watcher::step(float dt, V3 you, bool talks, const std::function<void(V3&)>& solid, bool clear) {
    auto go = [&](float& v, float want, float speed) { v += std::clamp(want - v, -speed * dt, speed * dt); };
    t_ += dt, roars_ = std::max(0.f, roars_ - dt), steady_ = std::max(0.f, steady_ - dt);
    for (Edge& e : trail_) e.age += dt;
    while (!trail_.empty() && trail_.front().age > 0.16f) trail_.pop_front();
    if (dead_) {                                  // he goes down, and lies there
        const float k = ease(t_, 0.55f, 1.25f) - ease(t_ - dt, 0.55f, 1.25f);
        yaw = std::remainder(yaw + turnBy_ * k, 2 * PI);
        go(going_, 0, 3), go(turning_, 0, 3), headYaw_ *= std::exp(-dt * 3), headPitch_ *= std::exp(-dt * 3), rear_ = 0;
        jaw_ += ((t_ < 1.3f ? 1.1f : 0.35f) - jaw_) * (1 - std::exp(-dt * 7));
        return;
    }
    clock_ += dt * (angry_ ? 1.8f : 1);
    if (act_ != NOTHING && t_ > LONG[act_]) {
        if (act_ <= SLASHES) pause_ = 0.45f + 0.9f * roll();
        act_ = NOTHING;
    }
    const V3 d{you.x - at.x, 0, you.z - at.z};
    const float far = length(d), to = std::atan2(d.x, d.z);
    V3 way;
    bool walks;
    float off, still = 0;                         // still: how far he keeps from turning
    if (angry_) {
        near_ = 1, pause_ -= dt;
        // To you, or round his coffin, the shorter way, until he sees you.
        const float s = along(at), all = [&] { float l = 0; for (size_t i = 0; i < round_.size(); i++) l += length(round_[(i + 1) % round_.size()] - round_[i]); return l; }();
        const float ahead = std::remainder(along(you) - s, all);
        way = clear ? d : on(s + (ahead > 0 ? 170.f : -170.f)) - at;
        walks = act_ == NOTHING && roars_ < 0.9f && (!clear || far > (going_ > 0.1f ? 300.f : 380.f));
        if (!clear && length(way) < 40) way = d;
        off = turnTo(yaw, walks ? std::atan2(way.x, way.z) : to);
        const float gone = act_ == SPITS ? SPIT - 0.25f : act_ == THROWS ? THROW - 0.25f : act_ == SLASHES ? SLASH - 0.35f : act_ == HURT || act_ == LEAPS ? 0.f : 9.f;
        still = t_ > gone ? 0.85f : 0;
        if (act_ == NOTHING && pause_ <= 0 && roars_ < 0.4f && clear && std::fabs(turnTo(yaw, to)) < 0.35f && far < 1700) {
            const float r = roll();
            begin(far < 290 ? r < 0.72f ? SLASHES : SPITS : last_ == SPITS ? r < 0.7f ? THROWS : SPITS : r < 0.7f ? SPITS : THROWS);
        }
        if (act_ == SLASHES && !done_ && t_ > SLASH) done_ = lands_ = true;
    } else {
        near_ = talks || roars_ > 0 || far < (near_ > 0.5f ? 620.f : 470.f) ? 1.f : 0.f;
        while (std::hypot(round_[to_].x - at.x, round_[to_].z - at.z) < 70) to_ = (to_ + 1) % round_.size();
        way = {round_[to_].x - at.x, 0, round_[to_].z - at.z};
        walks = near_ < 0.5f;
        off = turnTo(yaw, walks ? std::atan2(way.x, way.z) : to);
    }
    const bool turns = std::fabs(off) > (turning_ > 0.05f || walks ? 0.05f : angry_ ? 0.12f : 0.45f);
    const float quick = angry_ ? 1.9f : 0.95f;
    go(turning_, turns && still < 0.5f ? 1.f : 0.f, angry_ ? 5.f : 2.5f);
    yaw = std::remainder(yaw + std::clamp(off, -quick * dt, quick * dt) * turning_, 2 * PI);
    go(going_, walks && std::fabs(off) < (angry_ ? 0.8f : 1.1f) ? 1.f : 0.f, angry_ ? 2.6f : 1.5f);
    const float pace = angry_ ? 1.35f : 0.72f;    // double steps a second
    if (going_ > 0 || turning_ > 0) phase_ += dt * pace * std::max(going_, turning_ * 0.8f), phase_ -= std::floor(phase_);
    const V3 ahead{std::sin(yaw), 0, std::cos(yaw)};
    at = at + ahead * (Dragon::STRIDE * Dragon::WIDE * pace * going_ * dt);
    if (act_ == HURT) at = at - ahead * (150 * (1 - ease(t_, 0, 0.5f)) * dt);        // it throws him back
    if (act_ == LEAPS) at = at - ahead * (190 * std::sin(PI * ease(t_, 0.15f, 0.75f)) * dt);
    solid(at);
    if (angry_)                                   // his head and his tail go through nothing either
        for (float on_ : {86.f, -60.f}) { const V3 p = at + ahead * on_; V3 q = p; solid(q), at = at + (q - p) * 0.6f; }
    const float seen = turnTo(yaw, to), k = 1 - std::exp(-dt * (angry_ ? 7.f : 3.5f));
    const bool looks = far < (angry_ ? 3000.f : 900.f) && std::fabs(seen) < 1.7f;
    headYaw_ += ((looks ? std::clamp(seen, -1.1f, 1.1f) : 0.f) - headYaw_) * k;
    const float high = Dragon::HEAD_HIGH * Dragon::TALL, rise = std::atan2(you.y - at.y - high, std::max(60.f, far - Dragon::HEAD_ON * Dragon::WIDE));
    headPitch_ += ((looks ? std::clamp(rise, -0.5f, 0.4f) + 0.06f : 0.f) - headPitch_) * k;
    const float roar = roars_ > 0 ? std::sin(PI * std::min(1.f, (1.9f - roars_) / 1.9f)) : 0;
    rear_ += (roar - rear_) * (1 - std::exp(-dt * 8));
    const float wide = act_ == SPITS ? 1.15f * ease(t_, 0.45f, 0.95f) * (1 - ease(t_, 1.25f, 1.55f)) : act_ == THROWS ? 0.5f * ease(t_, 0.5f, 1.2f) : act_ == SLASHES ? 0.45f + 0.5f * ease(t_, 0.8f, 1.05f) * (1 - ease(t_, 1.2f, 1.5f)) : act_ == HURT ? 1.1f : 0;
    const float open = wide > 0 ? wide : speaks >= 0 && talks ? 0.10f + 0.55f * speaks : roar > 0 ? 1.1f * std::min(1.f, roar * 1.6f) : angry_ ? 0.22f : 0.05f;
    jaw_ += (open - jaw_) * (1 - std::exp(-dt * 16));
}

Dragon::Stance Watcher::stance() const {
    Dragon::Stance s;
    s.walk = std::max(going_ * going_ * (3 - 2 * going_), 0.45f * turning_), s.phase = phase_, s.headYaw = headYaw_, s.headPitch = headPitch_, s.jaw = jaw_, s.rear = rear_, s.flap = rear_, s.clock = clock_;
    if (angry_) s.flap = std::max(s.flap, 0.25f);
    auto hand = [&](int side, V3 p, float much) { s.hand[side] = {side ? -p.x : p.x, p.y, p.z}, s.grip[side] = much; };
    const float t = t_, out = 1 - ease(t, LONG[act_] - 0.4f, LONG[act_]);     // (and back to how he stands)
    if (dead_) {
        const float up = ease(t, 0, 0.45f) * (1 - ease(t, 0.7f, 1.2f)), down = std::pow(std::clamp((t - 0.55f) / 0.65f, 0.f, 1.f), 2.2f);
        s.rear = up, s.flap = 0.9f * up, s.headPitch = 0.5f * up, s.side = side_;
        s.lie = down - 0.045f * std::sin(PI * std::clamp((t - 1.2f) / 0.28f, 0.f, 1.f));      // (he strikes the ground, and gives a little)
        const float g = ease(t, 0.1f, 0.5f);
        hand(0, mix(V3{38, 6, 34}, V3{17, -22, 46}, s.lie), g), hand(1, mix(V3{38, 14, 34}, V3{21, -6, 50}, s.lie), g);
        s.headYaw = headYaw_ * (1 - s.lie), s.twist = 0.25f * up;
        return s;
    }
    if (act_ == SPITS) {                          // he turns aside and draws his neck back; then his head comes forward, and the fire with it
        const float back = ease(t, 0, 0.6f) * (1 - ease(t, 0.72f, 0.98f)), on_ = ease(t, 0.74f, 1.02f) * out;
        s.lunge = -0.75f * back + 1.05f * on_, s.twist = 0.42f * back - 0.08f * on_, s.headYaw = headYaw_ - 0.35f * back, s.flap = 0.35f + 0.6f * back;
        s.headPitch = headPitch_ + 0.10f * on_;
        hand(0, {24, -12, 46}, 0.8f * std::max(back, on_)), hand(1, {24, -10, 48}, 0.8f * std::max(back, on_));
    } else if (act_ == THROWS) {                  // his arms go out, a fire grows over each hand, and he throws them
        const float wide = ease(t, 0, 0.5f) * (1 - ease(t, THROW - 0.16f, THROW + 0.05f)), on_ = ease(t, THROW - 0.16f, THROW + 0.05f) * out;
        const V3 side{43, 4, 33}, front{19, 1, 62};
        const float g = std::max(wide, on_);
        const V3 p = mix(side, front, on_ / std::max(0.01f, wide + on_));
        hand(0, p, g), hand(1, p, g);
        s.rear = std::max(s.rear, 0.35f * wide), s.lunge = -0.25f * wide + 0.45f * on_, s.flap = 0.3f + 0.6f * wide;
    } else if (act_ == SLASHES) {                 // the blade grows in his left hand, held far out; then it sweeps across
        const float lift = ease(t, 0, 0.5f) * out, a = -1.45f + 2.25f * ease(t, 0.82f, 1.22f) - 0.7f * ease(t, 1.3f, 1.6f);
        s.hand[1] = V3{-13 + 36 * std::sin(a), 3, 26 + 33 * std::cos(a)}, s.grip[1] = lift;
        hand(0, {33, -4, 36}, 0.8f * lift);
        s.twist = (-0.45f + 0.95f * ease(t, 0.78f, 1.18f)) * lift, s.headYaw = headYaw_ - s.twist * 0.8f, s.flap = 0.35f, s.lunge = -0.25f * lift + 0.35f * ease(t, 0.85f, 1.1f) * lift;
    } else if (act_ == HURT) {
        const float k = ease(t, 0, 0.14f) * (1 - ease(t, 0.45f, 0.8f));
        s.rear = std::max(s.rear, 0.75f * k), s.twist = 0.35f * k, s.headPitch = headPitch_ + 0.4f * k, s.headYaw = headYaw_ + 0.5f * k, s.flap = 0.3f + 0.5f * k;
        hand(0, {44, 10, 30}, k), hand(1, {24, -4, 36}, k);
    } else if (act_ == LEAPS) {
        const float a = std::clamp((t - 0.17f) / 0.58f, 0.f, 1.f), sink = ease(t, 0, 0.12f) * (1 - ease(t, 0.12f, 0.2f)) + 0.8f * ease(t, 0.74f, 0.8f) * (1 - ease(t, 0.84f, 1.1f));
        s.hop = 4 * a * (1 - a) * 44 - 7 * sink, s.flap = 0.25f + 0.75f * std::sin(PI * a) , s.walk *= 1 - std::min(1.f, 4 * a * (1 - a) * 3);
        const float g = std::sin(PI * a);
        hand(0, {40, 4, 34}, g), hand(1, {40, 4, 34}, g);
    }
    return s;
}

V3 Watcher::world(V3 p, float floor) const {
    const float c = std::cos(yaw), k = std::sin(yaw);
    p = {p.x * Dragon::WIDE, p.y * Dragon::TALL, p.z * Dragon::WIDE};
    return {at.x + p.x * c + p.z * k, floor + p.y, at.z + p.z * c - p.x * k};
}
V3 Watcher::head(float floor) const { return dead_ ? at : V3{at.x + std::sin(yaw + headYaw_ * 0.5f) * Dragon::HEAD_ON * Dragon::WIDE, floor + Dragon::HEAD_HIGH * Dragon::TALL, at.z + std::cos(yaw + headYaw_ * 0.5f) * Dragon::HEAD_ON * Dragon::WIDE}; }

std::vector<Dragon::Point> Watcher::now(const Dragon& d, float floor) const {
    const Dragon::Stance s = stance();
    std::vector<Dragon::Point> p = d.pose(s);
    const float c = std::cos(yaw), k = std::sin(yaw);
    for (auto& q : p) {
        if (s.lie > 0 && q.p.y < 2) q.p.y = 0.4f + 1.6f * std::exp((q.p.y - 2) / 14);      // (the ground holds him: what would be under it lies flat)
        q.n = unit(V3{q.n.x / Dragon::WIDE, q.n.y / Dragon::TALL, q.n.z / Dragon::WIDE});
        q.p = world(q.p, floor), q.n = {q.n.x * c + q.n.z * k, q.n.y, q.n.z * c - q.n.x * k};
    }
    return p;
}

// ---------------------------------------------------------------- the fire in his hands

void Watcher::launch(Fires& f, V3 you, V3 goes, float floor) {
    if (act_ != SPITS && act_ != THROWS) return;
    const Dragon::Stance s = stance();
    auto from = [&](Dragon::Bone b, V3 rest) { return world(Dragon::spot(s, b, rest), floor); };
    you.y -= 12;
    if (act_ == SPITS && !thrown_ && t_ > SPIT) thrown_ = 1, f.fly(from(Dragon::HEAD, MOUTH), you, 760, 21, blow_);
    // (one to where you are, one to where you will be)
    if (act_ == THROWS && thrown_ < 1 && t_ > THROW) thrown_ = 1, f.fly(from(Dragon::R_HAND, FIST[0]), you, 680, 15, blow_);
    if (act_ == THROWS && thrown_ < 2 && t_ > THROW2) {
        const V3 a = from(Dragon::L_HAND, FIST[1]);
        thrown_ = 2, f.fly(a, you + goes * std::min(0.9f, length(you - a) / 680 * 0.85f), 680, 15, blow_);
    }
}

void Watcher::blade(float floor, V3& from, V3& to) const {
    const Dragon::Stance s = stance();
    from = world(Dragon::spot(s, Dragon::L_HAND, FIST[1]), floor);
    const V3 elbow = world(Dragon::spot(s, Dragon::BODY, {-10, 62, 20}), floor);
    V3 way = unit(from - elbow);
    way.y = 0.10f;
    to = from + unit(way) * (118 * ease(t_, 0.3f, 0.75f) * (1 - ease(t_, 1.3f, 1.5f)));
}

void Watcher::show(std::vector<Gpu::Flare>& flares, std::vector<Gpu::Glow>& lights, float floor, V3 eye) const {
    using F = Gpu::Flare;
    if (act_ < SPITS || act_ > SLASHES) return;
    const Dragon::Stance s = stance();
    auto ball = [&](Dragon::Bone b, V3 rest, V3 more, float size, int own) {
        if (size < 0.5f) return;
        const V3 p = world(Dragon::spot(s, b, rest), floor) + more;
        flares.push_back({F::BALL, p, size * 2, size * 2, own, 1, {}});
        lights.push_back({p, V3{9, 4.2f, 1.2f} * (size / 20), 800});
    };
    if (act_ == SPITS && !thrown_) ball(Dragon::HEAD, MOUTH, {}, 21 * ease(t_, 0.55f, SPIT) * ease(t_, 0.5f, 0.8f), 40);
    if (act_ == THROWS) {
        const float big = 15 * ease(t_, 0.45f, 1.1f);
        if (thrown_ < 1) ball(Dragon::R_HAND, FIST[0], {0, big * 0.9f, 0}, big, 41);
        if (thrown_ < 2) ball(Dragon::L_HAND, FIST[1], {0, big * 0.9f, 0}, big, 42);
    }
    if (act_ != SLASHES || t_ < 0.3f || t_ > 1.5f) return;
    V3 a, b;
    blade(floor, a, b);
    trail_.push_back({a, b, 0});
    // Bent back as it goes, and with what one still sees of where it was.
    const V3 was = trail_.front().to, lag = (was - b) * 0.16f;
    constexpr int MANY = 12;
    V3 line[MANY + 1];
    for (int i = 0; i <= MANY; i++) { const float k = float(i) / MANY; line[i] = mix(a, b, k) + lag * (k * k) + V3{0, 14 * k * (1 - k), 0}; }
    for (int i = 0; i < MANY; i++) {
        const V3 p = line[i], q = line[i + 1];
        auto wide = [&](V3 at_, int n) { return unit(cross(line[std::min(MANY, n + 1)] - line[std::max(0, n - 1)], eye - at_)) * 9.f; };
        const V3 u = wide(p, i), v = wide(q, i + 1);
        flares.push_back({F::BLADE, {}, -1, 1, 3, 1, {p - u, q - v, p + u, q + v}, float(i) / MANY, float(i + 1) / MANY});
    }
    for (size_t i = 1; i < trail_.size(); i++) {
        const Edge &p = trail_[i - 1], &q = trail_[i];
        flares.push_back({F::TRAIL, {}, p.age / 0.16f, q.age / 0.16f, 5, 1, {p.from, p.to, q.from, q.to}, 0, 1});
    }
    const float strong = length(b - a) / 118;
    lights.push_back({mix(a, b, 0.5f) + V3{0, 8, 0}, V3{9, 4.2f, 1.2f} * strong, 800});
}
