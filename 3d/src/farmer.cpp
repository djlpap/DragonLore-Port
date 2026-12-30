#include "farmer.h"
#include "bigview.h"
#include "cache.h"
#include "hnm.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <atomic>
#include <functional>
#include <iterator>
#include <mutex>
#include <stdexcept>
#include <thread>

// ---------------------------------------------------------------- how he moves, measured from the pictures

namespace {
constexpr float PI = 3.14159265f;
enum { PELVIS, KILT, TORSO, HEAD, R_ARM, R_FORE, R_HAND, L_ARM, L_FORE, L_HAND, R_THIGH, R_SHIN, R_FOOT, L_THIGH, L_SHIN, L_FOOT };   // right: his own
constexpr int PARENT[BONES] = {-1, PELVIS, PELVIS, TORSO, TORSO, R_ARM, R_FORE, TORSO, L_ARM, L_FORE, PELVIS, R_THIGH, R_SHIN, PELVIS, L_THIGH, L_SHIN};
// Each bone's joint, from its parent's.
constexpr float JOINTS[BONES][3] = {{0, 0, 0}, {1.29f, 4.23f, 1.49f}, {1.13f, 8.59f, -0.42f}, {0.98f, 34.64f, 1.5f}, {25.95f, 29.34f, -3.03f}, {0.17f, -28.27f, 0.23f}, {0.12f, -22.16f, 1.48f}, {-25.95f, 29.34f, -3.03f}, {-0.16f, -28.27f, 0.23f}, {-0.11f, -22.15f, 1.49f}, {13.52f, -7.59f, -4.17f}, {0.67f, -45.28f, -2.19f}, {-7.04f, -37.08f, -2.77f}, {-13.52f, -7.59f, -4.18f}, {-0.67f, -45.25f, -2.16f}, {7.04f, -37.08f, -2.78f}};
// The walk: thousandths of a radian. The mean, then the cosine and sine of the step's phase, of twice that, and so on.
constexpr short WALK[11][BONES][3] = {
    {{19, 82, 0}, {61, 168, -25}, {-123, -133, 4}, {215, 33, 93}, {162, 73, 397}, {-826, 70, 65}, {139, 112, -392}, {228, 85, -347}, {-973, 70, 58}, {88, 69, 282}, {-13, -64, -87}, {313, 119, 137}, {-242, 225, 340}, {-135, -85, 109}, {650, -150, -186}, {-230, -150, -224}},
    {{-14, -4, -13}, {10, 4, 26}, {12, 12, 15}, {1, -10, -2}, {401, 103, -80}, {-74, -70, 68}, {2, -59, -117}, {-252, 27, 1}, {44, 96, -4}, {27, -57, -10}, {-415, 51, 10}, {58, -149, -28}, {196, 17, 80}, {460, -56, 48}, {-134, 47, -25}, {-198, -40, 65}},
    {{-5, -2, 11}, {30, 4, -8}, {2, 0, -11}, {6, 2, 2}, {-100, -64, -17}, {128, -40, 12}, {24, -8, -1}, {-35, 54, -36}, {45, -94, 2}, {-22, 10, -13}, {-262, 76, -30}, {-391, -33, 49}, {6, -85, 382}, {252, 131, 14}, {533, -90, 20}, {-34, -83, 160}},
    {{-3, -4, -24}, {-34, 5, 22}, {0, 5, 26}, {4, -3, -2}, {13, 24, 38}, {14, 69, 7}, {-51, -21, -12}, {-137, -12, 14}, {38, 23, -28}, {-1, -34, -4}, {-70, 65, 17}, {-363, -102, -7}, {20, -33, 148}, {-97, -76, 32}, {-72, 27, -93}, {-197, 72, -5}},
    {{-14, 0, 0}, {27, 0, 3}, {15, -2, 2}, {-5, 3, 0}, {-15, 10, 10}, {-7, 31, -21}, {5, -51, 9}, {-6, 0, -2}, {1, -7, 3}, {-1, 18, -13}, {15, -12, -16}, {-62, -10, -14}, {33, 17, -121}, {140, 9, 18}, {-405, 45, 43}, {206, -59, -87}},
    {{-5, -2, -5}, {-1, 2, 7}, {3, 4, 6}, {1, -2, -2}, {15, 5, -2}, {6, -2, -3}, {2, 4, -14}, {-28, 3, 3}, {16, -1, -8}, {1, -8, 5}, {-31, -10, -3}, {-33, -12, -8}, {37, 20, -44}, {7, 77, -4}, {91, -118, 5}, {-72, 42, 49}},
    {{-8, -2, 2}, {-5, 1, -2}, {8, 1, -2}, {-3, 1, 1}, {7, 10, 2}, {-6, 16, -22}, {1, -33, -14}, {2, -6, 0}, {-3, 9, 11}, {8, 3, -3}, {29, 52, -1}, {-4, -73, -26}, {79, 25, -83}, {-67, 17, -8}, {180, -10, -43}, {-82, -8, -18}},
    {{-1, -2, -5}, {6, 2, 5}, {2, 2, 6}, {-1, -1, 0}, {6, -5, -1}, {-3, 6, 3}, {-1, -1, 3}, {-2, 1, -2}, {7, -8, 1}, {-9, 6, 4}, {-5, -9, 7}, {-9, 11, -3}, {28, -5, -6}, {21, -5, 33}, {-77, 39, 4}, {33, -33, -24}},
    {{-3, -1, -2}, {2, 1, 2}, {3, 2, 3}, {0, 0, 0}, {-6, -7, 4}, {13, 29, -8}, {-8, -23, -18}, {-2, 0, 1}, {0, 2, 0}, {1, -1, 6}, {11, 4, 3}, {-5, -11, -8}, {4, 9, -36}, {24, 85, 9}, {-64, -54, 49}, {33, -19, -33}},
    {{-1, -3, -3}, {0, 3, 4}, {1, 4, 4}, {-1, -2, -1}, {-5, -6, -2}, {5, 8, 3}, {2, -2, -6}, {6, 0, -2}, {-3, -8, 2}, {-5, 10, 2}, {4, 7, 7}, {0, -4, -3}, {2, 10, -19}, {-4, 15, -6}, {25, -7, -16}, {16, -17, 1}},
    {{1, 0, 1}, {0, 0, -1}, {0, 0, 0}, {-1, -1, 0}, {-1, -3, 1}, {0, 13, -10}, {2, -15, 7}, {-1, 0, 2}, {0, -1, -4}, {0, -1, 9}, {4, 1, 3}, {7, 0, -9}, {-12, -3, -48}, {-13, 33, 13}, {31, -2, 9}, {-8, -38, -13}},
};
// Where the hips are, and the swing of the kilt's hem: hundredths.
constexpr short WALK_AT[11][5] = {{-56, 9244, -319, -50, 20}, {-5, 7, 22, 21, 146}, {9, -201, 13, 19, -43}, {-9, -355, 12, 6, -59}, {4, -42, 9, -5, -7}, {-2, -31, 9, -3, 3}, {4, 37, 9, 2, -40}, {0, 3, 2, -4, 15}, {1, -4, 4, 1, -9}, {0, -1, 2, 2, -7}, {1, 3, -4, -4, 9}};
// How he stands and carves, from 30 pictures of it.
constexpr short STAND[7][BONES][3] = {
    {{51, 114, -46}, {38, 144, 38}, {-138, -103, 53}, {352, -52, 51}, {-847, 171, -148}, {-363, -445, -377}, {714, -376, -309}, {-710, 71, -130}, {-614, -186, 614}, {511, 644, -51}, {-170, -58, -34}, {140, 95, 269}, {-50, 310, 276}, {75, -249, 122}, {-7, -80, -50}, {-66, -187, -386}},
    {{-2, 0, 4}, {1, 0, -4}, {5, -7, 0}, {27, 38, 9}, {3, 7, 16}, {-18, 21, -17}, {9, -18, 31}, {3, 30, -9}, {-25, -14, 0}, {16, -10, 2}, {-5, 94, -7}, {-2, -74, -10}, {-4, 0, 1}, {2, 13, 1}, {-8, -9, -11}, {-2, 7, 8}},
    {{-1, -4, -1}, {3, 7, -1}, {-1, 13, -3}, {-2, -19, 7}, {0, -6, -3}, {-9, 15, -15}, {-70, -36, -7}, {14, 13, -16}, {-15, -8, -2}, {-4, -17, 4}, {-13, 184, -10}, {-18, -105, 1}, {3, -7, 4}, {-2, 26, 1}, {1, -18, -3}, {2, -9, 7}},
    {{-4, -1, 2}, {4, 5, -1}, {2, -3, 2}, {-25, -10, -13}, {1, 13, 5}, {-7, 6, -12}, {0, -15, 22}, {1, 19, -5}, {-10, -6, -8}, {5, -9, 5}, {-2, 57, -3}, {-12, -27, -3}, {3, 5, 5}, {8, 7, -3}, {0, 6, 6}, {1, -5, 0}},
    {{0, -2, -3}, {-2, 0, 7}, {4, 5, 5}, {-3, 4, 8}, {-1, -1, -2}, {4, -3, 3}, {-11, 2, 3}, {-1, -2, -1}, {-2, -3, 2}, {4, 3, 3}, {0, -36, 3}, {-9, 25, -2}, {1, 16, -20}, {-2, 0, 7}, {4, 3, -9}, {-2, 5, 4}},
    {{6, 7, -3}, {-9, -10, 2}, {-16, -21, 4}, {15, 30, 10}, {4, -12, -79}, {102, -165, 103}, {-74, 182, -199}, {-20, 16, 13}, {1, 31, -33}, {7, -38, 7}, {-2, -22, 5}, {0, 9, 1}, {3, 3, -5}, {-10, 9, 7}, {-1, -4, -4}, {0, -5, 3}},
    {{-1, 0, -2}, {0, -1, 6}, {-1, -4, 1}, {-1, 2, 0}, {-1, 1, 0}, {-2, -4, 0}, {3, 8, -2}, {-2, -12, 6}, {5, 11, 5}, {3, 2, 0}, {0, 11, 3}, {-7, -6, -5}, {-7, -2, -7}, {0, -9, -1}, {6, 2, 11}, {0, 1, 0}},
};
constexpr short STAND_AT[7][5] = {{-89, 8936, -1098, -163, 529}, {1, 4, 0, -22, 74}, {1, 0, 1, -3, -40}, {1, -4, 0, 13, -63}, {2, 0, 0, -9, -21}, {-6, -1, 1, 8, 10}, {0, 0, -1, 19, -98}};
constexpr int FRAMES = 17, SIDES = 8;       // the pictures of him walking: 17 of a double step from each side; side 0 from the front, 2 from his left

// The camera of the pictures: its distance, focal length, middle, and the height it looks at.
constexpr float AWAY = 335.26f, FOCAL = 350.55f, MID_X = 159.97f, MID_Y = 95.35f, HIGH = 87.33f;

struct Turn { V3 x, y, z; };                // a rotation's columns
V3 operator*(const Turn& t, V3 v) { return t.x * v.x + t.y * v.y + t.z * v.z; }
Turn operator*(const Turn& a, const Turn& b) { return {a * b.x, a * b.y, a * b.z}; }
Turn turned(V3 w) {
    const float a = length(w);
    if (a < 1e-6f) return {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const V3 k = w * (1 / a);
    const float c = std::cos(a), s = std::sin(a), d = 1 - c;
    return {{c + d * k.x * k.x, s * k.z + d * k.x * k.y, -s * k.y + d * k.x * k.z}, {-s * k.z + d * k.x * k.y, c + d * k.y * k.y, s * k.x + d * k.y * k.z}, {s * k.y + d * k.x * k.z, -s * k.x + d * k.y * k.z, c + d * k.z * k.z}};
}
struct Bones { Turn turn[BONES]; V3 at[BONES]; };
Bones set(const Stance& s) {
    Bones b;
    for (int i = 0; i < BONES; i++) {
        const int up = PARENT[i];
        if (up < 0) b.turn[i] = turned(s.turn[i]), b.at[i] = s.at;
        else b.turn[i] = b.turn[up] * turned(s.turn[i]), b.at[i] = b.at[up] + b.turn[up] * V3{JOINTS[i][0], JOINTS[i][1] - (i == R_ARM || i == L_ARM ? s.sink : 0), JOINTS[i][2]};
    }
    return b;
}
V3 resting(int bone) {   // its joint when nothing is turned
    V3 p;
    for (int i = bone; i >= 0; i = PARENT[i]) p = p + V3{JOINTS[i][0], JOINTS[i][1], JOINTS[i][2]};
    return p;
}

struct Seen { float x, y, z; };
struct Eye {                                // the pictures' camera, on one of the eight sides of him
    float c, s;
    explicit Eye(int side) : c(std::cos(float(side) * PI / 4)), s(-std::sin(float(side) * PI / 4)) {}
    Seen see(V3 p) const {
        const float z = AWAY - (p.x * s + p.z * c), k = FOCAL / z;
        return {MID_X - (p.x * c - p.z * s) * k, MID_Y - (p.y - HIGH) * k, z};
    }
    V3 at() const { return {s * AWAY, HIGH, c * AWAY}; }
};

template <class F> void spread(size_t n, F f) {
    std::atomic<size_t> next{0};
    std::vector<std::thread> t;
    for (int i = std::clamp(int(std::min(size_t(std::thread::hardware_concurrency()), n)), 1, 16); i > 0; i--)
        t.emplace_back([&] { for (size_t k; (k = next++) < n;) f(k); });
    for (auto& x : t) x.join();
}
}  // namespace

// ---------------------------------------------------------------- the pictures

struct Sheet {               // one, 4 times as large; its colours go on beyond the outline
    int x = 0, y = 0, w = 0, h = 0;                // where it is on the screen (320 x 200)
    std::vector<uint8_t> px;                       // R G B, and 255 where he is
    std::vector<float> off;                        // of each of the screen's pixels: how far outside him (inside: less than 0)
    // Its colour at a place of the screen, and how much of him is there.
    float at(float sx, float sy, V3& c) const {
        const float fx = (sx - float(x)) * 4 - 0.5f, fy = (sy - float(y)) * 4 - 0.5f;
        const int W = w * 4, H = h * 4, ix = int(std::floor(fx)), iy = int(std::floor(fy));
        if (ix < 0 || iy < 0 || ix + 1 >= W || iy + 1 >= H) return 0;
        const float a = fx - float(ix), b = fy - float(iy), k[4] = {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b};
        const uint8_t* p = &px[(size_t(iy) * size_t(W) + size_t(ix)) * 4];
        const uint8_t* q[4] = {p, p + 4, p + W * 4, p + W * 4 + 4};
        float o[4] = {};
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) o[j] += k[i] * float(q[i][j]);
        c = {o[0], o[1], o[2]};
        return o[3] / 255;
    }
};
struct Film { std::vector<Sheet> walk; Sheet face; int large = 0; };

