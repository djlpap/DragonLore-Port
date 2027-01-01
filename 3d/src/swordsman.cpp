#include "swordsman.h"
#include "cache.h"
#include "hnm.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <mutex>
#include <stdexcept>

// ---------------------------------------------------------------- how he moves, measured from the pictures

namespace {
constexpr float PI = 3.14159265f;
enum { PELVIS, SKIRT, TORSO, HEAD, R_ARM, R_FORE, R_HAND, L_ARM, L_FORE, L_HAND, R_THIGH, R_SHIN, R_FOOT, L_THIGH, L_SHIN, L_FOOT };   // right: his own
constexpr int PARENT[BONES] = {-1, PELVIS, PELVIS, TORSO, TORSO, R_ARM, R_FORE, TORSO, L_ARM, L_FORE, PELVIS, R_THIGH, R_SHIN, PELVIS, L_THIGH, L_SHIN};
// Each bone's joint, from its parent's.
constexpr float JOINTS[BONES][3] = {{0, 0, 0}, {0, 8, 0}, {0, 10.3f, 0.2f}, {0, 39.3f, 1}, {22.1f, 32.1f, -1.8f}, {2.3f, -28.5f, 0.7f}, {0, -17.2f, 0}, {-22.1f, 32.1f, -1.8f}, {-2.3f, -28.5f, 0.7f}, {0, -17.2f, 0},
    {10.8f, -3.1f, 0.6f}, {1.1f, -36.1f, -1.8f}, {0, -38.9f, 2.6f}, {-10.8f, -3.1f, 0.6f}, {-1.1f, -36.1f, -1.8f}, {0, -38.9f, 2.6f}};
// The walk: thousandths of a radian. The mean, then the cosine and sine of the step's phase, of twice that, and so on; and where his hips are, hundredths.
constexpr short WALK[11][BONES][3] = {
    {{251, 52, 64}, {-21, 21, 54}, {-222, 44, -138}, {-156, -906, 395}, {69, 478, 536}, {-1011, -506, -686}, {532, -182, 9}, {334, 107, -357}, {-738, -67, 273}, {-105, 25, 59}, {-207, 179, 80}, {430, 132, -244}, {-32, -280, -85}, {-161, -106, -207}, {414, -152, 292}, {-99, 180, 33}},
    {{-76, -14, 59}, {31, 17, -37}, {88, -18, -53}, {-49, 88, -16}, {10, -37, 0}, {-113, 33, 7}, {147, 46, 25}, {-113, -37, -7}, {85, 48, 37}, {5, -50, -50}, {-130, 69, -72}, {-400, -90, -103}, {65, 96, -14}, {372, -40, -52}, {369, -69, -99}, {-18, 192, 14}},
    {{100, -482, 22}, {-52, 104, 29}, {-126, 391, -27}, {65, -90, -1}, {-386, -251, -127}, {-202, -1, 230}, {158, 21, -59}, {411, -26, 86}, {387, -137, 144}, {-345, -77, -4}, {372, 305, 41}, {206, 175, 70}, {-201, -131, 31}, {-645, 347, 15}, {-60, 41, 8}, {133, -5, 48}},
    {{-27, -30, -13}, {-2, -1, 26}, {28, 18, 5}, {29, -13, -19}, {108, 73, 38}, {36, 29, -128}, {167, 32, 48}, {93, -11, 15}, {106, -90, 149}, {-33, -36, -47}, {151, 27, 87}, {135, 9, 44}, {45, -30, 19}, {190, 92, -46}, {91, -31, -69}, {63, -31, -31}},
    {{189, 10, -1}, {-25, 14, 4}, {-212, 4, -14}, {73, -110, 9}, {-26, -2, -8}, {106, -1, 25}, {-85, -19, -4}, {52, -5, 10}, {-10, -17, -27}, {9, 4, 6}, {-261, -33, -23}, {96, -6, -16}, {-123, 10, -12}, {-245, 35, 9}, {90, -6, 64}, {-118, -89, 43}},
    {{-38, 229, 16}, {6, -15, 9}, {52, -233, -20}, {-10, -2, 1}, {-1, 5, 20}, {-43, 4, -24}, {57, 4, -5}, {1, -2, -4}, {-16, -16, -3}, {26, 9, -7}, {-58, -167, -18}, {57, -21, 21}, {-24, -50, -41}, {182, -199, -12}, {-103, -31, 18}, {33, -11, -49}},
    {{-23, 33, -59}, {4, -3, 23}, {25, -27, 69}, {-4, -34, -6}, {36, -10, 9}, {-53, 27, -58}, {30, 35, 13}, {-53, 37, 11}, {102, -8, -67}, {-123, 0, 12}, {-2, 1, 65}, {-44, -5, -18}, {62, 1, 21}, {78, 79, 62}, {-9, -16, 14}, {-67, -79, 8}},
    {{-134, -13, 18}, {7, -1, 12}, {139, 14, -13}, {7, -38, 4}, {-2, -14, 0}, {-45, -5, 8}, {99, -3, -3}, {-30, 8, 5}, {64, -1, -8}, {-64, 1, -3}, {190, 7, -11}, {-68, 3, -16}, {48, -5, 8}, {182, -1, 7}, {-69, -5, 16}, {49, 8, 12}},
    {{-59, 13, -23}, {1, -7, -1}, {55, -4, 23}, {13, -31, -5}, {-12, -4, 9}, {72, 6, 5}, {-102, 6, 10}, {-5, -23, 11}, {10, 17, -12}, {0, 9, 17}, {60, 5, 67}, {14, -2, -3}, {-29, -21, 16}, {87, -6, 20}, {-16, 4, 3}, {-13, 3, -4}},
    {{-3, 9, 23}, {-1, -3, -3}, {9, -14, -22}, {-22, 14, -4}, {12, 14, 16}, {-71, -8, -38}, {99, -7, 3}, {-8, 2, 11}, {-9, -1, -13}, {14, 4, 3}, {-8, -40, -16}, {11, 6, -6}, {2, 4, 3}, {2, -20, -15}, {-1, 3, -10}, {6, 3, 2}},
    {{-11, 86, -17}, {0, -3, 1}, {10, -80, 12}, {11, -31, 8}, {5, -11, -2}, {5, 14, -4}, {-26, -6, 6}, {10, -11, -9}, {16, -3, 21}, {-27, -1, -3}, {-23, -61, 13}, {26, -14, 4}, {11, -21, -10}, {66, -64, 31}, {-54, -10, 6}, {15, -1, -9}},
};
constexpr short WALK_AT[11][3] = {{54, 8494, -686}, {38, 1, 48}, {31, 87, -88}, {-39, 360, 16}, {12, 133, -91}, {-59, -16, 16}, {-32, -13, 9}, {7, -62, 95}, {-36, 1, 64}, {8, -3, 1}, {-36, -1, 22}};
constexpr int FRAMES = 20, SIDES = 8;       // the pictures of him walking: side 0 from the front, 2 from his left
constexpr float AWAY = 335.26f, FOCAL = 350.55f, MID_X = 159.97f, MID_Y = 95.35f, HIGH = 87.33f;     // their camera, the same as the farmer's

struct Bones { Turn turn[BONES]; V3 at[BONES]; };
Bones set(const Swordsman::Stance& s) {
    Bones b;
    for (int i = 0; i < BONES; i++) {
        const int up = PARENT[i];
        if (up < 0) b.turn[i] = turned(s.turn[i]), b.at[i] = s.at;
        else b.turn[i] = b.turn[up] * turned(s.turn[i]), b.at[i] = b.at[up] + b.turn[up] * V3{JOINTS[i][0], JOINTS[i][1], JOINTS[i][2]};
    }
    return b;
}
V3 resting(int bone) {   // its joint when nothing is turned
    V3 p;
    for (int i = bone; i >= 0; i = PARENT[i]) p = p + V3{JOINTS[i][0], JOINTS[i][1], JOINTS[i][2]};
    return p;
}
struct Eye {                                // the pictures' camera, on one of the eight sides of him
    float c, s;
    explicit Eye(int side) : c(std::cos(float(side) * PI / 4)), s(-std::sin(float(side) * PI / 4)) {}
    Seen see(V3 p) const {
        const float z = AWAY - (p.x * s + p.z * c), k = FOCAL / z;
        return {MID_X - (p.x * c - p.z * s) * k, MID_Y - (p.y - HIGH) * k, z};
    }
    V3 at() const { return {s * AWAY, HIGH, c * AWAY}; }
};
float ease(float v, float a, float b) { const float q = std::clamp((v - a) / (b - a), 0.f, 1.f); return q * q * (3 - 2 * q); }
float bump(float d, float wide) { return std::exp(-d * d / (2 * wide * wide)); }
float noise(float x) { const float i = std::floor(x), f = x - i, a = std::sin(i * 127.1f) * 43758.5f, b = std::sin((i + 1) * 127.1f) * 43758.5f, t = f * f * (3 - 2 * f); return (a - std::floor(a)) * (1 - t) + (b - std::floor(b)) * t; }
float noise(float x, float y) {
    const float i = std::floor(y), f = y - i, t = f * f * (3 - 2 * f);
    return noise(x + i * 57.31f) * (1 - t) + noise(x + (i + 1) * 57.31f) * t;
}

// ---------------------------------------------------------------- his shape

enum Look { VEST, BELT, SLEEVE, BRACER, BREECHES, BOOT, SKIN, HAIR, COLLAR, SHEATH, GUARD, GRIP, POMMEL, FACE_, EAR, EYEBALL };
// How finely each is painted: pixels a unit.
constexpr float FINE[] = {6, 7, 4, 6, 4, 5, 8, 8, 5, 6, 7, 7, 7, 15, 16, 18};

// Numbers that change along a line, smoothly: at, and then what they are there.
template <size_t N> std::array<float, N - 1> along(const std::vector<std::array<float, N>>& l, float t) {
    const int n = int(l.size()), sign = l.back()[0] > l.front()[0] ? 1 : -1;
    int i = 0;
    while (i + 2 < n && (l[size_t(i + 1)][0] - t) * float(sign) < 0) i++;
    const auto &a = l[size_t(std::max(0, i - 1))], &b = l[size_t(i)], &c = l[size_t(i + 1)], &d = l[size_t(std::min(n - 1, i + 2))];
    const float h = c[0] - b[0], u = std::clamp((t - b[0]) / h, 0.f, 1.f), u2 = u * u, u3 = u2 * u;
    std::array<float, N - 1> o;
    for (size_t k = 1; k < N; k++) {
        const float m1 = i ? (c[k] - a[k]) * h / (c[0] - a[0]) : c[k] - b[k], m2 = i + 2 < n ? (d[k] - b[k]) * h / (d[0] - b[0]) : c[k] - b[k];
        o[k - 1] = (2 * u3 - 3 * u2 + 1) * b[k] + (u3 - 2 * u2 + u) * m1 + (3 * u2 - 2 * u3) * c[k] + (u3 - u2) * m2;
    }
    return o;
}
// A place on a rounded box about a middle: a: 0 to his right, a quarter turn ahead.
struct Two { float x, z; };
Two round_(float a, float wide, float deep, float n) {
    const float c = std::cos(a), s = std::sin(a), k = std::pow(std::pow(std::fabs(c), n) + std::pow(std::fabs(s), n), -1 / n);
    return {wide * c * k, deep * s * k};
}

// His head, from its joint: how far it goes to the front, to the back and to each side, at heights.
const std::vector<std::array<float, 4>> SKULL = {{27, 3, -5, 1.5f}, {26.3f, 5.4f, -7.6f, 4.4f}, {24.8f, 8.3f, -10.2f, 6.9f}, {22.5f, 10.5f, -11.8f, 8.3f}, {20, 11.7f, -12.6f, 8.85f}, {17.5f, 12.1f, -12.8f, 9}, {15, 11.9f, -12.6f, 8.9f}, {12.5f, 11.5f, -11.8f, 8.7f},
    {10, 11.4f, -10.4f, 8.2f}, {7.5f, 11.5f, -8.4f, 7.3f}, {5, 11.2f, -5.5f, 6.5f}, {3.2f, 10.8f, -2.5f, 5.3f}, {2, 10.0f, 0.5f, 4.0f}, {1.3f, 8.6f, 2.5f, 2}};
// As faces are: an eye's width between his eyes, his mouth as wide as from the middle of one to that of the other, his ears from the brows down to the nose.
constexpr float LIPS = 6.0f, MOUTH = 2.55f, EYES = 14.1f, EYE = 3.75f, LID = 1.9f, BALL = 2.7f;      // how high his mouth and his eyes are; half the mouth's width; how far an eye is from the middle; half its width; the eyeball
float lipsAt(float x) { return LIPS - 0.02f * x * x; }
V3 onSkull(float y, float a) {
    const auto v = along(SKULL, y);
    const float mid = 0.5f * (v[0] + v[1]) + 0.8f, s = std::sin(a), deep = s > 0 ? v[0] - mid : mid - v[1];
    const Two q = round_(a, v[2], deep, 2.1f);
    return {q.x, y, mid + q.z};
}
// Between his eyelids: 1 at the eye's middle, 0 at their edges, less beyond. out: from the eye's middle, away from the nose; up.
float between(float out, float up) {
    const float q = 1 - out * out / (LID * LID), arch = std::pow(std::max(0.f, q), 0.75f);
    up -= 0.10f * out;                       // (a little higher at the outer corner)
    if (q < 0.02f) return std::max(-9.f, (q - 0.02f) * 2 - std::fabs(up) * 5);
    return std::max(-9.f, up > 0 ? 1 - up / (0.66f * arch + 0.03f) : 1 + up / (0.46f * arch + 0.03f));
}
V3 eyeMiddle() {                             // his right one's
    static const V3 at = [] {
        float a = PI / 2;
        while (onSkull(EYES, a).x < EYE) a -= 0.002f;
        return V3{EYE, EYES, onSkull(EYES, a).z - 0.75f - BALL};
    }();
    return at;
}
// shut: with his eyes closed
V3 onFace(float y, float a, bool shut) {
    V3 p = onSkull(y, a);
    const float x = std::fabs(p.x), front = ease(std::sin(a), 0.30f, 0.62f);
    static const std::vector<std::array<float, 3>> NOSE = {{16.6f, 0, 1.3f}, {15.2f, 0.35f, 1.05f}, {14.1f, 0.75f, 0.88f}, {12.6f, 1.65f, 0.98f}, {11, 2.45f, 1.12f}, {9.9f, 2.95f, 1.28f}, {9.2f, 3.0f, 1.32f}, {8.7f, 2.45f, 1.25f}, {8.3f, 1.2f, 1.15f}, {7.9f, 0.25f, 1.1f}, {7.5f, 0, 1.1f}};     // how far it stands out, and how wide it is
    float on = 0;
    if (y < 16.6f && y > 7.5f) { const auto n = along(NOSE, y); on += std::max(0.f, n[0]) * std::exp(-std::pow(x / n[1], 2.3f) * 0.75f); }
    on += 1.15f * bump(x - 1.55f, 0.52f) * bump(y - 9.0f, 0.62f) - 0.35f * bump(x - 2.35f, 0.3f) * bump(y - 9.2f, 0.7f);      // its wings
    on -= 0.55f * bump(x - 0.75f, 0.32f) * bump(y - 8.35f, 0.25f);
    on += 0.55f * bump(y - 16.0f - 0.16f * (x - 3.5f), 0.95f) * ease(x, 7.4f, 5.4f) * ease(x, 0.2f, 1.9f);                    // brows
    on -= 0.95f * bump(x - EYE + 0.2f, 1.75f) * bump(y - EYES, 1.15f);                                                       // the sockets
    on += 0.50f * bump(x - 5.9f, 1.5f) * bump(y - 11.3f, 1.2f) - 0.30f * bump(x - 5.4f, 1.3f) * bump(y - 7.4f, 1.3f);         // cheekbones
    on += 0.35f * bump(x, 2.3f) * bump(y - LIPS, 1.5f);                                                                     // mouth
    const float lips = ease(x, MOUTH + 0.2f, MOUTH * 0.45f);
    on += 0.42f * bump(y - lipsAt(x) - 0.55f * lips - 0.05f, 0.38f) * lips + 0.52f * bump(y - lipsAt(x) + 0.62f * lips, 0.42f) * lips - 0.42f * bump(y - lipsAt(x), 0.17f) * ease(x, MOUTH + 0.3f, MOUTH * 0.7f);
    on -= 0.16f * bump(x, 0.3f) * bump(y - 7.4f, 0.5f) + 0.38f * bump(y - 4.25f, 0.5f) * ease(x, 3.4f, 1);
    on += 0.55f * bump(y - 2.7f, 0.9f) * ease(x, 3, 0.8f);                                                                  // chin
    p.z += on * front;
    // His eyelids lie about the eyeballs; between them one sees in.
    const V3 eye = eyeMiddle();
    const float out = x - eye.x, up = y - EYES, off = std::hypot(out, up * 1.25f);
    if (front > 0 && off < 3) {
        const float d = out * out + up * up, r = BALL + 0.20f, ball = eye.z + std::sqrt(std::max(0.2f, r * r - d)), w = between(out, up);
        p.z += (std::max(p.z - 0.35f, ball) - p.z) * ease(off, 2.9f, 1.9f);
        p.z += 0.10f * bump(w + 0.28f, 0.16f) * ease(off, 2.6f, 1.6f);              // their edges
        p.z -= 0.16f * bump(up - 1.12f - 0.10f * out + 0.10f * out * out, 0.15f) * ease(std::fabs(out), 2.2f, 1.4f);      // the fold over the upper one
        if (!shut) p.z += (ball - 1.1f - p.z) * ease(w, 0, 0.16f);
    }
    return p;
}
// How low his hair goes: round from the middle of his forehead (0) to his nape (half a turn).
float hairline(float off) {
    static const std::vector<std::array<float, 2>> LINE = {{0, 20.9f}, {0.28f, 21.7f}, {0.6f, 21.8f}, {0.95f, 19.9f}, {1.2f, 17.0f}, {1.34f, 14.9f}, {1.42f, 13.1f}, {1.55f, 12.7f}, {1.66f, 14.9f}, {1.85f, 15.4f}, {2.05f, 11.5f}, {2.35f, 7}, {3.15f, 5}};
    return along(LINE, off)[0];
}
V3 onHair(float y, float a) {
    const float off = std::fabs(std::remainder(a - PI / 2, 2 * PI)), line = hairline(off);
    V3 p = onSkull(std::min(y, 26.9f), a);
    const float all = ease(y, line - 0.25f, line + 1.9f);
    const float under = -1.3f - 3.2f * ease(off, 1.15f, 0.85f);      // (far enough under his face, whose eyes lie deep)
    const float thick = under + all * (1.4f - under + 0.4f * ease(off, 0.5f, 1.4f) + 0.8f * ease(off, 2.2f, 3) * ease(y, 6, 12) + 0.22f * std::sin(a * 23 + y * 0.5f) + 0.13f * std::sin(a * 51 - y * 0.8f));
    const V3 mid{0, std::min(y, 16.f), -1}, way = unit(V3{p.x, (p.y - mid.y) * 0.7f, p.z - mid.z});
    return p + way * thick;
}
}  // namespace

