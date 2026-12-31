#include "dog.h"
#include "bigview.h"
#include "cache.h"
#include "hnm.h"
#include "sheet.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <mutex>
#include <stdexcept>

// ---------------------------------------------------------------- how he moves, measured from the pictures

namespace {
constexpr float PI = 3.14159265f;
constexpr int JOINTED = Dog::MANY;
constexpr int PARENT[JOINTED] = {-1, Dog::PELVIS, Dog::CHEST, Dog::HEAD, Dog::PELVIS, Dog::TAIL, Dog::CHEST, Dog::R_ARM, Dog::R_FORE, Dog::CHEST, Dog::L_ARM, Dog::L_FORE, Dog::PELVIS, Dog::R_THIGH, Dog::R_SHIN, Dog::PELVIS, Dog::L_THIGH, Dog::L_SHIN};
constexpr int MIRROR[JOINTED] = {0, 1, 2, 3, 4, 5, 9, 10, 11, 6, 7, 8, 15, 16, 17, 12, 13, 14};
// Each bone's joint, from its parent's.
constexpr float JOINTS[JOINTED][3] = {{0, 0, 0}, {0, 1.8f, 41.63f}, {0, -7.37f, 55.22f}, {0, -17, 9}, {0, 9, -21.58f}, {0, 18.33f, -42.09f}, {21.43f, -9.87f, 43.33f}, {4.89f, -27.48f, -5.93f}, {-2.54f, -38.21f, 4.74f}, {-21.43f, -9.87f, 43.33f}, {-4.89f, -27.48f, -5.93f}, {2.54f, -38.21f, 4.74f}, {20.05f, -0.48f, -5.29f}, {4.12f, -29.91f, 15.08f}, {4.03f, -7.38f, -33.28f}, {-20.05f, -0.48f, -5.29f}, {-4.12f, -29.91f, 15.08f}, {-4.03f, -7.38f, -33.28f}};
// The walk: thousandths of a radian. The mean, then the cosine and sine of the step's phase, of twice that, and so on.
constexpr short WALK[13][JOINTED][3] = {
    {{-15, 26, -31}, {-40, -13, 29}, {81, -18, -28}, {0, 0, 0}, {33, -106, 10}, {-173, 120, -62}, {134, 19, 76}, {-124, -4, -55}, {-55, -2, -13}, {-70, 15, -36}, {-31, 12, -19}, {3, 8, -5}, {29, -224, 39}, {219, -164, -121}, {-133, 66, 5}, {-96, 193, 72}, {232, 110, -42}, {-54, 25, 98}},
    {{5, 31, -38}, {-2, -42, 51}, {7, 10, -27}, {0, 0, 0}, {-15, 16, 114}, {101, 1, 93}, {79, 180, 44}, {-488, 19, -85}, {263, -93, -7}, {372, 106, -5}, {64, 4, -6}, {-246, -99, -87}, {222, -34, 70}, {-204, 47, 7}, {308, -106, -87}, {-310, 9, 30}, {211, 19, 30}, {-132, -80, -56}},
    {{-6, 91, -40}, {9, -117, 44}, {-2, 32, -21}, {0, 0, 0}, {-7, 331, 78}, {-34, 211, 127}, {-400, -52, -58}, {251, 14, 71}, {97, -41, -3}, {152, 8, -28}, {-136, 9, 39}, {-40, -33, -63}, {416, -66, 188}, {-154, 118, 20}, {173, -176, -180}, {-228, -88, 172}, {34, 121, -89}, {-307, -84, -177}},
    {{-5, 10, -5}, {8, -21, 29}, {0, 13, -9}, {0, 0, 0}, {4, -17, -3}, {-20, 18, 25}, {72, 34, -27}, {-157, -10, -53}, {45, 7, 26}, {-42, 6, -20}, {-55, 8, 6}, {55, 19, -16}, {1, -27, 49}, {57, 59, 29}, {-198, -52, -26}, {0, 34, -41}, {63, -95, -15}, {-120, 52, 40}},
    {{-1, 17, -5}, {3, -25, -14}, {-6, 10, 17}, {0, 0, 0}, {13, -36, 61}, {24, -39, 44}, {-58, -31, -10}, {186, 9, 33}, {-54, 5, 26}, {77, 25, 16}, {164, 0, -5}, {-120, -23, -54}, {-16, -1, -6}, {-98, -37, 17}, {96, -12, -9}, {-12, -27, 33}, {-96, 52, 19}, {138, -49, -20}},
    {{-1, -11, 12}, {1, 20, -17}, {2, -9, -1}, {0, 0, 0}, {-10, 9, -16}, {2, -7, 3}, {43, 13, 6}, {-48, 4, -28}, {-15, 17, 6}, {-16, -6, 0}, {-36, -2, 0}, {34, -3, 16}, {7, 0, -16}, {44, 20, -20}, {38, 21, 6}, {-7, -4, -20}, {-29, 9, 3}, {26, -26, 0}},
    {{-1, -5, -2}, {2, 8, 6}, {-5, 0, 2}, {0, 0, 0}, {-1, -10, -28}, {-9, 1, -5}, {-27, 2, -10}, {17, 4, 20}, {-1, -4, -1}, {-19, -1, 3}, {10, 5, -6}, {5, -3, -14}, {-30, 3, 3}, {41, 0, 8}, {-28, 2, -9}, {19, 17, 4}, {-22, -9, 5}, {47, -10, 9}},
    {{-1, -1, 1}, {2, 2, 3}, {-2, -4, -13}, {0, 0, 0}, {4, 4, -3}, {-1, 4, 2}, {13, 5, -3}, {-30, -3, -10}, {-9, 1, -6}, {0, 3, -8}, {-17, 1, 3}, {-3, 3, 8}, {-8, -8, -11}, {-31, -13, -2}, {11, -9, 12}, {-11, -6, 3}, {-29, 9, 9}, {22, -6, -12}},
    {{-1, -1, 1}, {0, 1, -6}, {-1, -2, 0}, {0, 0, 0}, {1, -5, -11}, {-2, 10, -1}, {6, 11, 2}, {-9, 7, -1}, {-1, -6, -8}, {7, -10, 3}, {-14, -6, -3}, {9, 0, 2}, {9, 3, -4}, {11, 3, -4}, {-2, 15, 7}, {-2, -1, 1}, {18, -4, -4}, {-13, 2, 1}},
    {{2, 3, -1}, {0, -5, 2}, {-1, 1, 0}, {0, 0, 0}, {0, 0, 7}, {2, -14, -2}, {5, 5, 0}, {-8, -1, -4}, {-5, 2, 1}, {-9, 2, 0}, {-1, 4, 4}, {-1, 3, 2}, {10, -3, 7}, {2, 6, -1}, {7, -9, -18}, {-8, -3, 5}, {-2, 2, -2}, {-14, -7, -8}},
    {{0, 0, -1}, {2, 2, 0}, {0, 1, 3}, {0, 0, 0}, {0, 5, 8}, {3, -13, -4}, {7, 9, 1}, {-4, 8, -4}, {4, 1, 0}, {-5, 2, 2}, {-2, 1, -2}, {-7, 3, 5}, {1, 3, 3}, {-20, -1, 7}, {-24, -3, 0}, {-11, -4, 2}, {14, 5, 2}, {-3, 8, -6}},
    {{1, -1, 0}, {-2, -1, 0}, {0, 1, 0}, {0, 0, 0}, {-2, 4, -4}, {3, 0, 0}, {-1, -1, -1}, {2, -5, -4}, {-3, -1, -1}, {5, -1, -2}, {7, 4, 6}, {5, 1, -6}, {-3, -7, 4}, {12, 7, -4}, {-3, 0, 1}, {5, 5, 0}, {5, -3, 2}, {-8, -6, -1}},
    {{1, -1, 3}, {0, 1, -4}, {1, -4, -6}, {0, 0, 0}, {-3, 1, 0}, {-4, -2, -4}, {4, 4, 3}, {-7, 5, -7}, {4, -1, 1}, {-7, -5, 2}, {-3, -1, -3}, {-1, -2, 1}, {5, 6, -6}, {-1, -9, 4}, {12, -6, -4}, {-1, -1, -5}, {2, 4, 1}, {4, 4, 2}},
};
constexpr short WALK_AT[13][3] = {{56, 9563, -2400}, {7, 12, -25}, {-8, -9, 12}, {-10, 99, -2}, {1, -43, 19}, {-14, 1, -1}, {10, -3, 4}, {-5, 2, -1}, {6, -2, 4}, {-8, 4, -4}, {-3, -2, 0}, {0, 6, -3}, {-2, -2, 1}};     // where the hips are: hundredths
constexpr int FRAMES = 40, SIDES = 8, FIRST = 1;      // the pictures of him walking: 40 of a double step from each side; side 0 from the front, 2 from his left
constexpr float AWAY = 365.45f, FOCAL = 390.42f, MID_X = 161.09f, MID_Y = 99.94f, HIGH = 87.31f;     // their camera

struct Eye {                                // on one of the eight sides of him
    float c, s;
    explicit Eye(int side) : c(std::cos(float(side) * PI / 4)), s(-std::sin(float(side) * PI / 4)) {}
    Seen see(V3 p) const {
        const float z = AWAY - (p.x * s + p.z * c), k = FOCAL / z;
        return {MID_X - (p.x * c - p.z * s) * k, MID_Y - (p.y - HIGH) * k, z};
    }
    V3 at() const { return {s * AWAY, HIGH, c * AWAY}; }
};

struct Bones { Turn turn[JOINTED]; V3 at[JOINTED]; };
Bones set(const Dog::Stance& s) {
    Bones b;
    for (int i = 0; i < JOINTED; i++) {
        const int up = PARENT[i];
        if (up < 0) b.turn[i] = turned(s.turn[i]), b.at[i] = s.at;
        else b.turn[i] = b.turn[up] * turned(s.turn[i]), b.at[i] = b.at[up] + b.turn[up] * V3{JOINTS[i][0], JOINTS[i][1], JOINTS[i][2]};
    }
    return b;
}
V3 back(const Turn& t, V3 v) { return {dot(t.x, v), dot(t.y, v), dot(t.z, v)}; }
const Bones& atRest() { static const Bones b = set(Dog::standing()); return b; }

// From how he stands to a stance.
struct Skinner {
    Turn turn[JOINTED];
    V3 at[JOINTED];
    explicit Skinner(const Dog::Stance& s) {
        const Bones &r = atRest(), b = set(s);
        for (int i = 0; i < JOINTED; i++) {
            const Turn &t = r.turn[i], undo{{t.x.x, t.y.x, t.z.x}, {t.x.y, t.y.y, t.z.y}, {t.x.z, t.y.z, t.z.z}};
            turn[i] = b.turn[i] * undo, at[i] = b.at[i] - turn[i] * r.at[i];
        }
    }
    V3 way(V3 n, const Dog::Hold& h) const {
        V3 o;
        for (int k = 0; k < 4 && h.much[k] > 0; k++) o = o + turn[h.bone[k]] * n * h.much[k];
        return o;
    }
    V3 place(V3 p, const Dog::Hold& h) const {
        V3 o;
        for (int k = 0; k < 4 && h.much[k] > 0; k++) o = o + (turn[h.bone[k]] * p + at[h.bone[k]]) * h.much[k];
        return o;
    }
};

struct Dice {
    uint32_t s;
    float operator()() { s ^= s << 13, s ^= s >> 17, s ^= s << 5; return float(s >> 8) / 16777216.f; }
    float operator()(float a, float b) { return a + (b - a) * (*this)(); }
};
float ease(float v, float a, float b) { const float q = std::clamp((v - a) / (b - a), 0.f, 1.f); return q * q * (3 - 2 * q); }

// ---------------------------------------------------------------- his shape

// He is made of limbs with round ends, each on its bone (from the bone's joint), that run into one another.
struct Limb { int bone; V3 a, b; float ra, rb; bool face = false, pair = false; float sole = 0; };    // pair: and another like it on his left. sole: cut off flat that far down
const Limb LIMBS[] = {
    {Dog::CHEST, {0, 3.57f, 9.57f}, {0, 4.82f, 29.37f}, 22.81f, 20.58f},
    {Dog::CHEST, {5.59f, -7.24f, 34.91f}, {12.28f, -2.96f, 44.83f}, 18.66f, 22.03f, false, true},
    {Dog::PELVIS, {0, 2.77f, 3.92f}, {0, 6.9f, 30.69f}, 19.06f, 19.48f},
    {Dog::PELVIS, {5.91f, 3.99f, -9.98f}, {9.09f, -4.29f, 5.2f}, 13.71f, 15.74f, false, true},
    {Dog::TAIL, {0, -2.29f, -0.68f}, {0, 8.7f, -36.79f}, 9.7f, 8.05f},
    {Dog::TAIL2, {0, -5.5f, -4.48f}, {0, 13.13f, -37.73f}, 8.03f, 2.78f},
    {Dog::R_ARM, {1.38f, -7.75f, -3.91f}, {6.48f, -23.59f, -5.37f}, 11.44f, 5.57f, false, true},
    {Dog::R_FORE, {-0.46f, 1.46f, -0.65f}, {6.2f, -36.85f, 7.02f}, 6.64f, 6.09f, false, true, 45},
    {Dog::R_FORE, {-0.71f, -10.07f, 1.57f}, {-0.72f, -31.3f, 4.14f}, 6.56f, 12.09f, false, true, 45},
    {Dog::R_PAW, {-6, 0, 1}, {-7.2f, -2.2f, 8.5f}, 6, 3.6f, false, true, 6.5f},
    {Dog::R_PAW, {-2.4f, 1, 1}, {-2.4f, -2, 10}, 7, 3.8f, false, true, 6.5f},
    {Dog::R_PAW, {1.5f, 0, 1}, {2.6f, -2.2f, 8.5f}, 6, 3.6f, false, true, 6.5f},
    {Dog::R_THIGH, {11.52f, -5.69f, 2.56f}, {9.16f, -19.24f, 12.67f}, 8.74f, 13.35f, false, true},
    {Dog::R_THIGH, {1.17f, -1.89f, -2.4f}, {3.05f, -12.91f, 13.37f}, 11.16f, 11.52f, false, true},
    {Dog::R_SHIN, {2.03f, 1, -5.93f}, {-5.08f, -14.32f, -38.92f}, 7.59f, 6.63f, false, true},
    {Dog::R_FOOT, {-8.79f, -7.76f, -0.5f}, {-4.28f, -34.36f, 4.5f}, 7.54f, 10.35f, false, true, 42},
    {Dog::R_FOOT, {9.72f, -37.25f, 5.84f}, {-6.82f, -37.87f, 15.95f}, 4.25f, 7.08f, false, true, 42},
    // His head, from the pictures of it: the hood of black hair round his face, his muzzle and the lower jaw.
    {Dog::HEAD, {0, 1, -3}, {0, -4, 9}, 15, 12},
    {Dog::HEAD, {6.5f, -5, 11}, {6.5f, -5.5f, 18}, 8.5f, 7, true, true},
    {Dog::HEAD, {9, -8, 9}, {8.6f, -19.5f, 6}, 6.6f, 6.4f, true, true},
    {Dog::HEAD, {0, -2.2f, 21.5f}, {8, -2.6f, 19.5f}, 4.3f, 4.3f, true, true},
    {Dog::HEAD, {0, -11, 7}, {4.8f, -10.9f, 20.5f}, 5.5f, 5, true, true},
    {Dog::HEAD, {0, -11, 20}, {0, -11, 21.8f}, 5, 4.9f, true},
    {Dog::HEAD, {0, -8.4f, 26}, {3, -8.6f, 25.4f}, 2.3f, 2.1f, true, true},
    {Dog::HEAD, {8.5f, 5, 7}, {10.2f, 15.5f, 3.5f}, 3.4f, 0.7f, true, true},      // (an ear)
    {Dog::HEAD, {0, -19, 1}, {0, -20, 6}, 7, 6, true},
    {Dog::JAW, {8.4f, -6.6f, -2}, {4.6f, -8.8f, 11.2f}, 4.3f, 2.9f, true, true},
    {Dog::JAW, {0, -8.6f, 12.4f}, {4.6f, -8.8f, 11.2f}, 2.8f, 2.9f, true, true},
    {Dog::JAW, {0, -9, -3}, {0, -10, 10}, 4.4f, 2.6f, true},
    {Dog::JAW, {0, -10.4f, 13.5f}, {0, -9.4f, 19}, 2, 1.2f, true}, {Dog::JAW, {0, -9.4f, 19}, {0, -5.6f, 23.6f}, 1.2f, 0.5f, true},
};
struct Part { int bone; V3 a, b; float ra, rb; bool face; float sole; V3 up, joint; };   // as it lies when he stands
const std::vector<Part>& parts() {
    static const std::vector<Part> all = [] {
        std::vector<Part> o;
        const Bones& b = atRest();
        for (const Limb& l : LIMBS)
            for (int side = 0; side <= int(l.pair); side++) {
                const int i = side ? MIRROR[l.bone] : l.bone;
                const float m = side ? -1.f : 1.f;
                o.push_back({i, b.at[i] + b.turn[i] * V3{l.a.x * m, l.a.y, l.a.z}, b.at[i] + b.turn[i] * V3{l.b.x * m, l.b.y, l.b.z}, l.ra, l.rb, l.face, l.sole, b.turn[i].y, b.at[i]});
            }
        return o;
    }();
    return all;
}
float from(const Part& l, V3 p) {
    const V3 d = l.b - l.a, q = p - l.a;
    const float t = std::clamp(dot(q, d) / dot(d, d), 0.f, 1.f);
    const float r = length(q - d * t) - (l.ra + (l.rb - l.ra) * t);
    return l.sole > 0 ? std::max(r, -dot(p - l.joint, l.up) - l.sole) : r;
}
// How far a place is from his skin (inside: less than 0).
float field(V3 p) {
    constexpr float SOFT = 2.6f, SHARP = 0.9f, BOTH = 1.4f;
    float body = 0, face = 0;
    for (const Part& l : parts()) {
        const float d = from(l, p);
        if (d > 24) continue;
        (l.face ? face : body) += std::exp(-d / (l.face ? SHARP : SOFT));
    }
    const float a = body > 1e-9f ? -SOFT * std::log(body) : 25, b = face > 1e-9f ? -SHARP * std::log(face) : 25;
    const float low = std::min(a, b);
    return low - BOTH * std::log(std::exp(-(a - low) / BOTH) + std::exp(-(b - low) / BOTH));
}
}  // namespace