namespace {
// How far each pixel is from the nearest one that is `in`: first along the columns, then the rows.
std::vector<float> distance(const std::vector<uint8_t>& in, int w, int h) {
    std::vector<float> d(in.size(), 1e6f), o(in.size());
    for (int x = 0; x < w; x++) {
        float last = 1e3f;
        for (int y = 0; y < h; y++) last = in[size_t(y * w + x)] ? 0 : last + 1, d[size_t(y * w + x)] = last;
        last = 1e3f;
        for (int y = h; y-- > 0;) last = in[size_t(y * w + x)] ? 0 : last + 1, d[size_t(y * w + x)] = std::min(d[size_t(y * w + x)], last);
    }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float best = 1e9f;
            for (int k = 0; k < w && float(k * k) < best; k++)
                for (int i : {x - k, x + k})
                    if (i >= 0 && i < w) { const float v = d[size_t(y * w + i)]; best = std::min(best, v * v + float(k * k)); }
            o[size_t(y * w + x)] = std::sqrt(best);
        }
    return o;
}

Sheet sheet(const dl::Hnm& film, size_t n, const std::string& name, const bigview::Pack (&packs)[2], int& large) {
    const dl::Image f = film.frame(n);
    Sheet s;
    s.w = f.w, s.h = f.h;
    s.x = int16_t(f.x), s.y = int16_t(f.y);
    if (!f.w) return s;
    const size_t W = size_t(s.w) * 4, H = size_t(s.h) * 4;
    s.px.resize(W * H * 4);
    std::vector<uint8_t> in(320 * 200);
    for (int y = 0; y < s.h; y++)
        for (int x = 0; x < s.w; x++)
            if (const int sx = x + s.x, sy = y + s.y; f.pixels[size_t(y * s.w + x)] && sx >= 0 && sx < 320 && sy >= 0 && sy < 200) in[size_t(sy * 320 + sx)] = 1;
    s.off = distance(in, 320, 200);
    for (uint8_t& v : in) v = !v;
    const std::vector<float> other = distance(in, 320, 200);
    for (size_t i = 0; i < s.off.size(); i++) s.off[i] -= other[i] - (other[i] > 0 ? 1.f : 0.f);

    for (const bigview::Pack& p : packs) {
        const bigview::Place at = p.find(name, n);
        if (at.file.empty()) continue;
        int w = 0, h = 0;
        const std::vector<uint8_t> d = bigview::read(at, w, h);
        if (size_t(w) != W || size_t(h) != H * 2) continue;
        // Of this picture? Another release's may differ.
        double differ = 0, many = 0;
        for (size_t i = 0; i < f.pixels.size(); i++)
            if (f.pixels[i]) {
                const size_t k = ((i / size_t(s.w) * 4 + 2) * W + i % size_t(s.w) * 4 + 2) * 3;
                for (size_t c = 0; c < 3; c++) differ += std::abs(int(d[k + c]) - int(film.palette().rgb[f.pixels[i] * 3u + c]));
                many += 3;
            }
        if (many == 0 || differ > 30 * many) continue;
        for (size_t i = 0; i < W * H; i++) {
            for (size_t c = 0; c < 3; c++) s.px[i * 4 + c] = d[i * 3 + c];
            s.px[i * 4 + 3] = d[(W * H + i) * 3];
        }
        large++;
        return s;
    }
    // As it is: the colours carried on beyond the outline, then made larger smoothly.
    const int w = s.w, h = s.h;
    std::vector<V3> c(f.pixels.size());
    std::vector<uint8_t> is(f.pixels.size());
    for (size_t i = 0; i < c.size(); i++)
        if (f.pixels[i]) {
            const uint8_t* q = &film.palette().rgb[f.pixels[i] * 3u];
            c[i] = {float(q[0]), float(q[1]), float(q[2])}, is[i] = 1;
        }
    std::vector<float> a(is.begin(), is.end());
    for (int again = 0; again < 6; again++) {
        std::vector<uint8_t> now = is;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                if (is[size_t(y * w + x)]) continue;
                V3 sum;
                float n_ = 0;
                for (int j = std::max(0, y - 1); j <= std::min(h - 1, y + 1); j++)
                    for (int i = std::max(0, x - 1); i <= std::min(w - 1, x + 1); i++)
                        if (is[size_t(j * w + i)]) sum = sum + c[size_t(j * w + i)], n_++;
                if (n_ > 0) c[size_t(y * w + x)] = sum * (1 / n_), now[size_t(y * w + x)] = 1;
            }
        is = now;
    }
    auto cubic = [](float t, float k[4]) {
        k[0] = -0.5f * t + t * t - 0.5f * t * t * t, k[1] = 1 - 2.5f * t * t + 1.5f * t * t * t, k[2] = 0.5f * t + 2 * t * t - 1.5f * t * t * t, k[3] = -0.5f * t * t + 0.5f * t * t * t;
    };
    for (size_t y = 0; y < H; y++)
        for (size_t x = 0; x < W; x++) {
            const float fx = (float(x) + 0.5f) / 4 - 0.5f, fy = (float(y) + 0.5f) / 4 - 0.5f;
            const int ix = int(std::floor(fx)), iy = int(std::floor(fy));
            float kx[4], ky[4], in_ = 0;
            cubic(fx - float(ix), kx), cubic(fy - float(iy), ky);
            V3 sum;
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) {
                    const size_t k = size_t(std::clamp(iy + j - 1, 0, h - 1) * w + std::clamp(ix + i - 1, 0, w - 1));
                    sum = sum + c[k] * (kx[i] * ky[j]), in_ += a[k] * kx[i] * ky[j];
                }
            uint8_t* o = &s.px[(y * W + x) * 4];
            const float v[4] = {sum.x, sum.y, sum.z, in_ * 255};
            for (int i = 0; i < 4; i++) o[i] = uint8_t(std::clamp(v[i], 0.f, 255.f));
        }
    return s;
}

// The picture of his face is from right before him: where a point is on it (from the head's joint).
constexpr struct { float x = 159.3f, y = 150, k = 5.5f, away = 300; } FACING;
Seen onFace(V3 p) {
    const float k = FACING.k * FACING.away / (FACING.away - p.z);
    return {FACING.x - p.x * k, FACING.y - p.y * k, p.z};
}

constexpr const char *WALKS = "MO\\FARM0001", *FACE = "LP\\FARM0001";

Film readFilm(const dl::Hnm& walk, const dl::Hnm* face, const bigview::Pack (&packs)[2]) {
    Film f;
    f.walk.resize(FRAMES * SIDES);
    std::atomic<int> large{0};
    spread(f.walk.size(), [&](size_t i) {
        int n = 0;
        f.walk[i] = sheet(walk, i, WALKS, packs, n);
        large += n;
    });
    f.large = large;
    if (face) f.face = sheet(*face, 0, FACE, packs, f.large);
    return f;
}

// ---------------------------------------------------------------- his parts

