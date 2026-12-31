#include "arms.h"
#include <optional>

namespace {
constexpr float PI = 3.14159265f;
enum Tile { STEEL, IRON, BONE_, BLACK, RED, SKIN, LEATHER, CLOTH, TILES };
constexpr int SIDE = 256, SIZE = 1024;
constexpr float DOTS = 5;                                  // of the texture, a unit

float ease(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
float noise(int x, int y, uint32_t seed) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xFFFF) / 65535;
}
float cloud(float x, float y, uint32_t seed) {
    float sum = 0, much = 0.5f;
    for (uint32_t i = 0; i < 4; i++) {
        const int ix = int(std::floor(x)), iy = int(std::floor(y));
        const float a = ease(x - float(ix)), b = ease(y - float(iy));
        sum += much * ((noise(ix, iy, seed + i) * (1 - a) + noise(ix + 1, iy, seed + i) * a) * (1 - b) + (noise(ix, iy + 1, seed + i) * (1 - a) + noise(ix + 1, iy + 1, seed + i) * a) * b);
        much *= 0.55f, x *= 2.03f, y *= 2.03f;
    }
    return sum;
}
// How light each stuff is at a point of its square: only which is lighter counts. y: along the thing.
float grain(int tile, float x, float y) {
    switch (tile) {
    case STEEL: return 0.6f * cloud(x * 0.09f, y * 0.008f, 1) + 0.4f * cloud(x * 0.03f, y * 0.03f, 5);
    case IRON: return 0.6f * cloud(x * 0.035f, y * 0.035f, 11) + 0.4f * cloud(x * 0.12f, y * 0.02f, 15);
    case BONE_: return 0.6f * cloud(x * 0.09f, y * 0.02f, 21) + 0.4f * cloud(x * 0.03f, y * 0.03f, 25);
    case RED: return 0.5f * cloud(x * 0.05f, y * 0.05f, 31) + 0.5f * (0.5f + 0.5f * std::sin(y * 0.42f + x * 0.12f));     // (a cord wound round it)
    case SKIN: return 0.5f * cloud(x * 0.02f, y * 0.02f, 41) + 0.5f * cloud(x * 0.08f, y * 0.08f, 45);
    case LEATHER: return 0.45f * cloud(x * 0.03f, y * 0.03f, 51) + 0.55f * std::fabs(cloud(x * 0.09f, y * 0.09f, 55) - 0.45f) * 2.4f;
    case CLOTH: return 0.6f * cloud(x * 0.03f, y * 0.015f, 61) + 0.2f * (0.5f + 0.5f * std::sin(x * 1.6f)) + 0.2f * (0.5f + 0.5f * std::sin(y * 1.6f));
    default: return cloud(x * 0.04f, y * 0.04f, 71);
    }
}
// Where the pictures show that stuff: which of the two films and pictures, and a box in it (320 x 200); and what it is like if they aren't there.
struct Shown { int film, frame, x0, y0, x1, y1; float light; V3 low, high; };
const Shown SHOWN[TILES] = {{0, 10, 13, 20, 60, 160, 0.85f, {84, 88, 84}, {168, 172, 164}}, {1, 8, 5, 30, 110, 95, 1.25f, {38, 38, 40}, {112, 112, 114}}, {0, 10, 8, 173, 120, 187, 0.85f, {130, 104, 70}, {206, 172, 122}}, {-1, 0, 0, 0, 0, 0, 1, {14, 13, 12}, {44, 42, 40}},
    {1, 8, 80, 108, 105, 190, 1.4f, {46, 14, 12}, {112, 36, 28}}, {0, 20, 173, 149, 200, 173, 0.85f, {134, 96, 64}, {200, 154, 108}}, {0, 18, 53, 167, 226, 197, 1, {58, 32, 14}, {128, 78, 38}}, {0, 18, 247, 154, 317, 197, 0.8f, {96, 98, 100}, {158, 160, 162}}};

