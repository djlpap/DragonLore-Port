#include "dragon.h"
#include "bigview.h"
#include "cache.h"
#include "hnm.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <stdexcept>

namespace {
constexpr float PI = 3.14159265f;
constexpr int MANY = Dragon::MANY;
constexpr int PARENT[MANY] = {-1, Dragon::BODY, Dragon::NECK, Dragon::NECK2, Dragon::HEAD, Dragon::BODY, Dragon::PELVIS, Dragon::TAIL, Dragon::TAIL2, Dragon::PELVIS, Dragon::R_THIGH, Dragon::R_SHIN, Dragon::PELVIS, Dragon::L_THIGH, Dragon::L_SHIN,
    Dragon::BODY, Dragon::R_ARM, Dragon::R_FORE, Dragon::BODY, Dragon::L_ARM, Dragon::L_FORE, Dragon::BODY, Dragon::R_WING, Dragon::R_WING2, Dragon::BODY, Dragon::L_WING, Dragon::L_WING2};
// Where each bone's joint is in the pictures that he is made after: the eleventh of his walk, from all eight sides. (His right leg is ahead.)
const V3 JOINT[MANY] = {{0, 60, 0}, {0, 70, 37}, {0, 87, 52}, {0, 99, 73}, {0, 93.5f, 80}, {0, 59, -14}, {0, 59.5f, -38}, {0, 54, -66}, {0, 34.3f, -82}, {18, 58.5f, -11}, {15.7f, 35.9f, -2.3f}, {16.9f, 9, 3.2f}, {-19, 59, -11}, {-21.5f, 34.8f, -14}, {-20, 8, -21.8f},
    {14, 61.5f, 22}, {14.4f, 46, 19.2f}, {7, 29, 33}, {-13.5f, 61.5f, 26}, {-14.6f, 44.5f, 29}, {-15.2f, 30, 47.5f}, {8.4f, 74, 19}, {18.4f, 91.5f, -31}, {11.7f, 121.4f, 44.4f}, {-8.4f, 74, 19}, {-18.4f, 91.5f, -31}, {-11.7f, 121.4f, 44.4f}};

constexpr int FRAMES = 40, SIDES = 8, FIRST = 1, THAT = 10;          // the pictures of him walking: 40 of a double step from each side; the one of each that he is made after
constexpr float AWAY = 276.8f, FOCAL = 270.7f, MID_X = 159.9f, MID_Y = 99.94f, HIGH = 75.5f;       // their camera

struct Eye {                                // on one of the eight sides of him
    float c, s;
    explicit Eye(int side) : c(std::cos(float(side) * PI / 4)), s(-std::sin(float(side) * PI / 4)) {}
    Seen see(V3 p) const {
        p.x += 0.5f, p.z += 2.5f;
        const float z = AWAY - (p.x * s + p.z * c), k = FOCAL / z;
        return {MID_X - (p.x * c - p.z * s) * k, MID_Y - (p.y - HIGH) * k, z};
    }
    V3 at() const { return {s * AWAY - 0.5f, HIGH, c * AWAY - 2.5f}; }
    V3 way(float x, float y) const { const float a = (MID_X - x) / FOCAL, b = (MID_Y - y) / FOCAL; return {a * c - s, b, -a * s - c}; }     // from there through that point of the picture
};

float ease(float v, float a, float b) { const float q = std::clamp((v - a) / (b - a), 0.f, 1.f); return q * q * (3 - 2 * q); }
struct Dice {
    uint32_t s;
    float operator()() { s ^= s << 13, s ^= s >> 17, s ^= s << 5; return float(s >> 8) / 16777216.f; }
    float operator()(float a, float b) { return a + (b - a) * (*this)(); }
};

// ---------------------------------------------------------------- how his bones lie

struct Bones { Turn turn[MANY]; V3 at[MANY]; };
// The shortest turn from one way to another.
Turn onto(V3 a, V3 b) {
    a = unit(a), b = unit(b);
    const V3 n = cross(a, b);
    const float s = length(n), c = dot(a, b);
    return s < 1e-5f ? turned({}) : turned(n * (std::atan2(s, c) / s));
}

Bones set(const Dragon::Stance& s) {
    Bones b;
    V3 turn[MANY];
    const float walk = s.walk, still = 1 - walk, a = 2 * PI * s.phase, breath = std::sin(s.clock * 1.5f);
    const float lean = -walk * std::cos(2 * a);        // between two steps he is lower, and leans ahead
    turn[Dragon::BODY] = {0.05f * lean - 0.42f * s.rear, 0.05f * walk * std::sin(a), 0.045f * walk * std::cos(a)};
    turn[Dragon::PELVIS] = {0.25f * s.rear, -0.09f * walk * std::sin(a), -0.06f * walk * std::cos(a)};
    const float sway = std::sin(s.clock * 0.8f);
    turn[Dragon::NECK] = {0.15f * lean + 0.05f * walk - 0.12f * s.rear + 0.02f * breath * still, s.headYaw * 0.30f + 0.03f * sway * still, 0};
    turn[Dragon::NECK2] = {s.headPitch * -0.25f - 0.10f * s.rear + 0.10f * lean + 0.015f * breath * still, s.headYaw * 0.34f + 0.05f * std::sin(s.clock * 0.8f - 0.8f) * still, 0};
    turn[Dragon::HEAD] = {s.headPitch * -0.75f + 0.45f * s.rear - 0.20f * lean - 0.09f * s.jaw, s.headYaw * 0.36f + 0.04f * std::sin(s.clock * 0.8f - 1.5f) * still, 0.05f * std::sin(s.clock * 0.53f) * still};
    turn[Dragon::JAW] = {0.03f + 0.55f * s.jaw + 0.015f * breath, 0, 0};
    const float t = s.clock * 1.1f;
    turn[Dragon::TAIL] = {0.03f * walk * std::sin(2 * a) - 0.10f * s.rear, 0.10f * std::sin(t) * still + 0.12f * walk * std::sin(a - 0.6f) + s.tail * 0.2f, 0};
    turn[Dragon::TAIL2] = {0.04f * walk * std::sin(2 * a - 0.8f), 0.16f * std::sin(t - 0.8f) * still + 0.16f * walk * std::sin(a - 1.4f) + s.tail * 0.3f, 0};
    turn[Dragon::TAIL3] = {0.06f * walk * std::sin(2 * a - 1.6f), 0.22f * std::sin(t - 1.6f) * still + 0.20f * walk * std::sin(a - 2.2f) + s.tail * 0.3f, 0};
    for (int side = 0; side < 2; side++) {
        const float m = side ? -1.f : 1.f;
        const int w = side ? Dragon::L_WING : Dragon::R_WING;
        const float beat = 0.045f * breath * still + - 0.22f * lean ;
        // (up: spread out to the sides, and high)
        turn[w] = {-0.10f * beat - 0.10f * s.flap, m * -0.10f * s.flap, m * (0.55f * beat + 0.05f - 0.42f * s.flap)};
        turn[w + 1] = {-0.18f * beat + 0.15f * s.flap, m * -0.15f * s.flap, m * (0.25f * beat - 0.15f * s.flap)};
        turn[w + 2] = {0.12f * s.flap, m * -0.55f * s.flap, m * 0.10f * beat};
    }
    for (int i = 0; i < MANY; i++) {
        const int up = PARENT[i];
        if (up < 0) b.turn[i] = turned(turn[i]), b.at[i] = JOINT[i] + V3{0, -1.2f + 0.5f * breath * still + - 2.6f * lean - 1.5f * walk + 5 * s.rear, -4 * s.rear};
        else b.at[i] = b.at[up] + b.turn[up] * (JOINT[i] - JOINT[up]), b.turn[i] = b.turn[up] * turned(turn[i]);
    }
    // Two bones from a joint so that their end is where it is to be; bend: which way the joint between goes.
    auto reach = [&](int one, V3 goal, V3 bend) {
        const V3 from = b.at[one];
        const float l1 = length(JOINT[one + 1] - JOINT[one]), l2 = length(JOINT[one + 2] - JOINT[one + 1]);
        V3 d = goal - from;
        const float far = std::min(length(d), (l1 + l2) * 0.995f);
        d = unit(d), goal = from + d * far;
        const float x = (l1 * l1 - l2 * l2 + far * far) / (2 * far), y = std::sqrt(std::max(0.f, l1 * l1 - x * x));
        const V3 mid = from + d * x + unit(bend - d * dot(bend, d)) * y;
        b.turn[one] = onto(JOINT[one + 1] - JOINT[one], mid - from), b.turn[one + 1] = onto(JOINT[one + 2] - JOINT[one + 1], goal - mid);
        b.at[one + 1] = mid, b.at[one + 2] = goal;
    };
    for (int side = 0; side < 2; side++) {
        const float m = side ? -1.f : 1.f, p = s.phase + (side ? 0.5f : 0.f), q = p - std::floor(p);
        // On the ground for a little more than half of the time, then up and ahead.
        constexpr float DOWN_ = 0.56f, FAR = Dragon::STRIDE * DOWN_ / 2;
        const float lift = q > DOWN_ ? std::sin(PI * (q - DOWN_) / (1 - DOWN_)) : 0, g = (q - DOWN_) / (1 - DOWN_);
        const float z = q < DOWN_ ? FAR - 2 * FAR * q / DOWN_ : -FAR + 2 * FAR * (g * g * (3 - 2 * g));
        const int leg = side ? Dragon::L_THIGH : Dragon::R_THIGH, foot = leg + 2;
        const V3 stands{m * 18.5f, 8.2f, side ? -14.f : -4.f};
        const V3 goal = mix(stands, V3{m * 16.5f, 8.2f + 9 * lift, -9 + z}, walk);
        reach(leg, goal, {m * 0.12f, 0, 1});
        const float tip = walk * (q > DOWN_ ? 0.75f * std::sin(PI * std::min(1.f, g * 1.25f)) - 0.2f * ease(g, 0.7f, 1) : 0.45f * ease(q, DOWN_ - 0.16f, DOWN_));
        b.turn[foot] = turned({tip, m * 0.08f, 0});
        if (tip > 0 && q < DOWN_) b.at[foot].y += 0;       // (on his toes: the heel is up)
        const int arm = side ? Dragon::L_ARM : Dragon::R_ARM;
        const float hang = std::sin(a + (side ? PI : 0)) * walk;
        const V3 hand = b.at[Dragon::BODY] + b.turn[Dragon::BODY] * V3{m * (11.5f + 1.5f * s.rear * 6), -23 + 0.8f * breath * still + 1.5f * hang + 14 * s.rear, 44 - 7 * hang + 4 * s.rear};
        reach(arm, hand, {m * 0.35f, -0.4f, -1});
        b.turn[arm + 2] = b.turn[arm + 1] * turned({0.10f + 0.05f * breath * still - 0.3f * s.rear, 0, 0});
    }
    return b;
}

struct Skinner {
    Turn turn[MANY];
    V3 at[MANY];
    explicit Skinner(const Dragon::Stance& s) {
        const Bones b = set(s);
        for (int i = 0; i < MANY; i++) turn[i] = b.turn[i], at[i] = b.at[i] - b.turn[i] * JOINT[i];
    }
    V3 way(V3 n, const Dragon::Hold& h) const {
        V3 o;
        for (int k = 0; k < 4 && h.much[k] > 0; k++) o = o + turn[h.bone[k]] * n * h.much[k];
        return o;
    }
    V3 place(V3 p, const Dragon::Hold& h) const {
        V3 o;
        for (int k = 0; k < 4 && h.much[k] > 0; k++) o = o + (turn[h.bone[k]] * p + at[h.bone[k]]) * h.much[k];
        return o;
    }
};

// ---------------------------------------------------------------- his shape

// He is made of limbs with round ends that run into one another, each on its bone, where they are in those pictures. fine: his head,
// his hands and his feet, which run into one another less.
struct Part { int bone; V3 a, b; float ra, rb; bool fine; };
const std::vector<Part>& parts() {
    static const std::vector<Part> all = [] {
        std::vector<Part> o;
        auto one = [&](int bone, V3 a, V3 b, float ra, float rb, bool fine = false) { o.push_back({bone, a, b, ra, rb, fine}); };
        auto two = [&](int bone, V3 a, V3 b, float ra, float rb, bool fine = false) { one(bone, a, b, ra, rb, fine), one(bone, {-a.x, a.y, a.z}, {-b.x, b.y, b.z}, ra, rb, fine); };
        // His trunk: deep in the chest, slender before the hips; a ridge along his back.
        one(Dragon::BODY, {0, 61.5f, 23}, {0, 60, 4}, 13, 13.4f), one(Dragon::BODY, {0, 64, 28}, {0, 66.5f, 10}, 10.5f, 8.5f);
        two(Dragon::BODY, {7.5f, 63, 23}, {5, 61, 2}, 9, 9.5f);
        one(Dragon::PELVIS, {0, 59.6f, -2}, {0, 60, -20}, 12.6f, 10.8f), two(Dragon::PELVIS, {8.5f, 60, -10}, {5, 59.5f, -22}, 9.5f, 8);
        one(Dragon::PELVIS, {0, 60, -20}, {0, 60, -38}, 10.8f, 7.6f);
        one(Dragon::NECK, {0, 67, 33}, {0, 76, 43}, 9.2f, 7), one(Dragon::NECK, {0, 76, 43}, {0, 87, 52}, 7, 5.4f);
        one(Dragon::NECK2, {0, 87, 52}, {0, 95.5f, 61}, 5.4f, 4.7f), one(Dragon::NECK2, {0, 95.5f, 61}, {0, 99, 73}, 4.7f, 4.8f);
        one(Dragon::TAIL, {0, 60, -38}, {0, 58.6f, -53}, 7.6f, 5.6f), one(Dragon::TAIL, {0, 58.6f, -53}, {0, 54, -66}, 5.6f, 5);
        one(Dragon::TAIL2, {0, 54, -66}, {0, 46, -75}, 5, 4.5f), one(Dragon::TAIL2, {0, 46, -75}, {0, 34.3f, -82}, 4.5f, 3.3f);
        one(Dragon::TAIL3, {0, 34.3f, -82}, {0, 25.5f, -89.5f}, 3.3f, 2.4f), one(Dragon::TAIL3, {0, 25.5f, -89.5f}, {0, 20.6f, -99.5f}, 2.4f, 1.6f), one(Dragon::TAIL3, {0, 20.6f, -99.5f}, {0, 19.6f, -114}, 1.6f, 0.6f);
        // His head: the skull, a long muzzle with a hooked tip, ridges over the eyes, the jaw under it.
        one(Dragon::HEAD, {0, 99.5f, 75}, {0, 98.6f, 87}, 5.6f, 5, true), two(Dragon::HEAD, {2.6f, 98.5f, 76}, {2.6f, 97.4f, 88}, 4.4f, 3.6f, true);
        one(Dragon::HEAD, {0, 97.5f, 88}, {0, 94.6f, 105}, 3.8f, 2.2f, true), two(Dragon::HEAD, {2.4f, 95.4f, 88}, {1.2f, 93.4f, 104.5f}, 2.7f, 1.6f, true);
        one(Dragon::HEAD, {0, 94.4f, 105}, {0, 91.2f, 109}, 1.9f, 0.7f, true), two(Dragon::HEAD, {1.3f, 95.6f, 103.6f}, {1.1f, 95, 105.4f}, 1.1f, 0.9f, true);
        two(Dragon::HEAD, {4.2f, 101.4f, 90}, {6.4f, 103.8f, 79}, 1.5f, 2.1f, true), two(Dragon::HEAD, {5.6f, 97, 76}, {5.4f, 95.8f, 83}, 2.6f, 2, true);
        one(Dragon::JAW, {0, 92.6f, 80}, {0, 89.8f, 93}, 3, 2, true), two(Dragon::JAW, {4, 93.4f, 79}, {1.6f, 90.2f, 95}, 2.1f, 1.2f, true), one(Dragon::JAW, {0, 89.8f, 93}, {0, 89.6f, 102}, 2, 1.1f, true);
        for (int side = 0; side < 2; side++) {
            const float m = side ? -1.f : 1.f;
            // His legs: a strong thigh, the shin, a foot on three long toes and one behind.
            const int t = side ? Dragon::L_THIGH : Dragon::R_THIGH, s = t + 1, f = t + 2, u = side ? Dragon::L_ARM : Dragon::R_ARM, e = u + 1, h = u + 2;
            const V3 hip = JOINT[t], knee = JOINT[s], ankle = JOINT[f], shoulder = JOINT[u], elbow = JOINT[e], wrist = JOINT[h];
            one(t, hip, mix(hip, knee, 0.55f) + V3{0, 0, 2}, 9.2f, 8), one(t, mix(hip, knee, 0.5f) + V3{0, 0, 1.5f}, knee, 7.8f, 5.6f);
            one(s, knee, mix(knee, ankle, 0.35f) + V3{0, 0, -2.2f}, 5.6f, 5.4f), one(s, mix(knee, ankle, 0.35f) + V3{0, 0, -2}, ankle, 5.2f, 3.4f);
            one(f, ankle, ankle + V3{0, -4.6f, 4}, 3.6f, 3.2f, true);
            for (int i = -1; i <= 1; i++) one(f, ankle + V3{float(i) * 1.4f, -4.6f, 3}, ankle + V3{float(i) * 5.4f, -6.2f, 13 - 1.6f * float(i * i)}, 2.6f, 1.5f, true);
            one(f, ankle + V3{0, -4, 0}, ankle + V3{0, -6.2f, -6}, 2.4f, 1.3f, true);
            // His arms, and hands with three fingers and a thumb.
            one(u, shoulder, elbow, 6, 4), one(e, elbow, mix(elbow, wrist, 0.35f), 4.1f, 3.9f), one(e, mix(elbow, wrist, 0.35f), wrist, 3.9f, 2.6f);
            const V3 on = unit(wrist - elbow), out = unit(V3{m, 0, 0} - on * (m * on.x)), down = cross(on, out) * (cross(on, out).y > 0 ? -1.f : 1.f);
            one(h, wrist, wrist + on * 5, 2.7f, 2.7f, true);
            for (int i = 0; i < 4; i++) {
                const float a = (float(i) - 1.5f) / 1.5f;
                const V3 from = wrist + on * (i == 0 ? 2.f : 4.6f) + out * (2.2f * a * m * m), way = unit(on + out * (0.42f * a) + down * 0.15f);
                one(h, from, from + way * 5.2f, 1.45f, 1.2f, true), one(h, from + way * 5.2f, from + way * 8 + down * 2.4f, 1.2f, 0.95f, true);
            }
            // The arm of his wing: from his back to the elbow behind him, and up to the wrist.
            const int w = side ? Dragon::L_WING : Dragon::R_WING;
            one(Dragon::BODY, {m * 6, 70, 18}, JOINT[w], 5, 3.4f);
            one(w, JOINT[w], mix(JOINT[w], JOINT[w + 1], 0.4f), 3.4f, 2.5f), one(w, mix(JOINT[w], JOINT[w + 1], 0.4f), JOINT[w + 1], 2.5f, 2.2f);
            one(w + 1, JOINT[w + 1], mix(JOINT[w + 1], JOINT[w + 2], 0.3f), 2.2f, 2.4f), one(w + 1, mix(JOINT[w + 1], JOINT[w + 2], 0.3f), JOINT[w + 2], 2.4f, 1.6f);
        }
        return o;
    }();
    return all;
}
float from(const Part& l, V3 p) {
    const V3 d = l.b - l.a, q = p - l.a;
    const float t = std::clamp(dot(q, d) / dot(d, d), 0.f, 1.f);
    return length(q - d * t) - (l.ra + (l.rb - l.ra) * t);
}
bool jaw(const Part& l) { return l.bone == Dragon::JAW; }
// How far a place is from his skin (inside: less than 0).
float field(V3 p) {
    constexpr float SOFT = 1.9f, SHARP = 0.62f, BOTH = 1.1f;
    float body = 0, fine = 0, low_ = 1e9f;        // (his jaw is by itself, but for its hinge)
    for (const Part& l : parts()) {
        const float d = from(l, p);
        if (d > 15) continue;
        if (jaw(l) && p.z > 84) { low_ = std::min(low_, d); continue; }
        (l.fine ? fine : body) += std::exp(-d / (l.fine ? SHARP : SOFT));
    }
    const float a = body > 1e-9f ? -SOFT * std::log(body) : 16, b = fine > 1e-9f ? -SHARP * std::log(fine) : 16, low = std::min(a, b);
    return std::min(low - BOTH * std::log(std::exp(-(a - low) / BOTH) + std::exp(-(b - low) / BOTH)), low_);
}

constexpr int SIZE = 2048, EACH = 8, ACROSS = SIZE / EACH;      // each face of his skin has so many of the texture's pixels, each way
constexpr int SWATCH = 64;                                      // at its end: what horns, claws and eyes are painted with
constexpr int WING_X = 104, WING_Y = 18, WING_W = 168, WING_H = 64, FINE = 4, WING_TOP = SIZE - SWATCH - WING_H * FINE - 8;      // and before that his wing, as his 91st picture has it: which part of that
enum { HORN, EYE, MOUTH, SWATCHES };
Dragon::Place swatch(int which, float u, float v) {
    return {(float(which * SWATCH) + 5 + u * float(SWATCH - 10)) / SIZE, (float(SIZE - SWATCH) + 5 + v * float(SWATCH - 10)) / SIZE};
}
Dragon::Place onFace(size_t face, float u, float v) {            // u, v: 0 to 1
    return {(float(face % size_t(ACROSS) * EACH) + 0.5f + u * float(EACH - 1)) / SIZE, (float(face / size_t(ACROSS) * EACH) + 0.5f + v * float(EACH - 1)) / SIZE};
}

// Scales: cells about points strewn through space. How far into its cell a place is (0: at its edge), and a number of the cell's own.
std::pair<float, float> scale(V3 p, float wide) {
    p = p * (1 / wide);
    const int ix = int(std::floor(p.x)), iy = int(std::floor(p.y)), iz = int(std::floor(p.z));
    float one = 9, two = 9, own = 0;
    for (int k = 0; k < 27; k++) {
        const int x = ix + k % 3 - 1, y = iy + k / 3 % 3 - 1, z = iz + k / 9 - 1;
        uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2246822519u;
        auto next = [&] { h = (h ^ (h >> 13)) * 1274126177u; return float((h ^ (h >> 16)) & 0xFFFF) / 65535; };
        const float a = next(), b = next(), c = next();
        const float d = length(p - V3{float(x) + 0.5f + 0.7f * (a - 0.5f), float(y) + 0.5f + 0.7f * (b - 0.5f), float(z) + 0.5f + 0.7f * (c - 0.5f)});
        if (d < one) two = one, one = d, own = next(); else two = std::min(two, d);
    }
    return {two - one, own};
}
}  // namespace