// A part is a skin round a line through it: rings about the line, and a round end where it has one. Each point of the skin may
// lie as far out from the line as `wide` and `deep` say, and is then taken in until it is inside the outlines.
struct Station { int bone; V3 at; float wide, deep, other = 0; };     // at: from the bone's joint; other: how much it goes with the part's second bone
struct Shape {
    const char* name;
    int bone, second;
    bool lying;                          // its line goes ahead (a foot, the knife), not down
    float first, last;                   // how far its ends may bulge; 0: open
    std::vector<Station> line;
    int around;
    float step, detail;                  // between rings; the texture's pixels a unit
    float slack, lost;                   // how many of a picture's pixels it may stick out, and in how many of the pictures more than that
    float thin = 1;                      // so much narrower across than it seems
    bool wood = false;                   // what he carves: a stick that the pictures of him walking don't have
};
const std::vector<Shape>& shapes() {
    static const std::vector<Shape> all = {
        {"body", TORSO, PELVIS, false, 4, 4, {{TORSO, {0.5f, 38, -2}, 7.2f, 8}, {TORSO, {0.4f, 34, -2.2f}, 8.6f, 9}, {TORSO, {0.2f, 31, -2}, 17, 13}, {TORSO, {0, 26, -1}, 27, 17}, {TORSO, {0, 18, 1}, 33, 24}, {TORSO, {0, 8, 2}, 33, 26, 0.15f}, {TORSO, {0, -2, 2}, 34, 27, 0.6f}, {TORSO, {0, -14, 2}, 34, 27, 1}}, 224, 0.65f, 5, 0.6f, 0.03f},
        {"head", HEAD, HEAD, false, 0, 0, {{HEAD, {0, 23.2f, 2}, 10, 14}, {HEAD, {0, -3.6f, 2}, 10, 14}}, 192, 0.25f, 14, 0.5f, 0.03f},
        {"kilt", KILT, PELVIS, false, 0, 0, {{KILT, {0, 7, 0}, 38, 32, 1}, {KILT, {0, -4, 0}, 38, 32, 0.5f}, {KILT, {0, -20, 0}, 42, 36}, {KILT, {0, -38, 0}, 44, 40}}, 240, 0.7f, 5, 0.8f, 0.10f},
        {"right arm", R_ARM, R_FORE, false, 13, 6, {{R_ARM, {-3.4f, -3, -2.3f}, 14, 14}, {R_ARM, {-1.8f, -13, -3.3f}, 12, 12}, {R_ARM, {-1.1f, -22, 0.3f}, 10, 10, 0.2f}, {R_ARM, {-1.8f, -27, 2.4f}, 10, 10, 0.5f}, {R_FORE, {-1.7f, -5, 1.8f}, 10, 10, 0.85f}, {R_FORE, {-1.6f, -13, 0.7f}, 9, 9, 1}, {R_FORE, {-2.6f, -21, 1.8f}, 8, 8, 1}}, 128, 0.55f, 5, 0.5f, 0.03f},
        {"left arm", L_ARM, L_FORE, false, 13, 6, {{L_ARM, {2.6f, -3, -1.6f}, 14, 14}, {L_ARM, {-0.2f, -13, -2.5f}, 12, 12}, {L_ARM, {-0.5f, -22, 1.2f}, 10, 10, 0.2f}, {L_ARM, {0.1f, -27, 3.7f}, 10, 10, 0.5f}, {L_FORE, {-0.3f, -5, 3.3f}, 10, 10, 0.85f}, {L_FORE, {-0.4f, -13, 2.1f}, 9, 9, 1}, {L_FORE, {-0.6f, -21, 2.5f}, 8, 8, 1}}, 128, 0.55f, 5, 0.5f, 0.03f},
        {"right hand", R_HAND, R_HAND, false, 5, 8, {{R_HAND, {-3.6f, 1, -0.7f}, 6, 6}, {R_HAND, {-3.9f, -7, 0.8f}, 9, 9}}, 88, 0.4f, 6, 0.4f, 0.03f},
        {"left hand", L_HAND, L_HAND, false, 5, 8, {{L_HAND, {1.2f, 1, 2.5f}, 6, 6}, {L_HAND, {1.1f, -7, 2.9f}, 8, 9}, {L_HAND, {-0, -14, 2}, 7, 8}}, 88, 0.4f, 6, 0.4f, 0.03f},
        {"right leg", R_THIGH, R_SHIN, false, 6, 5, {{R_THIGH, {-2.9f, -14, 4.2f}, 14, 14}, {R_THIGH, {-2.1f, -30, 3.1f}, 13, 13}, {R_THIGH, {1, -40, 3}, 12, 12, 0.3f}, {R_SHIN, {0.1f, 0, 4.4f}, 12, 12, 0.6f}, {R_SHIN, {1.5f, -8, 2.7f}, 11, 12, 1}, {R_SHIN, {0.7f, -20, 0.9f}, 10, 11, 1}, {R_SHIN, {-1.8f, -35, 1.1f}, 8, 9, 1}}, 128, 0.6f, 5, 0.5f, 0.03f},
        {"left leg", L_THIGH, L_SHIN, false, 6, 5, {{L_THIGH, {2.4f, -14, 3.6f}, 14, 14}, {L_THIGH, {1, -30, 1.5f}, 13, 13}, {L_THIGH, {0.5f, -40, 0.8f}, 12, 12, 0.3f}, {L_SHIN, {-0.2f, 0, 1.4f}, 12, 12, 0.6f}, {L_SHIN, {-1.4f, -8, -0.1f}, 11, 12, 1}, {L_SHIN, {-1.4f, -20, 0.5f}, 10, 11, 1}, {L_SHIN, {1.2f, -35, 1.7f}, 8, 9, 1}}, 128, 0.6f, 5, 0.5f, 0.03f},
        {"right foot", R_FOOT, R_FOOT, true, 7, 6, {{R_FOOT, {6.5f, -2.8f, 0}, 8, 10}, {R_FOOT, {3.3f, -4.3f, 10}, 8, 9}, {R_FOOT, {0.5f, -5.8f, 24}, 7, 7}}, 96, 0.5f, 5, 0.5f, 0.03f},
        {"left foot", L_FOOT, L_FOOT, true, 7, 6, {{L_FOOT, {-2.9f, -4.1f, 0}, 8, 10}, {L_FOOT, {-3.6f, -4.5f, 10}, 8, 9}, {L_FOOT, {-1.3f, -6.6f, 22}, 7, 7}}, 96, 0.5f, 5, 0.5f, 0.03f},
        {"knife", R_HAND, R_HAND, true, 2, 6, {{R_HAND, {-1.8f, -7.5f, -6}, 4, 5}, {R_HAND, {-1.2f, -8.3f, 12}, 5, 6}, {R_HAND, {1.5f, -8, 34}, 5, 8}}, 32, 0.6f, 6, 0.3f, 0.03f, 0.35f},
        {"wood", L_HAND, L_HAND, true, 1.2f, 0.6f, {{L_HAND, {1.8f, -7, -9}, 1.9f, 1.7f}, {L_HAND, {1.9f, -7.2f, 6}, 1.7f, 1.8f}, {L_HAND, {1.6f, -7, 17}, 1.5f, 1.2f}, {L_HAND, {1.5f, -6.8f, 22}, 0.7f, 0.5f}}, 24, 0.6f, 8, 0, 0, 1, true},
    };
    return all;
}
// His head, measured: how far it goes to the front, to the back and to each side, at heights above its joint. (The outlines alone
// would leave it with corners, and the picture of his face shows its width far better than they do.)
constexpr float SKULL[][4] = {{23.2f, 3, 0, 1.2f}, {22.8f, 6.6f, -3.6f, 3.6f}, {22, 9.6f, -6, 5.7f}, {20.5f, 12.6f, -8.2f, 8.1f}, {19, 13.8f, -9.7f, 9.2f}, {17.5f, 14.3f, -10.9f, 9.65f}, {16, 14.5f, -11.6f, 9.7f}, {14, 14.4f, -11.9f, 9.65f},
    {11.5f, 14.4f, -11.5f, 9.6f}, {8.5f, 14.9f, -10.2f, 9.6f}, {5.5f, 16.2f, -8.8f, 9.65f}, {2.5f, 16.9f, -8, 9.65f}, {0, 16.5f, -7, 9.4f}, {-1.5f, 15.2f, -5.5f, 8.2f}, {-2.8f, 12.8f, -3, 6}, {-3.6f, 8, 1, 2.5f}};
constexpr float SKULL_X = 0.5f;           // its middle
// A head's point at height y, at the angle a round it (0: his right, a quarter turn: ahead).
V3 onHead(float y, float a) {
    constexpr int N = int(std::size(SKULL));
    int i = 0;
    while (i + 2 < N && SKULL[i + 1][0] > y) i++;
    const float t = std::clamp((SKULL[i][0] - y) / (SKULL[i][0] - SKULL[i + 1][0]), 0.f, 1.f);
    float v[4];
    for (int k = 1; k < 4; k++) {         // smoothly from one to the next
        const float p0 = SKULL[std::max(0, i - 1)][k], p1 = SKULL[i][k], p2 = SKULL[i + 1][k], p3 = SKULL[std::min(N - 1, i + 2)][k];
        const float h = SKULL[i][0] - SKULL[i + 1][0], h0 = i ? SKULL[i - 1][0] - SKULL[i][0] : h, h1 = i + 2 < N ? SKULL[i + 1][0] - SKULL[i + 2][0] : h;
        const float m1 = (p2 - p0) * h / (h + h0), m2 = (p3 - p1) * h / (h + h1), t2 = t * t, t3 = t2 * t;
        v[k] = (2 * t3 - 3 * t2 + 1) * p1 + (t3 - 2 * t2 + t) * (i ? m1 : 2 * (p2 - p1)) + (3 * t2 - 2 * t3) * p2 + (t3 - t2) * (i + 2 < N ? m2 : 2 * (p2 - p1));
    }
    const float mid = 0.5f * (v[1] + v[2]) + 1.0f, c = std::cos(a), s = std::sin(a);
    const float n = s > 0 ? 2.35f : 2.1f, deep = s > 0 ? v[1] - mid : mid - v[2];    // (squarer than an ellipse, in front)
    const float k = std::pow(std::pow(std::fabs(c), n) + std::pow(std::fabs(s), n), -1 / n);
    V3 p{SKULL_X + v[3] * c * k, y, mid + deep * s * k};

    // His features.
    auto bump = [](float d, float wide) { return std::exp(-d * d / (2 * wide * wide)); };
    auto from = [](float v_, float a_, float b_) { const float q = std::clamp((v_ - a_) / (b_ - a_), 0.f, 1.f); return q * q * (3 - 2 * q); };
    const float x = std::fabs(p.x - SKULL_X), front = from(s, 0.35f, 0.75f);
    float ahead = 3.3f * std::pow(std::clamp((13.4f - y) / 5.0f, 0.f, 1.f), 1.25f) * from(y, 7.2f, 8.1f) * (bump(x, 0.95f) + 0.28f * bump(x - 1.5f, 0.6f) * bump(y - 8.4f, 0.7f));   // the nose
    ahead -= 0.9f * bump(x - 4.4f, 1.6f) * bump(y - 12.2f, 0.95f);              // the eyes, deep under the brows
    ahead += 0.45f * bump(x - 4.4f, 1.0f) * bump(y - 12.2f, 0.5f);
    ahead += 0.75f * bump(y - 13.4f - 0.17f * x, 0.75f) * from(x, 9, 6.5f);
    ahead += 0.45f * bump(x - 5.8f, 1.6f) * bump(y - 9.3f, 1.1f);               // cheeks
    ahead += 0.8f * bump(y - 5.9f, 1.1f) * from(x, 8.5f, 5) - 0.7f * bump(y - 3.7f - 0.03f * x * x, 0.35f) * from(x, 6.5f, 5);     // moustache, mouth
    p.z += ahead * front;
    const float ear = bump(p.z + 2, 1.5f) * from(y, 8, 9.3f) * from(y, 14.6f, 13);
    p.x += std::copysign(1.35f * ear, p.x - SKULL_X);
    const float nape = from(y, 9, 1.5f) * from(p.z, 5, -1);                      // narrower towards the neck, behind his jaws
    p.x = SKULL_X + (p.x - SKULL_X) * (1 - 0.27f * nape), p.z += 1.2f * nape * from(p.z, 0, -5);
    return p;
}
constexpr int CAP = 14;                   // rings of a round end
}  // namespace