V3 along(const std::vector<V3>& p, float t) {              // a smooth way through all of them
    const int n = int(p.size());
    if (n == 2) return mix(p[0], p[1], t);
    const float x = std::clamp(t, 0.f, 1.f) * float(n - 1);
    const int i = std::min(int(x), n - 2);
    const float k = x - float(i);
    const V3 a = i ? p[size_t(i - 1)] : p[0] * 2 - p[1], b = p[size_t(i)], c = p[size_t(i + 1)], d = i + 2 < n ? p[size_t(i + 2)] : p[size_t(n - 1)] * 2 - p[size_t(n - 2)];
    return b + (c - a) * (0.5f * k) + (a * 2 - b * 5 + c * 4 - d) * (0.5f * k * k) + (b * 3 - a - c * 3 + d) * (0.5f * k * k * k);
}
}  // namespace

// Builds them: surfaces, each on one part and of one stuff. A weapon's grip is about 0, and it goes along y; the sleeve goes from the
// wrist along z.
struct Smith {
    Arms& s;
    uint32_t dice = 5;
    float roll(float a, float b) { dice = dice * 1103515245u + 12345u; return a + (b - a) * float(dice >> 16 & 0x7FFF) / 32767; }

    // Over u and v, 0 to 1; wide and high: how large the piece of its stuff is.
    void surface(Arms::Part part, int tile, int nu, int nv, float wide, float high, const std::function<V3(float, float)>& f, const std::function<float(float, float)>& dark = {}) {
        const uint32_t first = uint32_t(s.rest_.size());
        const float room = float(SIDE - 20), w = std::min(room, wide * DOTS), h = std::min(room, high * DOTS);
        const float x = float(tile % 4 * SIDE) + 10 + roll(0, room - w), y = float(tile / 4 * SIDE) + 10 + roll(0, room - h);
        for (int j = 0; j <= nv; j++)
            for (int i = 0; i <= nu; i++) {
                const float u = float(i) / float(nu), v = float(j) / float(nv), e = 0.4f / float(nu), g = 0.4f / float(nv);
                V3 n = cross(f(u + e, v) - f(u - e, v), f(u, v + g) - f(u, v - g));
                n = length(n) > 1e-9f ? unit(n) : V3{0, 1, 0};
                s.rest_.push_back({f(u, v), n * std::clamp(dark ? dark(u, v) : 1.f, 0.05f, 1.4f)});
                s.part_.push_back(part);
                s.places.push_back({(x + w * u) / SIZE, (y + h * v) / SIZE});
                const uint32_t q = first + uint32_t(j * (nu + 1) + i), r = uint32_t(nu + 1);
                if (i && j) s.tri.insert(s.tri.end(), {q - r - 1, q - r, q, q - r - 1, q, q - 1});
            }
    }
    // A rod with round ends through points; thick: at a share of its way; flat: along `up`, against across it.
    void rod(Arms::Part part, int tile, const std::vector<V3>& way, const std::function<float(float)>& thick, int round = 16, int parts = 20, float flat = 1, V3 up = {0.02f, 0, 1}, float dark = 1) {
        float far = 0;
        for (size_t i = 1; i < way.size(); i++) far += length(way[i] - way[i - 1]);
        surface(part, tile, round, parts, 2 * PI * thick(0.5f), far, [=](float u, float v) {
            v = std::clamp(v, 0.f, 1.f);
            constexpr float ENDS = 0.1f;
            float t = (v - ENDS) / (1 - 2 * ENDS), cap = 1, out = 0;
            if (t < 0) { const float a = (ENDS - v) / ENDS * PI / 2; cap = std::cos(a), out = -std::sin(a), t = 0; }
            if (t > 1) { const float a = (v - 1 + ENDS) / ENDS * PI / 2; cap = std::cos(a), out = std::sin(a), t = 1; }
            const float r = thick(t), a = 2 * PI * u;
            const V3 d = unit(along(way, std::min(1.f, t + 0.02f)) - along(way, std::max(0.f, t - 0.02f))), side = unit(cross(d, up)), over = cross(side, d);
            return along(way, t) + d * (out * r) + side * (std::cos(a) * r * cap) + over * (std::sin(a) * r * cap * flat);
        }, [=](float, float) { return dark; });
    }
    struct Flat2 { float r, y; };
    // Turned about y at c: how thick at which height.
    void lathe(Arms::Part part, int tile, V3 c, const std::vector<Flat2>& prof, int n = 24, float dark = 1) {
        std::vector<V3> q;
        for (const Flat2& p : prof) q.push_back({p.r, p.y, 0});
        surface(part, tile, n, int(prof.size()) * 5, 2 * PI * 3, std::fabs(prof.back().y - prof.front().y), [=](float u, float v) {
            const V3 p = along(q, std::clamp(v, 0.f, 1.f));
            const float r = std::max(0.02f, p.x);
            return c + V3{r * std::cos(2 * PI * u), p.y, -r * std::sin(2 * PI * u)};
        }, [=](float, float) { return dark; });
    }
    void sword() {
        // The blade: waves that grow longer towards its point; four sides, with a ridge along the middle of each face.
        constexpr float FROM = 9, TO = 86;
        for (float face : {1.f, -1.f})
            surface(Arms::BLADE, STEEL, 12, 170, 7, TO - FROM, [=](float u, float v) {
                const float k = std::clamp(v, 0.f, 1.f), y = FROM + (TO - FROM) * v;
                const float mid = 1.75f * std::sin(k * 2 * PI * 4.2f) * ease(k * 8) * (1 - 0.35f * k), half = 3.1f * (1 - 0.45f * k) * std::sqrt(std::max(0.f, 1 - std::pow(k, 9.f)));
                const float x = (2 * u - 1) * face, ridge = 0.95f * (1 - 0.4f * k) * (1 - std::fabs(x));
                return V3{mid + x * half, y, face * ridge * std::min(1.f, half)};
            }, [=](float u, float) { const float x = std::fabs(2 * u - 1); return x < 0.16f ? 0.72f : 1.f + 0.25f * x; });
        // The guard: a bone, with black ends.
        rod(Arms::BLADE, BONE_, {{-10.5f, 9.2f, 0}, {-5, 8.4f, 0}, {0, 8, 0}, {5, 8.4f, 0}, {10.5f, 9.2f, 0}}, [](float t) { const float e = std::fabs(2 * t - 1); return 1.15f + 0.75f * e * e * e * e + 0.55f * std::exp(-e * e * 30); }, 20, 44);
        for (float x : {-1.f, 1.f}) rod(Arms::BLADE, BLACK, {{x * 9.8f, 9.1f, 0}, {x * 12.6f, 9.5f, 0}}, [](float t) { return 1.75f - 0.35f * t; }, 18, 12, 1, {0, 0, 1}, 1.2f);
        rod(Arms::BLADE, LEATHER, {{0, 8, 0}, {0, -9, 0}}, [](float t) { return 1.35f + 0.18f * std::sin(t * 60) + 0.25f * std::sin(t * PI); }, 18, 70);
        rod(Arms::BLADE, BONE_, {{0, -8.6f, 0}, {0, -11.6f, 0}}, [](float t) { return 1.5f + 0.7f * std::sin(t * PI); }, 18, 16);
    }
    void hammer() {
        rod(Arms::MALLET, RED, {{0, -13, 0}, {0, 20, 0}, {0, 44, 0}}, [](float t) { return 1.55f + 0.10f * std::sin(t * 170); }, 18, 200);
        for (float y : {30.f, 34.f, 38.f, 42.f}) lathe(Arms::MALLET, RED, {0, y, 0}, {{1.6f, -1.9f}, {2.3f, -1}, {2.3f, 1}, {1.6f, 1.9f}}, 18, 0.8f);      // (wound thicker below the head)
        lathe(Arms::MALLET, IRON, {0, -13, 0}, {{0, -3}, {1.5f, -2.6f}, {2.1f, -1.2f}, {1.9f, 0.4f}, {1.5f, 1.4f}});
        // The head: a block along x, its edges cut off, its faces a little smaller; and a band round its middle.
        constexpr float HALF = 17.5f, HIGH = 9.2f, DEEP = 8.2f, MID = 53;
        auto cut = [](float u, float h, float d, float edge) {              // its outline, 0 to 1 round it: eight straight sides
            const float a = std::fmod(u + 1, 1.f) * 8;
            const int k = int(a) % 8;
            const V3 c[8] = {{h - edge, d, 0}, {h, d - edge, 0}, {h, edge - d, 0}, {h - edge, -d, 0}, {edge - h, -d, 0}, {-h, edge - d, 0}, {-h, d - edge, 0}, {edge - h, d, 0}};
            return mix(c[k], c[(k + 1) % 8], a - std::floor(a));
        };
        surface(Arms::MALLET, IRON, 64, 26, 46, 40, [=](float u, float v) {
            const float x = -HALF + 2 * HALF * std::clamp(v, 0.f, 1.f), e = std::clamp((HALF - std::fabs(x)) / 5, 0.f, 1.f), k = 0.84f + 0.16f * e;
            const V3 q = cut(u, HIGH * k, DEEP * k, 2.6f);
            return V3{x, MID + q.x, q.y};
        });
        for (float s : {-1.f, 1.f})
            surface(Arms::MALLET, IRON, 32, 6, 14, 14, [=](float u, float v) { const V3 q = cut(u, HIGH * 0.84f, DEEP * 0.84f, 2.6f) * std::max(v, 0.01f); return V3{s * (HALF + 0.6f * (1 - v * v)), MID + q.x, q.y}; }, [](float, float) { return 1.25f; });
        surface(Arms::MALLET, IRON, 64, 8, 46, 6, [=](float u, float v) {
            const float t = std::clamp(v, 0.f, 1.f), up = std::min({t * 5, (1 - t) * 5, 1.f});
            const V3 q = cut(u, HIGH + 0.9f * up, DEEP + 0.9f * up, 2.9f);
            return V3{-3 + 6 * t, MID + q.x, q.y};
        }, [](float, float) { return 0.75f; });
        lathe(Arms::MALLET, STEEL, {0, MID + HIGH, 0}, {{2.6f, 0}, {1.7f, 1.4f}, {2.1f, 2.4f}, {3, 4.1f}, {2.7f, 5.8f}, {1.5f, 6.9f}, {0, 7.3f}}, 24, 1.1f);
    }
    // The farmer's: a broad blade, bent back towards its point, sharp on one side; a black knob before the hand.
    void knife() {
        constexpr float FROM = 6, TO = 45;
        for (float face : {1.f, -1.f})
            surface(Arms::DAGGER, STEEL, 14, 90, 9, TO - FROM, [=](float u, float v) {
                const float k = std::clamp(v, 0.f, 1.f), y = FROM + (TO - FROM) * v, x = face > 0 ? u : 1 - u;
                const float back = 1.9f - 2.6f * std::sin(k * 2.2f) + 3.4f * k * k, edge = back - 5.6f * (0.72f + 0.36f * std::sin(k * PI * 0.72f)) * std::sqrt(std::max(0.f, 1 - std::pow(k, 3.2f)));
                const float t = std::clamp(x, 0.f, 1.f), thick = 0.55f * std::min(1.f, (1 - t) * 1.5f) * (1 - 0.5f * k) * std::min(1.f, (back - edge) / 2);
                return V3{back + (edge - back) * x, y, face * thick};
            }, [](float u, float) { return 0.92f + 0.2f * std::fabs(2 * u - 1); });
        lathe(Arms::DAGGER, BLACK, {0, 5.8f, 0}, {{0.6f, 1.7f}, {2.6f, 1.2f}, {3.3f, 0}, {2.7f, -1.1f}, {1.6f, -1.6f}}, 28, 1.3f);
        rod(Arms::DAGGER, BLACK, {{0, 5, 0}, {0, -8.4f, 0}}, [](float t) { return 1.5f + 0.35f * t + 0.12f * std::sin(t * 55); }, 18, 60, 1, {0.02f, 0, 1}, 1.2f);
        lathe(Arms::DAGGER, BLACK, {0, -8.8f, 0}, {{0, -2}, {1.7f, -1.5f}, {2.4f, 0}, {1.8f, 1.2f}}, 22, 1.4f);
    }
    // The right hand about a grip as thick as theirs: the back of it to the right, the fingers round its front, the thumb over them.
    void fist() {
        for (int k = 0; k < 4; k++) {
            const float y = 3.9f - 2.35f * float(k), r = k == 3 ? 1.02f : 1.2f, R = 2.7f + (k == 1 || k == 2 ? 0.15f : 0.f);
            std::vector<V3> way;
            for (int i = 0; i <= 9; i++) {
                const float a = (-52 + 262 * float(i) / 9) * PI / 180, bend = 0.35f * std::fabs(std::sin(a * 1.5f + 0.5f));       // (its joints stand out)
                way.push_back({(R + bend) * std::cos(a) + (i == 0 ? 0.9f : 0.f), y - 0.25f * float(i) / 9, (R + bend) * std::sin(a)});
            }
            rod(Arms::FIST, SKIN, way, [r](float t) { return r * (1 - 0.18f * t) * (1 + 0.07f * std::cos(t * 2 * PI * 3)); }, 16, 40, 1, {0, 1, 0});
        }
        rod(Arms::FIST, SKIN, {{1.2f, -1, -4.6f}, {-1.6f, 1.6f, -4}, {-3.4f, 4, -1.6f}, {-3.3f, 5, 1.2f}, {-2, 5.2f, 3}}, [](float t) { return 1.55f - 0.45f * t + 0.12f * std::sin(t * 9); }, 16, 30);
        // The palm and the back of the hand, down to the wrist.
        surface(Arms::FIST, SKIN, 34, 26, 24, 16, [](float u, float v) {
            const float a = 2 * PI * u, t = std::clamp(v, 0.f, 1.f), full = std::sin(PI * std::clamp(0.10f + 0.62f * t, 0.f, 1.f));
            const V3 c = mix(V3{2.5f, 0.6f, -0.6f}, V3{1.6f, -1.2f, -10.5f}, t);
            const float w = (t < 0.15f ? std::sqrt(t / 0.15f) : 1.f), high = (5 * full * (1 - 0.42f * t) + 0.6f * t) * w, wide = (2.5f * full + 0.2f + 0.3f * t) * w;
            return c + V3{wide * std::cos(a), high * std::sin(a), 0};
        });
    }
    void sleeve() {
        rod(Arms::SLEEVE, SKIN, {{0, 0, -1}, {0, 0, 8}}, [](float) { return 2.5f; }, 20, 10, 1.12f, {0, 1, 0});
        surface(Arms::SLEEVE, LEATHER, 40, 44, 26, 30, [](float u, float v) {
            const float t = std::clamp(v, 0.f, 1.f), a = 2 * PI * u, r = 3.05f + 2 * ease(t) + 0.10f * std::sin(t * 23 + 2 * std::sin(a)) + (t < 0.05f ? 0.35f * std::sin(t / 0.05f * PI) : 0);
            return V3{r * std::cos(a), r * 1.08f * std::sin(a), 3.4f + 25 * t};
        });
        surface(Arms::SLEEVE, CLOTH, 48, 40, 36, 30, [](float u, float v) {
            const float t = std::clamp(v, 0.f, 1.f), a = 2 * PI * u;
            const float r = (5.4f + 2.6f * ease(t * 1.6f) + 0.35f * std::sin(a * 5 + t * 4) * t + 0.3f * std::sin(t * 17 + std::sin(a * 2))) * (t < 0.06f ? 0.86f + 0.14f * t / 0.06f : 1);
            return V3{r * std::cos(a), r * 1.05f * std::sin(a), 25.5f + 34 * t};
        });
    }

