#include "skeleton.h"
#include "tomb.h"
#include <cstring>

namespace {
constexpr float THIGH = 37, SHANK = 40, ANKLE = 7, UPPER = 26, FORE = 26.5f;
constexpr Turn STRAIGHT{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
// Where each bone's joint is as he stands straight, in his own units (he is 168 high).
const std::array<V3, Skeleton::MANY> JOINT = {{{0, 84, 0}, {0, 84, 0}, {0, 84, 0}, {0, 96, -5}, {0, 138, -2}, {21, 130, -3}, {21, 130 - UPPER, -3}, {-21, 130, -3}, {-21, 130 - UPPER, -3}, {9, 104, 19},
    {9.5f, 84, 0}, {9.5f, 84 - THIGH, 0}, {9.5f, ANKLE, 0}, {-9.5f, 84, 0}, {-9.5f, 84 - THIGH, 0}, {-9.5f, ANKLE, 0}}};
constexpr float GRIP = -33;                          // on the axe: his right hand is at 0, his left there
const V3 WRIST{0, 2.5f, -8};                         // from the shaft to either hand's wrist

float ease(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }

// The stuffs he is of, each a square of the texture.
enum Tile { BONE_, STEEL, LEATHER, COPPER, CLOTH_, BLACK, TILES };
constexpr int SIZE = 1536, SIDE = 512;
constexpr float DOTS = 5;                            // of the texture, a unit

float noise(int x, int y, uint32_t seed) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xFFFF) / 65535;
}
float smooth(float x, float y, uint32_t seed) {
    const int ix = int(std::floor(x)), iy = int(std::floor(y));
    const float a = ease(x - float(ix)), b = ease(y - float(iy));
    return (noise(ix, iy, seed) * (1 - a) + noise(ix + 1, iy, seed) * a) * (1 - b) + (noise(ix, iy + 1, seed) * (1 - a) + noise(ix + 1, iy + 1, seed) * a) * b;
}
float rough(float x, float y, uint32_t seed, int times) {
    float sum = 0, much = 0.5f, all = 0;
    for (int i = 0; i < times; i++) sum += much * smooth(x, y, seed + uint32_t(i)), all += much, much *= 0.55f, x *= 2.03f, y *= 2.03f;
    return sum / all;
}
// How light each stuff is at a point of its square: only which is lighter counts.
float grain(int tile, float x, float y) {
    switch (tile) {
    case BONE_: {                                    // along the bone, with pores and stains
        const float pore = rough(x * 0.30f, y * 0.16f, 11, 2);
        return 0.55f * rough(x * 0.10f, y * 0.018f, 1, 4) + 0.45f * rough(x * 0.022f, y * 0.016f, 5, 4) - (pore > 0.74f ? (pore - 0.74f) * 2.2f : 0);
    }
    case STEEL: return 0.6f * rough(x * 0.017f, y * 0.017f, 21, 5) + 0.25f * rough(x * 0.004f + y * 0.09f, y * 0.012f, 26, 3) + 0.15f * smooth(x * 0.07f, y * 0.07f, 29);
    case LEATHER: return 0.5f * rough(x * 0.03f, y * 0.05f, 31, 5) + 0.5f * std::fabs(rough(x * 0.02f, y * 0.035f, 36, 4) - 0.5f) * 3;
    case COPPER: return 0.7f * rough(x * 0.035f, y * 0.035f, 41, 5) + 0.3f * smooth(x * 0.12f, y * 0.12f, 45);
    case CLOTH_: return 0.62f * rough(x * 0.045f, y * 0.012f, 51, 5) + 0.12f * (0.5f + 0.5f * std::sin(x * 1.6f)) + 0.12f * (0.5f + 0.5f * std::sin(y * 1.6f)) + 0.14f * rough(x * 0.012f, y * 0.014f, 57, 3);
    default: return 0.6f * rough(x * 0.03f, y * 0.03f, 61, 5) + 0.4f * rough(x * 0.006f, y * 0.11f, 66, 3);
    }
}
// Where the pictures show that stuff: which one, and a box in it (320 x 200).
struct Patch_ { int frame, x0, y0, x1, y1; };
const std::vector<Patch_> SHOWN[TILES] = {{{60, 176, 116, 181, 137}, {1, 180, 100, 184, 133}}, {{36, 155, 48, 170, 58}, {1, 92, 70, 104, 83}}, {{36, 184, 162, 198, 173}}, {{1, 155, 69, 161, 76}, {1, 159, 60, 163, 67}}, {{1, 156, 110, 172, 140}}, {{1, 148, 97, 176, 106}}};
}  // namespace

// Builds him: surfaces, each on one bone and of one stuff.
struct Mason {
    Skeleton& s;
    uint32_t dice = 7;
    float roll(float a, float b) { dice = dice * 1103515245u + 12345u; return a + (b - a) * float(dice >> 16 & 0x7FFF) / 32767; }

    using Shape = std::function<V3(float, float)>;
    // Over u and v, 0 to 1; wide and high: how large the piece of its stuff is. dark: how light, there.
    void surface(int bone, int tile, int nu, int nv, float wide, float high, const Shape& f, const std::function<float(float, float)>& dark = {}) {
        const uint32_t first = uint32_t(s.rest_.size());
        const float room = float(SIDE - 40), w = std::min(room, wide * DOTS), h = std::min(room, high * DOTS);
        const float x = float(tile % 3 * SIDE) + 20 + roll(0, room - w), y = float(tile / 3 * SIDE) + 20 + roll(0, room - h);
        for (int j = 0; j <= nv; j++)
            for (int i = 0; i <= nu; i++) {
                const float u = float(i) / float(nu), v = float(j) / float(nv), e = 0.5f / float(nu), g = 0.5f / float(nv);
                const V3 p = f(u, v);
                V3 n = cross(f(u + e, v) - f(u - e, v), f(u, v + g) - f(u, v - g));
                n = length(n) > 1e-9f ? unit(n) : V3{0, 1, 0};
                s.rest_.push_back({p - JOINT[size_t(bone)], n * std::clamp(dark ? dark(u, v) : 1.f, 0.05f, 1.4f)});
                s.bone_.push_back(uint8_t(bone));
                s.places.push_back({(x + w * u) / SIZE, (y + h * v) / SIZE});
                const uint32_t q = first + uint32_t(j * (nu + 1) + i), r = uint32_t(nu + 1);
                if (i && j) s.tri.insert(s.tri.end(), {q - r - 1, q - r, q, q - r - 1, q, q - 1});
            }
    }