void Farmer::build() {
    for (const Shape& s : shapes()) {
        // The line, in even steps.
        std::vector<Station> line;
        for (const Station& a : s.line) line.push_back({s.bone, a.at + resting(a.bone), a.wide, a.deep, a.other});
        std::vector<Station> even;
        for (size_t i = 0; i + 1 < line.size(); i++) {
            const int n = std::max(1, int(std::ceil(length(line[i + 1].at - line[i].at) / s.step)));
            for (int k = 0; k < n + (i + 2 == line.size()); k++) {
                const float t = float(k) / float(n);
                even.push_back({s.bone, mix(line[i].at, line[i + 1].at, t), line[i].wide + (line[i + 1].wide - line[i].wide) * t, line[i].deep + (line[i + 1].deep - line[i].deep) * t, line[i].other + (line[i + 1].other - line[i].other) * t});
            }
        }
        struct Ring { Station s; float tilt, bulge; };   // tilt: towards the end
        std::vector<Ring> rings;
        if (s.first > 0) for (int k = CAP; k > 0; k--) rings.push_back({even.front(), -PI / 2 * float(k) / CAP, s.first});
        for (const Station& e : even) rings.push_back({e, 0, 0});
        if (s.last > 0) for (int k = 1; k <= CAP; k++) rings.push_back({even.back(), PI / 2 * float(k) / CAP, s.last});

        const V3 X{1, 0, 0}, across = s.lying ? V3{0, 1, 0} : V3{0, 0, 1}, on = s.lying ? V3{0, 0, 1} : V3{0, -1, 0};
        Part part{int(rest_.size()), s.around, int(rings.size()), 0, 0, 0, 0};
        for (const Ring& r : rings)
            for (int k = 0; k <= s.around; k++) {   // (the first and the last the same: behind him, or on top)
                const float a = 2 * PI * float(k) / float(s.around) + (s.lying ? PI / 2 : -PI / 2);
                const V3 way = X * (std::cos(a) * r.s.wide * std::cos(r.tilt)) + across * (std::sin(a) * r.s.deep * std::cos(r.tilt)) + on * (std::sin(r.tilt) * r.bulge);
                rest_.push_back({r.s.at, way});      // (until it is hewn: from where, and how far at most)
                bones_.push_back({s.bone, s.second, r.s.other, {s.bone, s.bone}, {0, 0}});
            }
        parts_.push_back(part);
        const uint32_t first = uint32_t(part.first), row = uint32_t(s.around) + 1;
        for (uint32_t j = 0; j + 1 < uint32_t(part.along); j++)
            for (uint32_t i = 0; i < uint32_t(s.around); i++) {
                const uint32_t a = first + j * row + i;
                for (uint32_t c : {a, a + 1, a + row, a + 1, a + row + 1, a + row}) tri.push_back(c);
            }
    }
}

namespace {
constexpr float NECK = 5;                 // so much longer than in the pictures, where his beard lies on his chest and he seems to have none
// One point, with the bones as they are.
struct Skinner {
    const Stance& s;
    Bones b;
    V3 rest[BONES];
    explicit Skinner(const Stance& st, float neck = 0) : s(st), b(set(st)) {
        for (int i = 0; i < BONES; i++) rest[i] = resting(i);
        b.at[HEAD] = b.at[HEAD] + b.turn[TORSO] * V3{0, neck, 0};
    }
    V3 one(int bone, V3 p) const {
        p = p - rest[bone];
        if (bone == KILT) { const float k = -p.y / 40; p.x += k * s.swingX, p.z += k * s.swingZ; }
        return b.turn[bone] * p + b.at[bone];
    }
    V3 at(V3 p, int a, int c, float w) const { return w <= 0 ? one(a, p) : w >= 1 ? one(c, p) : mix(one(a, p), one(c, p), w); }
    Farmer::Point both(const Farmer::Point& r, const Farmer::Bone& o) const {
        Farmer::Point q{at(r.p, o.a, o.b, o.w), w01(o) ? b.turn[o.w <= 0 ? o.a : o.b] * r.n : mix(b.turn[o.a] * r.n, b.turn[o.b] * r.n, o.w)};
        const float k = o.much[0] + o.much[1];
        if (k <= 0) return {q.p, w01(o) ? q.n : unit(q.n)};
        q.p = q.p * (1 - k), q.n = q.n * (1 - k);
        for (int i = 0; i < 2; i++) if (o.much[i] > 0) q.p = q.p + one(o.to[i], r.p) * o.much[i], q.n = q.n + b.turn[o.to[i]] * r.n * o.much[i];
        return {q.p, unit(q.n)};
    }
    static bool w01(const Farmer::Bone& o) { return o.w <= 0 || o.w >= 1; }
};
}  // namespace

std::vector<Farmer::Point> Farmer::posed(const Stance& st, float neck) const {
    const Skinner k(st, neck);
    std::vector<Point> o(rest_.size());
    const size_t stick = size_t(parts_.back().first);
    const V3 held = k.one(L_HAND, k.rest[L_HAND] + V3{1.8f, -7, 0});
    spread(4, [&](size_t n) { for (size_t i = o.size() * n / 4; i < o.size() * (n + 1) / 4; i++) o[i] = k.both(rest_[i], bones_[i]); });
    for (size_t i = stick; i < o.size(); i++) o[i].p = mix(held, o[i].p, st.wood);
    if (st.brow != 0)
        for (const auto& [i, much] : brows_) {
            const float x = (rest_[i].p.x - resting(HEAD).x - SKULL_X) / 6;       // (down: towards the nose; up: the outer ends more)
            Point r = rest_[i];
            r.p.y += st.brow * much * (st.brow > 0 ? 0.75f + 0.35f * std::min(1.f, x * x) : 1.1f - 0.5f * std::min(1.f, x * x));
            o[i] = k.both(r, bones_[i]);
        }
    if (st.jaw > 0) {            // about a line through its joints, before his ears
        const V3 joint = resting(HEAD) + V3{SKULL_X, 8.5f, 0};
        for (const auto& [i, much] : jaw_) {
            const float a = st.jaw * much, c = std::cos(a), s = std::sin(a);
            const Point& r = rest_[i];
            const V3 d = r.p - joint;
            o[i] = k.both({joint + V3{d.x, d.y * c - d.z * s, d.z * c + d.y * s}, {r.n.x, r.n.y * c - r.n.z * s, r.n.z * c + r.n.y * s}}, bones_[i]);
        }
    }
    return o;
}

// Each point as far out as nearly all the pictures let it be.
void Farmer::hew(const Film& film) {
    std::vector<Skinner> pose;
    std::vector<Stance> stances;
    for (int i = 0; i < FRAMES; i++) stances.push_back(walking(float(i) / FRAMES));
    for (const Stance& s : stances) pose.emplace_back(s);
    std::vector<Eye> eyes;
    for (int d = 0; d < SIDES; d++) eyes.emplace_back(d);
    std::vector<float> out(rest_.size());
    for (size_t n = 0; n < parts_.size(); n++) {
        const Part& part = parts_[n];
        const Shape& s = shapes()[n];
        const size_t row = size_t(part.around) + 1;
        if (s.bone == HEAD) {
            const V3 joint = resting(HEAD);
            for (int j = 0; j < part.along; j++)
                for (size_t i = 0; i < row; i++) {
                    const float t = float(j) / float(part.along - 1), high = SKULL[0][0], low = SKULL[std::size(SKULL) - 1][0];
                    Point& p = rest_[size_t(part.first) + size_t(j) * row + i];
                    p.p = joint + onHead(high + (low - high) * (0.5f - 0.5f * std::cos(PI * t)), 2 * PI * float(i) / float(part.around) - PI / 2);
                    p.n = p.p - (joint + V3{SKULL_X, 9, 2});
                    if (j == 0 || j == part.along - 1) p.p.x = joint.x + SKULL_X, p.p.z = joint.z + (j ? 4.5f : 1.5f);
                }
            continue;
        }
        if (s.wood) {
            for (size_t i = size_t(part.first); i < size_t(part.first) + size_t(part.along) * row; i++) rest_[i].p = rest_[i].p + rest_[i].n;
            continue;
        }
        spread(size_t(part.along), [&](size_t j) {
            for (size_t i = size_t(part.first) + j * row; i < size_t(part.first) + (j + 1) * row; i++) {
                const V3 from = rest_[i].p, way = rest_[i].n;
                const Bone& b = bones_[i];
                const float reach = length(way);
                const int steps = std::max(2, int(reach / 0.25f));
                // Where the ends of the way are in every picture; between them it is as good as straight.
                Seen a[FRAMES * SIDES], c[FRAMES * SIDES];
                for (int f = 0; f < FRAMES; f++) {
                    const V3 p = pose[size_t(f)].at(from, b.a, b.b, b.w), q = pose[size_t(f)].at(from + way, b.a, b.b, b.w);
                    for (int d = 0; d < SIDES; d++) a[f + d * FRAMES] = eyes[size_t(d)].see(p), c[f + d * FRAMES] = eyes[size_t(d)].see(q);
                }
                float far = 0.3f;
                for (int k = 1; k <= steps; k++) {
                    const float t = float(k) / float(steps);
                    int lost = 0;
                    for (int v = 0; v < FRAMES * SIDES; v++) {
                        const int x = int(a[v].x + (c[v].x - a[v].x) * t), y = int(a[v].y + (c[v].y - a[v].y) * t);
                        lost += x < 0 || y < 0 || x >= 320 || y >= 200 || film.walk[size_t(v)].off[size_t(y * 320 + x)] > s.slack;
                    }
                    if (float(lost) > s.lost * FRAMES * SIDES) break;
                    far = t * reach;
                }
                out[i] = far;
            }
        });
        if (s.bone == KILT) {                    // its hem swings and is torn: it goes on as wide as it is above
            const int from = part.along * 7 / 10;
            for (int j = from; j < part.along; j++)
                for (size_t i = 0; i < row; i++) {
                    float& r = out[size_t(part.first) + size_t(j) * row + i];
                    r = std::max(r, out[size_t(part.first) + size_t(from - 1) * row + i] * (1 + 0.004f * float(j - from)));
                }
        }
        // Smooth: first what stands alone goes, then a little of everything.
        auto at = [&](int j, int i) -> float& { return out[size_t(part.first) + size_t(j) * row + size_t((i % part.around + part.around) % part.around)]; };
        for (int again = 0; again < (s.bone == KILT ? 5 : s.bone == TORSO ? 40 : 12); again++) {
            std::vector<float> now(size_t(part.along * part.around));
            for (int j = 0; j < part.along; j++)
                for (int i = 0; i < part.around; i++) {
                    float v[9], sum = 0, much = 0;
                    int m = 0;
                    for (int y = -1; y <= 1; y++)
                        for (int x = -1; x <= 1; x++) {
                            const float w = float((2 - std::abs(x)) * (2 - std::abs(y))), q = at(std::clamp(j + y, 0, part.along - 1), i + x);
                            v[m++] = q, sum += q * w, much += w;
                        }
                    std::nth_element(v, v + 4, v + 9);
                    now[size_t(j * part.around + i)] = again < (s.bone == TORSO ? 12 : 2) ? v[4] : sum / much;
                }
            for (int j = 0; j < part.along; j++) for (int i = 0; i < part.around; i++) at(j, i) = now[size_t(j * part.around + i)];
        }
        for (int j = 0; j < part.along; j++) out[size_t(part.first) + size_t(j) * row + size_t(part.around)] = at(j, 0);
        for (int j : {0, part.along - 1}) {      // a round end closes
            if ((j ? s.last : s.first) <= 0) continue;
            float sum = 0;
            for (int i = 0; i < part.around; i++) sum += at(j, i);
            for (int i = 0; i <= part.around; i++) out[size_t(part.first) + size_t(j) * row + size_t(i)] = sum / float(part.around);
        }
        for (size_t i = size_t(part.first); i < size_t(part.first) + size_t(part.along) * row; i++) {
            V3 way = unit(rest_[i].n) * out[i];
            way.x *= s.thin;
            if (s.bone == R_THIGH || s.bone == L_THIGH) way = way * (1 - 0.3f * std::clamp((rest_[i].p.y - resting(s.bone).y + 36) / 10, 0.f, 1.f));   // (not through his kilt)
            if (s.bone == KILT) way = way * (1 - 0.3f * std::clamp(1.6f - 2 * way.z / length(way), 0.f, 1.f) * std::pow(std::clamp((rest_[i].p.y - resting(KILT).y - 1.5f) / 5.5f, 0.f, 1.f), 1.5f));   // (its edge goes in, under his belly)
            if (s.bone == TORSO) way = way * (1 - 0.09f * std::clamp((resting(TORSO).y - 3 - rest_[i].p.y) / 5, 0.f, 1.f));   // (under the belt)
            rest_[i].p = rest_[i].p + way, rest_[i].n = way;
        }
        if (s.bone == KILT)                       // torn: teeth, long and short
            for (int j = part.along - 9; j < part.along; j++)
                for (size_t i = 0; i < row; i++) {
                    const float a = float(i % size_t(part.around)) / float(part.around);
                    auto tooth = [&](float n, float o) { return std::fabs(2 * (a * n + o - std::floor(a * n + o)) - 1); };
                    const float long_ = 0.5f + 0.5f * std::sin(a * 2 * PI * 7 + 1), t = float(j - (part.along - 9)) / 8;
                    rest_[size_t(part.first) + size_t(j) * row + i].p.y -= t * (7 * tooth(40, 0) * (0.35f + long_) + 3 * tooth(24, 0.3f) - 3);
                }
    }
    smooth();
    fuse();
}