    void paint(const std::optional<dl::Hnm> (&film)[2]) {
        s.atlas.size = SIZE, s.atlas.px.assign(size_t(SIZE) * SIZE, 0xFF000000u);
        for (int t = 0; t < TILES; t++) {
            const Shown& p = SHOWN[t];
            std::vector<V3> seen;
            if (p.film >= 0 && film[p.film] && film[p.film]->frameCount() > size_t(p.frame)) {
                const dl::Hnm& h = *film[p.film];
                const dl::Image f = h.frame(size_t(p.frame));
                for (int y = std::max(p.y0, int(f.y)); y < std::min(p.y1, int(f.y + f.h)); y++)
                    for (int x = std::max(p.x0, int(f.x)); x < std::min(p.x1, int(f.x + f.w)); x++)
                        if (const uint8_t v = f.pixels[size_t((y - f.y) * f.w + x - f.x)]) { const uint8_t* q = &h.palette().rgb[size_t(v) * 3]; seen.push_back(V3{float(q[0]), float(q[1]), float(q[2])} * p.light); }
            }
            if (seen.size() < 40) for (seen.clear(); seen.size() < 64;) seen.push_back(mix(p.low, p.high, float(seen.size()) / 63));
            auto light = [](V3 c) { return c.x * 0.3f + c.y * 0.55f + c.z * 0.15f; };
            std::sort(seen.begin(), seen.end(), [&](V3 a, V3 b) { return light(a) < light(b); });
            seen = std::vector<V3>(seen.begin() + std::ptrdiff_t(seen.size() / 6), seen.end());        // (the darkest are its unlit side)
            const int n = int(seen.size()), w = std::max(1, n / 10);
            std::vector<V3> even(seen.size());
            for (int i = 0; i < n; i++) { V3 sum; int many = 0; for (int k = std::max(0, i - w); k <= std::min(n - 1, i + w); k++) sum = sum + seen[size_t(k)], many++; even[size_t(i)] = sum * (1 / float(many)); }
            std::vector<float> g(size_t(SIDE) * SIDE);
            for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) g[size_t(y * SIDE + x)] = grain(t, float(x), float(y));
            std::vector<float> order = g;
            std::sort(order.begin(), order.end());
            for (int y = 0; y < SIDE; y++)
                for (int x = 0; x < SIDE; x++) {
                    const float k = float(std::lower_bound(order.begin(), order.end(), g[size_t(y * SIDE + x)]) - order.begin()) / float(order.size()) * float(n - 1);
                    const size_t i = size_t(k);
                    const V3 c = mix(even[i], even[std::min(i + 1, size_t(n - 1))], k - float(i));
                    auto b = [](float v) { return uint32_t(std::clamp(v, 0.f, 255.f) + 0.5f); };
                    s.atlas.px[size_t((t / 4 * SIDE + y) * SIZE + t % 4 * SIDE + x)] = 120u << 24 | b(c.z) << 16 | b(c.y) << 8 | b(c.x);
                }
        }
    }
};