void Dog::build() {
    // Cells, finer about his face; a point in each that his skin goes through, and a face wherever it goes between two.
    std::vector<float> X, Y, Z;
    for (float v = -46; v < 46; v += 1.15f) X.push_back(v);
    for (float v = 8; v < 152; v += 1.15f) Y.push_back(v);
    for (float v = -165; v < 125; v += v < 72 ? 1.4f : 0.8f) Z.push_back(v);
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
                for (size_t i = 0; i < 8; i++)
                    for (size_t bit : {1u, 2u, 4u}) {
                        const size_t j = i | bit;
                        if (j == i || (v[i] < 0) == (v[j] < 0)) continue;
                        auto corner = [&](size_t c) { return V3{X[x + (c & 1)], Y[y + (c >> 1 & 1)], Z[z + (c >> 2)]}; };
                        sum = sum + mix(corner(i), corner(j), v[i] / (v[i] - v[j])), n++;
                    }
                is[at(x, y, z)] = uint32_t(rest_.size());
                rest_.push_back({sum * (1 / n), {}});
            }
    skin_ = uint32_t(rest_.size());
    for (size_t z = 1; z + 1 < nz; z++)
        for (size_t y = 1; y + 1 < ny; y++)
            for (size_t x = 1; x + 1 < nx; x++) {
                const float a = f[at(x, y, z)];
                auto face = [&](float b, size_t p, size_t q, size_t r, size_t s) {
                    if ((a < 0) == (b < 0)) return;
                    const uint32_t c[4] = {is[p], is[q], is[r], is[s]};         // (in the order of a picture: two above, two below)
                    for (uint32_t i : c) from_.push_back(i);
                };
                face(f[at(x + 1, y, z)], at(x, y - 1, z - 1), at(x, y, z - 1), at(x, y - 1, z), at(x, y, z));
                face(f[at(x, y + 1, z)], at(x - 1, y, z - 1), at(x, y, z - 1), at(x - 1, y, z), at(x, y, z));
                face(f[at(x, y, z + 1)], at(x - 1, y - 1, z), at(x, y - 1, z), at(x - 1, y, z), at(x, y, z));
            }
    faces_ = uint32_t(from_.size() / 4);
    // Which bones each point goes with: those that are near.
    holds_.resize(rest_.size());
    spread(16, [&](size_t n) {
        for (size_t i = rest_.size() * n / 16; i < rest_.size() * (n + 1) / 16; i++) {
            float d[JOINTED], low = 1e9f, w[JOINTED], all = 0;
            std::fill(d, d + JOINTED, 1e9f);
            for (const Part& l : parts()) d[l.bone] = std::min(d[l.bone], from(l, rest_[i].p));
            for (float v : d) low = std::min(low, v);
            for (int k = 0; k < JOINTED; k++) w[k] = std::exp(-(d[k] - low) / (k == JAW || k == HEAD ? 1.6f : 3.2f));
            Hold& h = holds_[i];
            for (int k = 0; k < 4; k++) {
                const int b = int(std::max_element(w, w + JOINTED) - w);
                if (w[b] < 0.02f) break;
                h.bone[k] = uint8_t(b), h.much[k] = w[b], all += w[b], w[b] = 0;
            }
            for (float& v : h.much) v /= all;
        }
    });
    smooth();
}