// Which way each point looks.
void Farmer::smooth() {
    for (const Part& part : parts_) {
        const int row = part.around + 1;
        std::vector<V3> n(size_t(row * part.along));
        for (int j = 0; j < part.along; j++)
            for (int i = 0; i < part.around; i++) {
                auto at = [&](int y, int x) { return rest_[size_t(part.first + std::clamp(y, 0, part.along - 1) * row + (x + part.around) % part.around)].p; };
                V3 c = cross(at(j, i + 1) - at(j, i - 1), at(j + 1, i) - at(j - 1, i));
                const V3 way = rest_[size_t(part.first + j * row + i)].n;
                if (length(c) < 1e-4f) c = way;
                if (dot(c, way) < 0) c = c * -1;
                n[size_t(j * row + i)] = unit(c);
            }
        for (int j = 0; j < part.along; j++) {
            n[size_t(j * row + part.around)] = n[size_t(j * row)];
            for (int i = 0; i < row; i++) rest_[size_t(part.first + j * row + i)].n = n[size_t(j * row + i)];
        }
    }
}

// ---------------------------------------------------------------- one skin

namespace {
// How far a place is from a part's skin (inside: less than 0), smoothly, from the points of it that are near.
struct Skin {
    const Farmer::Point* q;
    size_t n;
    float far;                             // no farther than this
    V3 low;
    int nx, ny, nz;
    std::vector<uint32_t> first, all;
    static constexpr float CELL = 2;
    Skin(const Farmer::Point* q_, size_t n_, float far_) : q(q_), n(n_), far(far_) {
        V3 high = low = q[0].p;
        for (size_t i = 0; i < n; i++) low = {std::min(low.x, q[i].p.x), std::min(low.y, q[i].p.y), std::min(low.z, q[i].p.z)}, high = {std::max(high.x, q[i].p.x), std::max(high.y, q[i].p.y), std::max(high.z, q[i].p.z)};
        nx = int((high.x - low.x) / CELL) + 1, ny = int((high.y - low.y) / CELL) + 1, nz = int((high.z - low.z) / CELL) + 1;
        first.assign(size_t(nx) * size_t(ny) * size_t(nz) + 1, 0), all.resize(n);
        for (size_t i = 0; i < n; i++) first[cell(q[i].p) + 1]++;
        for (size_t i = 1; i < first.size(); i++) first[i] += first[i - 1];
        std::vector<uint32_t> next(first.begin(), first.end() - 1);
        for (size_t i = 0; i < n; i++) all[next[cell(q[i].p)]++] = uint32_t(i);
    }
    size_t cell(V3 p) const { return (size_t((p.z - low.z) / CELL) * size_t(ny) + size_t((p.y - low.y) / CELL)) * size_t(nx) + size_t((p.x - low.x) / CELL); }
    template <class F> void near(V3 p, float r, F f) const {
        auto from = [&](float v, float l) { return std::max(0, int(std::floor((v - r - l) / CELL))); };
        auto to = [&](float v, float l, int m) { return std::min(m - 1, int(std::floor((v + r - l) / CELL))); };
        for (int z = from(p.z, low.z); z <= to(p.z, low.z, nz); z++)
            for (int y = from(p.y, low.y); y <= to(p.y, low.y, ny); y++)
                for (int x = from(p.x, low.x); x <= to(p.x, low.x, nx); x++) {
                    const size_t c = (size_t(z) * size_t(ny) + size_t(y)) * size_t(nx) + size_t(x);
                    for (uint32_t i = first[c]; i < first[c + 1]; i++) f(q[all[i]]);
                }
    }
    // And which way is out.
    float at(V3 p, V3& way) const {
        float best = far * far;
        const Farmer::Point* is = nullptr;
        for (float r = CELL; !is && r < 2 * far; r *= 2)
            near(p, std::min(r, far), [&](const Farmer::Point& o) { const V3 d = p - o.p; if (const float l = dot(d, d); l < best) best = l, is = &o; });
        if (!is) return far;
        const float wide = 1.3f + 0.45f * std::sqrt(best), r = std::sqrt(best) + 1.6f * wide;
        float sum = 0, all_ = 0;
        V3 n_;
        near(p, r, [&](const Farmer::Point& o) {
            const V3 d = p - o.p;
            const float w = std::exp(-(dot(d, d) - best) / (wide * wide));
            sum += w * dot(d, o.n), all_ += w, n_ = n_ + o.n * w;
        });
        way = unit(n_);
        return std::clamp(sum / all_, -far, far);
    }
};
}  // namespace

// Where one part goes into another, the two become one skin: it runs over from one to the other in a hollow, looks the same way on
// both, and goes with the bones of both. (Each keeps its own points and its own place in the texture; the skins lie on each other there.)
void Farmer::fuse() {
    constexpr float LIFT = 1.05f;
    enum { BODY, HEAD_, KILT_, R_ARM_, L_ARM_, R_HAND_, L_HAND_, R_LEG_, L_LEG_, R_FOOT_, L_FOOT_ };
    auto from = [](float v, float a, float b) { const float q = std::clamp((v - a) / (b - a), 0.f, 1.f); return q * q * (3 - 2 * q); };
    // hollow: how wide it runs over; bend: how far the bones of the one take the other along; and how much of that there is at a place.
    struct Pair { int a, b, boneA, boneB; float hollow, bend; std::function<float(V3)> much; };
    const auto all = [](V3) { return 1.f; };
    const V3 head = resting(HEAD);
    const Pair pairs[] = {
        {BODY, R_ARM_, TORSO, R_ARM, 13, 14, all}, {BODY, L_ARM_, TORSO, L_ARM, 13, 14, all},
        {BODY, HEAD_, TORSO, HEAD, 8, 9, [=](V3 p) { return from(p.z - head.z, 5, -1); }},
        {R_ARM_, R_HAND_, R_FORE, R_HAND, 5, 7, all}, {L_ARM_, L_HAND_, L_FORE, L_HAND, 5, 7, all},
        {R_LEG_, R_FOOT_, R_SHIN, R_FOOT, 8, 9, all}, {L_LEG_, L_FOOT_, L_SHIN, L_FOOT, 8, 9, all},
    };
    // With his arms lifted, away from his sides.
    Stance lifted;
    lifted.turn[R_ARM] = {0, 0, LIFT}, lifted.turn[L_ARM] = {0, 0, -LIFT};
    const Skinner bones(lifted);
    const std::vector<Point> was = posed(lifted);
    std::vector<Point> now = was;
    for (const Pair& pair : pairs) {
        const Part *part[2] = {&parts_[size_t(pair.a)], &parts_[size_t(pair.b)]};
        const int bone[2] = {pair.boneA, pair.boneB};
        const float far = pair.bend + 3;
        std::vector<Skin> skins;
        for (const Part* p : part) skins.emplace_back(&was[size_t(p->first)], size_t(p->along) * size_t(p->around + 1), far);
        for (int own = 0; own < 2; own++) {
            const Skin &a = skins[size_t(own)], &b = skins[size_t(1 - own)];
            spread(size_t(part[own]->along), [&](size_t j) {
                const size_t row = size_t(part[own]->around) + 1;
                for (size_t i = size_t(part[own]->first) + j * row; i < size_t(part[own]->first) + (j + 1) * row; i++) {
                    V3 na, nb, n, p = was[i].p;
                    const float much = pair.much(p), deep = b.at(p, nb);
                    if (much <= 0 || deep >= far) continue;
                    auto go = [&](float farther) {       // how much with the other's bones: by the place alone, so that both skins do the same
                        const float k = from(0.5f - 0.5f * farther / pair.bend, 0, 1) * much;
                        if (k <= 0) return;
                        Bone& o = bones_[i];
                        const int slot = o.much[0] > 0 ? 1 : 0;
                        o.to[slot] = bone[1 - own], o.much[slot] = std::min(k, 1 - (slot ? o.much[0] : 0.f));
                    };
                    const float K = pair.hollow * much;
                    if (deep > K || deep < -7) {
                        go(deep);
                        continue;
                    }
                    float share = 0;
                    for (int again = 0; again < 5; again++) {
                        const float da = a.at(p, na), db = b.at(p, nb), h = std::max(0.f, K - std::fabs(da - db)) / K;
                        const float f = std::min(da, db) - h * h * K * 0.25f, t = da < db ? 1 - 0.5f * h : 0.5f * h;
                        n = na * t + nb * (1 - t), share = h;
                        p = p - unit(n) * (std::clamp(f, -2.f, 2.f) / std::max(0.35f, length(n)));
                    }
                    n = unit(n);
                    const float under = std::max(0.f, -deep), stay = from(under, 6.5f, 3.5f), now_ = b.at(p, nb) - a.at(p, na);   // (past the seam it goes on a little beneath the other)
                    go(deep + (now_ - deep) * stay);
                    p = p - n * (0.12f * under);
                    now[i].p = mix(was[i].p, p, stay), now[i].n = unit(mix(was[i].n, n, stay * std::min(1.f, share * 4)));
                }
            });
        }
    }
    // And down again: where each point has to be to come out there.
    for (size_t i = 0; i < now.size(); i++) {
        if (bones_[i].much[0] <= 0) continue;
        const V3 o = bones.both({{}, {0, 1, 0}}, bones_[i]).p;
        V3 c[3];
        for (int k = 0; k < 3; k++) c[k] = bones.both({{float(k == 0), float(k == 1), float(k == 2)}, {0, 1, 0}}, bones_[i]).p - o;
        const V3 yz = cross(c[1], c[2]), zx = cross(c[2], c[0]), xy = cross(c[0], c[1]);
        const float whole = 1 / dot(c[0], yz);
        auto back = [&](V3 p) { return V3{dot(yz, p) * whole, dot(zx, p) * whole, dot(xy, p) * whole}; };
        rest_[i] = {back(now[i].p - o), unit(back(now[i].n))};
    }
}