void Dragon::build() {
    // Cells, finer about his head; a point in each that his skin goes through, and a face wherever it goes between two.
    std::vector<float> X, Y, Z;
    for (float v = -40; v < 40; v += std::fabs(v) < 9 ? 0.85f : 1.1f) X.push_back(v);
    for (float v = -3; v < 128; v += v < 12 || (v > 84 && v < 108) ? 0.85f : 1.1f) Y.push_back(v);
    for (float v = -118; v < 114; v += v < 68 ? 1.1f : 0.75f) Z.push_back(v);
    const size_t nx = X.size(), ny = Y.size(), nz = Z.size();
    std::vector<float> f(nx * ny * nz);
    auto at = [&](size_t x, size_t y, size_t z) { return (z * ny + y) * nx + x; };
    spread(nz, [&](size_t z) { for (size_t y = 0; y < ny; y++) for (size_t x = 0; x < nx; x++) f[at(x, y, z)] = field({X[x], Y[y], Z[z]}); });
    std::vector<uint32_t> is(f.size(), ~0u);
    for (size_t z = 0; z + 1 < nz; z++)
        for (size_t y = 0; y + 1 < ny; y++)
            for (size_t x = 0; x + 1 < nx; x++) {
                float v[8];
                int in = 0;
                for (size_t i = 0; i < 8; i++) v[i] = f[at(x + (i & 1), y + (i >> 1 & 1), z + (i >> 2))], in += v[i] < 0;
                if (in == 0 || in == 8) continue;
                V3 sum;
                float n = 0;
                auto corner = [&](size_t c) { return V3{X[x + (c & 1)], Y[y + (c >> 1 & 1)], Z[z + (c >> 2)]}; };
                for (size_t i = 0; i < 8; i++)
                    for (size_t bit : {1u, 2u, 4u})
                        if (const size_t j = i | bit; j != i && (v[i] < 0) != (v[j] < 0)) sum = sum + mix(corner(i), corner(j), v[i] / (v[i] - v[j])), n++;
                is[at(x, y, z)] = uint32_t(rest_.size());
                rest_.push_back({sum * (1 / n), {}});
            }
    skin_ = uint32_t(rest_.size());
    for (size_t z = 1; z + 1 < nz; z++)
        for (size_t y = 1; y + 1 < ny; y++)
            for (size_t x = 1; x + 1 < nx; x++) {
                const float a = f[at(x, y, z)];
                auto face = [&](float b, size_t p, size_t q, size_t r, size_t s) {
                    if ((a < 0) != (b < 0)) for (size_t c : {p, q, r, s}) from_.push_back(is[c]);         // (in the order of a picture: two above, two below)
                };
                face(f[at(x + 1, y, z)], at(x, y - 1, z - 1), at(x, y, z - 1), at(x, y - 1, z), at(x, y, z));
                face(f[at(x, y + 1, z)], at(x - 1, y, z - 1), at(x, y, z - 1), at(x - 1, y, z), at(x, y, z));
                face(f[at(x, y, z + 1)], at(x - 1, y - 1, z), at(x, y - 1, z), at(x - 1, y, z), at(x, y, z));
            }
    faces_ = uint32_t(from_.size() / 4);
    // Which way each point looks, and which bones it goes with: those that are near.
    holds_.resize(rest_.size());
    spread(16, [&](size_t n) {
        for (size_t i = rest_.size() * n / 16; i < rest_.size() * (n + 1) / 16; i++) {
            const V3 p = rest_[i].p;
            constexpr float E = 0.35f;
            rest_[i].n = unit(V3{field(p + V3{E, 0, 0}) - field(p - V3{E, 0, 0}), field(p + V3{0, E, 0}) - field(p - V3{0, E, 0}), field(p + V3{0, 0, E}) - field(p - V3{0, 0, E})});
            float d[MANY], w[MANY], low = 1e9f, all = 0;
            std::fill(d, d + MANY, 1e9f);
            for (const Part& l : parts()) d[l.bone] = std::min(d[l.bone], from(l, p));
            const int own = int(std::min_element(d, d + MANY) - d);
            low = d[own];
            for (int k = 0; k < MANY; k++) {
                // (only a bone's neighbours pull at its skin: no arm at the leg beside it)
                const bool next = k == own || PARENT[k] == own || PARENT[own] == k || (PARENT[k] >= 0 && PARENT[k] == PARENT[own] && k < R_THIGH && own < R_THIGH);
                const float soft = k == JAW || own == JAW ? 0.5f : k == HEAD || own == HEAD ? 1.6f : 2.6f;
                w[k] = next ? std::exp(-(d[k] - low) / soft) : 0;
            }
            Hold& h = holds_[i];
            for (int k = 0; k < 4; k++) {
                const int b = int(std::max_element(w, w + MANY) - w);
                if (w[b] < 0.02f) break;
                h.bone[k] = uint8_t(b), h.much[k] = w[b], all += w[b], w[b] = 0;
            }
            for (float& v : h.much) v /= all;
        }
    });
    // (All faces the same way round.)
    for (size_t i = 0; i < size_t(faces_) * 4; i += 4) {
        uint32_t* c = &from_[i];
        const V3 v = cross(rest_[c[3]].p - rest_[c[0]].p, rest_[c[1]].p - rest_[c[2]].p);
        if (dot(v, rest_[c[0]].n) < 0) std::swap(c[0], c[1]), std::swap(c[2], c[3]);
    }
}