void Swordsman::build() {
    // A part: rows of points round a line. test: of how many of its rows (from the first) the outside is away from the row's middle.
    auto part = [&](Look look, int rows, int around, auto place, auto hold, int test = 1 << 20, bool closed = true) {
        Part p{int(rest_.size()), around, rows, 0, 0, 0, 0, look, closed};
        std::vector<V3> at;
        for (int j = 0; j < rows; j++) for (int i = 0; i <= around; i++) at.push_back(place(j, closed ? i % around : i));
        const size_t row = size_t(around) + 1;
        std::vector<V3> n(at.size());
        float out = 0;
        for (int j = 0; j < rows; j++) {
            V3 mid;
            for (int i = 0; i < around; i++) mid = mid + at[size_t(j) * row + size_t(i)] * (1 / float(around));
            for (int i = 0; i <= around; i++) {
                auto q = [&](int y, int x) { return at[size_t(std::clamp(y, 0, rows - 1)) * row + size_t(closed ? (x + around) % around : std::clamp(x, 0, around))]; };
                V3 c = cross(q(j, i + 1) - q(j, i - 1), q(j + 1, i) - q(j - 1, i));
                if (length(c) < 1e-5f) c = j ? n[size_t(j - 1) * row + size_t(i)] : cross(q(1, i + 1) - q(1, i - 1), q(2, i) - q(0, i));
                n[size_t(j) * row + size_t(i)] = unit(c);
                if (j < test) out += dot(unit(c), at[size_t(j) * row + size_t(i)] - mid);
            }
        }
        for (size_t i = 0; i < at.size(); i++) rest_.push_back({at[i], out < 0 ? n[i] * -1 : n[i]}), holds_.push_back(hold(at[i], int(i / row)));
        parts_.push_back(p);
        for (uint32_t j = 0; j + 1 < uint32_t(rows); j++)
            for (uint32_t i = 0; i < uint32_t(around); i++) {
                const uint32_t a = uint32_t(p.first) + j * uint32_t(row) + i, r = uint32_t(row);
                if (out < 0) for (uint32_t c : {a, a + r, a + 1, a + 1, a + r, a + r + 1}) tri.push_back(c);
                else for (uint32_t c : {a, a + 1, a + r, a + 1, a + r + 1, a + r}) tri.push_back(c);
            }
    };
    auto two = [](int a, int b, float much) { Hold h; h.bone[0] = uint8_t(a), h.bone[1] = uint8_t(b), h.much[0] = 1 - much, h.much[1] = much; return h; };
    auto one = [](int a) { Hold h; h.bone[0] = uint8_t(a); return h; };
    auto angle = [](int i, int around) { return 2 * PI * float(i) / float(around) - PI / 2; };     // (the seam behind him)
    using Line = std::vector<std::array<float, 5>>;      // at; then the middle, to the side and ahead; how wide and how deep
    auto at = [](float t, float from, float to) { return from + (to - from) * t; };

    // ---- his vest, as far as the belt, and what hangs out under it
    const V3 chest = resting(TORSO), hips = resting(SKIRT), head = resting(HEAD);
    {
        const Line line = {{43.6f, 0, 0, 8.6f, 7.6f}, {42.4f, 0, 0, 12.5f, 9.3f}, {40.2f, 0, -0.6f, 18.4f, 10.6f}, {37, 0, -1.4f, 23.2f, 11.9f}, {33, 0, -1.7f, 25.3f, 12.9f}, {26, 0, -1, 24.9f, 13.8f}, {18, 0, -0.7f, 23.4f, 14}, {10, 0, -0.6f, 21.5f, 13.6f}, {2, 0, -0.9f, 19.6f, 12.7f}, {-5, 0, -0.9f, 19.4f, 13}};
        part(VEST, 110, 200, [&](int j, int i) {
            const float y = at(float(j) / 109, 43.6f, -5), a = angle(i, 200);
            const auto v = along(line, y);
            const Two q = round_(a, v[2], v[3], 2.5f);
            const float front = ease(std::sin(a), 0.2f, 0.9f);
            const float open = 5.0f * ease(std::sin(a), 0.1f, 0.95f) * ease(y, 27, 44);      // (the neck's opening hangs lower in front)
            const float more = 1.0f * front * bump(std::fabs(q.x) - 9, 5) * bump(y - 26, 6) - 0.5f * front * bump(q.x, 2.5f) * bump(y - 24, 9) + 0.18f * std::sin(y * 0.9f + 2 * std::sin(a * 3)) * ease(y, 16, 2);
            return chest + V3{v[0] + q.x, y - open, v[1] + q.z + more};
        }, [&](V3 p, int) { return two(TORSO, SKIRT, ease(p.y - chest.y, 9, -6) * 0.6f); });
        const Line skirt = {{0, 0, 0.1f, 19.3f, 13.2f}, {-4, 0, 0.6f, 20.8f, 15}, {-9, 0, 0.5f, 22.6f, 16.4f}, {-13, 0, 0.4f, 24, 17.2f}};
        part(VEST, 44, 200, [&](int j, int i) {     // (and back up within, as cloth has two sides)
            const float y = j < 34 ? at(float(j) / 33, 0, -12.8f) : at(float(j - 34) / 9, -12.9f, -6), a = angle(i, 200);
            const auto v = along(skirt, y);
            const float down = -y / 13, fold = (0.9f * std::sin(a * 9 + 1) + 0.5f * std::sin(a * 17)) * down * down, in = j < 34 ? 0 : 1.3f;
            const Two q = round_(a, v[2] + fold - in, v[3] + fold - in, 2.4f);
            return hips + V3{v[0] + q.x, y + 0.5f * down * std::sin(a * 9 + 2.2f), v[1] + q.z};
        }, [&](V3 p, int) {      // (its hem goes a little with the leg under it)
            const float k = 0.45f * ease(hips.y - p.y, 2, 13), right = ease(p.x, -9, 9);
            Hold h;
            h.bone[0] = SKIRT, h.bone[1] = R_THIGH, h.bone[2] = L_THIGH, h.much[0] = 1 - k, h.much[1] = k * right, h.much[2] = k * (1 - right);
            return h;
        }, 30);
        part(BELT, 22, 200, [&](int j, int i) {
            const float t = float(j) / 21, a = angle(i, 200), y = at(t, 3.4f, -4.4f), over = 1.15f * std::pow(std::max(0.f, 1 - std::pow(std::fabs(2 * t - 1), 6.f)), 0.5f) - 0.5f;
            const auto v = along(line, y);
            const float buckle = 0.9f * (std::sin(a) > 0 ? 1.f : 0.f) * ease(std::fabs(v[2] * std::cos(a)) * (1 + 0.5f * std::fabs(2 * t - 1)), 6.4f, 5.4f);
            const Two q = round_(a, v[2] + over, v[3] + over, 2.5f);
            return chest + V3{v[0] + q.x, y, v[1] + q.z + buckle};
        }, [&](V3, int) { return two(TORSO, SKIRT, 0.5f); });
        // What he sits on, between his legs.
        const Line seat = {{6, 0, 0, 18.4f, 13.2f}, {0, 0, 0, 19.6f, 14}, {-6, 0, 0.3f, 18, 13.8f}, {-11, 0, 0.5f, 12.5f, 11.8f}, {-15, 0, 0.5f, 6, 8}, {-16.5f, 0, 0.5f, 0.3f, 0.5f}};
        part(BREECHES, 30, 90, [&](int j, int i) {
            const float y = at(float(j) / 29, 6, -16.5f);
            const auto v = along(seat, y);
            const Two q = round_(angle(i, 90), v[2], v[3], 2.2f);
            return resting(PELVIS) + V3{q.x, y, v[1] + q.z};
        }, [&](V3, int) { return one(PELVIS); });
    }
    // ---- his neck, and the white collar that stands about it, open in front
    part(SKIN, 24, 72, [&](int j, int i) {
        const float y = at(float(j) / 23, 9.5f, -10), a = angle(i, 72);
        const Two q = round_(a, 6.1f + 0.5f * ease(y, 2, -5), 6.4f + 0.6f * ease(y, 2, -5), 2);
        return head + V3{q.x, y, -0.6f - 0.10f * (9 - y) + q.z + 0.7f * ease(std::sin(a), 0.7f, 1) * bump(y + 0.5f, 1.3f)};
    }, [&](V3 p, int) { return two(HEAD, TORSO, ease(p.y - head.y, 6, -3)); });
    part(COLLAR, 54, 120, [&](int j, int i) {
        const float open = 0.56f, u = at(float(i) / 120, -PI + open, PI - open), off = std::fabs(u);       // from behind him
        const bool in = j >= 27;
        const float t = in ? float(53 - j) / 26 : float(j) / 26, thick = in ? -0.45f : 0.45f;
        const float high = at(ease(off, 0.7f, PI - open), 15.0f, 4.5f), low = at(ease(off, 1.2f, PI - open), 2.6f, -2.4f), wide = at(ease(off, 1.1f, PI - open), 17.6f, 14.5f), base = 8.9f;
        const float r = base + (wide - base) * std::pow(t, 1.7f) + 0.35f * std::sin(u * 5) * t, y = low + (high - low) * std::pow(t, 0.85f);
        return chest + V3{std::sin(u) * (r + thick) * 1.04f, 38.2f + y + (in && t > 0.999f ? 0 : 0), -0.8f - std::cos(u) * (r + thick) * (1 - 0.10f * ease(off, 1.6f, 2.6f))};
    }, [&](V3, int) { return one(TORSO); }, 20, false);
    // ---- his head, and his hair
    // (twice as many points in front as behind)
    auto before = [](int i) { const float t = 2 * PI * float(i) / 320 - PI; return PI / 2 + t - 0.55f * std::sin(t); };
    auto down = [](int j) { const float t = float(j) / 299; return 27 - 25.7f * (t - 0.07f * std::sin(2 * PI * t)); };
    part(FACE_, 300, 320, [&](int j, int i) {
        V3 p = onFace(down(j), before(i), false);
        if (j == 0 || j == 299) p.x = 0, p.z = j ? 5.5f : -1;
        return head + p;
    }, [&](V3, int) { return one(HEAD); });
    for (int j = 1; j < 299; j++)            // how his eyes close: from above
        for (int i = 0; i <= 320; i++) {
            const float y = down(j);
            if (std::fabs(y - EYES) > 1.2f) continue;
            const V3 open = onFace(y, before(i % 320), false), shut = onFace(y, before(i % 320), true);
            if (shut.z - open.z > 0.002f) lids_.push_back({uint32_t(parts_.back().first + j * 321 + i), shut - open, std::clamp((EYES + 0.9f - y) / 1.6f, 0.f, 1.f)});
        }
    part(HAIR, 150, 240, [&](int j, int i) {
        const float y = at(1 - std::pow(1 - float(j) / 149, 1.6f), 26.95f, 4);
        V3 p = onHair(y, angle(i, 240));
        if (j == 0) p = {0, 28.9f, -1.5f};
        return head + p;
    }, [&](V3, int) { return one(HEAD); });
    for (int side : {1, -1}) {
        const V3 eye = eyeMiddle();
        part(EYEBALL, 40, 60, [&](int j, int i) {       // (its middle row's end looks ahead)
            const float t = 1.5f * float(j) / 39, a = angle(i, 60);
            return head + V3{float(side) * eye.x + BALL * std::sin(t) * std::cos(a), eye.y + BALL * std::sin(t) * std::sin(a), eye.z + BALL * std::cos(t)};
        }, [&](V3, int) { return one(HEAD); }, 1 << 20);
        // An ear: from its hollow outwards to the rim, and round that back to the head.
        part(EAR, 60, 90, [&](int j, int i) {
            const float a = angle(i, 90) + PI / 2, c = std::cos(a), s = std::sin(a), t = float(j) / 59;      // a: 0 to the front, a quarter turn: up
            const float wide = c > 0 ? 1.55f : 2.15f, high = s > 0 ? 3.35f : 3.25f, lobe = 1 - 0.30f * std::max(0.f, -s) * std::max(0.f, -c) - 0.12f * std::max(0.f, -s);
            const bool back = j >= 44;
            const float q = back ? 1 - 0.42f * (t - 44 / 59.f) * 59 / 15 : t * 59 / 44;
            float lift = back ? 1.25f * (1 - std::pow((t - 44 / 59.f) * 59 / 15, 1.5f)) - 0.3f : 0.15f + 1.05f * ease(q, 0.34f, 0.60f) - 0.42f * bump(q - 0.78f, 0.07f) * ease(s, -0.75f, -0.2f) + 0.32f * bump(q - 0.93f, 0.06f);
            if (!back) lift -= 0.5f * ease(q, 0.3f, 0.05f);
            if (c > 0.2f) lift *= 1 - 0.75f * ease(c, 0.2f, 0.9f) * ease(q, 0.25f, 0.7f);             // (in front it joins the cheek)
            const float z = -2.1f + wide * lobe * q * c - 0.14f * high * q * s, y = 11.7f + high * q * s;
            float on = PI / 2;               // where the head's side is there
            V3 h = onSkull(y, 0);
            for (int k = 0; k < 90; k++) { const V3 g = onSkull(y, -0.9f + 0.02f * float(k)); if (g.z > z) break; h = g, on = -0.9f + 0.02f * float(k); }
            (void)on;
            return head + V3{float(side) * (h.x - 0.25f + lift * (0.75f + 0.55f * ease(c, 0.3f, -1))), y, z};
        }, [&](V3, int) { return one(HEAD); }, 44);
    }
    // ---- arms and legs; side: 1 his right ones, -1 his left ones
    for (int side : {1, -1}) {
        const float X = float(side);
        const int arm = side > 0 ? R_ARM : L_ARM, fore = arm + 1, hand = arm + 2, thigh = side > 0 ? R_THIGH : L_THIGH, shin = thigh + 1, foot = thigh + 2;
        const V3 shoulder = resting(arm), elbow = resting(fore), wrist = resting(hand), hip = resting(thigh), knee = resting(shin), ankle = resting(foot);
        {
            const Line line = {{7.5f, -1.5f, -0.4f, 0.4f, 0.4f}, {6.6f, -1.2f, -0.4f, 4, 4.6f}, {4, -0.4f, -0.4f, 6.6f, 7.4f}, {-1, 0.4f, -0.5f, 7.9f, 8.9f}, {-8, 0.8f, -0.4f, 8.9f, 9.9f}, {-15, 0.9f, 0.3f, 10.1f, 11.1f}, {-22, 0.9f, 1, 11.3f, 12.2f}, {-27, 1, 1.2f, 11.4f, 11.9f}, {-30.5f, 1.2f, 1.2f, 9.6f, 9.9f}, {-32.6f, 1.6f, 1, 6.4f, 6.8f}, {-33, 1.8f, 1, 4.8f, 5.2f}};
            part(SLEEVE, 110, 130, [&](int j, int i) {
                const float y = at(float(j) / 109, 7.5f, -33), a = angle(i, 130);
                const auto v = along(line, y);
                // Folds: down from the shoulder, across where it hangs over, and gathered at its end.
                const float f = 0.38f * std::sin(y * 0.75f + 2.2f * std::sin(a + 0.6f) + 1.1f * std::sin(a * 2)) * ease(y, 1, -9) * ease(y, -31, -25) + 0.30f * std::sin(a * 5 + y * 0.12f) * ease(y, 4, -4) * ease(y, -26, -14)
                              + 0.42f * std::sin(a * 17 + 0.8f * std::sin(y * 0.5f)) * ease(y, -23, -30) * ease(y, -33.2f, -31.8f) + 0.3f * std::sin(y * 1.55f + 1.6f * std::sin(a * 2 + 1)) * bump(y + 20, 5);
                const Two q = round_(a, std::max(0.1f, v[2] + f), std::max(0.1f, v[3] + f), 2.1f);
                return shoulder + V3{X * v[0] + q.x, y, v[1] + q.z};
            }, [&](V3 p, int) { return two(arm, fore, 0.35f * ease(p.y - elbow.y, 5, -6)); });
        }
        part(BRACER, 60, 64, [&](int j, int i) {
            const float y = at(float(j) / 59, 3, -16.9f), a = angle(i, 64), t = (3 - y) / 20;
            const float cuff = 0.35f * ease(y, -15.3f, -15.7f) + 0.3f * bump(y + 1, 0.8f), band = 0.12f * std::sin(y * 2.3f) + cuff - 1.6f * ease(y, -16.5f, -17);
            const Two q = round_(a, at(t, 5.3f, 3.5f) + band, at(t, 5.8f, 4.1f) + band, 2.1f);
            return elbow + V3{q.x, y, q.z};
        }, [&](V3 p, int) { return two(fore, hand, 0.4f * ease(p.y - wrist.y, 2.5f, -0.5f)); });
        {   // his hand: its palm towards him, the thumb ahead
            const Line line = {{3.5f, 0, 0, 2.6f, 3.1f}, {0, 0, 0.1f, 2.5f, 3.1f}, {-3, 0, 0.3f, 2.4f, 3.9f}, {-6, -0.1f, 0.2f, 2.2f, 4.5f}, {-9, -0.2f, 0, 1.8f, 4.3f}, {-10.8f, -0.3f, 0, 1.2f, 3.7f}, {-11.4f, -0.3f, 0, 0.2f, 1.5f}};
            part(SKIN, 40, 56, [&](int j, int i) {
                const float y = at(float(j) / 39, 3.5f, -11.4f), a = angle(i, 56);
                const auto v = along(line, y);
                const Two q = round_(a, v[2], v[3], 2.3f);
                const float back = X * std::cos(a) > 0.3f ? 0.16f * std::pow(std::max(0.f, std::cos(q.z * 2.9f)), 4.f) * ease(y, -3, -8) : 0;    // (the bones of its back)
                return wrist + V3{X * (v[0]) + q.x + X * back, y, v[1] + q.z};
            }, [&](V3 p, int) { return two(hand, fore, 0.5f * ease(p.y - wrist.y, -1, 2.5f)); });
            struct Finger { V3 from, way; float length, thick, curl; };
            const Finger fingers[] = {{{-0.2f, -9.6f, 3.0f}, {-0.05f, -1, 0.10f}, 7.6f, 1.16f, 0.42f}, {{-0.2f, -10, 1.0f}, {-0.05f, -1, 0.02f}, 8.5f, 1.22f, 0.50f}, {{-0.2f, -9.9f, -1.0f}, {-0.05f, -1, -0.05f}, 7.9f, 1.16f, 0.58f}, {{-0.2f, -9.2f, -2.9f}, {-0.05f, -1, -0.14f}, 6.2f, 1.0f, 0.66f}, {{-0.5f, -2.6f, 2.9f}, {-0.25f, -0.82f, 0.62f}, 8.0f, 1.38f, 0.15f}};
            for (const Finger& f : fingers) {
                const V3 on = unit(f.way);
                constexpr int N = 26;
                std::vector<V3> mid{f.from}, dir{on};
                for (int k = 1; k < N; k++) {      // bent at its joints, towards the palm
                    const float t = float(k) / (N - 1), bend = f.curl * (0.35f * ease(t, 0.05f, 0.2f) + 0.9f * ease(t, 0.35f, 0.5f) + 0.55f * ease(t, 0.65f, 0.78f));
                    dir.push_back(unit(V3{on.x * std::cos(bend) + on.y * std::sin(bend), on.y * std::cos(bend), on.z}));
                    mid.push_back(mid.back() + dir.back() * (f.length / (N - 1)));
                }
                part(SKIN, N, 20, [&](int j, int i) {
                    const float t = float(j) / (N - 1), a = angle(i, 20), end = std::sqrt(std::max(0.f, 1 - std::pow(std::clamp((t - 0.84f) / 0.16f, 0.f, 1.f), 2.f)));
                    const float r = f.thick * (1 - 0.24f * t) * (1 + 0.06f * bump(t - 0.42f, 0.05f) + 0.05f * bump(t - 0.72f, 0.04f)) * end;
                    const V3 z = unit(cross(dir[size_t(j)], {1, 0, 0})), x = unit(cross(z, dir[size_t(j)]));
                    const V3 p = mid[size_t(j)] + (x * std::cos(a) + z * std::sin(a)) * r;
                    return wrist + V3{X * p.x, p.y, p.z};
                }, [&](V3, int) { return one(hand); });
            }
        }
        {
            const Line line = {{7, -2.5f, 0, 9.5f, 12.2f}, {1, -1, 0.1f, 11.6f, 13.5f}, {-7, -0.4f, 0.5f, 11.8f, 13.6f}, {-15, 0, 0.9f, 11.7f, 13.7f}, {-23, 0.3f, 0.9f, 12.3f, 14.1f}, {-30, 0.4f, 0.7f, 13.2f, 14.3f}, {-36, 0.5f, 0.2f, 13.3f, 13.6f}, {-40, 0.4f, -0.3f, 11.6f, 11.8f}, {-42.6f, 0.3f, -0.7f, 8.8f, 9.1f}, {-43.2f, 0.3f, -0.8f, 6.6f, 7}};
            part(BREECHES, 120, 140, [&](int j, int i) {
                const float y = at(float(j) / 119, 7, -43.2f), a = angle(i, 140);
                const auto v = along(line, y);
                const float f = 0.40f * std::sin(a * 15 + 0.7f * std::sin(y * 0.4f)) * ease(y, -33, -40) * ease(y, -43.4f, -42) + 0.45f * std::sin(a * 4 + y * 0.10f + X) * ease(y, -6, -18) * ease(y, -41, -33) + 0.34f * std::sin(y * 0.62f + 1.9f * std::sin(a + X)) * ease(y, -4, -14) * ease(y, -41, -35);
                const Two q = round_(a, v[2] + f, v[3] + f, 2.15f);
                return hip + V3{X * v[0] + q.x, y, v[1] + q.z};
            }, [&](V3 p, int) {
                const float y = p.y - hip.y, up = ease(y, -13, 7) * (0.55f + 0.45f * ease(X * (p.x - hip.x), 2, -9)), down = 0.72f * ease(y, -29, -43);
                Hold h;
                h.bone[0] = uint8_t(thigh), h.bone[1] = PELVIS, h.bone[2] = uint8_t(shin), h.much[0] = 1 - up - down, h.much[1] = up, h.much[2] = down;
                return h;
            });
        }
        {   // his boot: down the shin, round the heel, and ahead to the toes
            constexpr int A = 70, B = 30, C = 46;
            const Line leg = {{0, 0, -0.6f, 7.4f, 7.6f}, {-7, 0, -0.9f, 6.9f, 7.5f}, {-14, 0, -0.9f, 6.5f, 7.1f}, {-22, 0.2f, -0.2f, 5.6f, 6.1f}, {-29, 0.2f, 0.6f, 4.8f, 5.3f}, {-34, 0.1f, 1.2f, 4.5f, 5.3f}, {-37.5f, 0, 1.6f, 4.5f, 5.9f}};
            const Line sole = {{5.2f, 0, 1.4f, 4.5f, 0}, {9, 0.1f, -1.4f, 4.8f, 0}, {13, 0.2f, -3.3f, 5, 0}, {17, 0.2f, -4.7f, 4.5f, 0}, {20, 0.1f, -5.5f, 3.3f, 0}, {21.8f, 0, -6.1f, 1.8f, 0}, {22.6f, 0, -7, 0.2f, 0}};      // ahead; its middle, the height of its top, its width
            const float bottom = -8.2f;
            part(BOOT, A + B + C, 90, [&](int j, int i) {
                const float a = angle(i, 90);
                if (j < A) {
                    const float y = at(float(j) / (A - 1), 0, -37.5f);
                    const auto v = along(leg, y);
                    const float band = 0.20f * std::pow(std::fabs(std::sin(y * 0.62f + 0.25f * std::sin(a * 2))), 0.6f) - 0.1f;
                    const Two q = round_(a, v[2] + band, v[3] + band, 2.1f);
                    return knee + V3{X * v[0] + q.x, y, v[1] + q.z};
                }
                const auto top = along(sole, 5.2f);
                V3 in, out;                     // on the instep, and under it
                float wide;
                if (j < A + B) {
                    const float t = float(j - A + 1) / B, w = t * PI / 2, k = std::pow(std::pow(std::cos(w), 3.f) + std::pow(std::sin(w), 3.f), -1 / 3.f);
                    in = mix(V3{0, 1.4f, 4.9f}, V3{0, top[1], 5.2f}, t);
                    out = {0, 1.4f - (1.4f - bottom) * std::min(1.f, std::sin(w) * k), -6.9f + 12.1f * (1 - std::min(1.f, std::cos(w) * k))};
                    wide = 4.5f + 0.2f * std::sin(w);
                } else {
                    const float z = at(float(j - A - B + 1) / C, 5.2f, 22.6f);
                    const auto v = along(sole, z);
                    in = {X * v[0], v[1], z}, out = {X * v[0], bottom + 0.9f * ease(z, 15, 22.6f) + 0.25f * bump(z - 7, 2), z}, wide = v[2];
                }
                const V3 mid = (in + out) * 0.5f, half = (in - out) * 0.5f;
                const Two q = round_(a, wide, 1, 2.5f);
                return ankle + mid + half * q.z + V3{q.x, 0, 0};
            }, [&](V3 p, int j) { return two(shin, foot, j >= A + B ? 1 : ease(float(j), A - 12, A + B * 0.6f) * (1 - 0 * p.x)); });
        }
    }
    // ---- his sword, on his back: the hilt over his left shoulder
    {
        const V3 a = chest + V3{-16.9f, 35, -21.6f}, b = chest + V3{31.4f, -22.4f, -21.2f}, on = unit(b - a), flat = unit(cross(on, {0, 0, 1}));
        const float all = length(b - a);
        part(SHEATH, 100, 48, [&](int j, int i) {
            const float t = float(j) / 99, s = t * all, k = angle(i, 48), end = ease(s, all + 0.1f, all - 5.5f), wide = (3.3f + 1.1f * t + 0.35f * ease(s, 1.6f, 1.2f) + 0.35f * bump(s - all * 0.3f, 0.9f)) * std::pow(end, 0.8f);
            const Two q = round_(k, std::max(0.05f, wide), 1.25f * std::max(0.05f, std::pow(end, 0.4f)), 2.5f);
            return a + on * (s + (t > 0.9f ? (q.x / 5) * 2.5f * (1 - end) : 0)) + flat * (q.x + 1.6f * (t - 0.5f) * (t - 0.5f) * 4 - 0.8f) + V3{0, 0, q.z};
        }, [&](V3, int) { return one(TORSO); });
        const V3 up = unit(V3{-18.2f, 20.5f, 0.6f}), side = unit(cross(up, {0, 0, 1}));
        part(GUARD, 14, 60, [&](int j, int i) {
            const float t = float(j) / 13, r = j == 0 || j == 13 ? 0.02f : std::pow(std::max(0.f, 1 - std::pow(std::fabs(2 * t - 1), 5.f)), 0.3f), k = angle(i, 60);
            return a + up * (at(t, 0, 1.3f)) + (side * (std::cos(k) * 5.6f) + V3{0, 0, std::sin(k) * 3.8f}) * r;
        }, [&](V3, int) { return one(TORSO); });
        auto grip = [&](float s) { return a + up * s + side * (-1.5f * std::pow(s / 27, 2.f)); };
        part(GRIP, 60, 24, [&](int j, int i) {
            const float s = at(float(j) / 59, 1, 24), k = angle(i, 24), r = 1.28f + 0.11f * std::sin(s * 2.6f + k) + 0.07f * std::sin(s * 2.6f - k * 1);
            return grip(s) + side * (std::cos(k) * r) + V3{0, 0, std::sin(k) * r * 0.85f};
        }, [&](V3, int) { return one(TORSO); });
        part(POMMEL, 16, 32, [&](int j, int i) {
            const float t = float(j) / 15, s = at(t, 23.4f, 28.2f), k = angle(i, 32), r = j == 0 || j == 15 ? 0.02f : std::pow(std::max(0.f, 1 - std::pow(std::fabs(2 * t - 1), 6.f)), 0.3f);
            const Two q = round_(k, 2.1f, 1.7f, 4);
            return grip(s) + (side * q.x + V3{0, 0, q.z}) * r;
        }, [&](V3, int) { return one(TORSO); });
    }
    spread_();
}