    static V3 along(const std::vector<V3>& p, float t) {     // a smooth way through all of them
        const int n = int(p.size());
        if (n == 2) return mix(p[0], p[1], t);
        const float x = std::clamp(t, 0.f, 1.f) * float(n - 1);
        const int i = std::min(int(x), n - 2);
        const float k = x - float(i);
        const V3 a = i ? p[size_t(i - 1)] : p[0] * 2 - p[1], b = p[size_t(i)], c = p[size_t(i + 1)], d = i + 2 < n ? p[size_t(i + 2)] : p[size_t(n - 1)] * 2 - p[size_t(n - 2)];
        return b + (c - a) * (0.5f * k) + (a * 2 - b * 5 + c * 4 - d) * (0.5f * k * k) + (b * 3 - a - c * 3 + d) * (0.5f * k * k * k);
    }
    static float between(const std::vector<float>& r, float t) {
        const float x = std::clamp(t, 0.f, 1.f) * float(r.size() - 1);
        const size_t i = std::min(size_t(x), r.size() - 2);
        return r[i] + (r[i + 1] - r[i]) * ease(x - float(i));
    }
    // A rod with round ends. flat: how thick it is along `up`, against across it.
    void rod(int bone, int tile, const std::vector<V3>& way, const std::vector<float>& rad, int round = 12, int parts = 14, float flat = 1, V3 up = {0, 0.02f, 1}, float dark = 1) {
        float far = 0;
        for (size_t i = 1; i < way.size(); i++) far += length(way[i] - way[i - 1]);
        const float ends = 0.09f;
        auto f = [&](float u, float v) {
            v = std::clamp(v, 0.f, 1.f);
            float t = (v - ends) / (1 - 2 * ends), cap = 1, out = 0;
            if (t < 0) { const float a = -t / ends * (1 - 2 * ends) * PI / 2; cap = std::cos(a), out = -std::sin(a), t = 0; }
            if (t > 1) { const float a = (t - 1) / ends * (1 - 2 * ends) * PI / 2; cap = std::cos(a), out = std::sin(a), t = 1; }
            const float r = between(rad, t);
            const V3 d = unit(along(way, std::min(1.f, t + 0.02f)) - along(way, std::max(0.f, t - 0.02f))), side = unit(cross(d, up)), over = cross(side, d);
            const float a = 2 * PI * u;
            return along(way, t) + d * (out * r) + side * (std::cos(a) * r * cap) + over * (std::sin(a) * r * cap * flat);
        };
        const float thick = *std::max_element(rad.begin(), rad.end());
        surface(bone, tile, round, parts + 6, 2 * PI * thick, far, f, [=](float, float) { return dark; });
    }
    void ball(int bone, int tile, V3 c, V3 r, int n = 14, float dark = 1) {
        surface(bone, tile, n, n * 2 / 3, 2 * PI * r.x, PI * r.y, [=](float u, float v) { const float a = 2 * PI * u, e = PI * std::clamp(v, 0.001f, 0.999f); return c + V3{r.x * std::sin(a) * std::sin(e), r.y * std::cos(e), r.z * std::cos(a) * std::sin(e)}; }, [=](float, float) { return dark; });
    }
    // A sheet with two sides and an edge.
    void plate(int bone, int tile, int nu, int nv, float wide, float high, float thick, const Shape& f, const std::function<float(float, float)>& dark = {}) {
        auto off = [&](float u, float v, float k) {
            const V3 n = unit(cross(f(u + 0.01f, v) - f(u - 0.01f, v), f(u, v + 0.01f) - f(u, v - 0.01f)));
            return f(u, v) + n * (k * thick / 2);
        };
        surface(bone, tile, nu, nv, wide, high, [&](float u, float v) { return off(u, v, 1); }, dark);
        surface(bone, tile, nu, nv, wide, high, [&](float u, float v) { return off(u, v, -1); }, [&](float u, float v) { return 0.8f * (dark ? dark(u, v) : 1.f); });
        for (int k = 0; k < 4; k++)
            surface(bone, tile, k < 2 ? nu : nv, 1, k < 2 ? wide : high, thick, [&, k](float u, float v) { return k == 0 ? off(u, 0, v * 2 - 1) : k == 1 ? off(u, 1, v * 2 - 1) : off(k == 2 ? 0 : 1, u, v * 2 - 1); });
    }