// Which way each point of his skin looks.
void Dog::smooth() {
    std::vector<V3> n(skin_);
    for (size_t i = 0; i < size_t(faces_) * 4; i += 4) {
        const uint32_t* c = &from_[i];
        V3 v = cross(rest_[c[3]].p - rest_[c[0]].p, rest_[c[1]].p - rest_[c[2]].p);
        const V3 mid = (rest_[c[0]].p + rest_[c[1]].p + rest_[c[2]].p + rest_[c[3]].p) * 0.25f, was = rest_[c[0]].n;
        if (length(was) > 0 ? dot(v, was) < 0 : field(mid + unit(v) * 0.4f) < field(mid - unit(v) * 0.4f)) v = v * -1;
        for (int k = 0; k < 4; k++) n[c[k]] = n[c[k]] + v;
    }
    for (size_t i = 0; i < skin_; i++) rest_[i].n = unit(n[i]);
}

// Each point as far out as nearly all the pictures let it be.
void Dog::hew(const std::vector<Sheet>& film) {
    constexpr float IN = 7, OUT = 2.5f;
    constexpr int EVERY = 2, STEPS = 34;
    std::vector<Skinner> pose;
    for (int f = 0; f < FRAMES; f += EVERY) pose.emplace_back(walking(float(f) / FRAMES));
    std::vector<float> out(skin_), much(skin_, 1);
    spread(64, [&](size_t part) {
        for (size_t i = skin_ * part / 64; i < skin_ * (part + 1) / 64; i++) {
            const Point& p = rest_[i];
            const Hold& h = holds_[i];
            int lost[STEPS + 1] = {}, all = 0;
            const int bone = h.bone[0];             // his hair stands out from his skin, most of all on his mane and his tail
            const float under = bone == TAIL || bone == TAIL2 ? 3.6f : bone == CHEST || bone == PELVIS || bone == HEAD ? 1 + (bone == PELVIS ? 1.5f : 4) * ease(p.n.y, -0.35f, 0.3f) : 0.9f;
            for (size_t f = 0; f < pose.size(); f++) {
                const V3 a = pose[f].place(p.p - p.n * IN, h), b = pose[f].place(p.p + p.n * OUT, h);
                for (int d = 0; d < SIDES; d++) {
                    const Sheet& s = film[size_t(d * FRAMES) + f * EVERY];
                    const Seen u = Eye(d).see(a), v = Eye(d).see(b);
                    all++;
                    for (int k = 0; k <= STEPS; k++) {
                        const float t = float(k) / STEPS;
                        const int x = int(u.x + (v.x - u.x) * t), y = int(u.y + (v.y - u.y) * t);
                        lost[k] += x >= 0 && y >= 0 && x < 320 && y < 200 && s.off[size_t(y * 320 + x)] > -under;
                    }
                }
            }
            int k = 0;
            while (k < STEPS && float(lost[k + 1]) <= 0.05f * float(all)) k++;
            out[i] = -IN + (IN + OUT) * float(k) / STEPS;
            float face = 1e9f, body = 1e9f;
            for (const Part& l : parts()) (l.face ? face : body) = std::min(l.face ? face : body, from(l, p.p));
            much[i] = ease(face - body, 0, 5);           // (his face is as it was measured)
        }
    });
    std::vector<std::vector<uint32_t>> by(skin_);
    for (size_t i = 0; i < size_t(faces_) * 4; i += 4)
        for (auto [a, b] : {std::pair{0, 1}, {1, 3}, {3, 2}, {2, 0}}) by[from_[i + size_t(a)]].push_back(from_[i + size_t(b)]), by[from_[i + size_t(b)]].push_back(from_[i + size_t(a)]);
    for (int again = 0; again < 14; again++) {
        std::vector<float> now(skin_);
        for (size_t i = 0; i < skin_; i++) {
            float sum = out[i] * 2, n = 2;
            for (uint32_t k : by[i]) sum += out[k], n++;
            now[i] = sum / n;
        }
        out.swap(now);
    }
    for (size_t i = 0; i < skin_; i++) rest_[i].p = rest_[i].p + rest_[i].n * (out[i] * much[i]);
    for (int again = 0; again < 4; again++) {
        std::vector<V3> now(skin_);
        for (size_t i = 0; i < skin_; i++) {
            V3 sum = rest_[i].p * 2;
            float n = 2;
            for (uint32_t k : by[i]) sum = sum + rest_[k].p, n++;
            now[i] = mix(rest_[i].p, sum * (1 / n), much[i]);
        }
        for (size_t i = 0; i < skin_; i++) rest_[i].p = now[i];
    }
    smooth();
}