// Each part's place in the texture: around it from left to right.
namespace { constexpr int SIZE = 2048, BORDER = 6; }
void Swordsman::spread_() {
    places.resize(rest_.size());
    std::vector<size_t> order(parts_.size());
    std::vector<std::vector<float>> downs(parts_.size());
    for (size_t n = 0; n < parts_.size(); n++) {
        Part& p = parts_[n];
        const int row = p.around + 1;
        std::vector<float> down(size_t(p.along), 0.f);
        float round = 0;
        for (int j = 0; j < p.along; j++) {
            float all = 0, on = 0;
            for (int i = 0; i < p.around; i++) {
                all += length(rest_[size_t(p.first + j * row + i + 1)].p - rest_[size_t(p.first + j * row + i)].p);
                if (j) on += length(rest_[size_t(p.first + j * row + i)].p - rest_[size_t(p.first + (j - 1) * row + i)].p);
            }
            round = std::max(round, all);
            if (j) down[size_t(j)] = down[size_t(j - 1)] + std::max(0.05f, on / float(p.around));
        }
        p.w = int(round * FINE[p.look]) + 2, p.h = int(down.back() * FINE[p.look]) + 2;
        order[n] = n, downs[n] = std::move(down);
    }
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return parts_[a].h > parts_[b].h; });
    int left = 0, top = 0, high = 0;
    for (size_t n : order) {
        Part& p = parts_[n];
        if (left + p.w + 2 * BORDER > SIZE) left = 0, top += high, high = 0;
        p.x = left + BORDER, p.y = top + BORDER;
        left += p.w + 2 * BORDER, high = std::max(high, p.h + 2 * BORDER);
        if (top + high > SIZE) throw std::runtime_error("the swordsman's skin is too large");
        for (int j = 0; j < p.along; j++)
            for (int i = 0; i <= p.around; i++)
                places[size_t(p.first + j * (p.around + 1) + i)] = {(float(p.x) + 0.5f + float(i) / float(p.around) * float(p.w - 1)) / SIZE, (float(p.y) + 0.5f + downs[n][size_t(j)] / downs[n].back() * float(p.h - 1)) / SIZE};
    }
}