    void spine() {
        for (int i = 0; i < 18; i++) {               // from the pelvis up into the neck
            const float t = float(i) / 17, y = 92 + 46 * t, z = -5 - 6.5f * std::sin(PI * std::clamp((t - 0.12f) / 0.75f, 0.f, 1.f)) + 3 * t, r = 3.5f - 1.3f * t;
            const int b = i < 2 ? Skeleton::PELVIS : Skeleton::CHEST;
            const V3 c{0, y, z};
            rod(b, BONE_, {c - V3{0, 1.0f, 0}, c + V3{0, 1.0f, 0}}, {r * 1.08f, r * 0.85f, r * 1.08f}, 14, 6, 0.85f, {0, 0, 1}, 0.8f);
            rod(b, BONE_, {c + V3{0, 0, -r * 0.6f}, c + V3{0, -2.2f, -r - 3.6f}}, {1.1f, 0.8f}, 8, 6, 1, {1, 0, 0}, 0.75f);
            for (float e : {-1.f, 1.f}) rod(b, BONE_, {c + V3{e * r * 0.6f, 0, -1}, c + V3{e * (r + 2.9f), 0.6f, -2.4f}}, {1.0f, 0.75f}, 8, 6, 1, {0, 0, 1}, 0.75f);
        }
    }
    void ribs() {
        constexpr int CH = Skeleton::CHEST;
        for (float e : {-1.f, 1.f}) {
            for (int i = 0; i < 10; i++) {
                const float t = float(i) / 9, top = 133 - 27 * t;
                const float wide = 11.5f + 8.2f * std::sin(PI * (0.12f + 0.62f * t)), deep = 7.5f + 4.8f * std::sin(PI * (0.12f + 0.55f * t));
                const float back = -11 + 1.5f * std::cos(PI * t), stop = i < 7 ? 0.10f : 0.22f + 0.13f * float(i - 6);       // the lowest end short of the middle
                const float low = top - 5 - 5 * t, front = i < 7 ? 128 - 2.05f * float(i) : low + 1;
                std::vector<V3> way;
                for (int k = 0; k <= 9; k++) {
                    const float q = float(k) / 9, a = PI * (0.93f - (0.93f - stop) * q);
                    way.push_back({e * wide * std::sin(a), q < 0.62f ? top + (low - top) * ease(q / 0.62f) : low + (front - low) * ease((q - 0.62f) / 0.38f), back + deep + 0.5f + deep * -std::cos(PI - a) * 1.02f});
                }
                rod(CH, BONE_, way, {1.0f, 1.25f, 1.3f, 1.25f, 1.05f}, 10, 30, 0.62f, V3{0.01f, 0, 0.02f} + V3{e * 0.001f, 0, 0}, 0.95f);
            }
            rod(CH, BONE_, {{e * 2.2f, 130.5f, 5.5f}, {e * 9, 132.5f, 5.5f}, {e * 15, 133, 1}, {e * 21, 132.5f, -3}}, {1.7f, 1.2f, 1.25f, 1.7f}, 12, 18);          // the collar bones
            // The shoulder blades.
            plate(CH, BONE_, 14, 16, 14, 20, 0.8f, [=](float u, float v) {
                const float w = (1 - 0.82f * v) * 14 * (1 - 0.1f * std::sin(PI * v));
                return V3{e * (7.5f + 1.2f * v + w * u), 131 - 19 * v + 1.5f * std::sin(PI * u), -15.2f + 1.1f * std::sin(PI * v) - 1.2f * std::sin(PI * u) + 8.6f * u * u * (1 - v) + 1.2f * v};
            });
            rod(CH, BONE_, {{e * 8, 125.5f, -16.2f}, {e * 15, 129.5f, -14.6f}, {e * 21.5f, 133.5f, -6.5f}}, {0.8f, 1.2f, 1.9f}, 10, 12);
        }
        plate(CH, BONE_, 8, 20, 6, 17, 1.6f, [](float u, float v) { const float w = v < 0.25f ? 3.4f - 3 * v : v < 0.85f ? 2.65f : 2.65f * (1 - (v - 0.85f) / 0.18f); return V3{(u * 2 - 1) * std::max(w, 0.3f), 131.5f - 19 * v, 5.4f + 3.1f * ease(v * 1.3f) - 0.6f * (u * 2 - 1) * (u * 2 - 1)}; });
    }
    void pelvis() {
        constexpr int P = Skeleton::PELVIS;
        for (float e : {-1.f, 1.f}) {
            plate(P, BONE_, 22, 16, 24, 14, 1.3f, [=](float u, float v) {          // the wing: from behind round to the front, from its crest down to the joint
                const float a = PI * (0.86f - 0.64f * u), r = 1 - ease(v) * 0.42f, crest = 95.5f + 2.6f * std::sin(PI * u) - 3 * u * u;
                return V3{e * (14.5f * std::sin(a) * r + 2.5f), crest + (84 - crest) * v, -1 + 9.5f * std::cos(a) * r - 1.5f};
            });
            ball(P, BONE_, {e * 9.5f, 84.5f, -0.5f}, {4.2f, 4.4f, 4.4f}, 16, 0.8f);
            rod(P, BONE_, {{e * 8.5f, 83, 3}, {e * 5, 81.5f, 6.5f}, {e * 0.8f, 79.5f, 7}}, {2, 1.5f, 1.9f}, 12, 10);
            rod(P, BONE_, {{e * 9, 81, -3}, {e * 8, 75, -4}, {e * 5, 74, 0}, {e * 1.2f, 78, 6}}, {2.1f, 2.1f, 1.6f, 1.4f}, 12, 16);
        }
        plate(P, BONE_, 10, 14, 11, 15, 2.6f, [](float u, float v) { return V3{(u * 2 - 1) * (6 - 4.6f * v), 93.5f - 14 * v, -8.2f - 3.6f * std::sin(PI * v * 0.8f) + 0.8f * (u * 2 - 1) * (u * 2 - 1)}; });
    }
    void head() {
        constexpr int H = Skeleton::HEAD;
        // The skull is as those on the walls.
        Tomb t;
        t.around = 110, t.down = 74;
        const int piece = t.piece("skull", 1, {0, 0, 1, 0, 1, 1, 0, 1}, 1000, 1000, 1);
        t.skull({0, 154.5f, -1.5f}, 0, 0.72f, piece);
        const Patch& p = t.r.patches.back();
        const uint32_t first = uint32_t(s.rest_.size());
        for (const Vertex& v : p.v) {
            s.rest_.push_back({v.p - JOINT[H], v.n * std::max(0.10f, 1.5f * v.shade - 0.1f)}), s.bone_.push_back(H);
            s.places.push_back({(30 + v.u * DOTS) / SIZE, (30 + v.v * DOTS) / SIZE});
        }
        for (uint32_t k : p.tri) s.tri.push_back(first + k);
        // The helmet: a cap with a band round it, what hangs down behind, and a plate before each cheek.
        auto cap = [](float a, float y, float out) {          // round his head at that angle (0: ahead) and height
            const float h = std::clamp((y - 154.5f) / 13.8f, 0.f, 1.f), r = std::sqrt(std::max(0.f, 1 - h * h));
            return V3{std::sin(a) * (11.6f * r + out), y, -1.2f + std::cos(a) * (13.6f * r + out)};
        };
        surface(H, STEEL, 56, 22, 60, 18, [&](float u, float v) { const float e = PI / 2 * std::clamp(v, 0.f, 1.f); return cap(2 * PI * u, 154.5f + 13.8f * std::cos(e * 0.998f), 0); }, [](float u, float v) { return 0.86f + 0.14f * std::cos(2 * PI * u) * v; });
        auto ring = [&](float y, float out, float high, float thick) {
            std::vector<V3> way;
            for (int i = 0; i <= 40; i++) way.push_back(cap(2 * PI * float(i) / 40, y - 0.8f * std::cos(2 * PI * float(i) / 40), out));
            rod(H, STEEL, way, {high, high}, 10, 90, thick / high, {0, 1, 0}, 0.95f);
        };
        ring(154.6f, 0.5f, 0.8f, 1.7f), ring(161.8f, 0.1f, 0.45f, 0.7f);
        plate(H, STEEL, 40, 16, 36, 13, 0.7f, [&](float u, float v) {
            const float a = PI + (u * 2 - 1) * PI * (0.62f - 0.10f * v), y = 154.4f - 13.5f * v * (1 - 0.18f * std::pow(std::fabs(u * 2 - 1), 3.f));
            return cap(a, std::max(y, 154.5f), 0.5f + 3.2f * std::sin(PI * std::min(1.f, v * 0.86f))) + V3{0, std::min(0.f, y - 154.5f), 0};
        }, [](float, float v) { return 0.95f - 0.2f * v; });
        for (float e : {-1.f, 1.f})
            plate(H, STEEL, 12, 20, 7, 15, 0.7f, [&, e](float u, float v) {
                const float half = 0.24f * (1 - 0.55f * v * v), a = e * (0.98f - 0.12f * v + (u * 2 - 1) * half), y = 154.4f - 15.5f * v + 1.6f * std::fabs(u * 2 - 1) * v;
                return cap(a, 154.5f, 0.6f - 1.4f * v * v) + V3{0, y - 154.5f, 0};
            });
        // From the brow a bar down over the nose.
        plate(H, STEEL, 6, 12, 3, 8, 0.8f, [&](float u, float v) { return cap((u * 2 - 1) * 0.10f * (1 - 0.3f * v), 154.5f, 0.7f + 0.8f * v) + V3{0, 1.2f - 6.5f * v, 0}; });
    }
    void shoulder() {        // the plates over his left shoulder, down to the elbow
        constexpr int CH = Skeleton::CHEST;
        auto shell = [](float a, float down, float out) {     // a: round the arm: 0: to his left, a quarter turn: ahead
            return V3{-19.5f - (10.5f + out) * std::cos(a), 137 - down, -3 + (14.5f + out) * std::sin(a)};
        };
        plate(CH, STEEL, 34, 14, 42, 16, 0.8f, [&](float u, float v) {      // the cap over it
            const float a = (u * 2 - 1) * PI * 0.60f, k = std::sin(PI / 2 * (0.16f + 0.84f * v));
            const V3 q = shell(a, 0, 1.8f);
            return V3{-17 + (q.x + 17) * k, 141 - 12 * (1 - std::cos(PI / 2 * (0.16f + 0.84f * v))), -3 + (q.z + 3) * k};
        }, [](float, float v) { return 1 - 0.1f * v; });
        for (int i = 0; i < 4; i++)
            plate(CH, STEEL, 34, 8, 40, 8.5f, 0.7f, [&, i](float u, float v) {
                const float a = (u * 2 - 1) * PI * (0.56f - 0.035f * float(i));
                return shell(a, 9.5f + 6.3f * float(i) + 7.6f * v + 1.0f * std::sin(PI * u), 0.6f - 1.0f * float(i) + 1.9f * v);
            }, [i](float, float v) { return (0.72f - 0.03f * float(i)) * (0.55f + 0.45f * std::min(1.f, v * 3)); });
        // The one that stands up beside his neck, with a corner.
        plate(CH, STEEL, 18, 12, 18, 10, 0.8f, [](float u, float v) {
            const float a = (u * 2 - 1);
            return V3{-11.5f - 3.5f * v * v - 2.0f * a * a, 135.5f + (7.5f + 2.5f * a) * v, -2 + 12.5f * a * (1 - 0.12f * v)} + V3{0, -2.5f * a * a, 0};
        });
        for (int k = 0; k < 5; k++) { const float a = (float(k) - 2) * 0.55f; const V3 q = shell(a, 7.5f, 2.6f); ball(CH, COPPER, q, {1.1f, 1.1f, 1.1f}, 10); }
    }
    void disc(int bone, V3 c, V3 out, float r) {
        out = unit(out);
        const V3 s_ = unit(cross({0, 1, 0}, out)), up = cross(out, s_);
        surface(bone, COPPER, 26, 12, 2 * PI * r * 0.6f, r * 2, [=](float u, float v) {      // domed, with a rim
            v = std::clamp(v, 0.f, 1.f);
            const float a = 2 * PI * u, d = v < 0.85f ? v / 0.85f : 1, h = v < 0.85f ? 0.9f * std::sqrt(std::max(0.f, 1 - d * d * 0.8f)) + 0.35f * std::exp(-(d - 0.86f) * (d - 0.86f) * 260) : 0.4f - (v - 0.85f) / 0.15f * 1.3f;
            return c + s_ * (std::cos(a) * r * d) + up * (std::sin(a) * r * d) + out * h;
        }, [](float, float v) { return v > 0.84f ? 0.6f : 0.75f + 0.35f * std::fabs(v / 0.85f - 0.4f); });
    }
    void strap() {
        const std::vector<V3> way = {{-13, 137.5f, 2}, {-8.5f, 134, 8.5f}, {-4.5f, 129, 10}, {-1, 121.5f, 12.4f}, {2.2f, 113.5f, 14.2f}, {5.2f, 105, 15}, {8, 96, 15.2f}, {11.5f, 87.5f, 14.4f}};
        rod(Skeleton::CHEST, LEATHER, way, {1.9f, 1.9f}, 10, 40, 0.28f, {0, 0.1f, 1}, 0.55f);
        for (int i = 0; i < 6; i++) { const float t = 0.27f + 0.135f * float(i); const V3 c = along(way, t); disc(Skeleton::CHEST, c + V3{0, 0, 0.6f}, {0.05f + 0.02f * float(i), 0.05f, 1}, 3.7f); }
    }
    void belt() {
        constexpr int B = Skeleton::BELT;
        auto round = [](float a, float x, float z, float y) { return V3{x * std::sin(a), y - 0.13f * x * std::sin(a) + 0.8f * std::cos(a), -0.5f + z * std::cos(a)}; };
        auto hoop = [&](int tile, float x, float z, float y, float high, float thick, float dark) {
            surface(B, tile, 90, 14, 90, high * 4, [&](float u, float v) {
                const float a = 2 * PI * u, e = 2 * PI * v, c = std::cos(e), t = std::sin(e);        // a flat band with rounded edges
                const float o = thick * std::copysign(std::pow(std::fabs(c), 0.5f), c), h = high * std::copysign(std::pow(std::fabs(t), 0.6f), t);
                return round(a, x + o, z + o, y) + V3{0, h, 0};
            }, [=](float, float) { return dark; });
        };
        hoop(BLACK, 20, 16.2f, 83.5f, 3.3f, 0.7f, 0.9f);
        hoop(STEEL, 18.4f, 14.8f, 89.2f, 1.7f, 0.55f, 0.75f);
        for (int i = 0; i < 9; i++) { const float a = 2 * PI * (float(i) + 0.5f) / 9; disc(B, round(a, 20.6f, 16.8f, 83.5f), {std::sin(a) * 0.8f, 0, std::cos(a)}, i == 0 || i == 8 ? 3.1f : 2.3f); }
    }
    void cloth() {
        plate(Skeleton::CLOTH, CLOTH_, 44, 60, 28, 56, 0.5f, [](float u, float v) {
            static const float LONG[][2] = {{0, 0.22f}, {0.1f, 0.38f}, {0.22f, 0.62f}, {0.36f, 0.86f}, {0.45f, 1}, {0.52f, 0.93f}, {0.62f, 0.72f}, {0.70f, 0.46f}, {0.74f, 0.42f}, {0.84f, 0.60f}, {0.90f, 0.58f}, {0.94f, 0.34f}, {1, 0.26f}};
            const float w = std::clamp(u, 0.f, 1.f);
            size_t i = 0;
            while (LONG[i + 1][0] < w) i++;
            float l = LONG[i][1] + (LONG[i + 1][1] - LONG[i][1]) * (w - LONG[i][0]) / (LONG[i + 1][0] - LONG[i][0]);
            l += 0.035f * (std::fabs(std::fmod(w * 9.3f, 1.f) - 0.5f) * 2 - 0.5f) + 0.02f * std::sin(w * 71);
            const float x = 14 - 28 * u, fold = std::sin(u * 21 + 0.6f) * (0.5f + 1.1f * v * l) + 0.5f * std::sin(u * 47 + v * 3);
            return V3{x * (1 - 0.10f * v), 82.5f + 0.8f * u - 54 * l * v - 0.09f * x, -0.5f + 15.6f * std::sqrt(std::max(0.f, 1 - x * x / 420)) + 0.5f * fold};
        }, [](float u, float v) { return 0.78f + 0.24f * std::cos(u * 21 + 0.6f) + 0.05f * v; });
    }
    void arms() {
        for (int e : {1, -1}) {
            const int a = e > 0 ? Skeleton::R_ARM : Skeleton::L_ARM, f = a + 1;
            const V3 j = JOINT[size_t(a)], k = JOINT[size_t(f)];
            ball(a, BONE_, j + V3{0, 0, 0}, {3.1f, 3.1f, 3.1f}, 16);
            rod(a, BONE_, {j + V3{0, -0.5f, 0}, j + V3{float(e) * 0.8f, -9, 0.6f}, k + V3{float(e) * 0.2f, 8, 0.2f}, k}, {2.7f, 1.75f, 1.55f, 1.7f, 2.7f}, 16, 24);
            rod(a, BONE_, {k + V3{-2.6f, 0.4f, 0}, k + V3{2.6f, 0.4f, 0}}, {1.9f, 1.6f, 1.9f}, 12, 8, 1, {0, 0, 1});
            rod(f, BONE_, {k + V3{-0.4f, 1.8f, -2}, k + V3{-1.6f, -8, -1.7f}, k + V3{-1.5f, -FORE + 6, -0.6f}, k + V3{-1.4f, -FORE + 0.5f, 0}}, {2.1f, 1.35f, 1.1f, 1.45f}, 12, 22);
            rod(f, BONE_, {k + V3{1.2f, -1.5f, 0.3f}, k + V3{1.9f, -9, 0.9f}, k + V3{1.6f, -FORE + 6, 0.4f}, k + V3{1.4f, -FORE + 0.5f, 0}}, {1.7f, 1.1f, 1.2f, 1.7f}, 12, 22);
        }
    }
    void axe() {
        constexpr int A = Skeleton::AXE;
        const V3 o = JOINT[A];
        std::vector<float> knots;
        for (int i = 0; i <= 30; i++) knots.push_back(1.45f + 0.16f * std::sin(float(i) * 2.4f));
        rod(A, BLACK, {o + V3{-53, 0, 0}, o + V3{48, 0, 0}}, knots, 14, 60, 1, {0, 1, 0}, 1.3f);
        for (float x : {-42.f, -20.f, -14.f, 14.f, 24.f}) {          // bound with cord
            for (int i = 0; i < 4; i++) rod(A, LEATHER, {o + V3{x + float(i) * 1.3f, 0, 0}, o + V3{x + 0.7f + float(i) * 1.3f, 0, 0}}, {1.95f, 1.95f}, 12, 3, 1, {0, 1, 0}, 0.85f);
        }
        // The blade: a broad one with a notched edge, and a horn that runs back under the shaft.
        const std::vector<Flat> over = {{33, 1.4f}, {40, 3}, {47, 8}, {54, 10.5f}, {62, 12}, {71, 13.5f}};
        const std::vector<Flat> under = {{18, -11.8f}, {28, -11}, {38, -9.2f}, {45, -5.8f}, {46.5f, -1.4f}};
        auto on = [](const std::vector<Flat>& p, float t) {
            std::vector<V3> q;
            for (const Flat& f : p) q.push_back({f[0], f[1], 0});
            return along(q, t);
        };
        auto edge = [](float t) {                                    // the outer edge, from the top corner round to the horn's point
            const std::vector<V3> q = {{71, 13.5f, 0}, {72.5f, 4, 0}, {70.5f, -4, 0}, {64, -9.5f, 0}, {53, -12.5f, 0}, {40, -14, 0}, {28, -13.6f, 0}, {18, -12, 0}};
            V3 p = along(q, t);
            if (t < 0.45f) p.x -= 1.5f * std::max(0.f, std::sin(t * 60)) * std::fabs(std::sin(t * 23));
            return p;
        };
        auto in = [&](float t) { return t < 0.45f ? on(over, 1 - t / 0.45f) : on(under, 1 - (t - 0.45f) / 0.55f); };
        for (float e : {-1.f, 1.f})
            surface(A, STEEL, 70, 14, 60, 26, [&, e](float u, float v) {
                u = std::clamp(u, 0.f, 1.f), v = std::clamp(v, 0.f, 1.f);
                V3 p = mix(in(u), edge(u), v);
                p.z = e * (v < 0.72f ? 1.0f - 0.25f * v : 0.82f * (1 - (v - 0.72f) / 0.28f) + 0.03f) * std::min(1.f, (1.02f - u) * 7);
                return o + p;
            }, [](float, float v) { return v > 0.72f ? 1.25f : 0.85f; });
        rod(A, STEEL, {o + V3{33, 0, 0}, o + V3{49, 0, 0}}, {2.3f, 2.1f, 2.5f}, 16, 12, 1, {0, 1, 0}, 0.8f);
        // His hands are closed about it, and stay on it whatever happens to him.
        for (float at : {0.f, GRIP}) {
            const V3 g = o + V3{at, 0, 0}, w = g + WRIST;
            for (int i = 0; i < 4; i++) rod(A, BONE_, {w + V3{-1.5f + float(i), float(i % 2), 0}, w + V3{-1.4f + float(i), 0.7f - float(i % 2), 1.6f}}, {1.4f, 1.3f}, 10, 6);
            for (int i = 0; i < 4; i++) {
                const float x = -4 + 2.7f * float(i);
                const V3 knuckle = g + V3{x, 3.6f, -1.6f};
                rod(A, BONE_, {w + V3{-1.4f + 0.95f * float(i), 0.6f, 1}, knuckle}, {0.95f, 0.65f, 1.05f}, 10, 10);
                for (int k = 0; k < 3; k++) {        // round the shaft, joint by joint
                    auto p = [&](int n) { const float a = -0.42f + 1.28f * float(n); return n ? g + V3{x + 0.1f * float(n), 2.9f * std::cos(a), 2.9f * std::sin(a)} : knuckle; };
                    rod(A, BONE_, {p(k), p(k + 1)}, {0.95f - 0.1f * float(k), 0.62f, 0.85f - 0.1f * float(k)}, 9, 7);
                }
            }
            rod(A, BONE_, {w + V3{-2, -0.6f, 1}, g + V3{-5.6f, -1.4f, -3.4f}, g + V3{-4.6f, -3, -0.4f}, g + V3{-2.4f, -2.5f, 1.6f}}, {1.1f, 0.8f, 0.9f, 0.75f}, 9, 14);      // the thumbs
        }
    }
    void legs() {
        for (int e : {1, -1}) {
            const int t = e > 0 ? Skeleton::R_THIGH : Skeleton::L_THIGH, n = t + 1, f = t + 2;
            const float E = float(e);
            const V3 h = JOINT[size_t(t)], k = JOINT[size_t(n)], a = JOINT[size_t(f)];
            ball(t, BONE_, h, {3.5f, 3.5f, 3.5f}, 16);
            rod(t, BONE_, {h, h + V3{E * 3.8f, -3.2f, -0.4f}}, {1.9f, 2.4f}, 12, 8);
            rod(t, BONE_, {h + V3{E * 4, -2, -0.4f}, h + V3{E * 3, -10, 0.8f}, k + V3{E * 0.8f, 11, 1.2f}, k + V3{0, 1.6f, 0}}, {2.9f, 2.2f, 1.95f, 2.1f, 3.6f}, 18, 30);
            for (float s_ : {-1.f, 1.f}) ball(t, BONE_, k + V3{s_ * 2.3f, 0.6f, -0.6f}, {2.6f, 3.1f, 3.6f}, 14);
            ball(n, BONE_, k + V3{0, -0.2f, 4.4f}, {2.5f, 2.9f, 1.5f}, 14);
            rod(n, BONE_, {k + V3{0, -2.6f, 0}, k + V3{-E * 0.8f, -10, 0.6f}, a + V3{-E * 0.6f, 10, 0.2f}, a + V3{0, 1, 0}}, {4.0f, 2.0f, 1.7f, 1.7f, 2.4f}, 16, 30);
            rod(n, BONE_, {k + V3{E * 3.6f, -4, -1.4f}, k + V3{E * 3.9f, -15, -1.4f}, a + V3{E * 2.8f, 10, -0.8f}, a + V3{E * 2.8f, 0, -0.4f}}, {1.6f, 1.0f, 0.95f, 1.0f, 1.7f}, 12, 26);
            // What is wound about them: strip over strip.
            surface(n, LEATHER, 34, 110, 34, 40, [=](float u, float v) {
                v = std::clamp(v, 0.f, 1.f);
                const float a_ = 2 * PI * u, turn = v * 7.2f + u, lap = turn - std::floor(turn);
                const float in = std::min(1.f, std::min(v, 1 - v) * 30 + 0.75f), r = (4.6f + 0.9f * std::cos(v * 5.2f) + 0.7f * v * v + 0.65f * (1 - lap) + 0.2f * std::sin(a_ * 3 + v * 40)) * in;
                return a + V3{E * 0.9f + r * std::cos(a_) * 0.95f, 19.5f - 21 * v, 0.1f + r * std::sin(a_)};
            }, [](float u, float v) { const float turn = v * 7.2f + u, lap = turn - std::floor(turn); return 1.05f * (0.45f + 0.55f * std::min(1.f, 4 * lap)); });
            // The foot: the heel, the arch, five toes.
            ball(f, BONE_, a + V3{0, -3.6f, -3.6f}, {2.7f, 2.9f, 4}, 14);
            ball(f, BONE_, a + V3{0, -2.0f, 2.2f}, {3.6f, 2.5f, 4.2f}, 14);
            for (int i = 0; i < 5; i++) {
                const float x = E * (-3.2f + 1.75f * float(i)), far = i == 0 ? 16.5f : 17 - 1.1f * float(i), r = i ? 0.95f : 1.4f;
                const V3 p0 = a + V3{x * 0.62f, -2.0f, 4.5f}, p1 = a + V3{x * 1.2f, -5.2f, far - 5.5f}, p2 = a + V3{x * 1.3f, -4.7f, far - 2.4f}, p3 = a + V3{x * 1.32f, -6.0f, far};
                rod(f, BONE_, {p0, p1}, {r * 1.15f, r * 0.8f, r * 1.15f}, 10, 10);
                rod(f, BONE_, {p1, p2}, {r, r * 0.7f, r * 0.95f}, 10, 7), rod(f, BONE_, {p2, p3}, {r * 0.9f, r * 0.65f, r * 0.7f}, 10, 7);
            }
        }
    }
    void paint(const dl::Hnm& film) {
        s.atlas.size = SIZE, s.atlas.px.assign(size_t(SIZE) * SIZE, 0xFF000000u);
        for (int t = 0; t < TILES; t++) {
            std::vector<V3> seen;
            for (const Patch_& p : SHOWN[t]) {
                const dl::Image f = film.frame(size_t(p.frame));
                for (int y = std::max(p.y0, int(f.y)); y < std::min(p.y1, int(f.y + f.h)); y++)
                    for (int x = std::max(p.x0, int(f.x)); x < std::min(p.x1, int(f.x + f.w)); x++)
                        if (const uint8_t v = f.pixels[size_t((y - f.y) * f.w + x - f.x)]) { const uint8_t* q = &film.palette().rgb[size_t(v) * 3]; seen.push_back({float(q[0]), float(q[1]), float(q[2])}); }
            }
            // (the metal is lit in the pictures: less of that light)
            for (V3& c : seen) c = c * (t == STEEL ? 0.66f : t == COPPER ? 0.85f : t == BONE_ ? 1.42f : 1.f);
            if (seen.empty()) seen = {{120, 105, 85}, {150, 135, 110}};
            auto light = [](V3 c) { return c.x * 0.3f + c.y * 0.55f + c.z * 0.15f; };
            std::sort(seen.begin(), seen.end(), [&](V3 a, V3 b) { return light(a) < light(b); });
            seen = std::vector<V3>(seen.begin() + std::ptrdiff_t(seen.size() / 8), seen.end());       // (the darkest are gaps)
            std::vector<V3> even(seen.size());       // neighbours alike, that no single colour stands out
            const int n = int(seen.size()), w = std::max(1, n / 12);
            for (int i = 0; i < n; i++) { V3 sum; int many = 0; for (int k = std::max(0, i - w); k <= std::min(n - 1, i + w); k++) sum = sum + seen[size_t(k)], many++; even[size_t(i)] = sum * (1 / float(many)); }
            std::vector<float> g(size_t(SIDE) * SIDE);
            spread(16, [&](size_t k) { for (int y = int(k) * SIDE / 16; y < int(k + 1) * SIDE / 16; y++) for (int x = 0; x < SIDE; x++) g[size_t(y * SIDE + x)] = grain(t, float(x), float(y)); });
            std::vector<float> order = g;
            std::sort(order.begin(), order.end());
            for (int y = 0; y < SIDE; y++)
                for (int x = 0; x < SIDE; x++) {
                    const float k = float(std::lower_bound(order.begin(), order.end(), g[size_t(y * SIDE + x)]) - order.begin()) / float(order.size()) * float(n - 1);
                    const size_t i = size_t(k);
                    V3 c = mix(even[i], even[std::min(i + 1, size_t(n - 1))], k - float(i));
                    c = {std::min(c.x, 255.f), std::min(c.y, 255.f), std::min(c.z, 255.f)};
                    // (how light it is painted: the same for all, that the dark stuffs stay dark)
                    s.atlas.px[size_t((t / 3 * SIDE + y) * SIZE + t % 3 * SIDE + x)] = 120u << 24 | uint32_t(c.z + 0.5f) << 16 | uint32_t(c.y + 0.5f) << 8 | uint32_t(c.x + 0.5f);
                }
        }
    }
};