// ---------------------------------------------------------------- teeth, claws, eyes, tongue and hair

namespace {
constexpr int SIZE = 2048, EACH = 8, ACROSS = SIZE / EACH;      // each face of his skin has so many of the texture's pixels, each way
constexpr int SWATCH = 64;                                      // at its end: what teeth, claws, tongue and eyes are painted with
enum { IVORY, CLAW, TONGUE, EYE, SWATCHES };
Farmer::Place swatch(int which, float u, float v) {
    return {(float(which * SWATCH) + 5 + u * float(SWATCH - 10)) / SIZE, (float(SIZE - SWATCH) + 5 + v * float(SWATCH - 10)) / SIZE};
}
Farmer::Place onFace(size_t face, float u, float v) {            // u, v: 0 to 1
    return {(float(face % size_t(ACROSS) * EACH) + 0.5f + u * float(EACH - 1)) / SIZE, (float(face / size_t(ACROSS) * EACH) + 0.5f + v * float(EACH - 1)) / SIZE};
}
}  // namespace

void Dog::add() {
    const Bones& b = atRest();
    auto point = [&](int bone, V3 p, V3 n, Place at) {       // p, n: as the bone has them
        rest_.push_back({b.at[bone] + b.turn[bone] * p, unit(b.turn[bone] * n)});
        Hold h;
        h.bone[0] = uint8_t(bone), h.much[0] = 1;
        holds_.push_back(h), from_.push_back(uint32_t(rest_.size() - 1)), places.push_back(at);
        return uint32_t(from_.size() - 1);
    };
    // Something pointed that bends over from `way` to `to`.
    auto horn = [&](int bone, V3 p, V3 way, V3 to, float len, float r, float flat, int which) {
        constexpr int ROUND = 10, UP = 7;
        V3 on = p, w = unit(way);
        for (int j = 0; j <= UP; j++) {
            const float t = float(j) / UP, thick = r * std::sqrt(std::max(0.f, 1 - t * t * 0.985f)) * (1 - 0.25f * t);
            V3 side = unit(cross(w, std::fabs(w.x) < 0.8f ? V3{1, 0, 0} : V3{0, 0, 1})), other = cross(w, side);
            for (int i = 0; i <= ROUND; i++) {
                const float a = 2 * PI * float(i) / ROUND;
                const V3 n = side * (std::cos(a) * flat) + other * std::sin(a);
                const uint32_t k = point(bone, on + n * thick, n + w * (0.25f + t * t), swatch(which, float(i) / ROUND, t));
                if (j && i) {
                    const uint32_t d = k, c = d - 1, bb = d - ROUND - 1, a_ = bb - 1;
                    for (uint32_t x : {a_, bb, c, bb, d, c}) tri.push_back(x);
                }
            }
            w = unit(mix(way, to, (t + 0.5f / UP))), on = on + w * (len / UP);
        }
    };
    auto ball = [&](int bone, V3 p, V3 r, int which) {
        constexpr int ROUND = 20, UP = 12;
        for (int j = 0; j <= UP; j++)
            for (int i = 0; i <= ROUND; i++) {
                const float a = 2 * PI * float(i) / ROUND, e = PI * float(j) / UP;
                const V3 n{std::cos(a) * std::sin(e), std::sin(a) * std::sin(e), std::cos(e)};
                const Place at = which == EYE ? swatch(which, 0.5f + 0.5f * n.x * std::min(1.f, e / (PI / 2)), 0.5f + 0.5f * n.y * std::min(1.f, e / (PI / 2))) : swatch(which, 0.5f + 0.5f * n.x, 0.5f - 0.5f * n.z);
                const uint32_t d = point(bone, p + V3{n.x * r.x, n.y * r.y, n.z * r.z}, {n.x / r.x, n.y / r.y, n.z / r.z}, at);
                if (j && i) { const uint32_t c = d - 1, bb = d - ROUND - 1, a_ = bb - 1; for (uint32_t x : {a_, bb, c, bb, d, c}) tri.push_back(x); }
            }
    };
    Dice roll{77};
    // His teeth stand along two bows, the upper from the head's joint, the lower from the jaw's; the third and the middle ones are long.
    for (int up = 0; up < 2; up++) {
        const int n = up ? 15 : 13;
        for (int i = 0; i < n; i++) {
            const float s = 2 * float(i) / float(n - 1) - 1, a = std::fabs(s), c = std::copysign(std::pow(a, 0.8f), s);
            const float round = std::sqrt(std::max(0.f, 1 - std::pow(std::fabs(c), 2.6f)));
            const V3 at = up ? V3{8.6f * c, -14.2f - 0.6f * a * a, 12.5f + 12.3f * round} : V3{8.2f * c, -5.6f + 1.9f * a * a, 0.5f + 13.6f * round};
            const bool long_ = std::fabs(a - 0.57f) < 0.075f, mid = a < 0.01f;
            const float len = (long_ ? 4.1f : mid ? 3.3f : 2.2f) * roll(0.92f, 1.08f), r = long_ ? 1.2f : mid ? 1.1f : 0.88f;
            const V3 out{0.22f * c, 0, 0.18f * round};
            horn(up ? HEAD : JAW, at, V3{0, up ? -1.f : 1.f, 0} + out, V3{0, up ? -1.f : 1.f, 0} - out * 0.6f, len, r, 0.95f, IVORY);
        }
    }
    ball(JAW, {0, -5.4f, 5}, {4.6f, 1.6f, 7}, TONGUE);
    for (float s : {-1.f, 1.f}) ball(HEAD, {7.4f * s, -7.0f, 23.6f}, {1.7f, 1.45f, 1.7f}, EYE);
    for (int side = 0; side < 2; side++) {
        const float s = side ? -1.f : 1.f;
        for (int i = 0; i < 4; i++) {
            const float a = (float(i) - 1.5f) / 1.5f;
            horn(side ? L_PAW : R_PAW, {s * (-2.4f + 7.0f * a), -2.6f, 11.6f - 2.4f * a * a}, {0.25f * a * s, 0.05f, 1}, {0.2f * a * s, -0.9f, 0.7f}, 7.5f, 2, 1, CLAW);
            horn(side ? L_FOOT : R_FOOT, {s * (-3 + 6.2f * a), -38.6f, 15.5f - 2.6f * a * a}, {0.25f * a * s, 0.05f, 1}, {0.2f * a * s, -0.9f, 0.7f}, 6.5f, 1.8f, 1, CLAW);
        }
    }
}