namespace {
struct Skinner {
    Bones b;
    V3 rest[BONES];
    explicit Skinner(const Swordsman::Stance& s) : b(set(s)) { for (int i = 0; i < BONES; i++) rest[i] = resting(i); }
    Farmer::Point operator()(const Farmer::Point& r, const Swordsman::Hold& h) const {
        Farmer::Point q{};
        for (int k = 0; k < 3; k++)
            if (h.much[k] > 0) q.p = q.p + (b.turn[h.bone[k]] * (r.p - rest[h.bone[k]]) + b.at[h.bone[k]]) * h.much[k], q.n = q.n + b.turn[h.bone[k]] * r.n * h.much[k];
        q.n = unit(q.n);
        return q;
    }
};
}  // namespace

std::vector<Swordsman::Point> Swordsman::pose(const Stance& s) const {
    const Skinner k(s);
    std::vector<Point> o(rest_.size());
    spread(4, [&](size_t n) { for (size_t i = o.size() * n / 4; i < o.size() * (n + 1) / 4; i++) o[i] = k(rest_[i], holds_[i]); });
    if (s.brow != 0)
        for (const auto& [i, much] : brows_) {
            const float x = (rest_[i].p.x - resting(HEAD).x) / 6;
            Point r = rest_[i];
            r.p.y += s.brow * much * (s.brow > 0 ? 0.75f + 0.35f * std::min(1.f, x * x) : 1.1f - 0.5f * std::min(1.f, x * x));
            o[i] = k(r, holds_[i]);
        }
    if (s.lids > 0)
        for (const Lid& l : lids_) {
            Point q = rest_[l.point];
            q.p = q.p + l.way * ease(s.lids * 1.35f - l.low, 0, 0.35f);
            o[l.point] = k(q, holds_[l.point]);
        }
    if (s.jaw > 0) {            // about a line through its joints, before his ears
        const V3 joint = resting(HEAD) + V3{0, 10.5f, -0.5f};
        for (const auto& [i, much] : jaw_) {
            const float a = s.jaw * much, c = std::cos(a), z = std::sin(a);
            const Point& r = rest_[i];
            const V3 d = r.p - joint;
            o[i] = k({joint + V3{d.x, d.y * c - d.z * z, d.z * c + d.y * z}, {r.n.x, r.n.y * c - r.n.z * z, r.n.z * c + r.n.y * z}}, holds_[i]);
        }
    }
    return o;
}