std::unique_ptr<Skeleton> Skeleton::make(const dl::Resources& res) {
    const auto b = res.tryLoad("MO\\SQUE0001.HNM");
    if (!b) return nullptr;
    const dl::Hnm film(*b);
    if (film.frameCount() < 100) return nullptr;
    std::unique_ptr<Skeleton> s(new Skeleton);
    Mason m{*s};
    m.spine(), m.ribs(), m.pelvis(), m.head(), m.shoulder(), m.strap(), m.belt(), m.cloth(), m.arms(), m.axe(), m.legs();
    m.paint(film);
    for (int k = 0; k < MANY; k++)
        for (int i = 0; i < 26; i++) {               // furthest in so many directions
            const float y = 1 - 2 * (float(i) + 0.5f) / 26, a = float(i) * 2.4f, r = std::sqrt(1 - y * y);
            const V3 d{r * std::cos(a), y, r * std::sin(a)};
            V3 best;
            float far = -1e9f;
            for (size_t v = 0; v < s->rest_.size(); v++) if (s->bone_[v] == k) if (const float g = dot(s->rest_[v].p, d); g > far) far = g, best = s->rest_[v].p;
            s->ends[size_t(k)].push_back(best);
        }
    return s;
}

namespace {
// A bone that goes from its joint down along d, with its front to `ahead`.
Turn hang(V3 d, V3 ahead) {
    const V3 y = unit(d) * -1, x = unit(cross(y, ahead));
    return {x, y, cross(x, y)};
}
// Two bones from a, so long, that reach to c, bent towards `out`: where the joint between them is.
V3 bend(V3 a, V3& c, float l1, float l2, V3 out) {
    V3 d = c - a;
    const float far = std::clamp(length(d), std::fabs(l1 - l2) + 0.5f, (l1 + l2) * 0.998f);
    d = unit(d), c = a + d * far;
    const float along = (l1 * l1 - l2 * l2 + far * far) / (2 * far), off = std::sqrt(std::max(0.f, l1 * l1 - along * along));
    return a + d * along + unit(out - d * dot(out, d)) * off;
}
}  // namespace

