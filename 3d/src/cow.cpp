#include "cow.h"
#include "bigview.h"
#include "cache.h"
#include "kfg.h"
#include "sheet.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <mutex>
#include <stdexcept>

// ---------------------------------------------------------------- where the pictures show her, and her bones

namespace {
constexpr float PI = 3.14159265f;
constexpr int JOINTED = Cow::MANY;

// She stands in two places, in one stance: her middle, which way she looks, and the cameras of the place.
struct Stand { const char* file; float x, y, z, way, fx, fy, cx, cy; };
constexpr Stand STANDS[2] = {{"RDOG", -1050.0f, -104.5f, -1505.0f, 116.6f, 221.95f, 266.35f, 160.05f, 98.78f},
                             {"PAT1", 254.6f, -125.0f, -506.0f, 314.9f, 236.73f, 277.43f, 159.4f, 100.04f}};
// The views in which nothing stands before her. good: how much the colours are worth there (she is lit from one side).
struct Look { int stand, view; float good; };
constexpr Look LOOKS[] = {{0, 25, 1}, {0, 14, 1.6f}, {0, 15, 1.6f}, {0, 19, 0.12f}, {0, 21, 0.12f}, {0, 26, 1}, {0, 8, 0.4f}, {0, 36, 0.5f}, {0, 33, 0.5f},
                          {1, 54, 1}, {1, 52, 1}, {1, 55, 1}, {1, 90, 0.5f}, {1, 45, 0.5f}, {1, 89, 0.12f}, {1, 83, 0.12f}, {1, 60, 1}, {1, 22, 0.7f}, {1, 23, 0.7f}, {1, 48, 0.2f},
                          {1, 62, 1}, {1, 85, 0.12f}, {1, 100, 1}, {1, 97, 1}, {1, 122, 0.1f}, {1, 75, 0.1f}, {1, 123, 0.1f}, {1, 77, 0.1f}, {1, 130, 0.2f}};

constexpr int PARENT[JOINTED] = {-1, Cow::PELVIS, Cow::CHEST, Cow::NECK, Cow::HEAD, Cow::HEAD, Cow::HEAD, Cow::HEAD, Cow::PELVIS, Cow::TAIL,
                                 Cow::CHEST, Cow::R_ARM, Cow::R_FORE, Cow::R_SHANK, Cow::CHEST, Cow::L_ARM, Cow::L_FORE, Cow::L_SHANK,
                                 Cow::PELVIS, Cow::R_THIGH, Cow::R_SHIN, Cow::R_HOCK, Cow::PELVIS, Cow::L_THIGH, Cow::L_SHIN, Cow::L_HOCK};
// Each bone's joint, as she stands in the pictures.
constexpr float JOINT[JOINTED][3] = {
    {0, 95, -60}, {0, 95, 10}, {0, 100, 88}, {0, 108, 178}, {0, 84, 184}, {0, 95.5f, 200}, {15, 114, 185}, {-15, 114, 185}, {0, 127, -123}, {0, 95, -131},
    {24, 98, 64}, {26, 54, 75.7f}, {29.5f, 33, 81.5f}, {31, 13, 84}, {-24, 98, 64}, {-26.7f, 54, 70}, {-30, 33, 71}, {-32.4f, 13, 64},
    {20, 93, -90}, {26, 56, -77}, {33, 35, -90}, {35.8f, 14, -76.5f}, {-20, 94, -91}, {-26.5f, 57, -80}, {-33.3f, 35.5f, -94}, {-37, 14, -91}};
V3 joint(int b) { return {JOINT[b][0], JOINT[b][1], JOINT[b][2]}; }

struct Eye {                                // of a view, in her own space
    V3 at;
    float c, s, fx, fy, cx, cy;
    Eye(const Stand& st, const dl::NavNode& n) : fx(st.fx), fy(st.fy), cx(st.cx), cy(st.cy) {
        const float way = st.way * PI / 180, C = std::cos(way), S = std::sin(way), x = float(n.x) - st.x, z = float(n.z) - st.z;
        at = {x * C - z * S, -st.y, x * S + z * C};
        const float t = float(n.facing & 7) * PI / 4 - way;
        c = std::cos(t), s = std::sin(t);
    }
    Seen see(V3 p) const {
        const V3 d = p - at;
        const float z = std::max(1.f, d.x * s + d.z * c);
        return {cx + fx * (d.x * c - d.z * s) / z, cy - fy * d.y / z, z};
    }
};

struct Bones { Turn turn[JOINTED]; V3 at[JOINTED]; };
Bones set(const Cow::Stance& s) {
    Bones b;
    for (int i = 0; i < JOINTED; i++) {
        const int up = PARENT[i];
        if (up < 0) b.turn[i] = turned(s.turn[i]), b.at[i] = joint(i) + s.at;
        else b.turn[i] = b.turn[up] * turned(s.turn[i]), b.at[i] = b.at[up] + b.turn[up] * (joint(i) - joint(up));
    }
    return b;
}
// From how she stands in the pictures to a stance.
struct Skinner {
    Turn turn[JOINTED];
    V3 at[JOINTED];
    explicit Skinner(const Cow::Stance& s) {
        const Bones b = set(s);
        for (int i = 0; i < JOINTED; i++) turn[i] = b.turn[i], at[i] = b.at[i] - turn[i] * joint(i);
    }
    V3 way(V3 n, const Cow::Hold& h) const {
        V3 o;
        for (int k = 0; k < 4 && h.much[k] > 0; k++) o = o + turn[h.bone[k]] * n * h.much[k];
        return o;
    }
    V3 place(V3 p, const Cow::Hold& h) const {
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
// Even noise, 0 to 1.
float noise(V3 p) {
    auto at = [](int x, int y, int z) { uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2147483647u; h = (h ^ (h >> 13)) * 1274126177u; return float((h ^ (h >> 16)) & 0xFFFF) / 65535.f; };
    const int x = int(std::floor(p.x)), y = int(std::floor(p.y)), z = int(std::floor(p.z));
    const float a = ease(p.x - float(x), 0, 1), b = ease(p.y - float(y), 0, 1), c = ease(p.z - float(z), 0, 1);
    float o = 0;
    for (int i = 0; i < 8; i++) o += at(x + (i & 1), y + (i >> 1 & 1), z + (i >> 2)) * (i & 1 ? a : 1 - a) * (i & 2 ? b : 1 - b) * (i & 4 ? c : 1 - c);
    return o;
}

// ---------------------------------------------------------------- her shape

// She is made of limbs with round ends that run into one another, a little fatter than she is: the pictures' outlines then cut
// away what is too much. fine: with sharper folds between them. sole: cut off flat below the ground.
struct Limb { int bone; V3 a, b; float ra, rb; bool fine = false, pair = false; };    // pair: and another like it on her left
const Limb LIMBS[] = {
    {Cow::PELVIS, {0, 88.5f, -56}, {0, 87, 0}, 50, 48}, {Cow::CHEST, {0, 87, 0}, {0, 85, 50}, 48, 44},
    {Cow::PELVIS, {0, 110, -74}, {0, 110.5f, -5}, 21, 23}, {Cow::CHEST, {0, 110.5f, -5}, {0, 111, 64}, 23, 25},
    {Cow::CHEST, {0, 84, 62}, {0, 86, 84}, 36, 36},
    {Cow::PELVIS, {14.6f, 107, -96}, {16.7f, 90, -74}, 33, 30, false, true},
    {Cow::NECK, {0, 108, 84}, {0, 109, 166}, 28, 17}, {Cow::NECK, {0, 90, 98}, {0, 94, 164}, 25, 14}, {Cow::CHEST, {0, 98, 80}, {0, 96, 104}, 32, 26},
    // her head: the skull with its tuft, the brows, the long face, cheeks and muzzle
    {Cow::HEAD, {0, 110, 181}, {0, 110.5f, 188}, 12.5f, 11.5f, true}, {Cow::HEAD, {5, 105, 187}, {7, 100, 193}, 11, 10.5f, true, true},
    {Cow::HEAD, {11.5f, 98, 195}, {10.5f, 92, 197.5f}, 7, 6, true, true},
    {Cow::HEAD, {0, 98, 197}, {0, 76, 207}, 11.5f, 9, true}, {Cow::HEAD, {4, 90, 194}, {3.6f, 74, 204}, 9.5f, 7.5f, true, true},
    {Cow::HEAD, {7, 92, 180}, {5.5f, 82, 191}, 11, 8.5f, true, true}, {Cow::HEAD, {4, 70.5f, 207}, {4.6f, 70, 210}, 7.2f, 6.6f, true, true},
    {Cow::JAW, {4.5f, 80, 185}, {2.8f, 66.5f, 203}, 7, 5, true, true}, {Cow::JAW, {0, 66, 203}, {0, 65.5f, 207}, 5, 4.4f, true},
    // the legs: fetlocks a little thicker, hooves of two claws
    {Cow::R_ARM, {24, 90, 66}, {25.5f, 57, 74}, 25, 15.5f, false, true}, {Cow::R_FORE, {26, 54, 75.7f}, {29.5f, 34, 81}, 12, 8.4f, false, true},
    {Cow::R_SHANK, {29.5f, 33, 81.5f}, {31, 15, 83.5f}, 8, 6.4f, true, true}, {Cow::R_HOOF, {31, 14, 84}, {31, 11, 86}, 7.4f, 7.2f, true, true},
    {Cow::R_HOOF, {34.6f, 9, 85.5f}, {35, 4.5f, 91.5f}, 5.8f, 6, true, true}, {Cow::R_HOOF, {27.4f, 9, 85.5f}, {27, 4.5f, 91.5f}, 5.8f, 6, true, true},
    {Cow::R_THIGH, {20, 86, -89}, {25.5f, 57, -78}, 33, 17, false, true}, {Cow::R_SHIN, {26, 56, -77}, {32.5f, 37, -89}, 14, 8.6f, false, true},
    {Cow::R_HOCK, {33, 36, -90}, {35.5f, 16, -78}, 8, 6.3f, true, true}, {Cow::R_FOOT, {35.8f, 14, -76.5f}, {36, 11, -74.5f}, 7.4f, 7.2f, true, true},
    {Cow::R_FOOT, {39.6f, 9, -75}, {40, 4.5f, -69}, 5.8f, 6, true, true}, {Cow::R_FOOT, {32.4f, 9, -75}, {32, 4.5f, -69}, 5.8f, 6, true, true},
    {Cow::PELVIS, {0, 48, -66}, {0, 47, -50}, 15, 11, true}, {Cow::PELVIS, {5.5f, 40, -64}, {5.8f, 25.5f, -64}, 3.6f, 2.6f, true, true}, {Cow::PELVIS, {5, 39, -53}, {5.3f, 27.5f, -53}, 3.4f, 2.5f, true, true},
    {Cow::TAIL, {0, 127, -121}, {0, 95, -131}, 7, 4, true}, {Cow::TAIL2, {0, 95, -131}, {0, 60, -129}, 3.8f, 3, true},
};
// Which bone of her left is this one's twin.
int twin(int b) {
    if (b == Cow::R_EAR) return Cow::L_EAR;
    if (b >= Cow::R_ARM && b < Cow::L_ARM) return b + 4;
    if (b >= Cow::R_THIGH && b < Cow::L_THIGH) return b + 4;
    return b;
}
struct Part { int bone; V3 a, b; float ra, rb; bool fine; };
const std::vector<Part>& parts() {
    static const std::vector<Part> all = [] {
        std::vector<Part> o;
        for (const Limb& l : LIMBS) {
            o.push_back({l.bone, l.a, l.b, l.ra, l.rb, l.fine});
            if (!l.pair) continue;
            // Her left legs stand elsewhere: each end goes with the joint that is nearest to it.
            const int first = l.bone, other = twin(first);
            auto over = [&](V3 p) {
                if (other == first) return V3{-p.x, p.y, p.z};
                const bool ends = first == Cow::R_HOOF || first == Cow::R_FOOT;
                const V3 a = joint(first), b = ends ? a : joint(first + 1), c = joint(other), d = ends ? c : joint(other + 1);
                const float t = ends ? 0.f : std::clamp(dot(p - a, b - a) / dot(b - a, b - a), 0.f, 1.f);
                const V3 q = p - mix(a, b, t), r = mix(c, d, t);
                return V3{r.x - q.x, r.y + q.y, r.z + q.z};
            };
            o.push_back({other, over(l.a), over(l.b), l.ra, l.rb, l.fine});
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
// How far a place is from her skin (inside: less than 0).
float field(V3 p) {
    constexpr float SOFT = 4.2f, SHARP = 1.3f, BOTH = 2.0f;
    float body = 0, fine = 0;
    for (const Part& l : parts()) {
        const float d = from(l, p);
        if (d > 30) continue;
        (l.fine ? fine : body) += std::exp(-d / (l.fine ? SHARP : SOFT));
    }
    const float a = body > 1e-12f ? -SOFT * std::log(body) : 31, b = fine > 1e-12f ? -SHARP * std::log(fine) : 31;
    const float low = std::min(a, b), all = low - BOTH * std::log(std::exp(-(a - low) / BOTH) + std::exp(-(b - low) / BOTH));
    return std::max(all, 0.2f - p.y);             // (her hooves are flat below)
}
}  // namespace

struct Cow::Shown { Sheet sheet; Eye eye; float good; int stand; };

void Cow::build() {
    // Cells, finer about her head; a point in each that her skin goes through, and a face wherever it goes between two.
    std::vector<float> X, Y, Z;
    for (float v = -64; v < 64; v += 1.66f) X.push_back(v);
    for (float v = -3; v < 150; v += 1.66f) Y.push_back(v);
    for (float v = -146; v < 226; v += v < 168 ? 1.8f : 1.1f) Z.push_back(v);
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
                    for (size_t i : {p, q, r, s}) from_.push_back(is[i]);     // (in the order of a picture: two above, two below)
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
            for (int k = 0; k < JOINTED; k++) w[k] = std::exp(-(d[k] - low) / (k == JAW ? 1.4f : k == NECK || k == CHEST || k == PELVIS || k == HEAD ? 6.f : 3.6f));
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

// Which way each point of her skin looks.
void Cow::smooth() {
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

// Each point as far out as the pictures let it be.
void Cow::hew(const std::vector<Shown>& shown) {
    constexpr float IN = 8, OUT = 2;
    constexpr int STEPS = 40;
    std::vector<float> out(skin_);
    spread(64, [&](size_t part) {
        for (size_t i = skin_ * part / 64; i < skin_ * (part + 1) / 64; i++) {
            const Point& p = rest_[i];
            const bool thin = holds_[i].bone[0] == TAIL || holds_[i].bone[0] == TAIL2 || (p.p.y < 60 && std::fabs(p.p.x) < 20 && p.p.z < -30);     // (her tail and udder: as they are)
            if (thin) continue;
            float lost[STEPS + 1] = {}, all = 0;
            for (const Shown& s : shown) {
                const Seen u = s.eye.see(p.p - p.n * IN), v = s.eye.see(p.p + p.n * OUT);
                if (u.z < 40 || v.z < 40) continue;
                if (std::min(u.x, v.x) < 1 || std::max(u.x, v.x) > 318 || std::min(u.y, v.y) < 1 || std::max(u.y, v.y) > 198) continue;
                const float worth = std::min(1.f, 420 / v.z);
                all += worth;
                for (int k = 0; k <= STEPS; k++) {
                    const float t = float(k) / STEPS;
                    const int x = int(u.x + (v.x - u.x) * t), y = int(u.y + (v.y - u.y) * t);
                    const float off = s.sheet.off[size_t(y * 320 + x)];
                    lost[k] += worth * std::clamp((off + 0.3f) / 0.8f, 0.f, 1.f);
                }
            }
            int k = 0;
            while (k < STEPS && lost[k + 1] <= 0.055f * all) k++;
            out[i] = std::min(0.f, -IN + (IN + OUT) * float(k) / STEPS);
        }
    });
    std::vector<std::vector<uint32_t>> by(skin_);
    for (size_t i = 0; i < size_t(faces_) * 4; i += 4)
        for (auto [a, b] : {std::pair{0, 1}, {1, 3}, {3, 2}, {2, 0}}) by[from_[i + size_t(a)]].push_back(from_[i + size_t(b)]), by[from_[i + size_t(b)]].push_back(from_[i + size_t(a)]);
    for (int again = 0; again < 26; again++) {
        std::vector<float> now(skin_);
        for (size_t i = 0; i < skin_; i++) {
            float sum = out[i] * 2, n = 2;
            for (uint32_t k : by[i]) sum += out[k], n++;
            now[i] = sum / n;
        }
        out.swap(now);
    }
    // Bones, sinews and folds need some thickness all the same.
    for (size_t i = 0; i < skin_; i++) {
        const int b = holds_[i].bone[0];
        const float most = b == HEAD || b == JAW || b >= R_ARM ? (rest_[i].p.y < 40 ? 2.f : 4.f) : 8.f;
        rest_[i].p = rest_[i].p + rest_[i].n * std::max(out[i], -most);
    }
    for (int again = 0; again < 8; again++) {
        std::vector<V3> now(skin_);
        for (size_t i = 0; i < skin_; i++) {
            V3 sum = rest_[i].p * 2;
            float n = 2;
            for (uint32_t k : by[i]) sum = sum + rest_[k].p, n++;
            const bool fine = holds_[i].bone[0] == HEAD || holds_[i].bone[0] == JAW || rest_[i].p.y < 16;
            now[i] = mix(rest_[i].p, sum * (1 / n), fine ? 0.18f : 1.f);
        }
        for (size_t i = 0; i < skin_; i++) rest_[i].p = now[i];
    }
    smooth();
}

// ---------------------------------------------------------------- horns, ears, eyes and rope

namespace {
constexpr int SIZE = 2048, EACH = 8, ACROSS = SIZE / EACH;      // each face of her skin has so many of the texture's pixels, each way
constexpr int SWATCH = 64;                                      // at its end: what the other parts are painted with
enum { HORN, EAR, INNER, EYE, CORD, SWATCHES };
constexpr int RING_AROUND = 56, RING = (RING_AROUND + 1) * (Cow::ROUND + 1);     // the rope round her neck
constexpr V3 NOOSE{0, 99, 146};                                 // the middle of that, and how it leans
Farmer::Place swatch(int which, float u, float v) {
    return {(float(SIZE - (SWATCHES - which) * SWATCH) + 5 + u * float(SWATCH - 10)) / SIZE, (float(SIZE - SWATCH) + 5 + v * float(SWATCH - 10)) / SIZE};
}
// Where a face's square is, in squares: along a curve that keeps to one spot as long as it can, as the faces do too (see `make`).
// So squares that touch are of neighbours, which seen from afar run into one another.
std::pair<uint32_t, uint32_t> square(size_t face) {
    uint32_t x = 0, y = 0;
    for (uint32_t k = 0; k < 8; k++) x |= uint32_t(face >> (2 * k) & 1) << k, y |= uint32_t(face >> (2 * k + 1) & 1) << k;
    return {x, y};
}
constexpr size_t ROOM = size_t(ACROSS) * size_t(ACROSS) * 7 / 8;     // (what comes after that would meet the swatches)
Farmer::Place onFace(size_t face, float u, float v) {            // u, v: 0 to 1
    const auto [x, y] = square(face);
    return {(float(x * EACH) + 1 + u * float(EACH - 2)) / SIZE, (float(y * EACH) + 1 + v * float(EACH - 2)) / SIZE};     // (one more pixel all round)
}
constexpr V3 EYES{16.2f, 95.5f, 199.5f};
constexpr float BALL = 3.5f;
}  // namespace

void Cow::add() {
    auto point = [&](int bone, V3 p, V3 n, Place at) {
        rest_.push_back({p, unit(n)});
        Hold h;
        h.bone[0] = uint8_t(bone), h.much[0] = 1;
        holds_.push_back(h), from_.push_back(uint32_t(rest_.size() - 1)), places.push_back(at);
        return uint32_t(from_.size() - 1);
    };
    auto quad = [&](uint32_t d, uint32_t row) { const uint32_t c = d - 1, b = d - row, a = b - 1; for (uint32_t x : {a, b, c, b, d, c}) tri.push_back(x); };
    auto curve = [](const V3 (&k)[4], float t) { const float s = 1 - t; return k[0] * (s * s * s) + k[1] * (3 * s * s * t) + k[2] * (3 * s * t * t) + k[3] * (t * t * t); };
    for (float side : {1.f, -1.f}) {
        auto m = [&](V3 v) { return V3{v.x * side, v.y, v.z}; };
        {   // a horn: out, forward and a little down, with rings near its root
            constexpr int AROUND = 16, UP = 26;
            const V3 k[4] = {m({6, 113, 190}), m({17, 116.5f, 191}), m({28, 111, 200}), m({31, 103.5f, 213})};
            for (int j = 0; j <= UP; j++) {
                const float t = float(j) / UP, thick = 3.9f * std::pow(1 - t * 0.93f, 0.62f) * std::sqrt(std::max(0.f, 1 - std::pow(t, 9.f))) * (1 + 0.035f * std::sin(t * 58) * (1 - ease(t, 0.2f, 0.6f)));
                const V3 on = curve(k, t), w = unit(curve(k, t + 0.02f) - curve(k, t - 0.02f)), a = unit(cross(w, {0, 1, 0})), b = cross(w, a);
                for (int i = 0; i <= AROUND; i++) {
                    const float q = 2 * PI * float(i) / AROUND;
                    const V3 n = a * std::cos(q) + b * std::sin(q);
                    const uint32_t d = point(HEAD, on + n * thick, n + w * (t > 0.95f ? 1.5f : 0.15f), swatch(HORN, 0.5f - 0.5f * std::cos(q), t));
                    if (j && i) quad(d, AROUND + 1);
                }
            }
        }
        {   // an ear: a leaf, rolled in at its root, its hollow to the front and a little down
            constexpr int WIDE = 14, UP = 22;
            const int bone = side > 0 ? R_EAR : L_EAR;
            const V3 k[4] = {m({11, 113, 184}), m({22, 117, 181}), m({34, 116, 182}), m({46, 111, 184})};
            const V3 front = m(unit({0.15f, -0.55f, 0.82f})), up = m(unit({0, 0.83f, 0.55f}));
            for (int face = 0; face < 2; face++)          // its back, and its hollow
                for (int j = 0; j <= UP; j++) {
                    const float t = float(j) / UP, wide = 5.4f * std::sqrt(std::max(0.f, std::sin(PI * std::min(1.f, 0.16f + 0.84f * std::pow(t, 0.82f))))) * (t > 0.97f ? 0.4f : 1) + 0.3f, deep = 5.2f * (1 - 0.72f * t);
                    const V3 on = curve(k, t);
                    for (int i = 0; i <= WIDE; i++) {
                        const float e = 2 * float(i) / WIDE - 1, roll = 1 - e * e, thin = (face ? -1.f : 1.f) * (0.5f + 0.7f * roll * (1 - 0.6f * t));
                        const V3 p = on + up * (wide * e) - front * (deep * roll - 0.4f * deep) - front * thin;
                        const V3 n = (front * -1.f + up * (e * (face ? -1.1f : 1.1f))) * (face ? -1.f : 1.f);
                        const uint32_t d = point(bone, p, n, swatch(face ? INNER : EAR, float(i) / WIDE, t));
                        if (j && i) quad(d, WIDE + 1);
                    }
                }
        }
        {   // an eye with its lids
            constexpr int AROUND = 22, UP = 14;
            const V3 out = m(unit({0.93f, 0.02f, 0.36f}));
            float far = -1e9f;                            // as far out as her skin is there
            for (uint32_t i = 0; i < skin_; i++) { const V3 d = rest_[i].p - m(EYES); const float o = dot(d, out); if (length(d - out * o) < 1.6f && std::fabs(o) < 12) far = std::max(far, o); }
            const V3 mid = m(EYES) + out * ((far < -1e8f ? 0 : far) - BALL + 1.2f), right = unit(cross({0, 1, 0}, out)), up = cross(out, right);
            for (int what = 0; what < 3; what++) {        // the ball; the upper lid, the lower one: shells about it
                const float r = what ? BALL + 0.55f : BALL;
                for (int j = 0; j <= UP; j++)
                    for (int i = 0; i <= AROUND; i++) {
                        const float a = 2 * PI * float(i) / AROUND, e = PI * 0.62f * float(j) / UP;
                        V3 l{std::cos(a) * std::sin(e), std::sin(a) * std::sin(e), std::cos(e)};       // right, up, out
                        if (what) {       // from the lid's edge, a bow over the eye, to its corner-fold
                            const float s = float(j) / UP, x = std::cos(PI * float(i) / AROUND), bow = std::sqrt(std::max(0.f, 1 - x * x));
                            const float from = what == 1 ? 0.30f * bow : -0.44f * bow, to = what == 1 ? 1.35f * bow + 0.25f : -1.35f * bow - 0.25f, q = from + (to - from) * s;
                            l = {x * 0.98f * std::cos(q), std::sin(q), std::max(0.f, bow) * std::cos(q)};
                            l = unit(l + V3{0, 0, 0.02f});
                        }
                        const V3 n = right * l.x + up * l.y + out * l.z;
                        const Place at = what ? swatch(EYE, 0.02f + 0.1f * float(i) / AROUND, 0.04f) : swatch(EYE, 0.5f + 0.5f * l.x * std::min(1.f, e / 1.45f + 0.1f), 0.5f - 0.5f * l.y * std::min(1.f, e / 1.45f + 0.1f));
                        const uint32_t d = point(what == 1 ? LID : HEAD, mid + n * r, n, at);
                        if (j && i) quad(d, AROUND + 1);
                    }
            }
        }
    }
}

// Her tail's tuft, and the tuft between her horns.
void Cow::hair() {
    Dice roll{4242};
    const size_t faces = faces_;
    for (size_t f = 0; f < faces; f++) {
        const uint32_t root = from_[f * 4 + size_t(roll() * 3.99f)];
        const Point r = rest_[root];              // (copies: the lists grow below, and may move)
        const Hold h = holds_[root];
        float len = 0, dense = 0, stand = 0.3f, thick = 0.34f;
        V3 lie{0, -1, 0};
        if (h.bone[0] == TAIL2) {
            const float t = ease(r.p.y, 84, 60);
            len = 3 + 15 * t, dense = 0.25f + 2.6f * t, stand = 0.18f;
        } else if (h.bone[0] == HEAD && std::fabs(r.p.x) < 9 && r.p.y > 112 && r.p.z > 180) len = 6.5f, dense = 1.3f, stand = 0.35f, lie = {r.p.x * 0.06f, -0.75f, 0.75f};
        if (len <= 0) continue;
        for (float n = 0; n < 5; n++) {
            if (roll() * 1.f > dense - n) continue;
            const float l = len * roll(0.6f, 1.2f), wide = thick * roll(0.7f, 1.3f);
            V3 along = unit(lie + V3{roll(-0.16f, 0.16f), roll(-0.1f, 0.1f), roll(-0.16f, 0.16f)});
            const V3 w0 = unit(along * (1 - stand) + r.n * stand), w1 = unit(along + V3{0, -0.2f, 0});
            const V3 side = unit(cross(w0, r.n + V3{0.01f, 0, 0})), p0 = r.p - r.n * 0.5f, p1 = p0 + w0 * (l * 0.5f), p2 = p1 + w1 * (l * 0.5f);
            const V3 at[5] = {p0 - side * wide, p0 + side * wide, p1 - side * (wide * 0.8f), p1 + side * (wide * 0.8f), p2};
            const uint32_t first = uint32_t(from_.size());
            for (int k = 0; k < 5; k++) {
                rest_.push_back({at[k], unit(r.n + w0 * 0.2f + side * (k == 4 ? 0.f : k & 1 ? 0.35f : -0.35f))}), holds_.push_back(h), from_.push_back(uint32_t(rest_.size() - 1));
                places.push_back(onFace(f, k == 4 ? 0.5f : k & 1 ? 0.62f : 0.38f, 0.5f));
            }
            for (uint32_t k : {0u, 1u, 2u, 1u, 3u, 2u, 2u, 3u, 4u}) tri.push_back(first + k);
        }
    }
    // The rope: a noose close about her neck, and what hangs from it.
    float far[RING_AROUND] = {};
    const V3 lean = unit({0, 0.25f, 1}), up = unit(V3{0, 1, 0} - lean * lean.y);
    for (uint32_t i = 0; i < skin_; i++) {
        const V3 d = rest_[i].p - NOOSE;
        if (length(d) > 34) continue;
        if (std::fabs(dot(d, lean)) > 2.2f) continue;
        const float x = d.x, y = dot(d, up), a = std::atan2(y, x);
        const int k = int(std::floor((a + 2 * PI) / (2 * PI) * RING_AROUND + 0.5f)) % RING_AROUND;
        for (int o : {k - 1, k, k + 1}) { float& v = far[(o + RING_AROUND) % RING_AROUND]; v = std::max(v, std::hypot(x, y)); }
    }
    const uint32_t ring = uint32_t(from_.size());
    for (int i = 0; i <= RING_AROUND; i++) {
        auto mid = [&](int k) { k = (k + RING_AROUND) % RING_AROUND; const float a = 2 * PI * float(k) / RING_AROUND, r = std::max(8.f, far[k]) + 0.7f; return NOOSE + V3{std::cos(a) * r, 0, 0} + up * (std::sin(a) * r); };
        const V3 c = mid(i), w = unit(mid(i + 1) - mid(i - 1)), a = unit(cross(w, lean)), b = cross(w, a);
        Hold h;
        h.bone[0] = NECK, h.much[0] = 1;
        for (int j = 0; j <= ROUND; j++) {
            const float q = 2 * PI * float(j) / ROUND;
            const V3 n = a * std::cos(q) + b * std::sin(q);
            rest_.push_back({c + n * 1.5f, n}), holds_.push_back(h), from_.push_back(uint32_t(rest_.size() - 1));
            places.push_back(swatch(CORD, float(i) / RING_AROUND, float(j) / ROUND));
        }
    }
    for (int i = 0; i <= ALONG; i++)
        for (int j = 0; j <= ROUND; j++) {
            rest_.push_back({joint(NECK), {0, 1, 0}}), holds_.push_back({{NECK}, {1}}), from_.push_back(uint32_t(rest_.size() - 1));
            places.push_back(swatch(CORD, float(i) / ALONG, float(j) / ROUND));
        }
    for (auto [first, along] : {std::pair{ring, RING_AROUND}, {ring + uint32_t(RING), ALONG}})
        for (int i = 1; i <= along; i++)
            for (int j = 1; j <= ROUND; j++) {
                const uint32_t d = first + uint32_t(i * (ROUND + 1) + j), c = d - 1, b = d - uint32_t(ROUND + 1), a = b - 1;
                for (uint32_t x : {a, b, c, b, d, c}) tri.push_back(x);
            }
}

// ---------------------------------------------------------------- her skin's paint

void Cow::paint(const std::vector<Shown>& shown) {
    const size_t texels = size_t(faces_) * EACH * EACH, views = shown.size();
    struct Got { std::vector<uint32_t> at; std::vector<V3> c; std::vector<float> w; };     // what a view shows: the texel, its colour, how well
    std::vector<Got> got(views);
    spread(views, [&](size_t v) {
        const Shown& s = shown[v];
        Got& g = got[v];
        std::vector<Seen> seen(from_.size());
        std::vector<float> looks(from_.size()), deep(640 * 400, 1e9f);
        for (size_t i = 0; i < from_.size(); i++) {
            const Point& p = rest_[from_[i]];
            seen[i] = s.eye.see(p.p), looks[i] = dot(p.n, unit(s.eye.at - p.p));
        }
        lay(seen, tri, 0, solid_, 2, 640, 400, [&](size_t i, float z, float, float, float) { deep[i] = std::min(deep[i], z); });
        for (size_t k = 0; k < faces_; k++) {
            const size_t c = k * 4;
            if (std::max({looks[c], looks[c + 1], looks[c + 2], looks[c + 3]}) < 0.15f) continue;
            for (size_t i = 0; i < size_t(EACH * EACH); i++) {
                const float a = (float(i % EACH) - 0.5f) / (EACH - 2), b = (float(i / EACH) - 0.5f) / (EACH - 2), w[4] = {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b};
                float l = 0, x = 0, y = 0, z = 0;
                for (size_t j = 0; j < 4; j++) l += w[j] * looks[c + j], x += w[j] * seen[c + j].x, y += w[j] * seen[c + j].y, z += w[j] * seen[c + j].z;
                if (l < 0.15f || z < 30) continue;
                const int dx = int(x * 2), dy = int(y * 2);
                if (dx < 1 || dy < 1 || dx >= 639 || dy >= 399) continue;
                const size_t at = size_t(dy) * 640 + size_t(dx);
                if (z > std::min({deep[at], deep[at - 1], deep[at + 1], deep[at - 640], deep[at + 640]}) + 3) continue;
                if (s.sheet.off[size_t(dy / 2 * 320 + dx / 2)] > -0.9f) continue;       // (the outline is mixed with what is behind her)
                V3 q;
                if (s.sheet.at(x, y, q) < 0.97f) continue;
                const float sharp = std::min(2.5f, 330 / z), in = ease(-s.sheet.off[size_t(dy / 2 * 320 + dx / 2)], 0.7f, 5) * ease(std::min({x, 320 - x, y, 200 - y}), 0, 14);      // (less near an edge: so none is seen on her)
                g.at.push_back(uint32_t(k * EACH * EACH + i)), g.c.push_back(q), g.w.push_back((l - 0.13f) * l * l * sharp * sharp * s.good * (0.004f + in));
            }
        }
    });
    // The light was another in each view: each gets its own share of red, green and blue, so that they agree where two show the same.
    std::vector<V3> gain(views, V3{1, 1, 1});
    std::vector<V3> sum(texels);
    std::vector<float> all(texels);
    auto mixed = [&](float narrow) {
        const std::vector<V3> was = sum;
        const std::vector<float> had = all;
        std::fill(sum.begin(), sum.end(), V3{}), std::fill(all.begin(), all.end(), 0.f);
        for (size_t v = 0; v < views; v++)
            for (size_t i = 0; i < got[v].at.size(); i++) {
                const V3 c{got[v].c[i].x * gain[v].x, got[v].c[i].y * gain[v].y, got[v].c[i].z * gain[v].z};
                const uint32_t t = got[v].at[i];
                float w = got[v].w[i];
                if (narrow > 0 && had[t] > 0) { const V3 d = c - was[t] * (1 / had[t]); w *= w * std::exp(-dot(d, d) / (2 * narrow * narrow)) + 1e-6f; }
                sum[t] = sum[t] + c * w, all[t] += w;
            }
    };
    for (int again = 0; again < 12; again++) {
        mixed(0);
        V3 mean;
        for (size_t v = 0; v < views; v++) {
            double r = 0, g = 0, b = 0, n = 0;
            for (size_t i = 0; i < got[v].at.size(); i += 5) {
                const uint32_t t = got[v].at[i];
                if (all[t] < got[v].w[i] * 1.05f) continue;                 // (nothing to compare with)
                const V3 m = sum[t] * (1 / all[t]), c = got[v].c[i];
                r += std::log((m.x + 4) / (c.x * gain[v].x + 4)), g += std::log((m.y + 4) / (c.y * gain[v].y + 4)), b += std::log((m.z + 4) / (c.z * gain[v].z + 4)), n++;
            }
            if (n < 200) continue;
            auto go = [&](float& k, double d) { k = std::clamp(k * float(std::exp(d / n)), 0.35f, 3.2f); };
            go(gain[v].x, r), go(gain[v].y, g), go(gain[v].z, b);
        }
        float n = 0;
        for (size_t v = 0; v < views; v++) mean = mean + V3{std::log(gain[v].x), std::log(gain[v].y), std::log(gain[v].z)} * shown[v].good, n += shown[v].good;
        for (V3& g : gain) g = {g.x * std::exp(-mean.x / n), g.y * std::exp(-mean.y / n), g.z * std::exp(-mean.z / n)};
    }
    mixed(0), mixed(34);
    // What no picture shows, or none well: from round about.
    constexpr float WELL = 0.03f;
    std::vector<V3> skin(texels), has(skin_);
    std::vector<uint8_t> sure(texels);
    std::vector<float> n(skin_);
    for (size_t k = 0; k < texels; k++)
        if (all[k] > WELL * 0.5f) {
            skin[k] = sum[k] * (1 / all[k]), sure[k] = 1;
            const size_t i = k % (EACH * EACH), c = k / (EACH * EACH) * 4 + (i % EACH >= EACH / 2) + (i / EACH >= EACH / 2) * 2;
            has[from_[c]] = has[from_[c]] + skin[k], n[from_[c]]++;
        }
    std::vector<uint8_t> known(skin_);
    for (size_t i = 0; i < skin_; i++) if (n[i] > 0) has[i] = has[i] * (1 / n[i]), known[i] = 1;
    const std::vector<uint8_t> first = known;
    for (int again = 0, more = 1; more || again < 60; again++) {
        more = 0;
        std::vector<V3> s(skin_);
        std::vector<float> m(skin_);
        for (size_t f = 0; f < size_t(faces_) * 4; f += 4)
            for (size_t a = 0; a < 4; a++) for (size_t c = 0; c < 4; c++) if (a != c && known[from_[f + c]]) s[from_[f + a]] = s[from_[f + a]] + has[from_[f + c]], m[from_[f + a]]++;
        for (size_t i = 0; i < skin_; i++) if (!first[i] && m[i] > 0) more += !known[i], has[i] = s[i] * (1 / m[i]), known[i] = 1;
        if (again > 2000) break;
    }
    // Her white is cream, whatever the light was.
    V3 white{1, 1, 1};
    {
        std::vector<float> r, g, b;
        for (size_t k = 0; k < texels; k += 37) if (sure[k]) r.push_back(skin[k].x), g.push_back(skin[k].y), b.push_back(skin[k].z);
        auto high = [](std::vector<float>& v) { if (v.empty()) return 200.f; const size_t q = v.size() * 85 / 100; std::nth_element(v.begin(), v.begin() + long(q), v.end()); return std::max(20.f, v[q]); };
        white = {168 / high(r), 155 / high(g), 130 / high(b)};
    }
    atlas.size = SIZE, atlas.px.assign(size_t(SIZE) * SIZE, 0xFF000000u);
    auto rgb = [](V3 c) { auto b = [](float v) { return uint32_t(std::clamp(v + 0.5f, 0.f, 255.f)); }; return 0xFF000000u | b(c.z) << 16 | b(c.y) << 8 | b(c.x); };
    Dice roll{9};
    for (size_t k = 0; k < texels; k++) {
        const size_t f = k / (EACH * EACH), i = k % (EACH * EACH), c = f * 4;
        const float a = (float(i % EACH) - 0.5f) / (EACH - 2), b = (float(i / EACH) - 0.5f) / (EACH - 2), w[4] = {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b};
        V3 p, way;
        float udder = 0, hoof = 0;
        for (size_t j = 0; j < 4; j++) {
            const Point& q = rest_[from_[c + j]];
            p = p + q.p * w[j], way = way + q.n * w[j];
        }
        V3 o;
        for (size_t j = 0; j < 4; j++) o = o + has[from_[c + j]] * w[j];
        if (sure[k]) o = mix(o, skin[k], ease(all[k], WELL * 0.5f, WELL * 6));
        o = {o.x * white.x, o.y * white.y, o.z * white.z};
        o = o * std::clamp(std::pow((o.x + o.y + o.z) / 480, 0.45f), 0.3f, 1.1f);        // (the light in the pictures is flat; hers here isn't)
        // Her coat: short hairs that lie back and down.
        const V3 q = p.z > 172 ? V3{p.x * 2.4f, p.y * 0.7f, p.z * 0.9f} : V3{p.x * 1.9f, p.y * 0.55f + p.z * 0.25f, p.z * 1.7f};
        o = o * (0.80f + 0.24f * noise(q) + 0.16f * noise(q * 2.3f));
        // Bare skin: the muzzle, the udder; horn: the hooves. What the pictures have there is only a few dots wide.
        const float muzzle = ease(p.z, 201, 211) * ease(p.y, 80, 73);
        if (muzzle > 0) o = mix(o, V3{168, 128, 108} * (0.80f + 0.2f * noise(p * 1.5f)), 0.85f * muzzle);
        if (p.z > 198 && p.y < 82) {
            const float x = std::fabs(p.x), nx = (x - 5.4f) / 1.7f, ny = (p.y - 74.5f - (x - 5.4f) * 0.7f) / 1.15f, hole = 1 - ease(std::sqrt(nx * nx + ny * ny), 0.5f, 1.5f);
            o = mix(o, V3{38, 22, 20}, 0.92f * hole);
            const float lip = std::fabs(p.y - (67.0f - 0.022f * x * x)), line = (1 - ease(lip, 0.15f, 0.8f)) * ease(p.z, 199, 204);
            o = mix(o, V3{58, 34, 30}, 0.75f * line);
        }
        if (p.z > -84 && p.z < -36 && p.y < 60 && std::fabs(p.x) < 17) for (const Part& l : parts()) if (l.bone == PELVIS && l.fine) udder = std::max(udder, 1 - ease(from(l, p), 0.5f, 3.5f));
        if (udder > 0) o = mix(o, V3{196, 128, 98} * (0.9f + 0.14f * noise(p * 0.7f)) * (0.9f + 0.1f * way.y), 0.9f * udder * ease(p.y, 57, 50));
        if (p.y < 12) hoof = 1 - ease(p.y, 7.6f + 1.2f * noise(p * 0.6f), 9.6f + 1.2f * noise(p * 0.6f));
        if (hoof > 0) o = mix(o, V3{72, 54, 38} * (0.72f + 0.25f * noise({p.x * 0.5f, p.y * 2.2f, p.z * 0.5f}) + 0.25f * noise(p * 2.f)), hoof);
        // The hollow of an eye.
        const V3 e = V3{std::fabs(p.x), p.y, p.z} - EYES;
        const float ring = length({e.x, e.y * 1.25f, e.z * 0.9f});
        if (ring < 9) o = o * (1 - 0.55f * (1 - ease(ring, 3.4f, 7.5f)));
        const auto [sx, sy] = square(f);
        atlas.px[(size_t(sy) * EACH + i / EACH) * SIZE + size_t(sx) * EACH + i % EACH] = rgb(o);
    }
    for (int w = 0; w < SWATCHES; w++)
        for (int y = 0; y < SWATCH; y++)
            for (int x = 0; x < SWATCH; x++) {
                const float u = std::clamp((float(x) - 4.5f) / float(SWATCH - 10), 0.f, 1.f), v = std::clamp((float(y) - 4.5f) / float(SWATCH - 10), 0.f, 1.f), g = roll(0.93f, 1.07f), r = std::hypot(u - 0.5f, v - 0.5f) * 2;
                V3 c;
                if (w == HORN) c = mix(mix(V3{70, 56, 40}, V3{112, 92, 66}, ease(v, 0.02f, 0.5f)), V3{40, 32, 25}, ease(v, 0.82f, 1)) * (g * (1 - 0.10f * (0.5f + 0.5f * std::sin(v * 58)) * (1 - ease(v, 0.2f, 0.6f))));
                if (w == EAR) c = mix(V3{150, 132, 104}, V3{100, 82, 62}, ease(std::fabs(u - 0.5f), 0.36f, 0.5f)) * (g * (0.9f + 0.14f * noise({u * 26, v * 5, 1})));
                if (w == INNER) c = mix(mix(V3{128, 96, 78}, V3{62, 44, 36}, ease(1 - v, 0.35f, 0.95f)), V3{178, 160, 130}, ease(std::fabs(u - 0.5f), 0.16f, 0.45f)) * (g * (0.84f + 0.24f * noise({u * 30, v * 4, 7})));
                if (w == EYE) {
                    c = mix(mix(V3{52, 32, 20}, V3{26, 16, 12}, r), V3{150, 134, 118}, ease(r, 0.60f, 0.72f)) * g;
                    c = mix(c, V3{42, 34, 29}, ease(r, 0.74f, 0.84f));
                    c = mix(V3{8, 7, 8}, c, ease(std::hypot((u - 0.5f) / 0.17f, (v - 0.5f) / 0.12f), 0.8f, 1.15f));
                    if (u < 0.14f && v < 0.14f) c = V3{42, 34, 29} * g;
                }
                if (w == CORD) c = mix(V3{122, 96, 58}, V3{196, 166, 112}, ease(std::fabs(std::remainder(u * 14 + v * 3, 1.f)), 0.02f, 0.4f)) * g;
                atlas.px[size_t(SIZE - SWATCH + y) * SIZE + size_t(SIZE - (SWATCHES - w) * SWATCH + x)] = rgb(c);
            }
}

// ---------------------------------------------------------------- how she stands and goes

// Her legs hang from the shoulder and the hip; where a foot is to be, the three joints between follow. Only to and fro: each leg keeps its own plane.
Cow::Stance Cow::walking(float phase, float far) {
    constexpr float DUTY = 0.62f;                 // the share of a double step in which a foot is on the ground
    constexpr struct { int top; bool fore; float when; } LEGS[4] = {{L_THIGH, false, 0}, {L_ARM, true, 0.22f}, {R_THIGH, false, 0.5f}, {R_ARM, true, 0.72f}};
    struct F2 { float z, y; };
    auto angle = [](F2 a, F2 b) { return std::atan2(b.z - a.z, a.y - b.y); };       // of what leads from a to b: 0: down; ahead: more
    Stance s;
    const float stands = STRIDE * DUTY * far, twice = std::sin(4 * PI * phase);
    s.at = {0, far * (-4.6f + 0.9f * twice), 0};
    s.turn[CHEST].y = 0.012f * far * std::sin(2 * PI * phase);
    for (const auto& l : LEGS) {
        F2 j[4], foot;
        float turn[3];
        for (int i = 0; i < 4; i++) j[i] = {JOINT[l.top + i][2], JOINT[l.top + i][1]};
        for (int i = 0; i < 3; i++) turn[i] = angle(j[i], j[i + 1]);
        // As she stands in the pictures one foot is ahead of the other; when she walks they all swing about the same place.
        const float rest = l.fore ? j[3].z + 5 : j[3].z + 5, mid = l.fore ? FRONT + 1 : REAR + 2, home = rest + (mid - rest) * std::min(1.f, far * 3);
        float t = phase - l.when;
        t -= std::floor(t);
        float dz, up = 0, tip = 0;                // tip: how far the hoof is bent back
        if (t < DUTY) {
            const float k = t / DUTY;
            dz = stands * (0.5f - k), tip = 0.5f * far * ease(k, 0.78f, 1);
        } else {
            const float k = (t - DUTY) / (1 - DUTY);
            dz = stands * (-0.5f + ease(k, 0, 1) * 1.03f - 0.03f * k), up = far * (l.fore ? 13.f : 10.f) * std::sin(PI * std::pow(k, 0.85f)), tip = 0.5f * far * (1 - ease(k, 0, 0.35f)) + 0.75f * far * std::sin(PI * std::min(1.f, k * 1.15f)) * (l.fore ? 1.f : 0.7f) * (1 - k);
        }
        foot = {home + dz, 6 + up};               // the middle of the hoof
        const F2 off{j[3].z - rest, j[3].y - 6};  // the fetlock over it
        const float c = std::cos(tip), d = std::sin(tip);
        const float lift = up > 0 ? 0 : 5.2f * d;       // (on its toe)
        const F2 fet{foot.z + off.z * c + off.y * d - (up > 0 ? 0 : 5.2f * (1 - c)), foot.y + lift + off.y * c - off.z * d};
        const F2 top{j[0].z, j[0].y + s.at.y};
        const float l0 = std::hypot(j[1].z - j[0].z, j[1].y - j[0].y), l1 = std::hypot(j[2].z - j[1].z, j[2].y - j[1].y), l2 = std::hypot(j[3].z - j[2].z, j[3].y - j[2].y);
        auto knee = [&](float k) {                // the first joint, when the upper bone takes k of the way
            const float a = turn[0] + k * std::asin(std::clamp((fet.z - j[3].z) / (l0 + 16), -0.9f, 0.9f)) + (up > 0 ? (l.fore ? 0.016f : 0.012f) * up : 0);
            return F2{top.z + l0 * std::sin(a), top.y - l0 * std::cos(a)};
        };
        auto reach = [&](float k) { const F2 a = knee(k); return std::hypot(fet.z - a.z, fet.y - a.y) - (l1 + l2 - 0.25f); };
        // As near to its usual share as lets the rest of the leg reach the ground; if none does, that which comes nearest.
        float k = 0.6f, least = reach(k);
        for (int i = 1; i <= 60 && least > 0; i++)
            for (float at : {0.6f + 0.01f * float(i), 0.6f - 0.01f * float(i)}) if (const float r = reach(at); r < least) least = r, k = at;
        const F2 a = knee(k);
        const float far_ = std::clamp(std::hypot(fet.z - a.z, fet.y - a.y), std::fabs(l1 - l2) + 0.5f, l1 + l2 - 0.02f), on = angle(a, fet);
        const float bend = std::acos(std::clamp((l1 * l1 + far_ * far_ - l2 * l2) / (2 * l1 * far_), -1.f, 1.f)) * (l.fore ? 1.f : -1.f);
        const F2 b{a.z + l1 * std::sin(on + bend), a.y - l1 * std::cos(on + bend)};
        const float now[4] = {angle(top, a) - turn[0], on + bend - turn[1], angle(b, fet) - turn[2], -tip};
        float before = 0;
        for (int i = 0; i < 4; i++) s.turn[l.top + i].x = -(now[i] - before), before = now[i];
    }
    s.turn[NECK].x = far * (0.05f + 0.045f * std::sin(4 * PI * phase + 0.9f));
    s.turn[HEAD].x = far * (0.02f - 0.03f * std::sin(4 * PI * phase + 0.9f));
    s.turn[TAIL].z = 0.05f * far * std::sin(2 * PI * phase);
    s.turn[TAIL2].z = 0.09f * far * std::sin(2 * PI * phase - 0.8f);
    return s;
}

std::vector<Cow::Point> Cow::pose(const Stance& s) const {
    const Skinner k(s);
    std::vector<Point> all(rest_.size()), o(from_.size());
    spread(4, [&](size_t n) { for (size_t i = all.size() * n / 4; i < all.size() * (n + 1) / 4; i++) all[i] = {k.place(rest_[i].p, holds_[i]), unit(k.way(rest_[i].n, holds_[i]))}; });
    for (size_t i = 0; i < o.size(); i++) o[i] = all[from_[i]];
    return o;
}
V3 Cow::neck(const Stance& s) {
    const Bones b = set(s);
    return b.at[NECK] + b.turn[NECK] * (NOOSE + V3{0, -19.5f, 4.8f} - joint(NECK));
}

void Cow::noRope(std::vector<Point>& p) {
    const size_t n = size_t(RING + ROPE);
    if (p.size() < n) return;
    const V3 at = p[p.size() - n].p;             // (at one point: nothing to be seen)
    for (size_t i = p.size() - n; i < p.size(); i++) p[i].p = at;
}
void Cow::rope(std::vector<Point>& p, V3 a, V3 b, float slack, float floor, float post) {
    const size_t first = p.size() - size_t(ROPE);
    const int turns = post > 0 ? 16 : 0;          // so many of its pieces go round the post
    const V3 to = unit({b.x - a.x, 0, b.z - a.z}), beside{to.z, 0, -to.x};
    const V3 end = post > 0 ? b + beside * post : b;
    auto mid = [&](float i) {
        const float t = i / float(ALONG - turns);
        if (t > 1) { const float q = 2 * PI * (i - float(ALONG - turns)) / float(turns); return b + beside * (post * std::cos(q)) + to * (post * std::sin(q)) + V3{0, -2.6f * q / (2 * PI), 0}; }
        V3 q = mix(a, end, t);
        q.y = std::max(q.y - slack * 4 * t * (1 - t), floor + 1.4f);
        return q;
    };
    for (int i = 0; i <= ALONG; i++) {
        const V3 c = mid(float(i)), w = unit(mid(float(i) + 0.4f) - mid(float(i) - 0.4f)), u = unit(cross(w, std::fabs(w.y) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0})), v = cross(w, u);
        for (int j = 0; j <= ROUND; j++) {
            const float q = 2 * PI * float(j) / ROUND;
            const V3 n = u * std::cos(q) + v * std::sin(q);
            p[first + size_t(i * (ROUND + 1) + j)] = {c + n * 1.4f, n};
        }
    }
}

std::vector<uint8_t> Cow::pack() const {
    std::vector<uint8_t> d;
    auto add = [&](const auto& v) {
        const uint64_t n = v.size() * sizeof v[0];
        const uint8_t *a = reinterpret_cast<const uint8_t*>(&n), *b = reinterpret_cast<const uint8_t*>(v.data());
        d.insert(d.end(), a, a + 8), d.insert(d.end(), b, b + n);
    };
    add(rest_), add(holds_), add(from_), add(places), add(tri);
    return d;
}
bool Cow::unpack(const std::vector<uint8_t>& d) {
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
    if (rest_.size() != holds_.size() || from_.size() != places.size() || from_.size() < size_t(RING + ROPE)) return false;
    for (uint32_t i : from_) if (i >= rest_.size()) return false;
    for (uint32_t i : tri) if (i >= from_.size()) return false;
    for (const Hold& h : holds_) for (uint8_t b : h.bone) if (b >= JOINTED) return false;
    return true;
}

std::unique_ptr<Cow> Cow::make(const dl::Resources& res, const std::string& keep, bool again) {
    std::unique_ptr<Cow> d(new Cow);
    Mark mark;
    mark.add(DL3D_COW, sizeof DL3D_COW);            // (CMakeLists.txt makes it from the sources)
    std::unique_ptr<dl::Location> places[2];
    for (int i = 0; i < 2; i++)
        if (auto b = res.tryLoad(std::string(STANDS[i].file) + ".KFG")) mark.add(b->data(), b->size()), places[i] = std::make_unique<dl::Location>(std::move(*b));
    if (!places[0] || !places[1]) return nullptr;   // (it takes both to see her from all sides)
    std::vector<uint8_t> more;
    d->kept = !keep.empty() && !again && loadPainting(keep, mark.n, d->atlas, d->large, &more) && d->unpack(more);
    if (d->kept) return d;
    d.reset(new Cow);

    std::vector<std::unique_ptr<Shown>> film(std::size(LOOKS));
    spread(film.size(), [&](size_t i) {
        const Look& l = LOOKS[i];
        const dl::Location& p = *places[l.stand];
        const size_t node = size_t(l.view - 1);
        if (node >= p.nodeCount() || node >= p.navigation().size()) return;
        const auto all = p.obstacleSprites(node);
        const auto her = all.find(1);
        if (her == all.end() || her->second.empty() || !her->second[0].w) return;
        film[i].reset(new Shown{readSheet(her->second[0], p.view(node).palette), Eye(STANDS[l.stand], p.navigation()[node]), l.good, l.stand});
    });
    std::vector<Shown> shown;
    for (auto& f : film) if (f) shown.push_back(std::move(*f));
    if (shown.size() < 20) return nullptr;          // (another release's places?)
    d->build();
    d->hew(shown);
    {   // The faces in the order of their squares: by the way they look, then by where they are.
        std::vector<std::pair<uint64_t, std::array<uint32_t, 4>>> order(d->faces_);
        for (size_t f = 0; f < d->faces_; f++) {
            auto& [key, c] = order[f];
            V3 p, n;
            for (size_t k = 0; k < 4; k++) c[k] = d->from_[f * 4 + k], p = p + d->rest_[c[k]].p * 0.25f, n = n + d->rest_[c[k]].n;
            const float a[3] = {std::fabs(n.x), std::fabs(n.y) * 0.8f, std::fabs(n.z) * 0.7f};
            const int k = int(std::max_element(a, a + 3) - a);
            const float along = k == 0 ? p.z : p.x, up = k == 1 ? p.z : p.y;
            key = uint64_t(k * 4 + ((k == 0 ? n.x : k == 1 ? n.y : n.z) < 0) * 2 + (p.x < 0) + (k == 2 && p.z > 0 ? 100 : 0)) << 32;
            const uint32_t u = uint32_t((along + 160) * 0.6f), v = uint32_t((up + 160) * 0.6f);
            for (uint32_t b = 0; b < 9; b++) key |= uint64_t(u >> b & 1) << (2 * b) | uint64_t(v >> b & 1) << (2 * b + 1);
        }
        std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (size_t f = 0; f < d->faces_; f++) std::copy(order[f].second.begin(), order[f].second.end(), d->from_.begin() + long(f * 4));
    }
    if (d->faces_ > ROOM) throw std::runtime_error("the cow's skin is too large");
    for (size_t f = 0; f < d->faces_; f++) {
        for (int k = 0; k < 4; k++) d->places.push_back(onFace(f, float(k & 1), float(k >> 1)));
        const uint32_t a = uint32_t(f * 4);
        for (uint32_t k : {a, a + 1, a + 2, a + 1, a + 3, a + 2}) d->tri.push_back(k);
    }
    d->add();
    d->solid_ = uint32_t(d->tri.size());
    d->paint(shown);
    d->hair();
    if (!keep.empty() && !savePainting(keep, mark.n, d->atlas, d->large, d->pack())) std::fprintf(stderr, "Can't write %s\n", keep.c_str());
    return d;
}

// ---------------------------------------------------------------- what she does

void Herd::put(V3 where, float way) {
    at = where, yaw = way;
    const V3 on{std::sin(yaw), 0, std::cos(yaw)};
    front_ = at + on * Cow::FRONT, rear_ = at + on * Cow::REAR, goal_ = front_;
    speed_ = going_ = stuck_ = late_ = 0, through_ = false, trail_.clear();
}

void Herd::step(float dt, V3 you, float yourYaw, const std::function<void(V3&)>& solid) {
    // Nothing may keep her from you for long, or the rope would keep you from going on: after some seconds she comes through whatever it is.
    const auto free = [&](V3& p) { if (!through_) solid(p); };
    clock_ += dt;
    const V3 d{you.x - front_.x, 0, you.z - front_.z};
    const float far = length(d), toYou = std::remainder(std::atan2(d.x, d.z) - yaw, 2 * PI);
    const float came = near_ - far;                  // closer than before
    near_ = far;
    late_ = does == LED && far > 215 && came < 30 * dt && length(front_ - was_) < 60 * dt ? late_ + dt : std::max(0.f, late_ - 0.4f * dt);
    was_ = front_;
    if (late_ > 2.5f) through_ = true;
    if (far < 170 || does != LED) through_ = false;
    float want = 0;
    constexpr float FAST = 250;
    if (does == LED) {
        // To your right, her head beside you.
        const V3 ahead{std::sin(yourYaw), 0, std::cos(yourYaw)}, right{ahead.z, 0, -ahead.x};
        V3 beside = V3{you.x, 0, you.z} + right * 118.f - ahead * 35.f;
        const V3 asked = beside;
        free(beside);
        const V3 here{front_.x, 0, front_.z}, at_{you.x, 0, you.z};
        if (trail_.empty() || length(at_ - trail_.back()) > 24) trail_.push_back(at_);
        if (trail_.size() > 400) trail_.pop_front();
        auto open = [&](V3 to) {                      // nothing stands between her and there
            const float l = length(to - here);
            for (float t = 20; t < l; t += 20) { V3 q = mix(here, to, t / l); const V3 was = q; free(q); if (length(q - was) > 12) return false; }
            return true;
        };
        V3 to = beside;
        float gap = 0;
        if (length(beside - asked) > 45 || far > 420 || !open(beside)) {
            // Behind you, then: to the last place you walked over that she can go straight to.
            to = at_, gap = 150;
            if (!open(at_)) {
                size_t k = trail_.size();
                while (k > 1 && !open(trail_[k - 1])) k--;
                if (k == 1) {                         // (none: to the nearest)
                    size_t best = 0;
                    for (size_t i = 0; i < trail_.size(); i++) if (length(trail_[i] - here) < length(trail_[best] - here)) best = i;
                    k = std::min(best + (length(trail_[best] - here) < 22 ? 2 : 1), trail_.size());
                }
                to = trail_[k - 1], gap = 0;
            }
        }
        const V3 way = to - here;
        const float left = length(way) - gap;
        if (left > (speed_ > 1 ? 14.f : 70.f)) want = std::clamp(left * 1.5f, 45.f, FAST), goal_ = way * (1 / std::max(1.f, length(way)));
        if (gap == 0 && to.x == beside.x && to.z == beside.z && trail_.size() > 60) trail_.erase(trail_.begin(), trail_.end() - 60);
    }
    speed_ += std::clamp(want - speed_, -420 * dt, 260 * dt);
    if (speed_ > 0.5f) {
        // Her front goes where she wants to, no sharper than she can turn; her hind legs follow it.
        const V3 on = unit(front_ - rear_);
        const float off = std::remainder(std::atan2(goal_.x, goal_.z) - std::atan2(on.x, on.z), 2 * PI), way = std::atan2(on.x, on.z) + std::clamp(off, -1.15f, 1.15f);
        const V3 was = front_;
        if (stuck_ > 0.4f) {                          // something stands before her: a step back, and she turns
            const float to = std::atan2(on.x, on.z) + std::clamp(off, -1.4f * dt, 1.4f * dt);
            const V3 mid = front_ - on * (Cow::FRONT + 90 * dt), dir{std::sin(to), 0, std::cos(to)};
            front_ = mid + dir * Cow::FRONT, rear_ = mid + dir * Cow::REAR;
        }
        front_ = front_ + V3{std::sin(way), 0, std::cos(way)} * (speed_ * dt);
        free(front_);
        const V3 nose = front_ + on * 105.f;          // (her head too stays out of walls and fences)
        V3 clear = nose;
        free(clear);
        if (stuck_ < 1) front_ = front_ + (clear - nose) * 0.6f;
        // If she gets nowhere, her head may go through a twig.
        stuck_ = std::clamp(stuck_ + (length(front_ - was) < 0.3f * speed_ * dt ? dt : -dt), 0.f, 2.f);
        constexpr float LONG = Cow::FRONT - Cow::REAR;
        V3 back = front_ - rear_;
        back.y = 0;
        rear_ = front_ - unit(back) * LONG;
        const V3 now = unit(front_ - rear_);
        yaw = std::atan2(now.x, now.z), at = front_ - now * Cow::FRONT;
    }
    calls_ = std::max(0.f, calls_ - dt);
    going_ += (std::min(1.f, speed_ / 110) - going_) * (1 - std::exp(-dt * 6));
    phase_ += dt * speed_ / (Cow::STRIDE * std::max(0.35f, going_)), phase_ -= std::floor(phase_);
    // She grazes when nobody is close, and now and then in between.
    if (clock_ > float(until_)) {
        wants_ = !wants_ && does != LED;
        until_ = double(clock_) + (wants_ ? 9 + 6 * std::fabs(std::sin(clock_ * 1.7f)) : 5 + 5 * std::fabs(std::sin(clock_ * 2.3f)));
    }
    const bool grazes = wants_ && does != LED && far > 330;
    graze_ += std::clamp((grazes ? 1.f : 0.f) - graze_, -0.7f * dt, 0.55f * dt);
    const bool looks = !grazes && far < 700 && std::fabs(toYou) < 2.0f;
    const float k = 1 - std::exp(-dt * 2.2f);
    headYaw_ += ((looks ? std::clamp(toYou, -0.8f, 0.8f) * (does == LED && speed_ > 20 ? 0.3f : 1.f) : 0.f) - headYaw_) * k;
    headPitch_ += ((looks ? -0.10f : 0.f) - headPitch_) * k;
}

void Herd::keepOff(V3& p, float body) const {
    static constexpr float ON[] = {-90, -35, 25, 80, 130, 180}, WIDE[] = {42, 48, 46, 38, 24, 20};
    for (int i = 0; i < 6; i++) {
        const float dx = p.x - at.x - std::sin(yaw) * ON[i], dz = p.z - at.z - std::cos(yaw) * ON[i], d = std::hypot(dx, dz), need = WIDE[i] + body;
        if (d < need && d > 0.01f) p.x += dx / d * (need - d), p.z += dz / d * (need - d);
    }
}

float Herd::lets(V3 you, V3 way) const {
    if (does != LED) return 1;
    const V3 d{you.x - front_.x, 0, you.z - front_.z};
    const float far = length(d);
    if (far < 1 || dot(d, way) <= 0) return 1;
    return std::clamp(1 - (far - 210) / 130, 0.f, 1.f);
}

std::vector<Cow::Point> Herd::now(const Cow& cow, const std::function<float(float, float)>& ground, V3 hand) const {
    Cow::Stance s = Cow::walking(phase_, going_);
    const float t = clock_, calm = 1 - going_, g = graze_ * graze_ * (3 - 2 * graze_), breath = std::sin(t * 1.5f);
    const float chews = (does == STANDS || does == TIED ? 1.f : 0.6f) * (0.5f + 0.5f * std::tanh(3 * std::sin(t * 0.31f))) * (1 - 0.3f * g);
    s.turn[Cow::NECK] = s.turn[Cow::NECK] + V3{headPitch_ + 0.012f * breath * calm + 0.70f * g + 0.03f * g * std::sin(t * 2.1f), headYaw_ * 0.45f + 0.03f * std::sin(t * 0.37f) * calm + 0.10f * g * std::sin(t * 0.6f), 0};
    s.turn[Cow::HEAD] = s.turn[Cow::HEAD] + V3{-0.35f * g + 0.02f * std::sin(t * 0.9f) + 0.05f * g * std::sin(t * 2.1f + 1), headYaw_ * 0.55f, 0.04f * std::sin(t * 0.43f) * calm};
    s.turn[Cow::JAW] = s.turn[Cow::JAW] + V3{0.055f * (1 + std::sin(t * 6.2f)) * chews, 0.07f * std::cos(t * 6.2f) * chews, 0};
    if (calls_ > 0) {     // she lows: her head goes up and forward, her mouth opens
        const float k = std::sin(PI * std::min(1.f, (LOWS - calls_) / LOWS));
        s.turn[Cow::NECK].x -= 0.16f * k, s.turn[Cow::HEAD].x -= 0.22f * k, s.turn[Cow::JAW] = V3{0.30f * std::sqrt(k), 0, 0};
    }
    // A blink now and then, an ear against the flies, her tail to and fro.
    const float b = std::fmod(t, 3.7f), blink = b < 0.24f ? std::sin(PI * b / 0.24f) : 0.f;
    s.turn[Cow::LID].x = 0.62f * blink + 0.12f * g;
    for (int side = 0; side < 2; side++) {
        const float e = std::fmod(t + float(side) * 2.9f, 5.3f), flick = e < 0.7f ? std::sin(PI * e / 0.7f) * std::sin(e * 26) : 0.f, m = side ? -1.f : 1.f;
        s.turn[side ? Cow::L_EAR : Cow::R_EAR] = V3{0.05f * std::sin(t * 0.7f), m * (0.30f * flick - 0.10f), m * (-0.22f * std::fabs(flick) - 0.05f)};
    }
    const float swish = 0.25f + 0.75f * std::pow(0.5f + 0.5f * std::sin(t * 0.45f), 3.f);
    s.turn[Cow::TAIL] = s.turn[Cow::TAIL] + V3{0.03f * std::sin(t * 0.8f) + 0.05f * swish, 0, 0.16f * swish * std::sin(t * 1.9f)};
    s.turn[Cow::TAIL2] = s.turn[Cow::TAIL2] + V3{0.04f * swish, 0, 0.36f * swish * std::sin(t * 1.9f - 0.9f)};
    std::vector<Cow::Point> p = cow.pose(s);
    const float c = std::cos(yaw), k = std::sin(yaw);
    const float high = ground ? ground(front_.x, front_.z) : 0, low = ground ? ground(rear_.x, rear_.z) : 0;      // on a slope she leans with it
    auto world = [&](V3 q) { return V3{at.x + q.x * c + q.z * k, low + (high - low) * std::clamp((q.z - Cow::REAR) / (Cow::FRONT - Cow::REAR), -0.4f, 1.8f) + q.y, at.z + q.z * c - q.x * k}; };
    for (auto& q : p) q.p = world(q.p), q.n = {q.n.x * c + q.n.z * k, q.n.y, q.n.z * c - q.n.x * k};
    if (does == STANDS) {
        Cow::noRope(p);
    } else {
        const V3 a = world(Cow::neck(s)), b = does == TIED ? post_ : hand;
        const float gap = length(b - a);
        Cow::rope(p, a, b, std::max(4.f, does == TIED ? (260 - gap) * 0.42f : (230 - gap) * 0.4f), (low + high) / 2, does == TIED ? thick_ : 0);
    }
    return p;
}