void Dog::hair() {
    const Bones& b = atRest();
    Dice roll{4242};
    const size_t faces = faces_;
    for (size_t f = 0; f < faces; f++) {
        const uint32_t root = from_[f * 4 + size_t(roll() * 3.99f)];
        const Point r = rest_[root];     // (copies: the lists grow below, and may move)
        const Hold h = holds_[root];
        const int bone = h.bone[0];
        const V3 q = back(b.turn[bone], r.p - b.at[bone]), up{0, 1, 0};
        float len = 0, dense = 0, stand = 0.35f;       // stand: how far it stands off
        V3 lie{0, -0.35f, -1};
        const float above = ease(r.n.y, -0.35f, 0.35f);
        switch (bone) {
        case PELVIS: len = 2 + 4.5f * above, dense = 0.15f + 0.4f * above, stand = 0.3f; break;
        case CHEST: len = 2.4f + (5 + 3.5f * ease(q.z, 5, 45)) * above, dense = 0.18f + 0.62f * above, stand = 0.3f + 0.3f * ease(q.z, 20, 55); break;
        case HEAD:
            if (std::fabs(q.x) > 6 && q.z > -1 && q.z < 11 && q.y > 8) len = 1.6f, dense = 0.5f, lie = {0, 1, -0.2f};
            else if (q.z > 4 && q.y < 5) len = q.z > 17 && q.y < -4 ? 0 : 1.9f, dense = 0.5f, lie = {r.n.x, 0.2f, -0.8f};     // the hood
            else len = 9.5f * ease(q.y, -14, -2) + 2, dense = 0.95f, stand = 0.75f, lie = {r.n.x * 0.5f, 0.7f, -0.3f};
            break;
        case TAIL: case TAIL2: len = bone == TAIL ? 4 + 5 * ease(-q.z, 4, 30) : 9.5f, dense = 0.95f, stand = 0.42f, lie = b.turn[TAIL2] * V3{0, 0.42f, -0.9f}; break;
        case R_ARM: case L_ARM: len = 2.2f, dense = 0.12f, lie = {0, -1, -0.3f}; break;
        case R_FORE: case L_FORE: len = 1.8f + 3.6f * ease(-q.y, 12, 34), dense = 0.15f + 0.45f * ease(-q.y, 12, 34), stand = 0.22f, lie = b.turn[bone] * V3{0, -1, -0.12f}; break;
        case R_THIGH: case L_THIGH: len = 2.2f + 3 * ease(q.z, 6, 22), dense = 0.15f + 0.35f * ease(q.z, 6, 22), lie = {0, -1, -0.35f}; break;
        case R_SHIN: case L_SHIN: len = 2.2f, dense = 0.15f, lie = b.turn[bone] * V3{0, -0.3f, -1}; break;
        case R_FOOT: case L_FOOT: len = 2 + 3.6f * ease(-q.z, -4, 5), dense = 0.3f + 0.3f * ease(-q.z, -4, 5), stand = 0.3f, lie = b.turn[bone] * V3{0, -0.8f, -0.6f}; break;
        case R_PAW: case L_PAW: if (q.z < 6) len = 3, dense = 0.4f, stand = 0.25f, lie = {0, -1, 0}; break;
        default: break;
        }
        if (len <= 0 || r.n.y < -0.85f) continue;
        for (int n = 0; n < 5; n++) {
            if (roll() > dense) continue;
            const float l = len * roll(0.65f, 1.25f), wide = std::min(0.5f, 0.2f + 0.035f * l);
            V3 along = lie - r.n * dot(lie, r.n);
            along = unit(along) + V3{roll(-0.35f, 0.35f), roll(-0.25f, 0.35f), roll(-0.35f, 0.35f)};
            const V3 w0 = unit(unit(along) * (1 - stand) + r.n * (stand + 0.12f)), w1 = unit(w0 + unit(along) * 0.5f - up * 0.12f);
            const V3 side = unit(cross(w0, r.n)), p0 = r.p - r.n * 0.7f + side * roll(-0.8f, 0.8f) + unit(along) * roll(-0.8f, 0.8f), p1 = p0 + w0 * (l * 0.55f), p2 = p1 + w1 * (l * 0.55f);
            const V3 n0 = unit(r.n + w0 * 0.1f), at[5] = {p0 - side * wide, p0 + side * wide, p1 - side * (wide * 0.62f), p1 + side * (wide * 0.62f), p2};
            const uint32_t first = uint32_t(from_.size());
            for (int k = 0; k < 5; k++) {
                rest_.push_back({at[k], unit(n0 + side * (k == 4 ? 0.f : k & 1 ? 0.35f : -0.35f))}), holds_.push_back(h), from_.push_back(uint32_t(rest_.size() - 1));
                places.push_back(onFace(f, k == 4 ? 0.5f : k & 1 ? 0.62f : 0.38f, 0.5f));
            }
            for (uint32_t k : {0u, 1u, 2u, 1u, 3u, 2u, 2u, 3u, 4u}) tri.push_back(first + k);
        }
    }
}