std::unique_ptr<Arms> Arms::make(const dl::Resources& res) {
    std::unique_ptr<Arms> a(new Arms);
    Smith m{*a};
    m.sword(), m.hammer(), m.knife(), m.fist(), m.sleeve();
    std::optional<dl::Hnm> film[2];
    for (int k = 0; k < 2; k++)
        try { if (const auto b = res.tryLoad(k ? "AR\\MART0001.HNM" : "AR\\EPEE0001.HNM")) film[k].emplace(*b); } catch (const std::exception&) {}
    m.paint(film);
    return a;
}

std::vector<Farmer::Point> Arms::pose(const Held& sword, const Held& hammer, const Held& knife, const V3* elbow, const Held& hand) const {
    std::vector<Farmer::Point> out(rest_.size());
    const V3 wrist = hand.at + hand.t * V3{1.6f, -1.2f, -9.5f};
    Turn arm;
    if (elbow) {
        const V3 z = unit(*elbow - wrist), x = unit(cross(hand.t.y, z));
        arm = {x, cross(z, x), z};
    }
    for (size_t i = 0; i < out.size(); i++) {
        const Farmer::Point& p = rest_[i];
        const Held* h = part_[i] == BLADE ? &sword : part_[i] == MALLET ? &hammer : part_[i] == DAGGER ? &knife : part_[i] == FIST && elbow ? &hand : nullptr;
        if (h && (h->there || h == &hand)) out[i] = {h->at + h->t * p.p * h->size, h->t * p.n};
        else if (part_[i] == SLEEVE && elbow) out[i] = {wrist + arm * p.p, arm * p.n};
        else out[i] = {{0, -1e5f, 0}, {0, 1, 0}};           // (nowhere)
    }
    return out;
}