void Dragon::add() {
    auto point = [&](int bone, V3 p, V3 n, Place at) {
        rest_.push_back({p, unit(n)});
        Hold h;
        h.bone[0] = uint8_t(bone), h.much[0] = 1;
        holds_.push_back(h), from_.push_back(uint32_t(rest_.size() - 1)), places.push_back(at);
        return uint32_t(from_.size() - 1);
    };
    // Something pointed, along a curve through a, b and c.
    auto horn = [&](int bone, V3 a, V3 b, V3 c, float r, int which = HORN, float flat = 1, float knots = 0) {
        constexpr int ROUND = 14, UP = 22;
        auto on = [&](float t) { return a * ((1 - t) * (1 - t)) + (b * 2 - (a + c) * 0.5f) * (2 * t * (1 - t)) + c * (t * t); };
        for (int j = 0; j <= UP; j++) {
            const float t = float(j) / UP, thick = r * (1 - t * 0.97f) * (1 + knots * std::sin(t * 46) * (1 - t));
            const V3 w = unit(on(std::min(1.f, t + 0.02f)) - on(std::max(0.f, t - 0.02f))), side = unit(cross(w, std::fabs(w.x) < 0.8f ? V3{1, 0, 0} : V3{0, 0, 1})), other = cross(w, side);
            for (int i = 0; i <= ROUND; i++) {
                const float e = 2 * PI * float(i) / ROUND;
                const V3 n = side * std::cos(e) + other * (std::sin(e) * flat);
                const uint32_t d = point(bone, on(t) + n * thick, n + w * 0.12f, swatch(which, float(i) / ROUND, t));
                if (j && i) { const uint32_t k = d - 1, bb = d - ROUND - 1, a_ = bb - 1; for (uint32_t x : {a_, bb, k, bb, d, k}) tri.push_back(x); }
            }
        }
    };
    auto ball = [&](int bone, V3 p, V3 r, int which, V3 looks) {
        constexpr int ROUND = 24, UP = 14;
        const V3 z = unit(looks), x = unit(cross({0, 1, 0}, z)), y = cross(z, x);
        for (int j = 0; j <= UP; j++)
            for (int i = 0; i <= ROUND; i++) {
                const float a = 2 * PI * float(i) / ROUND, e = PI * float(j) / UP, w = std::min(1.f, e / (PI / 2)) * 0.5f;
                const V3 n = x * (std::cos(a) * std::sin(e)) + y * (std::sin(a) * std::sin(e)) + z * std::cos(e);
                const uint32_t d = point(bone, p + V3{n.x * r.x, n.y * r.y, n.z * r.z}, {n.x / r.x, n.y / r.y, n.z / r.z}, swatch(which, 0.5f + w * std::cos(a), 0.5f + w * std::sin(a)));
                if (j && i) { const uint32_t k = d - 1, bb = d - ROUND - 1, a_ = bb - 1; for (uint32_t q : {a_, bb, k, bb, d, k}) tri.push_back(q); }
            }
    };
    for (float s : {-1.f, 1.f}) {
        ball(HEAD, {s * 5.1f, 99.9f, 86}, {1.75f, 1.5f, 2.5f}, EYE, {s, 0.12f, 0.45f});
        horn(HEAD, {s * 5, 102.5f, 78}, {s * 9, 114, 64}, {s * 12.4f, 119.5f, 44}, 1.9f, HORN, 1, 0.10f);
        horn(HEAD, {s * 6.8f, 99, 76}, {s * 11, 102, 68}, {s * 14, 101.5f, 58}, 1.3f, HORN, 1, 0.08f);
        horn(HEAD, {s * 6.4f, 95.4f, 77}, {s * 10, 94, 71}, {s * 12, 90.5f, 63}, 1.1f);
        horn(JAW, {s * 2.4f, 89.8f, 86}, {s * 3.6f, 85.6f, 81}, {s * 4.4f, 84.5f, 75}, 0.9f), horn(JAW, {s * 1.4f, 88.6f, 95}, {s * 2, 85.6f, 91.5f}, {s * 2.4f, 84.8f, 87}, 0.7f);
        for (int i = 0; i < 9; i++) {              // his teeth
            const float t = float(i) / 8, z = 87.5f + 18.5f * t, x = s * (4.0f - 2.8f * t), l = i == 7 || i == 5 ? 3.1f : 1.9f + 0.4f * float(i % 2);
            horn(HEAD, {x, 93.7f - 1.7f * t, z}, {x * 1.06f, 93.7f - 1.7f * t - l * 0.55f, z + 0.1f}, {x * 1.02f, 93.6f - 1.7f * t - l, z - 0.3f}, 0.58f);
            if (i < 8) horn(JAW, {x * 0.86f, 91.2f - 0.6f * t, z - 1}, {x * 0.9f, 91.2f - 0.6f * t + l * 0.5f, z - 0.9f}, {x * 0.88f, 91.2f - 0.6f * t + l * 0.9f, z - 1.2f}, 0.52f);
        }
        horn(s < 0 ? L_WING3 : R_WING3, V3{s * 11.7f, 121, 43}, {s * 9.4f, 120.4f, 50}, {s * 8.6f, 116, 55}, 1.5f);       // the claw on his wing
    }
    ball(JAW, {0, 91.2f, 90}, {2.1f, 0.8f, 8}, MOUTH, {0, 0, 1});
    horn(HEAD, {0, 103.2f, 79}, {0, 111, 70}, {0, 119, 62}, 1.7f, HORN, 1, 0.10f), horn(HEAD, {0, 95.8f, 103}, {0, 99.2f, 102.6f}, {0, 101.4f, 100}, 1.1f);
    // Spines along his neck, his back and his tail.
    const std::vector<std::array<float, 4>> LINE = {{103, 72, 11, 1.2f}, {102.2f, 66.5f, 12, 1.25f}, {99.4f, 60.5f, 12.5f, 1.3f}, {94.6f, 55.5f, 12, 1.3f}, {89, 51, 10.5f, 1.3f}, {83.6f, 46.6f, 8.5f, 1.2f}};
    for (size_t i = 0; i < LINE.size(); i++) {
        const auto& [y, z, l, r] = LINE[i];
        const V3 up = unit(V3{0, 1, -0.42f - 0.04f * float(i)});
        horn(i < 4 ? NECK2 : NECK, V3{0, y - 1.6f, z}, V3{0, y, z} + up * (l * 0.5f) + V3{0, 0, 0.7f}, V3{0, y, z} + up * l, r, HORN, 0.7f);
    }
    // Claws on his toes and fingers: at the ends of what those are.
    for (const Part& l : parts()) {
        if (!l.fine || !(l.bone == R_FOOT || l.bone == L_FOOT || l.bone == R_HAND || l.bone == L_HAND)) continue;
        const bool foot = l.bone == R_FOOT || l.bone == L_FOOT;
        if (foot ? l.rb > 1.6f : l.rb > 1) continue;
        const V3 way = unit(l.b - l.a), down{0, foot ? -1.f : -0.7f, 0};
        const float s = foot ? 5 : 4.2f;
        horn(l.bone, l.b - way * 0.5f, l.b + way * (s * 0.55f) + V3{0, 0.5f, 0}, l.b + way * s + down * (foot ? 0.7f : 1.5f), foot ? 1.25f : 0.85f);
    }
}