// ---------------------------------------------------------------- his skin's paint

void Dog::paint(const std::vector<Sheet>& film) {
    struct Sum { float r = 0, g = 0, b = 0, w = 0; };
    const size_t texels = size_t(faces_) * EACH * EACH;
    std::vector<Sum> total(texels), before;
    constexpr int EVERY = 4;
    std::vector<std::vector<Point>> frames;
    for (int f = 0; f < FRAMES; f += EVERY) frames.push_back(pose(walking(float(f) / FRAMES)));
    // Not his hair (it comes last): the skin, the teeth and the claws are what hides one another.
    const size_t solid = solid_;
    std::vector<uint8_t> face(faces_);
    for (size_t f = 0; f < faces_; f++) {
        float a = 1e9f, b = 1e9f;
        for (const Part& l : parts()) (l.face ? a : b) = std::min(l.face ? a : b, from(l, rest_[from_[f * 4]].p));
        face[f] = a < b + 1;
    }
    for (int pass = 0; pass < 2; pass++) {
        before = total;
        std::fill(total.begin(), total.end(), Sum{});
        std::atomic<int> next{0};
        std::mutex one;
        std::vector<std::thread> threads;
        const int views = int(frames.size()) * SIDES;
        for (int t = std::clamp(int(std::thread::hardware_concurrency()), 1, 8); t > 0; t--)
            threads.emplace_back([&] {
                std::vector<Sum> own(texels);
                std::vector<Seen> seen(from_.size());
                std::vector<float> looks(from_.size()), deep;
                for (int v; (v = next++) < views;) {
                    const int side = v % SIDES, f = v / SIDES;
                    const Sheet& s = film[size_t(side * FRAMES + f * EVERY)];
                    if (!s.w) continue;
                    const Eye eye(side);
                    const std::vector<Point>& p = frames[size_t(f)];
                    for (size_t i = 0; i < p.size(); i++) seen[i] = eye.see(p[i].p), looks[i] = dot(p[i].n, unit(eye.at() - p[i].p));
                    deep.assign(640 * 400, 1e9f);
                    lay(seen, tri, 0, solid, 2, 640, 400, [&](size_t i, float z, float, float, float) { deep[i] = std::min(deep[i], z); });
                    const float off = std::remainder(float(f * EVERY - 20), float(FRAMES)), mostly = 0.004f + std::exp(-off * off / 8);
                    for (size_t k = 0; k < faces_; k++) {
                        const size_t c = k * 4;
                        if (std::max({looks[c], looks[c + 1], looks[c + 2], looks[c + 3]}) < 0.2f) continue;
                        for (size_t i = 0; i < size_t(EACH * EACH); i++) {
                            const float a = float(i % EACH) / (EACH - 1), b = float(i / EACH) / (EACH - 1), w[4] = {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b};
                            float l = 0, x = 0, y = 0, z = 0;
                            for (size_t j = 0; j < 4; j++) l += w[j] * looks[c + j], x += w[j] * seen[c + j].x, y += w[j] * seen[c + j].y, z += w[j] * seen[c + j].z;
                            if (l < 0.2f) continue;
                            const int dx = int(x * 2), dy = int(y * 2);
                            if (dx < 1 || dy < 1 || dx >= 639 || dy >= 399) continue;
                            const size_t at = size_t(dy) * 640 + size_t(dx);
                            if (z > std::min({deep[at], deep[at - 1], deep[at + 1], deep[at - 640], deep[at + 640]}) + 1.8f) continue;
                            V3 q;
                            if (s.at(x, y, q) < 0.97f) continue;
                            if (q.y > 118 && q.y > 0.62f * q.x) continue;                      // a tooth
                            if (!face[k] && q.x < 34 && q.x < 1.5f * q.y + 12) continue;       // his hood, not his neck
                            float much = l * l * l * l;
                            if (pass) {
                                const Sum& o = before[k * EACH * EACH + i];
                                const V3 d = q - V3{o.r, o.g, o.b} * (1 / o.w);
                                much *= std::exp(-dot(d, d) / (2 * 40 * 40)) * much * mostly;
                            }
                            Sum& o = own[k * EACH * EACH + i];
                            o.r += q.x * much, o.g += q.y * much, o.b += q.z * much, o.w += much;
                        }
                    }
                }
                std::lock_guard<std::mutex> l(one);
                for (size_t k = 0; k < texels; k++) total[k].r += own[k].r, total[k].g += own[k].g, total[k].b += own[k].b, total[k].w += own[k].w;
            });
        for (auto& t : threads) t.join();
    }
    // What no picture shows: from round about.
    std::vector<V3> skin(texels), has(skin_);
    std::vector<uint8_t> sure(texels);
    std::vector<float> n(skin_);
    for (size_t k = 0; k < texels; k++)
        if (total[k].w > 0.004f) {
            skin[k] = V3{total[k].r, total[k].g, total[k].b} * (1 / total[k].w), sure[k] = 1;
            const size_t i = k % (EACH * EACH), c = k / (EACH * EACH) * 4 + (i % EACH >= EACH / 2) + (i / EACH >= EACH / 2) * 2;
            has[from_[c]] = has[from_[c]] + skin[k], n[from_[c]]++;
        }
    std::vector<uint8_t> known(skin_);
    for (size_t i = 0; i < skin_; i++) if (n[i] > 0) has[i] = has[i] * (1 / n[i]), known[i] = 1;
    const std::vector<uint8_t> first = known;
    for (int again = 0, more = 1; more || again < 60; again++) {
        more = 0;
        std::vector<V3> sum(skin_);
        std::vector<float> m(skin_);
        for (size_t f = 0; f < size_t(faces_) * 4; f += 4)
            for (size_t a = 0; a < 4; a++) for (size_t c = 0; c < 4; c++) if (a != c && known[from_[f + c]]) sum[from_[f + a]] = sum[from_[f + a]] + has[from_[f + c]], m[from_[f + a]]++;
        for (size_t i = 0; i < skin_; i++) if (!first[i] && m[i] > 0) more += !known[i], has[i] = sum[i] * (1 / m[i]), known[i] = 1;
        if (again > 2000) break;
    }
    atlas.size = SIZE, atlas.px.assign(size_t(SIZE) * SIZE, 0xFF000000u);
    auto rgb = [](V3 c) { auto b = [](float v) { return uint32_t(std::clamp(v + 0.5f, 0.f, 255.f)); }; return 0xFF000000u | b(c.z) << 16 | b(c.y) << 8 | b(c.x); };
    Dice roll{9};
    for (size_t k = 0; k < texels; k++) {
        const size_t f = k / (EACH * EACH), i = k % (EACH * EACH), c = f * 4;
        if (!sure[k]) {
            const float a = float(i % EACH) / (EACH - 1), b = float(i / EACH) / (EACH - 1);
            skin[k] = ((has[from_[c]] * (1 - a) + has[from_[c + 1]] * a) * (1 - b) + (has[from_[c + 2]] * (1 - a) + has[from_[c + 3]] * a) * b) * (i % EACH && i / EACH && i % EACH < EACH - 1 && i / EACH < EACH - 1 ? roll(0.9f, 1.1f) : 1.f);
        }
        atlas.px[(f / size_t(ACROSS) * EACH + i / EACH) * SIZE + f % size_t(ACROSS) * EACH + i % EACH] = rgb(skin[k]);
    }
    for (int w = 0; w < SWATCHES; w++)
        for (int y = 0; y < SWATCH; y++)
            for (int x = 0; x < SWATCH; x++) {
                const float u = std::clamp((float(x) - 4.5f) / float(SWATCH - 10), 0.f, 1.f), v = std::clamp((float(y) - 4.5f) / float(SWATCH - 10), 0.f, 1.f), g = roll(0.94f, 1.06f), r = std::hypot(u - 0.5f, v - 0.5f) * 2;
                V3 c;
                if (w == IVORY) c = mix(V3{120, 92, 48}, V3{232, 224, 158}, ease(v, 0, 0.45f)) * g;
                if (w == CLAW) c = mix(V3{44, 38, 32}, V3{92, 86, 76}, ease(v, 0, 0.6f)) * (g * (0.9f + 0.1f * std::sin(u * 40)));
                if (w == TONGUE) c = mix(V3{218, 96, 84}, V3{120, 34, 30}, v) * (g * (0.75f + 0.25f * std::min(1.f, std::fabs(u - 0.5f) * 9)));
                if (w == EYE) c = r < 0.3f ? V3{8, 6, 6} : r < 0.62f ? mix(V3{235, 150, 40}, V3{150, 58, 14}, (r - 0.3f) / 0.32f) * g : V3{34, 14, 9};
                atlas.px[size_t(SIZE - SWATCH + y) * SIZE + size_t(w * SWATCH + x)] = rgb(c);
            }
}