namespace {
// The arm at one moment of a blow: when, the hand, where the weapon points, the elbow.
struct Key { float t; V3 hand, way, elbow; };
const V3 REST{15.5f, -20, 35}, READY = {-0.10f, 0.58f, 0.80f}, ELBOW{25, -39, 8};
const std::vector<Key> BLOWS[3] = {
    // from the upper right across to the left
    {{0, REST, READY, ELBOW}, {0.30f, {24, 5, 33}, {0.50f, 0.85f, -0.10f}, {31, -22, 14}}, {0.46f, {9, -4, 45}, {-0.30f, 0.45f, 0.84f}, {30, -25, 16}}, {0.58f, {-8, -11, 45}, {-0.93f, 0.02f, 0.35f}, {20, -28, 18}}, {0.70f, {-14, -17, 40}, {-0.98f, -0.20f, -0.05f}, {14, -30, 16}}, {1, REST, READY, ELBOW}},
    // back from the left
    {{0, REST, READY, ELBOW}, {0.30f, {-9, 0, 34}, {-0.75f, 0.65f, 0.05f}, {14, -20, 14}}, {0.46f, {6, -5, 45}, {0.05f, 0.42f, 0.90f}, {22, -25, 15}}, {0.58f, {19, -10, 42}, {0.85f, 0.05f, 0.52f}, {27, -28, 12}}, {0.70f, {25, -14, 36}, {0.97f, -0.10f, 0.05f}, {29, -31, 8}}, {1, REST, READY, ELBOW}},
    // down from above
    {{0, REST, READY, ELBOW}, {0.32f, {13, 11, 30}, {-0.05f, 0.80f, -0.60f}, {27, -16, 14}}, {0.46f, {7, 3, 44}, {-0.05f, 0.62f, 0.78f}, {26, -22, 16}}, {0.58f, {4, -9, 48}, {-0.06f, -0.05f, 1}, {24, -27, 17}}, {0.70f, {4, -20, 45}, {-0.08f, -0.45f, 0.89f}, {24, -33, 14}}, {1, REST, READY, ELBOW}}};
Key at(const std::vector<Key>& keys, float t) {
    size_t i = 0;
    while (i + 2 < keys.size() && t > keys[i + 1].t) i++;
    const Key &a = keys[i ? i - 1 : 0], &b = keys[i], &c = keys[i + 1], &d = keys[std::min(i + 2, keys.size() - 1)];
    const float k = std::clamp((t - b.t) / (c.t - b.t), 0.f, 1.f), long_ = c.t - b.t;
    auto go = [&](V3 Key::*m) {         // smooth through all of them, however long each lasts
        const V3 u = i ? (c.*m - a.*m) * (long_ / (c.t - a.t)) : V3{}, v = i + 2 < keys.size() ? (d.*m - b.*m) * (long_ / (d.t - b.t)) : V3{};
        const float k2 = k * k, k3 = k2 * k;
        return b.*m * (2 * k3 - 3 * k2 + 1) + u * (k3 - 2 * k2 + k) + c.*m * (3 * k2 - 2 * k3) + v * (k3 - k2);
    };
    return {t, go(&Key::hand), unit(go(&Key::way)), go(&Key::elbow)};
}
constexpr float HITS = 0.50f;
}  // namespace