// ---------------------------------------------------------------- his skin

namespace {
// Triangles on a picture w x h whose pixels are `scale` to one of the screen's: put(pixel, z, the shares of the three corners).
template <class F> void lay(const std::vector<Seen>& p, const std::vector<uint32_t>& tri, size_t from, size_t to, float scale, int w, int h, F put) {
    for (size_t t = from; t < to; t += 3) {
        const Seen &a = p[tri[t]], &b = p[tri[t + 1]], &c = p[tri[t + 2]];
        const float ax = a.x * scale, ay = a.y * scale, bx = b.x * scale, by = b.y * scale, cx = c.x * scale, cy = c.y * scale;
        const float area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
        if (std::fabs(area) < 1e-6f) continue;
        const int x0 = std::max(0, int(std::floor(std::min({ax, bx, cx}) - 0.5f))), x1 = std::min(w - 1, int(std::ceil(std::max({ax, bx, cx}))));
        const int y0 = std::max(0, int(std::floor(std::min({ay, by, cy}) - 0.5f))), y1 = std::min(h - 1, int(std::ceil(std::max({ay, by, cy}))));
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                const float kb = ((px - ax) * (cy - ay) - (cx - ax) * (py - ay)) / area, kc = ((bx - ax) * (py - ay) - (px - ax) * (by - ay)) / area, ka = 1 - kb - kc;
                if (ka < -1e-4f || kb < -1e-4f || kc < -1e-4f) continue;
                put(size_t(y) * size_t(w) + size_t(x), ka * a.z + kb * b.z + kc * c.z, ka, kb, kc);
            }
    }
}
constexpr int SIZE = 2048, BORDER = 6, BEST = 4;
}  // namespace