// ---------------------------------------------------------------- his ways to stand and go

Dog::Stance Dog::walking(float phase) {
    Stance s;
    for (int h = 0; h < int(std::size(WALK)); h++) {
        const float a = 2 * PI * phase * float((h + 1) / 2), k = !h ? 1 : h & 1 ? std::cos(a) : std::sin(a);
        for (int i = 0; i < JOINTED; i++) s.turn[i] = s.turn[i] + V3{float(WALK[h][i][0]), float(WALK[h][i][1]), float(WALK[h][i][2])} * (k / 1000);
        s.at = s.at + V3{float(WALK_AT[h][0]), float(WALK_AT[h][1]), float(WALK_AT[h][2])} * (k / 100);
    }
    return s;
}
// The mean of his walk, the same on both sides.
Dog::Stance Dog::standing() {
    Stance s;
    for (int i = 0; i < JOINTED; i++) {
        const short *a = WALK[0][i], *b = WALK[0][MIRROR[i]];
        s.turn[i] = V3{float(a[0] + b[0]), float(a[1] - b[1]), float(a[2] - b[2])} * 0.0005f;
    }
    s.at = V3{0, float(WALK_AT[0][1]), float(WALK_AT[0][2])} * 0.01f;
    return s;
}
float Dog::stride() {
    static const float all = [] {
        constexpr int N = 80;
        float sum = 0;
        std::vector<Bones> b;
        for (int i = 0; i < N; i++) b.push_back(set(walking(float(i) / N)));
        for (int i = 0; i < N; i++) {
            const Bones &p = b[size_t(i)], &q = b[size_t((i + 1) % N)];
            const int foot = p.at[R_PAW].y < p.at[L_PAW].y ? R_PAW : L_PAW;
            sum += p.at[foot].z - q.at[foot].z;
        }
        return sum;
    }();
    return all;
}

std::vector<Dog::Point> Dog::pose(const Stance& s) const {
    const Skinner k(s);
    std::vector<Point> all(rest_.size()), o(from_.size());
    spread(4, [&](size_t n) { for (size_t i = all.size() * n / 4; i < all.size() * (n + 1) / 4; i++) all[i] = {k.place(rest_[i].p, holds_[i]), unit(k.way(rest_[i].n, holds_[i]))}; });
    for (size_t i = 0; i < o.size(); i++) o[i] = all[from_[i]];
    return o;
}

std::vector<uint8_t> Dog::pack() const {
    std::vector<uint8_t> d;
    auto add = [&](const auto& v) {
        const uint64_t n = v.size() * sizeof v[0];
        const uint8_t *a = reinterpret_cast<const uint8_t*>(&n), *b = reinterpret_cast<const uint8_t*>(v.data());
        d.insert(d.end(), a, a + 8), d.insert(d.end(), b, b + n);
    };
    add(rest_), add(holds_), add(from_), add(places), add(tri);
    return d;
}
bool Dog::unpack(const std::vector<uint8_t>& d) {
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
    for (const Hold& h : holds_) for (uint8_t b : h.bone) if (b >= JOINTED) return false;
    return true;
}