void Swing::step(float dt) {
    out_ += std::clamp((wanted_ || at_ >= 0 ? 1.f : 0.f) - out_, -3.5f * dt, 3.5f * dt);
    shaken_ = std::max(0.f, shaken_ - dt * 5);
    if (at_ < 0) return;
    at_ += dt * quick_ / 0.68f;
    if (at_ >= 0.82f && again_) begin();
    if (at_ >= 1) at_ = -1;
}
bool Swing::lands() {
    if (at_ < HITS || hit_) return false;
    return hit_ = true;
}
void Swing::now(float walked, float moves, float seconds, Arms::Held& hand, V3& elbow) const {
    const Key k = at(BLOWS[kind_], at_ < 0 ? 0 : at_);
    const float calm = at_ < 0 ? 1.f : 0.f, low = 1 - ease(out_);
    const V3 sway{calm * (1.1f * moves * std::sin(walked) + 0.25f * std::sin(seconds * 1.1f)), calm * (0.8f * moves * std::fabs(std::cos(walked)) + 0.35f * std::sin(seconds * 1.7f)) - 34 * low, -1.5f * shaken_ * std::cos(shaken_ * 20)};
    hand.there = out_ > 0.02f, hand.at = k.hand + sway, elbow = k.elbow + sway * 0.7f;
    // Its guard lies across the arm: the hand could not hold it otherwise.
    const V3 y = unit(k.way + V3{0, 0.05f * shaken_ * std::sin(shaken_ * 25), 0});
    V3 z = hand.at - elbow;
    z = unit(z - y * dot(z, y));
    hand.t = {cross(y, z), y, z}, hand.size = 1;
}