// His wing: every point of the picture from his left that shows it, on the surface that it is in space; his right one is the same.
void Dragon::wings(const Sheet& side) {
    if (!side.w) return;
    const Eye eye(2);
    const V3 a = JOINT[L_WING3], b{-54.4f, 134, -86.3f}, c{-12, 100, -25}, n = unit(cross(b - a, c - a)), from = eye.at();
    auto there = [&](float x, float y) { const V3 d = eye.way(x, y); V3 p = from + d * (dot(a - from, n) / dot(d, n)); return p; };
    constexpr float STEP = 0.5f;
    const int nx = int(WING_W / STEP), ny = int(WING_H / STEP);
    auto alpha = [&](float x, float y) {
        // Over the bone from his wing's wrist (115, 52) to its elbow (189, 84); the rest is the other wing.
        if (y > 50.5f + (x - 115) * 0.437f && x < 190) return 0.f;
        V3 q;
        return side.at(x, y, q);
    };
    for (int m = 0; m < 2; m++)
        for (int out = 0; out < 2; out++) {
            std::vector<uint32_t> is(size_t((nx + 1) * (ny + 1)), ~0u);
            auto point = [&](int i, int j) {
                uint32_t& k = is[size_t(j * (nx + 1) + i)];
                if (k != ~0u) return k;
                float x = WING_X + float(i) * STEP, y = WING_Y + float(j) * STEP;
                if (const float own = alpha(x, y); own < 0.5f) {        // outside: on to its edge
                    float best = own, bx = 0, by = 0;
                    for (int k = 0; k < 9; k++) if (const float q = alpha(x + float(k % 3 - 1) * STEP, y + float(k / 3 - 1) * STEP); q > best) best = q, bx = float(k % 3 - 1), by = float(k / 3 - 1);
                    const float t = best > own ? std::min(1.f, (0.5f - own) / (best - own)) : 0;
                    x += bx * STEP * t, y += by * STEP * t;
                }
                V3 p = there(x, y);
                // (it bellies out between his fingers, and hangs in folds)
                const float u = std::clamp((a.z - p.z) / 131, 0.f, 1.f), v = std::clamp((y - 24) / 45, 0.f, 1.f), belly = 5 * std::sin(PI * u) * v * (1.3f - v) + 0.7f * std::sin(u * 26 + v * 2) * v;
                const float du = (5 * PI * std::cos(PI * u) * v * (1.3f - v) + 0.7f * 26 * std::cos(u * 26 + v * 2) * v) / 131;
                V3 q = n * (n.x > 0 ? -1.f : 1.f);          // outwards: to his left
                V3 way = unit(q + unit(b - a) * -du);
                p = p + q * (belly + (out ? 0.10f : -0.10f));
                if (!out) way = way * -1;
                if (!m) p.x = -p.x, way.x = -way.x;
                rest_.push_back({p, way});
                Hold h;
                const float t = ease(u, 0, 0.12f);          // (at its wrist it goes with the arm too)
                h.bone[0] = uint8_t(m ? L_WING3 : R_WING3), h.much[0] = 0.5f + 0.5f * t, h.bone[1] = uint8_t(m ? L_WING2 : R_WING2), h.much[1] = 0.5f - 0.5f * t;
                holds_.push_back(h), from_.push_back(uint32_t(rest_.size() - 1));
                places.push_back({(4 + (x - WING_X) * FINE) / SIZE, (float(WING_TOP) + (y - WING_Y) * FINE) / SIZE});
                return k = uint32_t(from_.size() - 1);
            };
            for (int j = 0; j < ny; j++)
                for (int i = 0; i < nx; i++) {
                    const float ex = WING_X + float(i) * STEP, ey = WING_Y + float(j) * STEP;
                    if (std::max({alpha(ex, ey), alpha(ex + STEP, ey), alpha(ex, ey + STEP), alpha(ex + STEP, ey + STEP)}) < 0.5f) continue;
                    const uint32_t p = point(i, j), q = point(i + 1, j), r = point(i, j + 1), s = point(i + 1, j + 1);
                    if ((m == 0) == (out == 0)) for (uint32_t k : {p, q, r, q, s, r}) tri.push_back(k);
                    else for (uint32_t k : {p, r, q, q, r, s}) tri.push_back(k);
                }
        }
    // The finger along its upper edge, on beyond it.
    std::vector<V3> edge{a};
    {
        std::vector<std::pair<float, float>> top;
        for (float x = 124; x <= 262; x += 1)
            for (float y = WING_Y; y < 60; y += 0.25f) if (alpha(x, y) > 0.5f) { top.push_back({x, y}); break; }
        for (float x = 128; x <= 260; x += 12) {       // (a parabola through what is near: its edge is ragged)
            double m[3][4] = {};
            for (const auto& [u, v] : top)
                if (const double d = double(u - x) / 14; std::fabs(d) < 1) for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) m[r][c] += std::pow(d, r) * (c < 3 ? std::pow(d, c) : double(v));
            for (int r = 0; r < 3; r++) for (int q = 0; q < 3; q++) if (q != r && std::fabs(m[r][r]) > 1e-9) { const double f = m[q][r] / m[r][r]; for (int c = 0; c < 4; c++) m[q][c] -= f * m[r][c]; }
            if (std::fabs(m[0][0]) > 1e-9) edge.push_back(there(x, float(m[0][3] / m[0][0]) + 0.5f));
        }
        if (edge.size() < 3) edge = {a, there(190, 26), there(262, 28)};
        const V3 end = edge.back(), on = unit(end - edge[edge.size() - 2]);
        edge.push_back(end + on * 9 + V3{0, -0.6f, 0}), edge.push_back(end + on * 18 + V3{0, -2.2f, 0});
    }
    for (int m = 0; m < 2; m++) {
        const float s = m ? -1.f : 1.f;
        const std::vector<V3>& bow = edge;
        constexpr int ROUND = 10, EVERY = 8;
        const int rows = int(bow.size() - 1) * EVERY;
        auto on = [&](float t) {
            const int i = std::clamp(int(t), 0, int(bow.size()) - 2);
            const float f = t - float(i);
            const V3 q0 = bow[size_t(std::max(i - 1, 0))], q1 = bow[size_t(i)], q2 = bow[size_t(i + 1)], q3 = bow[size_t(std::min(i + 2, int(bow.size()) - 1))];
            const V3 q = q1 + ((q2 - q0) + ((q0 * 2 - q1 * 5 + q2 * 4 - q3) + (q1 * 3 - q2 * 3 + q3 - q0) * f) * f) * (0.5f * f);
            return V3{-q.x * s, q.y, q.z};
        };
        for (int j = 0; j <= rows; j++) {
            const float t = float(j) / EVERY, thick = 1.6f - 1.35f * float(j) / float(rows);
            const V3 w = unit(on(std::min(t + 0.1f, float(bow.size() - 1))) - on(std::max(0.f, t - 0.1f))), x = unit(cross(w, {1, 0, 0})), y = cross(w, x);
            for (int i = 0; i <= ROUND; i++) {
                const float e = 2 * PI * float(i) / ROUND;
                const V3 q = x * std::cos(e) + y * std::sin(e);
                rest_.push_back({on(t) + q * thick, q});
                Hold h;
                h.bone[0] = uint8_t(m ? L_WING3 : R_WING3), h.much[0] = 1;
                holds_.push_back(h), from_.push_back(uint32_t(rest_.size() - 1)), places.push_back(swatch(HORN, float(i) / ROUND, 0.02f + 0.3f * float(j % 8) / 8));
                if (j && i) { const uint32_t d = uint32_t(from_.size() - 1), k = d - 1, bb = d - ROUND - 1, a_ = bb - 1; for (uint32_t z : {a_, bb, k, bb, d, k}) tri.push_back(z); }
            }
        }
    }
}