void Farmer::paint(const Film& film) {
    // Each part's place in the texture: around it from left to right.
    places.resize(rest_.size());
    int left = 0, top = 0, high = 0;
    for (size_t n = 0; n < parts_.size(); n++) {
        Part& p = parts_[n];
        const Shape& s = shapes()[n];
        const int row = p.around + 1;
        std::vector<float> down(size_t(p.along), 0.f);
        float round = 0;
        for (int j = 0; j < p.along; j++) {
            float all = 0, on = 0;
            for (int i = 0; i < p.around; i++) {
                all += length(rest_[size_t(p.first + j * row + i + 1)].p - rest_[size_t(p.first + j * row + i)].p);
                if (j) on += length(rest_[size_t(p.first + j * row + i)].p - rest_[size_t(p.first + (j - 1) * row + i)].p);
            }
            if (s.bone != KILT || j < p.along - 9) round = std::max(round, all);   // (not the teeth of its hem)
            if (j) down[size_t(j)] = down[size_t(j - 1)] + std::max(0.05f, on / float(p.around));
        }
        p.w = int(round * s.detail) + 2, p.h = int(down.back() * s.detail) + 2;
        if (left + p.w + 2 * BORDER > SIZE) left = 0, top += high, high = 0;
        p.x = left + BORDER, p.y = top + BORDER;
        left += p.w + 2 * BORDER, high = std::max(high, p.h + 2 * BORDER);
        if (top + high > SIZE) throw std::runtime_error("the farmer's skin is too large");
        for (int j = 0; j < p.along; j++)
            for (int i = 0; i < row; i++)
                places[size_t(p.first + j * row + i)] = {(float(p.x) + 0.5f + float(i) / float(p.around) * float(p.w - 1)) / SIZE, (float(p.y) + 0.5f + down[size_t(j)] / down.back() * float(p.h - 1)) / SIZE};
    }
    // Which points each spot of the texture lies between.
    struct Spot { uint32_t a, row; float u, v; };
    std::vector<Spot> spots(size_t(SIZE) * SIZE, Spot{0, 0, 0, 0});
    for (const Part& p : parts_) {
        const int row = p.around + 1;
        for (int y = 0; y < p.h; y++) {
            const float at = (float(p.y + y) + 0.5f) / SIZE;
            int j = 0;
            while (j + 2 < p.along && places[size_t(p.first + (j + 1) * row)].v <= at) j++;
            const float a = places[size_t(p.first + j * row)].v, b = places[size_t(p.first + (j + 1) * row)].v;
            for (int x = 0; x < p.w; x++) {
                const float u = float(x) / float(p.w - 1) * float(p.around);
                const int i = std::min(int(u), p.around - 1);
                spots[size_t(p.y + y) * SIZE + size_t(p.x + x)] = {uint32_t(p.first + j * row + i), uint32_t(row), u - float(i), std::clamp((at - a) / (b - a), 0.f, 1.f)};
            }
        }
    }
    std::vector<uint32_t> used;
    for (size_t i = 0; i < spots.size(); i++) if (spots[i].row) used.push_back(uint32_t(i));

    struct Sum { float r = 0, g = 0, b = 0, w = 0; };
    std::vector<Sum> total(used.size()), before;
    std::vector<std::vector<Point>> frames;
    for (int f = 0; f < FRAMES; f++) frames.push_back(posed(walking(float(f) / FRAMES)));
    const float neck = resting(TORSO).y + 24, chin = resting(HEAD).y + 3, front = resting(HEAD).z + 4;
    // Mostly from a few pictures one after the other, as no two have him quite alike: all together would blur.
    float mostly[FRAMES];
    for (int f = 0; f < FRAMES; f++) {
        const float off = std::remainder(float(f - BEST), float(FRAMES));
        mostly[f] = 0.004f + std::exp(-off * off / 0.8f);
    }
    for (int pass = 0; pass < 2; pass++) {
        before = total;
        std::fill(total.begin(), total.end(), Sum{});
        std::atomic<int> next{0};
        std::mutex one;
        std::vector<std::thread> threads;
        for (int t = std::clamp(int(std::thread::hardware_concurrency()), 1, 8); t > 0; t--)
            threads.emplace_back([&] {
                std::vector<Sum> own(used.size());
                std::vector<Seen> seen(rest_.size());
                std::vector<float> face(rest_.size()), deep;
                for (int v; (v = next++) < FRAMES * SIDES;) {
                    const Sheet& sheet_ = film.walk[size_t(v)];
                    const Eye eye(v / FRAMES);
                    const std::vector<Point>& p = frames[size_t(v % FRAMES)];
                    if (!sheet_.w) continue;
                    for (size_t i = 0; i < p.size(); i++) seen[i] = eye.see(p[i].p), face[i] = dot(p[i].n, unit(eye.at() - p[i].p));
                    deep.assign(640 * 400, 1e9f);
                    lay(seen, tri, 0, tri.size(), 2, 640, 400, [&](size_t i, float z, float, float, float) { deep[i] = std::min(deep[i], z); });
                    for (size_t k = 0; k < used.size(); k++) {
                        const Spot& s = spots[used[k]];
                        const uint32_t q[4] = {s.a, s.a + 1, s.a + s.row, s.a + s.row + 1};
                        const float w[4] = {(1 - s.u) * (1 - s.v), s.u * (1 - s.v), (1 - s.u) * s.v, s.u * s.v};
                        float f = 0, x = 0, y = 0, z = 0;
                        for (int i = 0; i < 4; i++) f += w[i] * face[q[i]];
                        if (f < 0.2f) continue;
                        for (int i = 0; i < 4; i++) x += w[i] * seen[q[i]].x, y += w[i] * seen[q[i]].y, z += w[i] * seen[q[i]].z;
                        const int dx = int(x * 2), dy = int(y * 2);
                        if (dx < 1 || dy < 1 || dx >= 639 || dy >= 399) continue;
                        const size_t at = size_t(dy) * 640 + size_t(dx);
                        if (z > std::min({deep[at], deep[at - 1], deep[at + 1], deep[at - 640], deep[at + 640]}) + 1.6f) continue;
                        V3 c, e;
                        if (sheet_.at(x, y, c) < 0.97f || sheet_.off[size_t(y) * 320 + size_t(x)] > -0.9f) continue;
                        if (bones_[s.a].a == TORSO && rest_[s.a].p.y > neck && c.x - c.z < 30) continue;   // his beard, not his neck
                        if (bones_[s.a].a == HEAD && rest_[s.a].p.y < chin && rest_[s.a].p.z > front && c.x - c.z > 24) continue;   // and the other way about
                        float much = f * f * f * f;
                        if (pass) {   // what most of the pictures have there, and more of those that look at it straightest
                            const Sum& b = before[k];
                            const V3 d = c - V3{b.r, b.g, b.b} * (1 / b.w);
                            much *= std::exp(-dot(d, d) / (2 * 45 * 45)) * much * mostly[v % FRAMES];
                        }
                        own[k].r += c.x * much, own[k].g += c.y * much, own[k].b += c.z * much, own[k].w += much;
                    }
                }
                std::lock_guard<std::mutex> l(one);
                for (size_t k = 0; k < own.size(); k++) total[k].r += own[k].r, total[k].g += own[k].g, total[k].b += own[k].b, total[k].w += own[k].w;
            });
        for (auto& t : threads) t.join();
    }
    std::vector<V3> skin(size_t(SIZE) * SIZE);
    std::vector<float> sure(size_t(SIZE) * SIZE, 0.f);
    auto softer = [](int bone) { return bone == TORSO || bone == R_ARM || bone == L_ARM; };     // (bare skin: rather too little than what isn't his)
    for (size_t k = 0; k < used.size(); k++)
        if (total[k].w > (softer(bones_[spots[used[k]].a].a) ? 0.1f : 0.02f)) skin[used[k]] = V3{total[k].r, total[k].g, total[k].b} * (1 / total[k].w), sure[used[k]] = 1;
    // The wood: long grain, and paler where he has cut it.
    const Part& stick = parts_.back();
    auto noise = [](float x) { const float i = std::floor(x), f = x - i, a = std::sin(i * 127.1f) * 43758.5f, b = std::sin((i + 1) * 127.1f) * 43758.5f; return (a - std::floor(a)) * (1 - f) + (b - std::floor(b)) * f; };
    for (int y = 0; y < stick.h; y++)
        for (int x = 0; x < stick.w; x++) {
            const float on = float(y) / float(stick.h), round = float(x) / float(stick.w), g = 0.6f * noise(round * 26 + 0.7f * std::sin(on * 9)) + 0.4f * noise(round * 61 + on * 3);
            const float cut = std::clamp((on - 0.62f + 0.12f * noise(round * 9)) * 9, 0.f, 1.f);
            const size_t k = size_t(stick.y + y) * SIZE + size_t(stick.x + x);
            skin[k] = mix(V3{96, 62, 36}, V3{176, 134, 88}, cut) * (0.62f + 0.5f * g), sure[k] = 1;
        }
    // His face, from the picture of it close to, as bright as the others have it.
    if (film.face.w) {
        const V3 joint = resting(HEAD);
        std::vector<std::pair<uint32_t, V3>> found;
        std::vector<float> much;
        V3 small, big;
        for (uint32_t k : used) {
            const Spot& s = spots[k];
            if (bones_[s.a].a != HEAD) continue;
            const uint32_t q[4] = {s.a, s.a + 1, s.a + s.row, s.a + s.row + 1};
            const float w[4] = {(1 - s.u) * (1 - s.v), s.u * (1 - s.v), (1 - s.u) * s.v, s.u * s.v};
            V3 at, n;
            for (int i = 0; i < 4; i++) at = at + rest_[q[i]].p * w[i], n = n + rest_[q[i]].n * w[i];
            const float f = std::clamp((n.z - 0.20f) / 0.35f, 0.f, 1.f) * std::clamp((at.z - joint.z - 2.5f) / 5, 0.f, 1.f);
            const Seen e = onFace(at - joint);
            V3 c;
            if (f <= 0 || film.face.at(e.x, e.y, c) < 0.9f || (at.y < joint.y + 3 && c.x - c.z > 24)) continue;   // (nor his chest, under his beard)
            found.push_back({k, c}), much.push_back(f * f * (3 - 2 * f));
            if (sure[k] > 0) small = small + skin[k], big = big + c;
        }
        const V3 as{small.x / std::max(1.f, big.x), small.y / std::max(1.f, big.y), small.z / std::max(1.f, big.z)};
        for (size_t i = 0; i < found.size() && big.x > 0; i++) {
            const V3 c = found[i].second, own{c.x * as.x, c.y * as.y, c.z * as.z};
            const uint32_t k = found[i].first;
            skin[k] = sure[k] > 0 ? mix(skin[k], own, much[i]) : own, sure[k] = 1;
        }
    }
    // No picture looks down on his head: there it is as at the top of his forehead and all round, with a little of its own grain.
    {
        const Part& p = parts_[1];
        const float joint = resting(HEAD).y;
        auto high = [&](int y) { const Spot& s = spots[size_t(p.y + y) * SIZE + size_t(p.x)]; return rest_[s.a].p.y + (rest_[s.a + s.row].p.y - rest_[s.a].p.y) * s.v - joint; };
        int from = 0;
        while (from + 1 < p.h && high(from) > 18.2f) from++;
        std::vector<V3> edge(size_t(p.w));
        V3 all;
        float n = 0;
        for (int x = 0; x < p.w; x++) {
            V3 sum;
            float m = 0;
            for (int y = from; y < from + 12; y++)
                for (int i = -40; i <= 40; i += 4)
                    if (const size_t k = size_t(p.y + y) * SIZE + size_t(p.x + (x + i + p.w) % p.w); sure[k] > 0) sum = sum + skin[k], m++;
            if (m > 0) edge[size_t(x)] = sum * (1 / m), all = all + edge[size_t(x)], n++;
        }
        all = all * (1 / std::max(1.f, n));
        for (int y = 0; y < from; y++)
            for (int x = 0; x < p.w; x++) {
                const size_t k = size_t(p.y + y) * SIZE + size_t(p.x + x);
                const float h = high(y), k0 = std::clamp((h - 18.2f) / 1.3f, 0.f, 1.f), k1 = std::clamp((h - 19) / 3, 0.f, 1.f);
                const V3 e = edge[size_t(x)].x > 0 ? edge[size_t(x)] : all;
                const float a = 2 * PI * float(x) / float(p.w), at = 23.5f - h, grain = 0.96f + 0.08f * noise(std::cos(a) * at * 1.3f + 40 + 3 * noise(std::sin(a) * at * 1.1f + 20));
                skin[k] = mix(sure[k] > 0 ? skin[k] : e, mix(e, all, k1) * grain, sure[k] > 0 ? k0 : 1), sure[k] = 1;
            }
    }
    // What no picture shows: from round about.
    for (const Part& p : parts_) {
        std::vector<V3> c(size_t(p.w * p.h));
        std::vector<uint8_t> is(c.size());
        for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) if (sure[size_t(p.y + y) * SIZE + size_t(p.x + x)] > 0) c[size_t(y * p.w + x)] = skin[size_t(p.y + y) * SIZE + size_t(p.x + x)], is[size_t(y * p.w + x)] = 1;
        for (bool more = true; more;) {
            more = false;
            std::vector<uint8_t> now = is;
            for (int y = 0; y < p.h; y++)
                for (int x = 0; x < p.w; x++) {
                    if (is[size_t(y * p.w + x)]) continue;
                    V3 sum;
                    float n = 0;
                    for (int j = std::max(0, y - 1); j <= std::min(p.h - 1, y + 1); j++)
                        for (int i = x - 1; i <= x + 1; i++)
                            if (const size_t k = size_t(j * p.w + (i + p.w) % p.w); is[k]) sum = sum + c[k], n++;
                    if (n > 0) c[size_t(y * p.w + x)] = sum * (1 / n), now[size_t(y * p.w + x)] = 1, more = true;
                }
            is.swap(now);
        }
        for (int step : {9, 7, 5, 4, 3, 2, 2, 1, 1, 1}) {      // softly
            const std::vector<V3> old = c;
            for (int y = 0; y < p.h; y++)
                for (int x = 0; x < p.w; x++) {
                    if (sure[size_t(p.y + y) * SIZE + size_t(p.x + x)] > 0) continue;
                    auto at = [&](int j, int i) { return old[size_t(std::clamp(j, 0, p.h - 1) * p.w + (i + p.w) % p.w)]; };
                    c[size_t(y * p.w + x)] = (at(y, x) * 2 + at(y - step, x) + at(y + step, x) + at(y, x - step) + at(y, x + step)) * (1 / 6.f);
                }
        }
        for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) skin[size_t(p.y + y) * SIZE + size_t(p.x + x)] = c[size_t(y * p.w + x)];
    }
    // Where two parts are one skin, one colour: what the ones round about differ by goes, half on either side.
    // (Not what only seems so, though, where no picture shows it.)
    std::vector<V3> has(rest_.size()), more(rest_.size());
    std::vector<float> seen(rest_.size());
    for (size_t i = 0; i < has.size(); i++) {
        const size_t k = size_t(places[i].v * SIZE) * SIZE + size_t(places[i].u * SIZE);
        has[i] = skin[k], seen[i] = sure[k] > 0 ? 1.f : 0.02f;
    }
    for (size_t own = 0; own < parts_.size(); own++) {
        const Part& p = parts_[own];
        for (size_t other = 0; other < parts_.size(); other++) {
            const Part& o = parts_[other];
            const Shape &a = shapes()[own], &b = shapes()[other];
            if (own == other || a.bone == R_HAND || a.bone == L_HAND || b.bone == R_HAND || b.bone == L_HAND || b.bone == KILT) continue;   // (there his cuffs end)
            auto slot = [&](size_t i) { for (int k = 0; k < 2; k++) if (bones_[i].much[k] > 0 && (bones_[i].to[k] == b.bone || bones_[i].to[k] == b.second)) return k; return -1; };
            const size_t first = size_t(p.first), n = size_t(p.along) * size_t(p.around + 1);
            bool any = false;
            for (size_t i = first; i < first + n && !any; i++) any = slot(i) >= 0;
            if (!any) continue;
            const Skin here(&rest_[first], n, 6), there(&rest_[size_t(o.first)], size_t(o.along) * size_t(o.around + 1), 6);
            auto mean = [&](const Skin& s, V3 at, V3& c, float& is, bool any_) {
                float all = 0, sum = 0;
                c = {};
                s.near(at, 4.5f, [&](const Point& q) { const V3 d = at - q.p; const size_t k = size_t(&q - rest_.data()); const float w = std::exp(-dot(d, d) / 5), v = any_ ? w : w * seen[k]; c = c + has[k] * v, all += v, sum += w, is += w * seen[k]; });
                if (all > 0) c = c * (1 / all), is /= sum;
                return sum > 1;
            };
            spread(n, [&](size_t k) {
                const size_t i = first + k;
                const int at = slot(i);
                V3 c, d;
                float a_ = 0, b_ = 0;
                if (at < 0 || !mean(here, rest_[i].p, c, a_, true) || !mean(there, rest_[i].p, d, b_, false)) return;
                const float m = bones_[i].much[at];
                more[i] = more[i] + (d - c) * (m * b_ / (m * b_ + (1 - m) * a_ + 1e-4f));
            });
        }
    }
    for (uint32_t k : used) {
        const Spot& s = spots[k];
        skin[k] = skin[k] + (more[s.a] * (1 - s.u) + more[s.a + 1] * s.u) * (1 - s.v) + (more[s.a + s.row] * (1 - s.u) + more[s.a + s.row + 1] * s.u) * s.v;
    }
    atlas.size = SIZE, atlas.px.assign(size_t(SIZE) * SIZE, 0xFF000000u);
    for (const Part& p : parts_)
        for (int y = -BORDER; y < p.h + BORDER; y++)
            for (int x = -BORDER; x < p.w + BORDER; x++) {
                const V3 c = skin[size_t(p.y + std::clamp(y, 0, p.h - 1)) * SIZE + size_t(p.x + (x + p.w) % p.w)];
                auto b = [](float v) { return uint32_t(std::clamp(v + 0.5f, 0.f, 255.f)); };
                atlas.px[size_t(p.y + y) * SIZE + size_t(p.x + x)] = 0xFF000000u | b(c.z) << 16 | b(c.y) << 8 | b(c.x);
            }
}

// ---------------------------------------------------------------- his ways to stand

Stance blend(const Stance& a, const Stance& b, float k) {
    Stance s;
    for (int i = 0; i < BONES; i++) s.turn[i] = mix(a.turn[i], b.turn[i], k);
    s.at = mix(a.at, b.at, k), s.swingX = a.swingX + (b.swingX - a.swingX) * k, s.swingZ = a.swingZ + (b.swingZ - a.swingZ) * k, s.wood = a.wood + (b.wood - a.wood) * k, s.jaw = a.jaw + (b.jaw - a.jaw) * k, s.brow = a.brow + (b.brow - a.brow) * k, s.sink = a.sink + (b.sink - a.sink) * k;
    return s;
}