Skeleton::Frames Skeleton::frames(const Stance& s) {
    Frames f;
    const float w = ease(s.walk), ph = s.phase * 2 * PI, sway = std::sin(s.clock * 1.35f), idle = 1 - w;
    auto on = [&](int parent, V3 p) { return f[size_t(parent)].at + f[size_t(parent)].t * (p - JOINT[size_t(parent)]); };
    // The hips: a little lower than he could stand, over the foot that carries him.
    Frame& hip = f[PELVIS];
    hip.at = V3{1.6f * std::sin(ph) * w + 0.5f * sway * idle, 84 - 3.2f - 1.5f * w + 1.2f * w * std::cos(2 * ph) - 1.5f * s.strike, 0};
    hip.t = turned({0.05f * w, 0.09f * std::cos(ph) * w, 0.035f * std::sin(ph) * w});
    f[BELT] = {hip.t * turned({0.02f * std::sin(ph * 2 + 1) * w, 0, 0.03f * std::sin(ph - 0.6f) * w}), hip.at};
    f[CLOTH] = {hip.t * turned({-0.10f * w - 0.05f * std::sin(2 * ph) * w - 0.012f * sway, 0, 0.05f * std::sin(ph - 0.9f) * w}), hip.at};
    f[CHEST] = {hip.t * turned({0.10f + 0.02f * sway * idle + 0.03f * w + 0.32f * s.strike, -0.15f * std::cos(ph) * w + 0.25f * s.up - 0.45f * s.strike, -0.05f * std::sin(ph) * w}), on(PELVIS, JOINT[CHEST])};
    f[HEAD] = {f[CHEST].t * turned({-0.08f - 0.02f * sway * idle - 0.03f * w - 0.25f * s.strike - s.headPitch, 0.12f * std::cos(ph) * w - 0.25f * s.up + 0.45f * s.strike + s.headYaw, 0.02f * sway * idle}), on(CHEST, JOINT[HEAD])};
    // The axe: across him; up beside his head; down before him.
    auto lie = [](V3 along_, V3 up) { const V3 x = unit(along_), z = unit(cross(x, up)); return Turn{x, cross(z, x), z}; };
    struct Hold { V3 at, along, up; };
    const Hold low{{9, 104, 21}, {0.97f, 0.215f, 0.06f}, {-0.2f, 1, 0}}, high{{8, 128, 19}, {0.60f, 0.78f, 0.12f}, {-0.78f, 0.60f, 0}}, down{{4, 106, 30}, {0.30f, -0.30f, 0.90f}, {0.2f, 0.95f, 0.3f}};
    auto blend = [](const Hold& a, const Hold& b, float k) { return Hold{mix(a.at, b.at, k), mix(a.along, b.along, k), mix(a.up, b.up, k)}; };
    const Hold h = blend(blend(low, high, ease(s.up)), down, s.strike);
    f[AXE] = {f[CHEST].t * turned({0, 0.05f * std::cos(ph) * w, 0.03f * std::sin(2 * ph) * w + 0.015f * sway}) * lie(h.along, h.up), on(CHEST, h.at)};
    for (int e : {1, -1}) {
        const int a = e > 0 ? R_ARM : L_ARM;
        const V3 from = on(CHEST, JOINT[size_t(a)]);
        V3 to = f[AXE].at + f[AXE].t * (V3{e > 0 ? 0 : GRIP, 0, 0} + WRIST);
        const V3 out = f[CHEST].t * (e > 0 ? V3{1, -0.45f, -0.9f} : V3{-0.55f, -0.6f, -1}), k = bend(from, to, UPPER, FORE, out);
        const V3 ahead = f[CHEST].t * V3{0, 0.4f, 1};
        f[size_t(a)] = {hang(k - from, ahead), from}, f[size_t(a + 1)] = {hang(to - k, ahead), k};
        // The legs: each foot is on the ground for more than half of the time, and goes back there as fast as he goes on.
        const int t = e > 0 ? R_THIGH : L_THIGH;
        float p = s.phase + (e > 0 ? 0 : 0.5f);
        p -= std::floor(p);
        constexpr float ON = 0.60f;
        const float reach = STRIDE * ON / 2;
        float z, y = 0, tip = 0;
        if (p < ON) { const float q = p / ON; z = reach * (1 - 2 * q), tip = q < 0.15f ? -0.30f * (1 - q / 0.15f) : 0.62f * ease((q - 0.62f) / 0.38f); }
        else { const float q = (p - ON) / (1 - ON); z = -reach + 2 * reach * ease(q), y = 11 * std::sin(PI * q) * (1 - 0.25f * q), tip = 0.62f * (1 - ease(q * 1.6f)) - 0.30f * ease((q - 0.5f) * 2); }
        z = z * w + float(e) * -6 * idle, y *= w, tip *= w;
        const float over = tip > 0 ? 13 * std::sin(tip) : 5 * std::sin(-tip);          // (he rolls over his toes, and comes down on his heel)
        V3 ankle{float(e) * (8.8f + 1.2f * idle) , ANKLE + y + over, z + (tip > 0 ? 13 * (1 - std::cos(tip)) : 0)};
        const V3 top = on(PELVIS, JOINT[size_t(t)]), knee = bend(top, ankle, THIGH, SHANK, {float(e) * 0.12f, 0, 1}), fore{float(e) * 0.12f, 0, 1};
        f[size_t(t)] = {hang(knee - top, fore), top}, f[size_t(t + 1)] = {hang(ankle - knee, fore), knee};
        f[size_t(t + 2)] = {turned({0, float(e) * 0.13f, 0}) * turned({tip, 0, 0}), ankle};
    }
    return f;
}