// ---------------------------------------------------------------- the pictures, and his paint

struct Pictures { std::vector<Sheet> walk; int large = 0; };

namespace {
constexpr const char* WALKS = "MO\\ROGU0001";
enum { NECK_PART = 4 };                     // which of his parts his neck is
// Cloth, leather and hair up close: the pictures are far too small for that.
float cloth(float x, float y) { return 0.94f + 0.05f * std::sin(x * 2.1f) * std::sin(y * 2.1f) + 0.09f * (noise(x * 0.23f, y * 0.23f) - 0.5f) + 0.08f * (noise(x * 0.9f, y * 0.9f) - 0.5f); }
float leather(float x, float y) { return 0.90f + 0.24f * (noise(x * 0.35f, y * 0.35f) - 0.5f) + 0.18f * (noise(x * 0.11f + 9, y * 0.11f) - 0.5f) + 0.10f * (noise(x * 1.1f, y * 1.1f) - 0.5f); }
}  // namespace

void Swordsman::paint(const Pictures& film) {
    struct Spot { uint32_t a, row; float u, v; };
    std::vector<Spot> spots(size_t(SIZE) * SIZE, Spot{0, 0, 0, 0});
    std::vector<uint8_t> whose(spots.size());
    for (size_t n = 0; n < parts_.size(); n++) {
        const Part& p = parts_[n];
        const int row = p.around + 1;
        for (int y = 0, j = 0; y < p.h; y++) {
            const float at = (float(p.y + y) + 0.5f) / SIZE;
            while (j + 2 < p.along && places[size_t(p.first + (j + 1) * row)].v <= at) j++;
            const float a = places[size_t(p.first + j * row)].v, b = places[size_t(p.first + (j + 1) * row)].v;
            for (int x = 0; x < p.w; x++) {
                const float u = float(x) / float(p.w - 1) * float(p.around);
                const int i = std::min(int(u), p.around - 1);
                spots[size_t(p.y + y) * SIZE + size_t(p.x + x)] = {uint32_t(p.first + j * row + i), uint32_t(row), u - float(i), std::clamp((at - a) / (b - a), 0.f, 1.f)};
                whose[size_t(p.y + y) * SIZE + size_t(p.x + x)] = uint8_t(n);
            }
        }
    }
    auto photo = [](int look) { return look == VEST || look == BELT || look == SLEEVE || look == BREECHES || look == BOOT; };
    std::vector<uint32_t> used;
    for (size_t i = 0; i < spots.size(); i++) if (spots[i].row && photo(parts_[whose[i]].look)) used.push_back(uint32_t(i));
    struct Sum { float r = 0, g = 0, b = 0, w = 0; };
    std::vector<Sum> total(used.size()), before;
    for (int pass = 0; pass < 3; pass++) {       // each time nearer to what most of them have there
        before = total;
        std::fill(total.begin(), total.end(), Sum{});
        std::mutex one;
        spread(FRAMES, [&](size_t f) {
            std::vector<Sum> own(used.size());
            const std::vector<Point> p = pose(walking(float(f) / FRAMES));
            std::vector<Seen> seen(p.size());
            std::vector<float> looks(p.size()), deep;
            for (int d = 0; d < SIDES; d++) {
                const Sheet& s = film.walk[size_t(d * FRAMES) + f];
                if (!s.w) continue;
                const Eye eye(d);
                for (size_t i = 0; i < p.size(); i++) seen[i] = eye.see(p[i].p), looks[i] = dot(p[i].n, unit(eye.at() - p[i].p));
                deep.assign(640 * 400, 1e9f);
                lay(seen, tri, 0, tri.size(), 2, 640, 400, [&](size_t i, float z, float, float, float) { deep[i] = std::min(deep[i], z); });
                for (size_t k = 0; k < used.size(); k++) {
                    const Spot& o = spots[used[k]];
                    const uint32_t q[4] = {o.a, o.a + 1, o.a + o.row, o.a + o.row + 1};
                    const float w[4] = {(1 - o.u) * (1 - o.v), o.u * (1 - o.v), (1 - o.u) * o.v, o.u * o.v};
                    float l = 0, x = 0, y = 0, z = 0;
                    for (int i = 0; i < 4; i++) l += w[i] * looks[q[i]], x += w[i] * seen[q[i]].x, y += w[i] * seen[q[i]].y, z += w[i] * seen[q[i]].z;
                    if (l < 0.25f) continue;
                    const int dx = int(x * 2), dy = int(y * 2);
                    if (dx < 3 || dy < 3 || dx >= 637 || dy >= 397) continue;
                    const size_t at = size_t(dy) * 640 + size_t(dx);
                    // (nor just beside what stands before it)
                    if (z > std::min({deep[at], deep[at - 2], deep[at + 2], deep[at - 1280], deep[at + 1280]}) + 2.2f) continue;
                    V3 c;
                    if (s.at(x, y, c) < 0.97f) continue;
                    float much = l * l * l;
                    if (pass) {
                        const Sum& b = before[k];
                        if (b.w <= 0) continue;
                        const V3 e = c - V3{b.r, b.g, b.b} * (1 / b.w);
                        const float wide = pass == 1 ? 60.f : 32.f;
                        much *= std::exp(-dot(e, e) / (2 * wide * wide)) * l * l + 1e-5f;
                    }
                    own[k].r += c.x * much, own[k].g += c.y * much, own[k].b += c.z * much, own[k].w += much;
                }
            }
            std::lock_guard<std::mutex> hold(one);
            for (size_t k = 0; k < own.size(); k++) total[k].r += own[k].r, total[k].g += own[k].g, total[k].b += own[k].b, total[k].w += own[k].w;
        });
    }
    std::vector<V3> skin(size_t(SIZE) * SIZE);
    std::vector<uint8_t> sure(skin.size());
    for (size_t k = 0; k < used.size(); k++) if (total[k].w > 1e-4f) skin[used[k]] = V3{total[k].r, total[k].g, total[k].b} * (1 / total[k].w), sure[used[k]] = 1;
    // What no picture shows: from round about, softly.
    for (const Part& p : parts_) {
        if (!photo(p.look)) continue;
        std::vector<V3> c(size_t(p.w) * size_t(p.h));
        std::vector<uint8_t> is(c.size());
        auto k = [&](int x, int y) { return size_t(p.y + y) * SIZE + size_t(p.x + x); };
        for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) if (sure[k(x, y)]) c[size_t(y * p.w + x)] = skin[k(x, y)], is[size_t(y * p.w + x)] = 1;
        for (bool more = true; more;) {
            more = false;
            std::vector<uint8_t> now = is;
            for (int y = 0; y < p.h; y++)
                for (int x = 0; x < p.w; x++) {
                    if (is[size_t(y * p.w + x)]) continue;
                    V3 sum;
                    float n = 0;
                    for (int j = std::max(0, y - 1); j <= std::min(p.h - 1, y + 1); j++) for (int i = x - 1; i <= x + 1; i++) if (const size_t q = size_t(j * p.w + (i + p.w) % p.w); is[q]) sum = sum + c[q], n++;
                    if (n > 0) c[size_t(y * p.w + x)] = sum * (1 / n), now[size_t(y * p.w + x)] = 1, more = true;
                }
            is.swap(now);
        }
        for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) skin[k(x, y)] = c[size_t(y * p.w + x)];
    }

    // (the game's picture of his face close to is flat, and from the front only: round a head it would be drawn out. And its skin is greenish)
    constexpr V3 flesh{216, 172, 138};
    const V3 joint = resting(HEAD);
    atlas.size = SIZE, atlas.px.assign(size_t(SIZE) * SIZE, 0xFF000000u);
    auto byte = [](float v) { return uint32_t(std::clamp(v + 0.5f, 0.f, 255.f)); };
    spread(parts_.size(), [&](size_t n) {
        const Part& p = parts_[n];
        std::vector<V3> c(size_t(p.w) * size_t(p.h));
        for (int y = 0; y < p.h; y++)
            for (int x = 0; x < p.w; x++) {
                const size_t k = size_t(p.y + y) * SIZE + size_t(p.x + x);
                const Spot& s = spots[k];
                const uint32_t q[4] = {s.a, s.a + 1, s.a + s.row, s.a + s.row + 1};
                const float w[4] = {(1 - s.u) * (1 - s.v), s.u * (1 - s.v), (1 - s.u) * s.v, s.u * s.v};
                V3 at, n_;
                for (int i = 0; i < 4; i++) at = at + rest_[q[i]].p * w[i], n_ = n_ + rest_[q[i]].n * w[i];
                const float X = float(x), Y = float(y), round = X / float(p.w), on = Y / float(p.h);
                V3 o = skin[k];
                const float light = std::max(175.f, (o.x + o.y + o.z) / 3);
                switch (p.look) {
                case VEST: {        // gold and black, woven; its edges sharper than the pictures can have them
                    const float gold = ease(o.x - o.z, 52, 84), shirt = ease(o.z, 118, 150) * ease(o.x - o.z, 50, 30) * std::max(ease(std::fabs(at.x), 11, 9.5f), ease(n_.z, 0, -0.3f));
                    const V3 yellow = mix(V3{214, 152, 46}, o * 1.15f, 0.45f), black = mix(V3{40, 42, 34}, o, 0.5f), white = mix(V3{226, 226, 222}, o, 0.4f);
                    if (at.y < resting(TORSO).y - 1 || n == 1) {      // what hangs under the belt swings about in the pictures: its stripes go on
                        const float a = std::atan2(at.x, at.z), w = a * 20 + (at.x > 0 ? 0.7f : -0.7f) * (at.y - 84) + 1.2f * noise(a * 4, at.y * 0.1f);
                        o = mix(V3{40, 42, 34}, V3{206, 142, 42}, ease(std::sin(w * 2 * PI / 7.5f), 0.02f, 0.30f)) * cloth(X, Y);
                        break;
                    }
                    const float above = ease(at.y - resting(TORSO).y - 4 * ease(n_.z, 0.1f, 0.5f), 38.2f, 39.6f);      // (under the collar)
                    o = mix(mix(mix(black, yellow, gold), white, shirt), mix(V3{40, 42, 34}, V3{222, 221, 217}, ease(std::hypot(at.x, at.z), 14, 12)), above) * cloth(X, Y);
                    break;
                }
                case BELT: o = o * (1.08f * leather(X, Y)); break;
                case SLEEVE: o = mix(V3{228, 227, 222}, V3{light, light, light} * 1.05f, 0.45f) * (0.5f + 0.5f * cloth(X, Y)); break;
                case BREECHES: o = o * (1.05f * cloth(X, Y)) * (0.94f + 0.16f * noise(X * 0.05f, Y * 0.02f)); break;
                case BOOT: o = o * leather(X, Y) * 1.08f; break;
                case BRACER: {      // black leather, laced along its inner side
                    const float lace = bump(std::fabs(std::remainder(round - 0.5f, 1.f)) * float(p.w) - 9 * std::fabs(std::remainder(Y / 15, 2.f)), 1.3f);
                    o = mix(V3{44, 46, 50} * leather(X, Y), V3{112, 110, 104}, 0.75f * lace);
                    break;
                }
                case HAIR: {        // combed back
                    const V3 d = at - joint;
                    const float strand = noise(std::atan2(d.x, d.y - 15) * 60 + 0.05f * d.z, d.z * 0.16f) * 0.6f + noise(std::atan2(d.x, d.y - 15) * 150, d.z * 0.25f + 7) * 0.4f;
                    o = V3{22, 22, 26} + V3{44, 45, 50} * (strand * strand * (0.45f + 0.9f * bump(d.y - 21, 4)));
                    break;
                }
                case COLLAR: o = V3{230, 229, 226} * (0.55f + 0.45f * cloth(X, Y)) * (on > 0.5f ? 0.93f : 1.f); break;
                case SHEATH: {
                    const float ring = std::max(ease(on, 0.035f, 0.028f), bump(on - 0.3f, 0.012f)), pattern = ease(noise(X * 0.16f, Y * 0.13f), 0.60f, 0.72f) * ease(on, 0.05f, 0.1f) * ease(on, 0.8f, 0.6f);
                    o = mix(mix(V3{30, 31, 30} * leather(X, Y), V3{84, 82, 84}, 0.35f * pattern), V3{178, 142, 84}, ring);
                    break;
                }
                case GUARD: case POMMEL: o = V3{206, 168, 102} * (0.86f + 0.28f * noise(X * 0.2f, Y * 0.2f)); break;
                case GRIP: o = V3{50, 48, 46} * (0.75f + 0.5f * std::fabs(std::sin(Y * 0.19f + round * PI * 2)) * std::fabs(std::sin(Y * 0.19f - round * PI * 2))); break;
                default: o = flesh * (0.965f + 0.05f * noise(X * 0.5f, Y * 0.5f) + 0.03f * noise(X * 0.07f, Y * 0.07f)); break;
                }
                if (p.look == FACE_) {
                    const V3 d = at - joint;
                    const float side = std::fabs(d.x), front = ease(n_.z, -0.1f, 0.2f) * ease(d.z, 3, 6), fine = noise(d.x * 9, d.y * 9 + d.z * 3);
                    auto tint = [&](V3 c, float much) { o = mix(o, c, std::clamp(much, 0.f, 1.f) * front); };
                    tint({204, 138, 112}, 0.34f * bump(side - 5.2f, 1.9f) * bump(d.y - 10, 1.7f) + 0.30f * bump(side, 1.5f) * bump(d.y - 9.2f, 1.1f));     // where the blood shines through
                    tint({172, 136, 118}, (0.32f + 0.14f * fine) * ease(d.y, 7.9f, 5.5f) * (1 - bump(d.y - LIPS, 1) * ease(side, 3.2f, 2.4f)));           // shaven
                    const float out = side - EYE, up = d.y - EYES, w = between(out, up), lidded = ease(std::hypot(out, up * 1.25f), 3, 2);
                    tint({158, 106, 84}, 0.42f * bump(up - 1.12f - 0.10f * out + 0.10f * out * out, 0.17f) * ease(std::fabs(out), 2.3f, 1.3f));                  // the lid's fold
                    tint({170, 120, 98}, 0.28f * lidded * ease(up, 1.2f, 0.2f) + 0.20f * bump(up + 1.25f - 0.08f * out * out, 0.25f) * ease(std::fabs(out), 2.1f, 1));
                    tint({166, 112, 92}, 0.35f * bump(side - 1.75f, 0.35f) * bump(up, 0.8f));
                    tint({34, 22, 18}, 0.88f * lidded * ease(w, -0.30f - 0.10f * std::max(0.f, out), -0.06f) * ease(w, 0.55f, 0.25f) * (up - 0.10f * out > 0 ? 1.f : 0.38f) * ease(out, -2.0f, -1.1f));                 // lashes
                    // His brows: hairs, close together, up and outwards.
                    const float b = (side - 1.55f) / 5.0f, line = 15.55f + 1.75f * ease(b, 0, 0.72f) - 0.55f * ease(b, 0.66f, 1), thick = 0.60f * ease(b, -0.06f, 0.10f) * (1 - 0.72f * ease(b, 0.45f, 1));
                    const float hair = 0.84f + 0.16f * ease(noise(side * 3.6f - d.y * 2.2f, d.y * 1.1f), 0.25f, 0.6f);
                    if (b > -0.1f && b < 1.05f) tint({30, 22, 20}, 0.93f * hair * ease(std::fabs(d.y - line), thick + 0.12f, thick * 0.55f) * ease(b, -0.08f, 0.05f) * ease(b, 1.04f, 0.9f));
                    // Lips.
                    const float l = lipsAt(side), full = ease(side, MOUTH, MOUTH * 0.55f), bow = 1 - 0.22f * bump(side, 0.35f), over = d.y - l;
                    const float red = over > 0 ? ease(over, 0.70f * full * bow + 0.10f, 0.70f * full * bow - 0.10f) : ease(-over, 1.05f * full + 0.10f, 1.05f * full - 0.14f);
                    tint(over > 0 ? V3{164, 104, 88} : V3{182, 120, 102}, 0.78f * red * ease(side, MOUTH + 0.05f, MOUTH - 0.25f));
                    tint({84, 42, 36}, 0.80f * bump(over, 0.085f) * ease(side, MOUTH + 0.15f, MOUTH - 0.2f));
                    tint({70, 38, 30}, 0.85f * bump(side - 0.78f, 0.27f) * bump(d.y - 8.42f, 0.17f));                                                       // nostrils
                    tint({156, 106, 86}, 0.30f * bump(side - 2.3f, 0.28f) * bump(d.y - 9.0f, 0.7f) + 0.22f * bump(d.y - 7.9f, 0.3f) * ease(side, 2, 1));
                    o = o * (1 - 0.25f * ease(d.y, 3, 1.6f)) * (0.985f + 0.03f * fine);
                }
                if (p.look == EAR) {
                    const float q = on * 60 / 44;
                    o = mix(o, V3{196, 130, 106}, 0.35f) * (1 - 0.48f * ease(q, 0.50f, 0.20f) - 0.20f * bump(q - 0.78f, 0.06f));
                }
                if (p.look == EYEBALL) {
                    const V3 eye = eyeMiddle(), d = at - joint;
                    const float x = d.x - std::copysign(eye.x, d.x), y = d.y - eye.y, e = std::hypot(x, y), ring = std::atan2(y, x);
                    const V3 iris = mix(V3{92, 58, 34}, V3{48, 29, 19}, ease(e, 0.45f, 0.80f) * 0.8f + 0.25f * noise(ring * 9 + 30));
                    o = mix(V3{214, 205, 194}, V3{196, 160, 146}, 0.6f * ease(std::fabs(x), 1.1f, 1.8f));
                    o = mix(o, iris, ease(e, 0.86f, 0.76f)), o = mix(o, V3{9, 7, 7}, ease(e, 0.40f, 0.33f));
                    o = o * (1 - 0.42f * ease(y, 0.15f, 0.62f));       // (the upper lid's shadow)
                    o = mix(o, V3{250, 250, 250}, 0.85f * ease(std::hypot(x + 0.28f, y - 0.26f), 0.16f, 0.09f));
                }
                // Where little light comes.
                const V3 d = at - resting(TORSO);
                if (n == NECK_PART) o = o * (0.62f + 0.38f * ease(at.y - joint.y, -4, 5));
                if (p.look == VEST && at.y < resting(TORSO).y - 14) o = o * (0.8f + 0.2f * ease(on, 0.9f, 0.7f));
                if (p.look == COLLAR) o = o * (0.80f + 0.20f * ease(d.y, 38, 44));
                if (p.look == BOOT) o = o * (0.72f + 0.28f * ease(on, 0, 0.10f));
                if (p.look == BRACER) o = o * (0.6f + 0.4f * ease(on, 0.05f, 0.35f));
                c[size_t(y) * size_t(p.w) + size_t(x)] = o;
            }
        for (int y = -BORDER; y < p.h + BORDER; y++)
            for (int x = -BORDER; x < p.w + BORDER; x++) {
                const V3 o = c[size_t(std::clamp(y, 0, p.h - 1)) * size_t(p.w) + size_t(p.closed ? (x + p.w) % p.w : std::clamp(x, 0, p.w - 1))];
                atlas.px[size_t(p.y + y) * SIZE + size_t(p.x + x)] = 0xFF000000u | byte(o.z) << 16 | byte(o.y) << 8 | byte(o.x);
            }
    });
}