std::unique_ptr<Dog> Dog::make(const dl::Resources& res, const std::string& keep, bool again) {
    constexpr const char* WALKS = "MO\\DOGI0001";
    const auto walk = res.tryLoad(std::string(WALKS) + ".HNM");
    if (!walk) return nullptr;
    const dl::Hnm walks(*walk);
    if (walks.frameCount() < FIRST + FRAMES * SIDES) return nullptr;
    bigview::Pack packs[2];
    packs[0].read(res.findBeside(bigview::kPeople2, false, {"."})), packs[1].read(res.findBeside(bigview::kPeople, false, {"."}));
    std::unique_ptr<Dog> d(new Dog);
    Mark mark;
    mark.add(DL3D_DOG, sizeof DL3D_DOG);            // (CMakeLists.txt makes it from the sources)
    mark.add(walk->data(), walk->size());
    for (const bigview::Pack& p : packs)
        for (int i = 0; i < FRAMES * SIDES; i++) {
            const bigview::Place at = p.find(WALKS, size_t(FIRST + i));
            mark.add(at.at), mark.add(at.size);
        }
    std::vector<uint8_t> more;
    d->kept = !keep.empty() && !again && loadPainting(keep, mark.n, d->atlas, d->large, &more) && d->unpack(more);
    if (d->kept) return d;
    d.reset(new Dog);

    std::vector<Sheet> film(FRAMES * SIDES);
    std::atomic<int> large{0};
    spread(film.size(), [&](size_t i) {
        int n = 0;
        film[i] = readSheet(walks, i + FIRST, WALKS, packs, n);
        large += n;
    });
    d->large = large;
    d->build();
    d->hew(film);
    if ((d->faces_ + size_t(ACROSS) - 1) / size_t(ACROSS) * EACH > size_t(SIZE - SWATCH)) throw std::runtime_error("the dog's skin is too large");
    for (size_t f = 0; f < d->faces_; f++) {
        for (int k = 0; k < 4; k++) d->places.push_back(onFace(f, float(k & 1), float(k >> 1)));
        const uint32_t a = uint32_t(f * 4);
        for (uint32_t k : {a, a + 1, a + 2, a + 1, a + 3, a + 2}) d->tri.push_back(k);
    }
    d->add();
    d->solid_ = uint32_t(d->tri.size());
    d->paint(film);
    d->hair();
    if (!keep.empty() && !savePainting(keep, mark.n, d->atlas, d->large, d->pack())) std::fprintf(stderr, "Can't write %s\n", keep.c_str());
    return d;
}

// ---------------------------------------------------------------- what he does

void Watch::step(float dt, V3 you) {
    clock_ += dt;
    const V3 d{you.x - at.x, 0, you.z - at.z};
    const float far = length(d);
    auto go = [&](float& v, float to, float speed) { v += std::clamp(to - v, -speed * dt, speed * dt); };
    // With his bone he first goes back a few steps, out of the gate: there is room to turn round.
    const V3 behind = home_ - V3{std::sin(homeYaw_), 0, std::cos(homeYaw_)} * 190.f;
    const bool backs = leaves_ && !turned_;
    while (!way_.empty() && std::hypot(way_[0].x - at.x, way_[0].z - at.z) < 60) way_.erase(way_.begin());
    hears_ = std::max(0.f, hears_ - dt);
    const V3 goal = backs ? behind : way_.empty() ? to_ : way_[0], way{goal.x - at.x, 0, goal.z - at.z};
    const bool left = leaves_ && hears_ <= 0 && length(way) > 8;
    const bool blocked = pace_ < 1 && far < 210 && dot(unit(way), unit(d)) > 0.6f;     // somebody stands in his way: he waits (not if he was whistled at)
    const bool walks = left && !blocked;
    if (backs && !left) turned_ = true;
    go(anger_, !leaves_ && far < 620 ? 1.f : 0.f, 1.4f);
    // He faces whoever comes, as far as the gate lets him.
    const float to = std::atan2(d.x, d.z);
    const float want = backs ? homeYaw_ : walks ? std::atan2(way.x, way.z) : leaves_ ? (far < 500 ? to : yaw) : homeYaw_ + (far < 620 ? std::clamp(std::remainder(to - homeYaw_, 2 * PI), -about_, about_) : 0.f);
    const float off = std::remainder(want - yaw, 2 * PI);
    const bool turns = std::fabs(off) > (turning_ > 0.05f || walks ? 0.04f : leaves_ ? 0.9f : 0.2f);
    go(turning_, turns ? 1.f : 0.f, 3);
    yaw += std::clamp(off, -1.5f * dt, 1.5f * dt) * turning_;
    go(going_, walks && std::fabs(off) < 0.6f ? 1.f : 0.f, 1.8f);
    const float pace = backs ? 0.55f : pace_;
    if (going_ > 0 || turning_ > 0) phase_ += dt * pace * std::max(going_, turning_ * 0.8f) * (backs ? -1.f : 1.f), phase_ -= std::floor(phase_);
    const float on = std::min(Dog::stride() * pace * going_ * dt, length(way));
    if (on > 0 && walks) at = at + unit(way) * on;
    const float seen = std::remainder(std::atan2(d.x, d.z) - yaw, 2 * PI);
    const bool looks = !walks && far < 900 && std::fabs(seen) < 1.5f;
    const float k = 1 - std::exp(-dt * 4);
    headYaw_ += ((looks ? std::clamp(seen, -0.7f, 0.7f) : 0.f) - headYaw_) * k;
    headPitch_ += ((hears_ > 0 ? -0.30f : looks ? -0.10f : 0.05f) - headPitch_) * k;
    bark_ += (growl - bark_) * (1 - std::exp(-dt * 14));
}

std::vector<Dog::Point> Watch::now(const Dog& dog, const std::function<float(float, float)>& ground) {
    const float g = going_ * going_ * (3 - 2 * going_), t = std::max(g, 0.5f * turning_);
    const Dog::Stance still = Dog::standing(), walk = Dog::walking(phase_);
    Dog::Stance s;
    for (int i = 0; i < Dog::MANY; i++) s.turn[i] = mix(still.turn[i], walk.turn[i], t);
    s.at = mix(still.at, walk.at, t);
    const float breath = std::sin(clock_ * (1.9f + 0.9f * anger_)), calm = 1 - g;
    s.turn[Dog::CHEST] = s.turn[Dog::CHEST] + V3{0.012f * breath * calm - 0.03f * bark_, headYaw_ * 0.15f, 0};
    s.turn[Dog::HEAD] = s.turn[Dog::HEAD] + V3{headPitch_ - 0.02f * breath - 0.16f * bark_ + 0.03f * std::sin(clock_ * 0.8f), headYaw_ * 0.85f + 0.05f * std::sin(clock_ * 0.53f) * calm, (0.05f * std::sin(clock_ * 0.71f) + 0.035f * std::sin(clock_ * 31) * bark_) * calm};
    s.turn[Dog::JAW].x += -0.20f + 0.24f * anger_ + 0.05f * breath * anger_ + 0.30f * bark_;     // (open as in the pictures: 0)
    s.turn[Dog::TAIL].y += (0.16f * std::sin(clock_ * 1.3f) + 0.05f * std::sin(clock_ * 2.9f)) * calm;
    s.turn[Dog::TAIL2].y += (0.20f * std::sin(clock_ * 1.3f - 0.9f)) * calm;
    std::vector<Dog::Point> p = dog.pose(s);
    float low = 1e9f;
    for (const auto& q : p) low = std::min(low, q.p.y);
    at.y = ground ? ground(at.x, at.z) : 0;
    const float c = std::cos(yaw), k = std::sin(yaw);
    for (auto& q : p) {
        q.p = {at.x + q.p.x * c + q.p.z * k, at.y + q.p.y - low, at.z + q.p.z * c - q.p.x * k};
        q.n = {q.n.x * c + q.n.z * k, q.n.y, q.n.z * c - q.n.x * k};
    }
    return p;
}