// ---------------------------------------------------------------- his skin's paint

void Dragon::paint(const std::vector<Sheet>& film) {
    struct Sum { float r = 0, g = 0, b = 0, w = 0; };
    constexpr size_t N = size_t(EACH) * EACH;
    const size_t texels = size_t(faces_) * N;
    std::vector<Sum> total(texels), before;
    std::vector<std::vector<Seen>> seen(SIDES, std::vector<Seen>(from_.size()));
    std::vector<std::vector<float>> deep(SIDES);
    spread(SIDES, [&](size_t d) {
        const Eye eye(static_cast<int>(d));
        for (size_t i = 0; i < from_.size(); i++) seen[d][i] = eye.see(rest_[from_[i]].p);
        deep[d].assign(640 * 400, 1e9f);
        lay(seen[d], tri, 0, tri.size(), 2, 640, 400, [&](size_t i, float z, float, float, float) { deep[d][i] = std::min(deep[d][i], z); });
    });
    for (int pass = 0; pass < 2; pass++) {
        before = total;
        std::fill(total.begin(), total.end(), Sum{});
        spread(64, [&](size_t part) {
            for (size_t k = size_t(faces_) * part / 64; k < size_t(faces_) * (part + 1) / 64; k++)
                for (int d = 0; d < SIDES; d++) {
                    const Sheet& s = film[size_t(d)];
                    if (!s.w) continue;
                    const V3 eye = Eye(d).at();
                    const size_t c = k * 4;
                    float looks[4];
                    for (size_t j = 0; j < 4; j++) { const Point& p = rest_[from_[c + j]]; looks[j] = dot(p.n, unit(eye - p.p)); }
                    if (std::max({looks[0], looks[1], looks[2], looks[3]}) < 0.15f) continue;
                    for (size_t i = 0; i < N; i++) {
                        const float a = float(i % EACH) / (EACH - 1), b = float(i / EACH) / (EACH - 1), w[4] = {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b};
                        float l = 0, x = 0, y = 0, z = 0;
                        for (size_t j = 0; j < 4; j++) { const Seen& q = seen[size_t(d)][c + j]; l += w[j] * looks[j], x += w[j] * q.x, y += w[j] * q.y, z += w[j] * q.z; }
                        if (l < 0.15f) continue;
                        const int dx = int(x * 2), dy = int(y * 2);
                        if (dx < 1 || dy < 1 || dx >= 639 || dy >= 399) continue;
                        const size_t at = size_t(dy) * 640 + size_t(dx);
                        const std::vector<float>& e = deep[size_t(d)];
                        if (z > std::min({e[at], e[at - 1], e[at + 1], e[at - 640], e[at + 640]}) + 2.2f) continue;
                        V3 q;
                        if (s.at(x, y, q) < 0.97f) continue;
                        float much = l * l * l;
                        if (pass) {
                            const Sum& o = before[k * N + i];
                            if (o.w > 0) { const V3 f = q - V3{o.r, o.g, o.b} * (1 / o.w); much *= std::exp(-dot(f, f) / (2 * 38 * 38)) * much; }
                        }
                        Sum& o = total[k * N + i];
                        o.r += q.x * much, o.g += q.y * much, o.b += q.z * much, o.w += much;
                    }
                }
        });
    }
    // What no picture shows: from round about.
    std::vector<V3> skin(texels), has(skin_);
    std::vector<uint8_t> sure(texels), known(skin_);
    std::vector<float> n(skin_);
    for (size_t k = 0; k < texels; k++)
        if (total[k].w > 0.003f) {
            skin[k] = V3{total[k].r, total[k].g, total[k].b} * (1 / total[k].w), sure[k] = 1;
            const size_t i = k % N, c = k / N * 4 + (i % EACH >= EACH / 2) + (i / EACH >= EACH / 2) * 2;
            has[from_[c]] = has[from_[c]] + skin[k], n[from_[c]]++;
        }
    for (size_t i = 0; i < skin_; i++) if (n[i] > 0) has[i] = has[i] * (1 / n[i]), known[i] = 1;
    const std::vector<uint8_t> first = known;
    for (int again = 0, more = 1; (more || again < 60) && again < 1500; again++) {
        more = 0;
        std::vector<V3> sum(skin_);
        std::vector<float> m(skin_);
        for (size_t f = 0; f < size_t(faces_) * 4; f += 4)
            for (size_t a = 0; a < 4; a++) for (size_t c = 0; c < 4; c++) if (a != c && known[from_[f + c]]) sum[from_[f + a]] = sum[from_[f + a]] + has[from_[f + c]], m[from_[f + a]]++;
        for (size_t i = 0; i < skin_; i++) if (!first[i] && m[i] > 0) more += !known[i], has[i] = sum[i] * (1 / m[i]), known[i] = 1;
    }
    atlas.size = SIZE, atlas.px.assign(size_t(SIZE) * SIZE, 0xFF000000u);
    auto rgb = [](V3 c) { auto b = [](float v) { return uint32_t(std::clamp(v + 0.5f, 0.f, 255.f)); }; return 0xFF000000u | b(c.z) << 16 | b(c.y) << 8 | b(c.x); };
    // (what the pictures have is him in some dim light: as he would be in a white one)
    auto lit = [](V3 c, float much) {
        const float top = std::max({c.x, c.y, c.z, 1.f}), want = 255 * (1 - std::exp(-top * much / 255));
        return V3{c.x, c.y * 0.98f, c.z * 1.05f + 4} * (want / top);
    };
    spread(64, [&](size_t part) {
        for (size_t k = texels * part / 64; k < texels * (part + 1) / 64; k++) {
            const size_t f = k / N, i = k % N, c = f * 4;
            const float a = float(i % EACH) / (EACH - 1), b = float(i / EACH) / (EACH - 1), w[4] = {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b};
            V3 p, q, m;
            for (size_t j = 0; j < 4; j++) p = p + rest_[from_[c + j]].p * w[j], q = q + has[from_[c + j]] * w[j], m = m + rest_[from_[c + j]].n * w[j];
            if (!sure[k]) skin[k] = q;
            // The pictures have a point for a scale: their colours, a little evened out, and scales, or the plates of his belly and throat.
            V3 e = mix(skin[k], q, 0.35f);
            const int bone = holds_[from_[c]].bone[0];
            const bool small = bone == HEAD || bone == JAW || bone >= R_THIGH;
            const float pale = ease(e.x + e.y - 1.4f * e.z, 130, 190) * ease(-m.y + (bone == NECK || bone == NECK2 ? m.z : 0), 0.1f, 0.5f) * (bone <= NECK2 || bone == PELVIS ? 1.f : 0.f);
            const auto [in, own] = scale(p, small ? 1.7f : 2.4f);
            const float skale = (0.62f + 0.40f * ease(in, 0.02f, 0.28f)) * (0.86f + 0.28f * own);
            const float along = bone == NECK || bone == NECK2 ? (p.y * 0.75f + p.z * 0.66f) / 4.4f : p.z / 4.4f, fold = along - std::floor(along);
            const float plate = (0.60f + 0.44f * ease(std::min(fold, 1 - fold), 0.02f, 0.14f)) * (0.92f + 0.12f * fold);
            e = e * (1.10f * (skale + (plate - skale) * pale));
            e = lit(e, 2.0f);
            atlas.px[(f / size_t(ACROSS) * EACH + i / EACH) * SIZE + f % size_t(ACROSS) * EACH + i % EACH] = rgb(e);
        }
    });
    Dice roll{9};
    for (int w = 0; w < SWATCHES; w++)
        for (int y = 0; y < SWATCH; y++)
            for (int x = 0; x < SWATCH; x++) {
                const float u = std::clamp((float(x) - 4.5f) / float(SWATCH - 10), 0.f, 1.f), v = std::clamp((float(y) - 4.5f) / float(SWATCH - 10), 0.f, 1.f), g = roll(0.93f, 1.07f), du = u - 0.5f, dv = v - 0.5f, r = std::hypot(du, dv) * 2;
                V3 c;
                if (w == HORN) c = mix(V3{74, 52, 22}, V3{158, 128, 74}, ease(v, 0.05f, 0.9f)) * (g * (0.88f + 0.12f * std::sin(v * 60 + std::sin(u * 12))));
                if (w == EYE) c = std::fabs(du) < 0.035f + 0.05f * (1 - std::min(1.f, std::fabs(dv) * 4)) && std::fabs(dv) < 0.28f ? V3{10, 6, 4} : r < 0.72f ? mix(V3{255, 196, 60}, V3{214, 84, 12}, ease(r, 0.1f, 0.72f)) * g : V3{70, 30, 10};
                if (w == MOUTH) c = mix(V3{168, 62, 40}, V3{96, 26, 18}, r) * g;
                atlas.px[size_t(SIZE - SWATCH + y) * SIZE + size_t(w * SWATCH + x)] = rgb(c);
            }
    // His wing: the picture as it is, its colours on beyond its edges.
    for (int y = -2; y < WING_H * FINE + 2; y++)
        for (int x = -4; x < WING_W * FINE + 4; x++) {
            V3 c{70, 62, 20};
            film[2].at(WING_X + float(x) / FINE, WING_Y + float(y) / FINE, c), c.x *= 1.14f;
            const auto [in, own] = scale({float(x), float(y), 0}, 9);
            atlas.px[size_t(WING_TOP + y) * SIZE + size_t(4 + x)] = rgb(lit(c * (0.9f + 0.14f * ease(in, 0, 0.25f) + 0.08f * (own - 0.5f)), 1.5f));
        }
}