std::unique_ptr<Swordsman> Swordsman::make(const dl::Resources& res, const std::string& keep, bool again) {
    const auto walk = res.tryLoad(std::string(WALKS) + ".HNM");
    if (!walk) return nullptr;
    const dl::Hnm walks(*walk);
    if (walks.frameCount() < FRAMES * SIDES) return nullptr;
    bigview::Pack packs[2];
    packs[0].read(res.findBeside(bigview::kPeople2, false, {"."})), packs[1].read(res.findBeside(bigview::kPeople, false, {"."}));
    std::unique_ptr<Swordsman> f(new Swordsman);
    f->build(), f->findFace();
    Mark mark;
    mark.add(DL3D_SWORDSMAN, sizeof DL3D_SWORDSMAN);      // (CMakeLists.txt makes it from the sources)
    mark.add(walk->data(), walk->size());
    for (const bigview::Pack& p : packs)
        for (int i = 0; i < FRAMES * SIDES; i++) {
            const bigview::Place at = p.find(WALKS, size_t(i));
            mark.add(at.at), mark.add(at.size);
        }
    f->kept = !keep.empty() && !again && loadPainting(keep, mark.n, f->atlas, f->large);
    if (f->kept) return f;
    Pictures film;
    film.walk.resize(FRAMES * SIDES);
    std::atomic<int> large{0};
    spread(film.walk.size(), [&](size_t i) { int n = 0; film.walk[i] = readSheet(walks, i, WALKS, packs, n), large += n; });
    film.large = large;
    f->large = film.large;
    f->paint(film);
    if (!keep.empty() && !savePainting(keep, mark.n, f->atlas, f->large)) std::fprintf(stderr, "Can't write %s\n", keep.c_str());
    return f;
}