std::vector<Skeleton::Point> Skeleton::pose(const Frames& f, bool whole) const {
    std::vector<Point> o(rest_.size());
    struct Leg { V3 hip, knee, ankle; } legs[2];
    for (int k = 0; k < 2; k++) legs[k] = {f[size_t(k ? L_THIGH : R_THIGH)].at, f[size_t(k ? L_SHIN : R_SHIN)].at, f[size_t(k ? L_FOOT : R_FOOT)].at};
    for (size_t i = 0; i < o.size(); i++) {
        const Frame& b = f[bone_[i]];
        o[i] = {b.at + b.t * rest_[i].p, b.t * rest_[i].n};
        if (bone_[i] != CLOTH || !whole) continue;
        V3& p = o[i].p;
        float push = 0;
        for (const Leg& l : legs) {
            const V3 a = p.y > l.knee.y ? l.hip : l.knee, c = p.y > l.knee.y ? l.knee : l.ankle;
            const float t = std::clamp((a.y - p.y) / std::max(1.f, a.y - c.y), 0.f, 1.f);
            const V3 q = mix(a, c, t);
            const float need = q.z + 6.2f - p.z, much = ease((13 - std::fabs(p.x - q.x)) / 8) * ease((l.hip.y - 1 - p.y) / 7);
            push = std::max(push, need * much);
        }
        p.z += push;
    }
    return o;
}