std::vector<Dragon::Point> Dragon::pose(const Stance& s) const {
    const Skinner k(s);
    std::vector<Point> all(rest_.size()), o(from_.size());
    spread(4, [&](size_t n) { for (size_t i = all.size() * n / 4; i < all.size() * (n + 1) / 4; i++) all[i] = {k.place(rest_[i].p, holds_[i]), unit(k.way(rest_[i].n, holds_[i]))}; });
    for (size_t i = 0; i < o.size(); i++) o[i] = all[from_[i]];
    return o;
}

std::vector<uint8_t> Dragon::pack() const {
    std::vector<uint8_t> d;
    auto add = [&](const auto& v) {
        const uint64_t n = v.size() * sizeof v[0];
        const uint8_t *a = reinterpret_cast<const uint8_t*>(&n), *b = reinterpret_cast<const uint8_t*>(v.data());
        d.insert(d.end(), a, a + 8), d.insert(d.end(), b, b + n);
    };
    add(rest_), add(holds_), add(from_), add(places), add(tri);
    return d;
}
bool Dragon::unpack(const std::vector<uint8_t>& d) {
    size_t at = 0;
    auto get = [&](auto& v) {
        uint64_t n = 0;
        if (d.size() - at < 8) return false;
        std::memcpy(&n, d.data() + at, 8), at += 8;
        if (d.size() - at < n || n % sizeof v[0]) return false;
        v.resize(size_t(n) / sizeof v[0]);
        if (n) std::memcpy(static_cast<void*>(v.data()), d.data() + at, size_t(n));
        at += size_t(n);
        return true;
    };
    if (!get(rest_) || !get(holds_) || !get(from_) || !get(places) || !get(tri) || at != d.size()) return false;
    if (rest_.size() != holds_.size() || from_.size() != places.size() || rest_.empty()) return false;
    for (uint32_t i : from_) if (i >= rest_.size()) return false;
    for (uint32_t i : tri) if (i >= from_.size()) return false;
    for (const Hold& h : holds_) for (uint8_t b : h.bone) if (b >= MANY) return false;
    return true;
}