// ---------------------------------------------------------------- how he talks

void Swordsman::findFace() {
    const Part& p = *std::find_if(parts_.begin(), parts_.end(), [](const Part& q) { return q.look == FACE_; });
    const V3 joint = resting(HEAD);
    for (uint32_t i = uint32_t(p.first); i < uint32_t(p.first + p.along * (p.around + 1)); i++) {
        const V3 d = rest_[i].p - joint;
        const float x = std::fabs(d.x), line = lipsAt(x), soft = 0.14f + 2.4f * ease(x, MOUTH * 0.5f, MOUTH * 1.8f);
        const float much = ease(d.y, line + soft, line - soft) * ease(d.z, 1, 7) * (1 - 0.35f * ease(x, 4, 8));
        if (much > 0.002f) jaw_.push_back({i, much});
        const float up = ease(d.y, 15.1f, 15.9f) * ease(d.y, 21.3f, 18) * ease(d.z, 3, 8) * ease(x, 9.5f, 7);
        if (up > 0.002f) brows_.push_back({i, up});
    }
}

Farmer::Mouth Swordsman::mouth() const {
    constexpr int STEPS = 6;
    Farmer::Mouth out;
    if (atlas.px.empty()) return out;
    struct At { int x, y; float much; };
    std::vector<At> at;
    const Part& p = *std::find_if(parts_.begin(), parts_.end(), [](const Part& q) { return q.look == FACE_; });
    const size_t row = size_t(p.around) + 1;
    const V3 joint = resting(HEAD);
    int x0 = atlas.size, y0 = atlas.size, x1 = 0, y1 = 0;
    for (int y = 0, j = 0; y < p.h; y++) {
        const float v = (float(p.y + y) + 0.5f) / float(atlas.size);
        while (j + 2 < p.along && places[size_t(p.first) + size_t(j + 1) * row].v <= v) j++;
        const float a = places[size_t(p.first) + size_t(j) * row].v, b = places[size_t(p.first) + size_t(j + 1) * row].v, t = std::clamp((v - a) / (b - a), 0.f, 1.f);
        for (int x = 0; x < p.w; x++) {
            const float u = float(x) / float(p.w - 1) * float(p.around);
            const int i = std::min(int(u), p.around - 1);
            const size_t q = size_t(p.first) + size_t(j) * row + size_t(i);
            const V3 d = mix(mix(rest_[q].p, rest_[q + 1].p, u - float(i)), mix(rest_[q + row].p, rest_[q + row + 1].p, u - float(i)), t) - joint;
            const float side = std::fabs(d.x), off = std::fabs(d.y - lipsAt(side)), much = std::clamp((0.24f - off) / 0.12f, 0.f, 1.f) * std::clamp((MOUTH - side) / 1.1f, 0.f, 1.f);
            if (d.z < 3 || much <= 0) continue;
            at.push_back({p.x + x, p.y + y, much});
            x0 = std::min(x0, p.x + x), x1 = std::max(x1, p.x + x + 1), y0 = std::min(y0, p.y + y), y1 = std::max(y1, p.y + y + 1);
        }
    }
    if (at.empty()) return out;
    out.x = x0, out.y = y0, out.w = x1 - x0, out.h = y1 - y0;
    std::vector<uint32_t> own;
    for (int y = y0; y < y1; y++) own.insert(own.end(), atlas.px.begin() + y * atlas.size + x0, atlas.px.begin() + y * atlas.size + x1);
    out.px.assign(STEPS, own);
    for (int n = 1; n < STEPS; n++)
        for (const At& a : at) {
            uint32_t& to = out.px[size_t(n)][size_t(a.y - y0) * size_t(out.w) + size_t(a.x - x0)];
            const float k = a.much * float(n) / float(STEPS - 1);
            auto b = [&](int shift, float dark) { return uint32_t(float(to >> shift & 255) * (1 - k) + dark * k + 0.5f) << shift; };
            to = 0xFF000000u | b(0, 46) | b(8, 16) | b(16, 16);
        }
    return out;
}