// ---------------------------------------------------------------- what he does

Guard::Guard(std::vector<V3> round, int from) : at(round[size_t(from)]), round_(std::move(round)), to_((size_t(from) + 1) % round_.size()) {
    const V3 d = round_[to_] - at;
    yaw = std::atan2(d.x, d.z);
}

void Guard::step(float dt, V3 you, bool sees, const std::function<void(V3&)>& solid) {
    clock_ += dt;
    const V3 d{you.x - at.x, 0, you.z - at.z};
    const float far = length(d);
    close_ = far < 900;
    if (dead_) {
        for (Piece& p : pieces_) if (thrown_ && !p.rests) { const float y = p.f.at.y; solid(p.f.at), p.f.at.y = y; }
        return;
    }
    auto go = [&](float& v, float to, float speed) { v += std::clamp(to - v, -speed * dt, speed * dt); };
    if (angry_ > 0) angry_ -= dt;
    if (angry_ > 0 && sees && far < 1400) angry_ = std::max(angry_, 10.f);
    const bool chases = angry_ > 0 && sees && far < 1400, notes = sees && far < (near_ > 0.5f ? 430.f : 340.f);
    go(near_, notes || chases ? 1.f : 0.f, 3);
    V3 goal = chases ? you : round_[to_];
    if (!chases && std::hypot(goal.x - at.x, goal.z - at.z) < 25) to_ = (to_ + 1) % round_.size(), goal = round_[to_];
    const V3 way{goal.x - at.x, 0, goal.z - at.z};
    const bool on = chases ? far > (going_ > 0.05f ? 160.f : 190.f) && !duel.strikes() && !duel.hurt() : !notes;
    const float want = on ? std::atan2(way.x, way.z) : std::atan2(d.x, d.z), off = std::remainder(want - yaw, 2 * PI);
    go(turning_, std::fabs(off) > (turning_ > 0.05f || on ? 0.04f : 0.5f) ? 1.f : 0.f, 4);
    yaw += std::clamp(off, -1.9f * dt, 1.9f * dt) * turning_;
    go(going_, on && std::fabs(off) < 0.7f ? 1.f : 0.f, 2);
    const float pace = chases ? 1.35f : 0.95f;
    phase_ += dt * pace * std::max(going_, turning_ * std::min(1.f, std::fabs(off) * 2) * 0.6f), phase_ -= std::floor(phase_);
    if (going_ > 0 && on) {
        at = at + V3{std::sin(yaw), 0, std::cos(yaw)} * (Skeleton::STRIDE * pace * going_ * dt);
        const float y = at.y;
        solid(at), at.y = y;
    }
    duel.step(dt, chases && far < 215 && std::fabs(off) < 0.4f);
    if (duel.hurt() && far > 1) {                 // it throws him back
        at = at - d * (130 * duel.reels() * dt / far);
        const float y = at.y;
        solid(at), at.y = y;
    }
    go(up_, chases ? 1.f : 0.f, 2.2f);
    const float seen = std::remainder(std::atan2(d.x, d.z) - yaw, 2 * PI), k = 1 - std::exp(-dt * 5);
    const bool looks = sees && far < 700 && std::fabs(seen) < 1.7f;
    headYaw_ += ((looks ? std::clamp(seen, -0.8f, 0.8f) : 0.f) - headYaw_) * k;
    headPitch_ += ((looks ? std::clamp((you.y - at.y - 152) / std::max(far, 60.f), -0.35f, 0.2f) : 0.f) - headPitch_) * k;
}