std::unique_ptr<Dragon> Dragon::make(const dl::Resources& res, const std::string& keep, bool again) {
    constexpr const char* WALKS = "MO\\DRAS0001";
    const auto walk = res.tryLoad(std::string(WALKS) + ".HNM");
    if (!walk) return nullptr;
    const dl::Hnm walks(*walk);
    if (walks.frameCount() < FIRST + FRAMES * SIDES) return nullptr;
    bigview::Pack packs[2];
    packs[0].read(res.findBeside(bigview::kPeople2, false, {"."})), packs[1].read(res.findBeside(bigview::kPeople, false, {"."}));
    std::unique_ptr<Dragon> d(new Dragon);
    Mark mark;
    mark.add(DL3D_DRAGON, sizeof DL3D_DRAGON);      // (CMakeLists.txt makes it from the sources)
    mark.add(walk->data(), walk->size());
    auto frame = [](int side) { return size_t(FIRST + side * FRAMES + THAT); };
    for (const bigview::Pack& p : packs)
        for (int i = 0; i < SIDES; i++) { const bigview::Place at = p.find(WALKS, frame(i)); mark.add(at.at), mark.add(at.size); }
    std::vector<uint8_t> more;
    d->kept = !keep.empty() && !again && loadPainting(keep, mark.n, d->atlas, d->large, &more) && d->unpack(more);
    if (d->kept) return d;
    d.reset(new Dragon);
    std::vector<Sheet> film(SIDES);
    for (int i = 0; i < SIDES; i++) film[size_t(i)] = readSheet(walks, frame(i), WALKS, packs, d->large);
    d->build();
    if ((d->faces_ + size_t(ACROSS) - 1) / size_t(ACROSS) * EACH > size_t(WING_TOP - 4)) throw std::runtime_error("the dragon's skin is too large");
    for (size_t f = 0; f < d->faces_; f++) {
        for (int k = 0; k < 4; k++) d->places.push_back(onFace(f, float(k & 1), float(k >> 1)));
        const uint32_t a = uint32_t(f * 4);
        for (uint32_t k : {a, a + 1, a + 2, a + 1, a + 3, a + 2}) d->tri.push_back(k);
    }
    d->add(), d->wings(film[2]);
    d->paint(film);
    if (!keep.empty() && !savePainting(keep, mark.n, d->atlas, d->large, d->pack())) std::fprintf(stderr, "Can't write %s\n", keep.c_str());
    return d;
}