// ---------------------------------------------------------------- his ways to stand, and what he does

Swordsman::Stance Swordsman::walking(float phase) {
    Stance s;
    for (int h = 0; h < int(std::size(WALK)); h++) {
        const float a = 2 * PI * phase * float((h + 1) / 2), k = !h ? 1 : h & 1 ? std::cos(a) : std::sin(a);
        for (int i = 0; i < BONES; i++) s.turn[i] = s.turn[i] + V3{float(WALK[h][i][0]), float(WALK[h][i][1]), float(WALK[h][i][2])} * (k / 1000);
        s.at = s.at + V3{float(WALK_AT[h][0]), float(WALK_AT[h][1]), float(WALK_AT[h][2])} * (k / 100);
    }
    return s;
}
Swordsman::Stance Swordsman::standing(float clock) {
    const float breath = std::sin(clock * 1.5f), sway = std::sin(clock * 0.37f);
    Stance s;
    s.at = {0.5f * sway, 88, 0};
    s.turn[PELVIS] = {0.02f, 0.03f * sway, 0.012f * sway}, s.turn[TORSO] = {-0.03f - 0.008f * breath, 0, -0.012f * sway}, s.turn[HEAD] = {0.04f + 0.004f * breath, -0.03f * sway, 0};
    s.turn[R_ARM] = {0.06f, 0.10f, 0.34f + 0.008f * breath}, s.turn[L_ARM] = {0.02f, -0.10f, -0.34f - 0.008f * breath};
    s.turn[R_FORE] = {-0.42f, -0.10f, -0.30f}, s.turn[L_FORE] = {-0.36f, 0.10f, 0.30f};
    s.turn[R_HAND] = {0.05f, 0.25f, 0.02f}, s.turn[L_HAND] = {0.05f, -0.25f, -0.02f};
    s.turn[R_THIGH] = {-0.06f, 0.16f, 0.09f}, s.turn[L_THIGH] = {0.03f, -0.20f, -0.09f};
    s.turn[R_SHIN] = {0.10f, 0, -0.06f}, s.turn[L_SHIN] = {0.05f, 0, 0.06f}, s.turn[R_FOOT] = {-0.04f, 0.08f, -0.03f}, s.turn[L_FOOT] = {-0.08f, -0.08f, 0.03f};
    return s;
}

void Stroll::step(float dt, V3 you, const std::function<void(V3&)>& solid) {
    const V3 d{you.x - at.x, 0, you.z - at.z};
    const float far = length(d);
    clock_ += dt, start_ = std::max(0.f, start_ - dt / 0.8f);
    auto go = [&](float& v, float to, float speed) { v += std::clamp(to - v, -speed * dt, speed * dt); };
    shy_ += ((start_ > 0 ? 1.f : 0.f) - shy_) * (1 - std::exp(-dt * (start_ > 0 ? 18 : 6)));
    talk_ += ((talks ? 1.f : 0.f) - talk_) * (1 - std::exp(-dt * 4));
    stress_ += ((talks ? loud : 0.f) - stress_) * (1 - std::exp(-dt * 6));
    const bool near = far < 300 || talks;
    const V3 way{round_[to_].x - at.x, 0, round_[to_].z - at.z};
    if (length(way) < 8) to_ = (to_ + 1) % round_.size(), rests_ = to_ % 2 ? 0.f : 5.f;
    rests_ = std::max(0.f, rests_ - dt);
    const bool walks = !near && rests_ <= 0;
    const float want = near ? std::atan2(d.x, d.z) : walks ? std::atan2(way.x, way.z) : yaw, off = std::remainder(want - yaw, 2 * PI);
    const bool turns = std::fabs(off) > (turning_ > 0.05f || walks ? 0.03f : talks ? 0.2f : 0.6f);
    go(turning_, turns ? 1.f : 0.f, 3.5f), yaw += std::clamp(off, -2.0f * dt, 2.0f * dt) * turning_;
    go(going_, walks && std::fabs(off) < 0.5f ? 1.f : 0.f, 2.6f);
    if (going_ <= 0 && turning_ <= 0) phase_ = 0;
    constexpr float PACE = 0.80f;            // double steps a second
    if (going_ > 0 || turning_ > 0) phase_ += dt * PACE * std::max(going_, turning_), phase_ -= std::floor(phase_);
    at = at + V3{std::sin(yaw), 0, std::cos(yaw)} * std::min(Swordsman::STRIDE * BIG * PACE * going_ * dt, length(way));
    if (solid) solid(at);
    const float seen = std::remainder(std::atan2(d.x, d.z) - yaw, 2 * PI);
    headYaw_ += ((far < 800 && std::fabs(seen) < 1.7f ? std::clamp(seen, -1.f, 1.f) : 0.f) - headYaw_) * (1 - std::exp(-dt * 5));
}

std::vector<Farmer::Point> Stroll::now(const Swordsman& who, const std::function<float(float, float)>& ground) {
    const float g = going_ * going_ * (3 - 2 * going_), t = std::max(g, 0.5f * turning_);
    const Swordsman::Stance walk = Swordsman::walking(phase_), stand = Swordsman::standing(clock_);
    Swordsman::Stance s;
    for (int i = 0; i < BONES; i++) s.turn[i] = mix(stand.turn[i], walk.turn[i], i >= R_THIGH ? t : g);
    s.at = mix(stand.at, walk.at, g);
    s.turn[HEAD] = s.turn[HEAD] + V3{0, headYaw_ * 0.32f, 0}, s.turn[TORSO].y += headYaw_ * 0.45f;
    if (talk_ > 0.001f) {        // he nods with what he stresses, and opens a hand with it
        s.turn[HEAD] = s.turn[HEAD] + V3{0.04f * std::sin(clock_ * 1.6f) + 0.11f * stress_ * (1 - 0.9f * std::min(1.f, std::fabs(headYaw_))) - 0.02f, 0.06f * std::sin(clock_ * 1.1f), 0.04f * std::sin(clock_ * 0.8f + 1)} * talk_;
        s.turn[TORSO] = s.turn[TORSO] + V3{0.02f * std::sin(clock_ * 0.9f), 0.03f * std::sin(clock_ * 0.7f), 0} * talk_;
        const float up = 0.55f + 0.45f * std::sin(clock_ * 0.53f);
        s.turn[R_ARM] = s.turn[R_ARM] + V3{-0.22f * up, 0, 0.04f} * talk_;
        s.turn[R_FORE] = s.turn[R_FORE] + V3{-0.62f * up - 0.18f * stress_, 0.25f * up, 0} * talk_;
        s.turn[L_FORE] = s.turn[L_FORE] + V3{-0.15f - 0.10f * stress_, 0, 0} * talk_;
    }
    if (shy_ > 0.001f) {         // a step back, both hands before him
        s.turn[R_ARM] = mix(s.turn[R_ARM], V3{-0.95f, 0.15f, 0.30f}, shy_), s.turn[R_FORE] = mix(s.turn[R_FORE], V3{-1.25f, -0.35f, -0.1f}, shy_);
        s.turn[L_ARM] = mix(s.turn[L_ARM], V3{-0.80f, -0.15f, -0.30f}, shy_), s.turn[L_FORE] = mix(s.turn[L_FORE], V3{-1.15f, 0.35f, 0.1f}, shy_);
        s.turn[TORSO].x -= 0.16f * shy_, s.turn[L_THIGH].x += 0.22f * shy_, s.turn[R_SHIN].x += 0.18f * shy_, s.turn[R_THIGH].x -= 0.16f * shy_;
    }
    const float wink = std::fmod(clock_ + 0.9f * std::sin(clock_ * 0.31f), 4.1f);
    s.lids = wink < 0.17f ? std::sin(wink / 0.17f * PI) : 0;
    s.jaw = 0.10f * jaw, s.brow = 0.8f * brow - 0.4f * shy_;
    std::vector<Farmer::Point> p = who.pose(s);
    float low = 1e9f;
    for (const auto& q : p) low = std::min(low, q.p.y);
    at.y = ground ? ground(at.x, at.z) : 0;
    const float c = std::cos(yaw), k = std::sin(yaw);
    for (auto& q : p) {
        q.p = {at.x + (q.p.x * c + q.p.z * k) * BIG, at.y + (q.p.y - low) * BIG, at.z + (q.p.z * c - q.p.x * k) * BIG};
        q.n = {q.n.x * c + q.n.z * k, q.n.y, q.n.z * c - q.n.x * k};
    }
    return p;
}