void Guard::burst(V3 push) { if (!dead_) dead_ = true, push_ = push; }

void Guard::fall(const Skeleton& s, float floor, float dt) {
    for (size_t b = 0; b < pieces_.size(); b++) {
        Piece& p = pieces_[b];
        if (p.rests) continue;
        p.v.y -= 760 * dt, p.f.at = p.f.at + p.v * dt;
        p.f.t = turned(p.spin * dt) * p.f.t;
        float low = 1e9f;
        for (const V3& e : s.ends[b]) low = std::min(low, (p.f.t * e).y);
        const float in = floor + 0.4f - (p.f.at.y + low);
        if (in <= 0) continue;
        p.f.at.y += in;
        if (p.v.y < 0) p.v.y *= -0.28f;
        const float k = std::exp(-dt * 7);
        p.v.x *= k, p.v.z *= k, p.spin = p.spin * k;
        // It comes to lie as flat as it can: its middle sinks towards the ground.
        float best = 0;
        V3 tip, mid;
        for (const V3& e : s.ends[b]) mid = mid + p.f.t * e * (1.f / float(s.ends[b].size()));
        for (const V3& e : s.ends[b]) if ((p.f.t * e).y < low + 0.01f) tip = p.f.t * e;
        const V3 arm = mid - tip, turn = cross(V3{0, -1, 0}, V3{arm.x, 0, arm.z});
        best = length(turn);
        if (best > 0.8f) p.spin = p.spin + turn * (-dt * 42 / (best + 6));
        if (length(p.v) < 14 && length(p.spin) < 0.35f && (p.v.y < 10)) p.rests = true;
    }
}

void Guard::lie(const Skeleton& s, float floor) {
    burst({-60, 0, 20});
    for (int i = 0; i < 500; i++) now(s, floor, 1 / 90.f);
}

std::vector<Skeleton::Point> Guard::now(const Skeleton& s, float floor, float dt) {
    at.y = floor;
    if (!thrown_) {
        Skeleton::Stance q;
        q.walk = std::max(going_, turning_ * 0.35f), q.phase = phase_, q.up = up_, q.strike = duel.down() - 0.28f * duel.lifted() - 0.34f * duel.reels(), q.headYaw = headYaw_, q.headPitch = headPitch_, q.clock = clock_;
        Skeleton::Frames f = Skeleton::frames(q);
        const float c = std::cos(yaw), k = std::sin(yaw);
        auto turn = [&](V3 v) { return V3{v.x * c + v.z * k, v.y, v.z * c - v.x * k}; };
        if (!dead_) {
            std::vector<Skeleton::Point> p = s.pose(f);
            for (auto& v : p) v.p = turn(v.p) + at, v.n = turn(v.n);
            return p;
        }
        uint32_t dice = 77;
        auto roll = [&](float a, float b) { dice = dice * 1103515245u + 12345u; return a + (b - a) * float(dice >> 16 & 0x7FFF) / 32767; };
        for (size_t b = 0; b < pieces_.size(); b++) {
            Piece& p = pieces_[b];
            p.f = {{turn(f[b].t.x), turn(f[b].t.y), turn(f[b].t.z)}, turn(f[b].at) + at};
            p.v = push_ * roll(0.5f, 1.15f) + V3{roll(-150, 150), roll(40, 260), roll(-90, 90)}, p.spin = {roll(-7, 7), roll(-5, 5), roll(-7, 7)};
        }
        thrown_ = true;
    }
    for (float left = std::min(dt, 0.05f); left > 0; left -= 1 / 120.f) fall(s, floor, std::min(left, 1 / 120.f));
    Skeleton::Frames f;
    for (size_t b = 0; b < f.size(); b++) f[b] = pieces_[b].f;
    return s.pose(f, false);
}