// ---------------------------------------------------------------- what he does

void Watcher::step(float dt, V3 you, bool talks, const std::function<void(V3&)>& solid) {
    clock_ += dt;
    const V3 d{you.x - at.x, 0, you.z - at.z};
    const float far = length(d), to = std::atan2(d.x, d.z);
    auto go = [&](float& v, float want, float speed) { v += std::clamp(want - v, -speed * dt, speed * dt); };
    roars_ = std::max(0.f, roars_ - dt);
    near_ = talks || roars_ > 0 || far < (near_ > 0.5f ? 620.f : 470.f) ? 1.f : 0.f;
    while (std::hypot(round_[to_].x - at.x, round_[to_].z - at.z) < 70) to_ = (to_ + 1) % round_.size();
    const V3 way{round_[to_].x - at.x, 0, round_[to_].z - at.z};
    const bool walks = near_ < 0.5f;
    const float off = std::remainder((walks ? std::atan2(way.x, way.z) : to) - yaw, 2 * PI);
    const bool turns = std::fabs(off) > (turning_ > 0.05f || walks ? 0.05f : 0.45f);
    go(turning_, turns ? 1.f : 0.f, 2.5f);
    yaw = std::remainder(yaw + std::clamp(off, -0.95f * dt, 0.95f * dt) * turning_, 2 * PI);
    go(going_, walks && std::fabs(off) < 1.1f ? 1.f : 0.f, 1.5f);
    constexpr float PACE = 0.72f;                 // double steps a second
    if (going_ > 0 || turning_ > 0) phase_ += dt * PACE * std::max(going_, turning_ * 0.8f), phase_ -= std::floor(phase_);
    at = at + V3{std::sin(yaw), 0, std::cos(yaw)} * (Dragon::STRIDE * Dragon::WIDE * PACE * going_ * dt);
    solid(at);
    const float seen = std::remainder(to - yaw, 2 * PI), k = 1 - std::exp(-dt * 3.5f);
    const bool looks = far < 900 && std::fabs(seen) < 1.7f;
    headYaw_ += ((looks ? std::clamp(seen, -1.1f, 1.1f) : 0.f) - headYaw_) * k;
    const float high = Dragon::HEAD_HIGH * Dragon::TALL, rise = std::atan2(you.y - at.y - high, std::max(60.f, far - Dragon::HEAD_ON * Dragon::WIDE));
    headPitch_ += ((looks ? std::clamp(rise, -0.5f, 0.4f) + 0.06f : 0.f) - headPitch_) * k;
    const float roar = roars_ > 0 ? std::sin(PI * std::min(1.f, (1.9f - roars_) / 1.9f)) : 0;
    rear_ += (roar - rear_) * (1 - std::exp(-dt * 8));
    const float open = speaks >= 0 && talks ? 0.10f + 0.55f * speaks : roar > 0 ? 1.1f * std::min(1.f, roar * 1.6f) : 0.05f;
    jaw_ += (open - jaw_) * (1 - std::exp(-dt * 16));
}
V3 Watcher::head(float floor) const { return {at.x + std::sin(yaw + headYaw_ * 0.5f) * Dragon::HEAD_ON * Dragon::WIDE, floor + Dragon::HEAD_HIGH * Dragon::TALL, at.z + std::cos(yaw + headYaw_ * 0.5f) * Dragon::HEAD_ON * Dragon::WIDE}; }

std::vector<Dragon::Point> Watcher::now(const Dragon& d, float floor) const {
    Dragon::Stance s;
    s.walk = std::max(going_ * going_ * (3 - 2 * going_), 0.45f * turning_), s.phase = phase_, s.headYaw = headYaw_, s.headPitch = headPitch_, s.jaw = jaw_, s.rear = rear_, s.flap = rear_, s.clock = clock_;
    std::vector<Dragon::Point> p = d.pose(s);
    const float c = std::cos(yaw), k = std::sin(yaw);
    for (auto& q : p) {
        q.p = {q.p.x * Dragon::WIDE, q.p.y * Dragon::TALL, q.p.z * Dragon::WIDE}, q.n = unit(V3{q.n.x / Dragon::WIDE, q.n.y / Dragon::TALL, q.n.z / Dragon::WIDE});
        q.p = {at.x + q.p.x * c + q.p.z * k, floor + q.p.y, at.z + q.p.z * c - q.p.x * k};
        q.n = {q.n.x * c + q.n.z * k, q.n.y, q.n.z * c - q.n.x * k};
    }
    return p;
}