namespace {
template <int N> Stance wave(const short (&turn)[N][BONES][3], const short (&at)[N][5], float phase) {
    Stance s;
    for (int h = 0; h < N; h++) {
        const float a = 2 * PI * phase * float((h + 1) / 2), k = !h ? 1 : h & 1 ? std::cos(a) : std::sin(a);
        for (int i = 0; i < BONES; i++) s.turn[i] = s.turn[i] + V3{float(turn[h][i][0]), float(turn[h][i][1]), float(turn[h][i][2])} * (k / 1000);
        s.at = s.at + V3{float(at[h][0]), float(at[h][1]), float(at[h][2])} * (k / 100);
        s.swingX += float(at[h][3]) * k / 100, s.swingZ += float(at[h][4]) * k / 100;
    }
    return s;
}
}  // namespace
Stance Farmer::walking(float phase) { return wave(WALK, WALK_AT, phase); }
Stance Farmer::carving(float phase) {
    Stance s = wave(STAND, STAND_AT, phase);
    s.wood = 1, s.sink = 3.5f;
    return s;
}
float Farmer::stride() {   // as far as the foot he stands on goes back under him
    static const float all = [] {
        constexpr int N = 68;
        Bones b[N];
        for (int i = 0; i < N; i++) b[i] = set(walking(float(i) / N));
        float sum = 0;
        for (int i = 0; i < N; i++) {
            const int foot = b[i].at[R_FOOT].y < b[i].at[L_FOOT].y ? R_FOOT : L_FOOT;
            sum += b[i].at[foot].z - b[(i + 1) % N].at[foot].z;
        }
        return sum;
    }();
    return all;
}

std::vector<Farmer::Point> Farmer::pose(const Stance& s) const { return posed(s, NECK); }

std::vector<uint8_t> Farmer::pack() const {
    std::vector<uint8_t> d;
    auto add = [&](const void* p, size_t n) { d.insert(d.end(), static_cast<const uint8_t*>(p), static_cast<const uint8_t*>(p) + n); };
    add(rest_.data(), rest_.size() * sizeof(Point)), add(places.data(), places.size() * sizeof(Place)), add(bones_.data(), bones_.size() * sizeof(Bone));
    for (const Part& p : parts_) {          // where each is on the skin
        const int32_t at[4] = {p.x, p.y, p.w, p.h};
        add(at, sizeof at);
    }
    return d;
}
bool Farmer::unpack(const std::vector<uint8_t>& d) {
    const size_t a = rest_.size() * sizeof(Point), b = rest_.size() * sizeof(Place), c = bones_.size() * sizeof(Bone);
    if (d.size() != a + b + c + parts_.size() * 16) return false;
    places.resize(rest_.size());
    std::memcpy(static_cast<void*>(rest_.data()), d.data(), a), std::memcpy(static_cast<void*>(places.data()), d.data() + a, b), std::memcpy(static_cast<void*>(bones_.data()), d.data() + a + b, c);
    for (size_t i = 0; i < parts_.size(); i++) {
        int32_t at[4];
        std::memcpy(at, d.data() + a + b + c + i * 16, 16);
        parts_[i].x = at[0], parts_[i].y = at[1], parts_[i].w = at[2], parts_[i].h = at[3];
    }
    return true;
}

std::unique_ptr<Farmer> Farmer::make(const dl::Resources& res, const std::string& keep, bool again) {
    const auto walk = res.tryLoad(std::string(WALKS) + ".HNM");
    if (!walk) return nullptr;
    const auto face = res.tryLoad(std::string(FACE) + ".LIP");
    const dl::Hnm walks(*walk);
    if (walks.frameCount() < FRAMES * SIDES) return nullptr;
    bigview::Pack packs[2];
    packs[0].read(res.findBeside(bigview::kPeople2, false, {"."})), packs[1].read(res.findBeside(bigview::kPeople, false, {"."}));

    std::unique_ptr<Farmer> f(new Farmer);
    f->build();
    Mark mark;
    mark.add(DL3D_FARMER, sizeof DL3D_FARMER);      // (CMakeLists.txt makes it from the sources)
    mark.add(walk->data(), walk->size());
    if (face) mark.add(face->data(), face->size());
    for (const bigview::Pack& p : packs)
        for (int i = 0; i <= FRAMES * SIDES; i++) {
            const bigview::Place at = i < FRAMES * SIDES ? p.find(WALKS, size_t(i)) : p.find(FACE, 0);
            mark.add(at.at), mark.add(at.size);
        }
    std::vector<uint8_t> more;
    f->kept = !keep.empty() && !again && loadPainting(keep, mark.n, f->atlas, f->large, &more) && f->unpack(more);
    if (f->kept) {
        f->findFace();
        return f;
    }

    const std::unique_ptr<dl::Hnm> talks(face ? new dl::Hnm(*face) : nullptr);
    const Film film = readFilm(walks, talks.get(), packs);
    f->large = film.large;
    f->hew(film);
    f->paint(film);
    f->findFace();
    if (!keep.empty() && !savePainting(keep, mark.n, f->atlas, f->large, f->pack())) std::fprintf(stderr, "Can't write %s\n", keep.c_str());
    return f;
}

// ---------------------------------------------------------------- how he talks

// His face is always the same picture; the skin moves, as a real one does.
constexpr float LIPS = 3.7f, LIPS_UP = 0.03f, MOUTH = 3.4f;     // the line between them, and half its width
float lipsAt(float x) { return LIPS + LIPS_UP * x * x; }

void Farmer::findFace() {
    jaw_.clear(), brows_.clear();
    const Part& p = parts_[1];
    const V3 joint = resting(HEAD);
    auto from = [](float v, float a, float b) { const float q = std::clamp((v - a) / (b - a), 0.f, 1.f); return q * q * (3 - 2 * q); };
    for (uint32_t i = uint32_t(p.first); i < uint32_t(p.first + p.along * (p.around + 1)); i++) {
        const V3 d = rest_[i].p - joint;
        // All of his beard below the mouth, and a little of his cheeks: sharp at his lips, stretched beside them.
        const float x = std::fabs(d.x - SKULL_X), line = lipsAt(x), soft = 0.16f + 2.6f * from(x, MOUTH * 0.45f, MOUTH * 1.7f);
        const float much = from(d.y, line + soft, line - soft) * from(d.z, 1, 7) * (1 - 0.35f * from(x, 5, 9.5f)) * (1 - bones_[i].much[0]);
        if (much > 0.002f) jaw_.push_back({i, much});
        const float up = from(d.y, 12.6f, 14.1f) * from(d.y, 19.5f, 15.2f) * from(d.z, 3, 8) * from(x, 9.5f, 7);
        if (up > 0.002f) brows_.push_back({i, up});
    }
}

Farmer::Mouth Farmer::mouth() const {
    constexpr int STEPS = 6;
    Mouth out;
    if (atlas.px.empty()) return out;
    struct At { int x, y; float much; };
    std::vector<At> at;
    const Part& p = parts_[1];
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
            const float side = std::fabs(d.x - SKULL_X), off = std::fabs(d.y - lipsAt(side)), much = std::clamp((0.24f - off) / 0.12f, 0.f, 1.f) * std::clamp((MOUTH - side) / 1.2f, 0.f, 1.f);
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
            to = 0xFF000000u | b(0, 44) | b(8, 20) | b(16, 17);
        }
    return out;
}

// ---------------------------------------------------------------- what he does

void Life::step(float dt, V3 you) {
    const V3 d{you.x - at.x, 0, you.z - at.z};
    const float far = length(d);
    const bool near = far < 430;
    clock_ += dt;
    talk_ += ((talks ? 1.f : 0.f) - talk_) * (1 - std::exp(-dt * 4)), work_ += dt * (1 - talk_);
    stress_ += ((talks ? loud : 0.f) - stress_) * (1 - std::exp(-dt * 6));
    // Now and then to the other of his two spots, if nobody is about.
    const V3 way{spots_[to_].x - at.x, 0, spots_[to_].z - at.z};
    const bool there = length(way) < 6;
    if (near) waited_ = std::min(waited_, 8.f);
    else if (there && (waited_ += dt) > 17) waited_ = 0, to_ ^= 1;
    const bool walks = !near && !there;
    const float want = near ? std::atan2(d.x, d.z) : walks ? std::atan2(way.x, way.z) : yaws_[to_], off = std::remainder(want - yaw, 2 * PI);
    // He turns on the spot, with small steps, once it is worth it; the rest his head does.
    const bool turns = std::fabs(off) > (turning_ > 0.05f || walks ? 0.03f : talks ? 0.2f : 0.6f) && (near || walks || std::fabs(off) > 0.05f);
    auto go = [&](float& v, float to, float speed) { v += std::clamp(to - v, -speed * dt, speed * dt); };
    go(turning_, turns ? 1.f : 0.f, 3.5f);
    yaw += std::clamp(off, -1.9f * dt, 1.9f * dt) * turning_;
    go(going_, walks && std::fabs(off) < 0.5f ? 1.f : 0.f, 2.6f);
    const float pace = 0.62f;               // double steps a second
    if (going_ > 0 || turning_ > 0) phase_ += dt * pace * std::max(going_, turning_ * 1.1f), phase_ -= std::floor(phase_);
    const float on = std::min(Farmer::stride() * pace * going_ * dt, length(way));
    if (on > 0) at = at + V3{std::sin(yaw), 0, std::cos(yaw)} * on;
    // He looks at whoever is near.
    const float seen = std::remainder(std::atan2(d.x, d.z) - yaw, 2 * PI);
    const bool looks = far < 900 && std::fabs(seen) < 1.7f;
    const float ease = 1 - std::exp(-dt * 5);
    headYaw_ += ((looks ? std::clamp(seen, -1.f, 1.f) : 0.f) - headYaw_) * ease;
    headPitch_ += ((looks ? 0.f : 0.16f) - headPitch_) * ease;      // (else at what he does)
}

std::vector<Farmer::Point> Life::now(const Farmer& f, const std::function<float(float, float)>& ground) {
    const float g = going_ * going_ * (3 - 2 * going_), t = std::max(g, 0.55f * turning_);
    const Stance walk = Farmer::walking(phase_), carve = Farmer::carving(work_ / 2.8f - std::floor(work_ / 2.8f));
    Stance s = blend(carve, walk, g);
    for (int i : {R_THIGH, R_SHIN, R_FOOT, L_THIGH, L_SHIN, L_FOOT}) s.turn[i] = mix(carve.turn[i], walk.turn[i], t);
    const float clear = 0.8f * g * (1 - g);      // between the two his hands go round his hips, not through them
    s.turn[R_ARM].z += clear, s.turn[L_ARM].z -= clear;
    s.turn[HEAD] = s.turn[HEAD] + V3{headPitch_ * (1 - g), headYaw_ * 0.8f, 0};
    s.turn[TORSO].y += headYaw_ * 0.2f;
    if (talk_ > 0.001f) {        // he nods with what he stresses, and the knife goes with it
        s.turn[HEAD] = s.turn[HEAD] + V3{0.05f * std::sin(clock_ * 1.7f) + 0.13f * stress_ - 0.03f, 0.07f * std::sin(clock_ * 1.13f), 0.05f * std::sin(clock_ * 0.83f + 1)} * talk_;
        s.turn[TORSO] = s.turn[TORSO] + V3{0.02f * std::sin(clock_ * 0.9f), 0.04f * std::sin(clock_ * 0.71f), 0} * talk_;
        s.turn[R_FORE] = s.turn[R_FORE] + V3{-0.22f * stress_ - 0.05f * std::sin(clock_ * 1.31f), 0, 0} * talk_;
        s.turn[L_FORE] = s.turn[L_FORE] + V3{0.12f - 0.08f * stress_, 0, 0} * talk_;
    }
    s.jaw = 0.10f * jaw, s.brow = brow;
    std::vector<Farmer::Point> p = f.pose(s);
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
