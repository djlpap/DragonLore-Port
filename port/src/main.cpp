// dlview: viewer for Dragon Lore game data, the first step of the SDL2 port.
//
//   dlview [--archive DRAGON1]... [--data DIR]... [--scale N] COMMAND NAME
//   commands:
//     list [TEXT]   list files (optionally only names containing TEXT)
//     play NAME     play a video (.HNM old or HNM4, .LIP); HNM4 plays its .GLD sound cues
//     loc NAME      browse the viewpoints of a location (.KFG) in file order
//     walk NAME     walk around a location: click hotspots or use the arrow keys
//                   (with --save FILE, NAME may be left out: start where the save was)
//     save FILE     print a summary of a save game (DRAGON.S1..S4)
//     talk C [L]    play character C's lines (or just line L): talking head, voice, subtitle
//     run COND.xxx N   run script N (COND.POR/BLK/VID/OBJ) and report what it changed;
//                   with --save, against that save; --hold OBJECT puts an object on the cursor
//     actors LOC.KFG  print where the location's character stands in each view
//     fight LOC.KFG   fight the location's character blow by blow with the game's dice
//     ambience LOC.KFG [SECONDS]  the location's music and sounds, and what plays (AMBI.BIN)
//     game          play as the game starts: the intro, then the main menu
//                   (--weapon N sets the weapon class; --save FILE uses a save's stats)
//   --weapon N    (walk, fight) put weapon class N in the player's hand (255 = the Spell Book)
//   --spells MASK (walk) the spells known (script global 15; 0xff = all)
//   --spell N     (fight) cast spell N (1..9) each round instead of striking
//   --save-to FILE (walk) where F5 saves and F9 loads (default DLVIEW.S1)
//   --save-dir DIR (walk) where the menus' DRAGON.S1..S4 are (default: the current folder)
//   --menu        (walk) start at the game's main menu
//   --hold N      (walk, run) start holding object N
//   --goto LOC[:VIEW] (game) a new game at location LOC (name like PONT, or number), view VIEW
//   --give N      (game, with --goto) put object N in the satchel; may be repeated
//     locations     list every location (number, name, character, views if its KFG is here)
//     objects       list every object's number and name
//   F1 in the game opens the Enhancement Options menu (not in the original, kept in
//   DLPORT.CFG next to the saves); these switch them on from the command line:
//   --bars        (walk, game) life and mana bars
//   --better-enemies (walk, game) enemy improvements: no idle or frozen characters (old name --steady-foes)
//   --no-damage   (walk, game) nothing lowers your life
//   --fade        (walk, game) cross-fades between scenes
//   --smooth-scaling (walk, game) the picture enlarged with a bicubic filter
//   --sharp-scaling  (walk, game) the same, then sharpened
//   --ai-scaling  (walk, game) the views as tools/upscale.py enlarged them, the rest as --sharp-scaling
//   --touch       (walk, game) touch controls (the left button too)
//   --autosave    (walk, game) save by itself on entering a location (DRAGON.AUT, .AU2)
//   --map         (walk, game) the automatic map (M)
//   --mini-map    (walk, game) the same, and a small one in the corner
//   --clean-outlines (walk, game) bodies in the satchel without their blue fringe
//   --smooth-turning (walk, game) turning on the spot rotates the view
//   --wide-screen black|blurred|decorative|wide (walk, game) beside the picture on a wide screen
//                 (test: DLVIEW_ASPECT=16:9 makes --shot as wide as that screen; DLVIEW_REACH=X puts
//                 the pointer at X, out in the sides when below 0 or past 319)
//     spr NAME      browse a sprite bank (.SPR, or CURSOR.BIN)
//     sound NAME    play a .VOC / .MUS file or every sound in a .SND bank
//   --shot FILE.bmp --after N   render N steps without a window, save a screenshot, exit
//   --click X,Y   (with --shot) click at screen position X,Y first; may be repeated
//   --key NAME    (with --shot) press a key first, e.g. Right, PageDown; may be repeated
//   --wait N      (with --shot) run N steps between the clicks and keys
//   --rclick X,Y  (with --shot) right-click at X,Y
//   --tap X,Y / --dtap X,Y / --press X,Y (with --shot, --touch) a tap, double tap, hold
//   --swipe X,Y,X2,Y2 / --drag X,Y,X2,Y2 (with --shot, --touch) a swipe; a hold, then a drag
//
// Keys: Esc quit, Space pause, Left/Right previous/next (frame, node, sprite page),
//       O toggle overlays (loc), T toggle transparency, A toggle accumulate (old HNM).
//       walk: arrows turn / step, H shows hotspots, I shows the satchel, T talks to
//       the character in the location (until characters are drawn),
//       PgUp/PgDn step through views.
#include "actors.h"
#include "combat.h"
#include "ambience.h"
#include "hnm.h"
#include "kfg.h"
#include "resources.h"
#include "sound.h"
#include "sprite.h"
#include "world.h"
#include "widesides.h"
#include "bigview.h"
#include "automap.h"
#include "save.h"
#include <ctime>
#include <fstream>
#include <iterator>
#include <sys/stat.h>

#include <SDL.h>

#include <algorithm>
#include <deque>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <atomic>
#include <mutex>
#include <future>
#include <thread>
#include <optional>
#include <string>

using namespace dl;

namespace {
// Headless shots wait for work a window would let run in the background (the focal length).
bool gWaitForFocal = false;

constexpr int kW = 320, kH = 200;

// 320x200 indexed screen plus palette.
struct Screen {
    Bytes px = Bytes(kW * kH, 0);
    Palette pal;
    void clear() { std::fill(px.begin(), px.end(), 0); }
    void blit(const uint8_t* src, int x, int y, int w, int h, bool transparent) {
        for (int r = 0; r < h; r++) {
            int yy = y + r;
            if (yy < 0 || yy >= kH) continue;
            for (int c = 0; c < w; c++) {
                int xx = x + c;
                uint8_t v = src[size_t(r) * w + c];
                if (xx < 0 || xx >= kW || (transparent && v == 0)) continue;
                px[size_t(yy) * kW + xx] = v;
            }
        }
    }
    void toArgb(uint32_t* out) const {
        for (int i = 0; i < kW * kH; i++) {
            const uint8_t* c = &pal.rgb[px[size_t(i)] * 3];
            out[i] = 0xFF000000u | uint32_t(c[0]) << 16 | uint32_t(c[1]) << 8 | c[2];
        }
    }
};

// Enhanced, not in the original: a cross-fade from the last frame shown to the
// new scene whenever the mode's scene changes (a new view or location, an animation, a
// conversation). Works on the final colours, so the two palettes don't matter.
struct Fader {
    static constexpr double kSeconds = 0.6;
    std::vector<uint32_t> from, shown;
    std::string key;
    double t = -1;   // seconds into the fade; < 0: none
    // px holds n pixels: the picture, or on a wide screen the picture with its sides.
    void frame(uint32_t* px, const std::string& k, bool on, double dt, size_t n = size_t(kW * kH)) {
        if (!on) t = -1;
        else if (!key.empty() && !k.empty() && k != key && shown.size() == n) { from = shown; t = 0; }
        if (!k.empty()) key = k;
        if (t >= 0) {
            double a = std::min(1.0, t / kSeconds);
            a = a * a * (3 - 2 * a);   // smooth start and end
            int w = int(a * 256), v = 256 - w;
            for (size_t i = 0; i < n; i++) {
                uint32_t p = px[i], q = from[i];
                uint32_t r = (((p >> 16) & 255) * w + ((q >> 16) & 255) * v) >> 8;
                uint32_t g = (((p >> 8) & 255) * w + ((q >> 8) & 255) * v) >> 8;
                uint32_t b = ((p & 255) * w + (q & 255) * v) >> 8;
                px[i] = 0xFF000000u | r << 16 | g << 8 | b;
            }
            t += dt;
            if (t >= kSeconds) t = -1;
        }
        shown.assign(px, px + n);
    }
};

// Enhanced, not in the original: smooth turning. The views of a spot face 8 ways,
// 45 degrees apart, each seeing about 2 * atan(160 / 222) = 71 degrees across (222 fits the
// neighbours' overlaps best; the game draws characters at 220, kFocal), so two neighbours
// overlap. A turn shows the angles between, each column cast as a ray into both pictures (the
// row scaled by the ratio of the two cosines; rows past a picture's top or bottom repeat its
// edge). The two were rendered separately and never match exactly, so where both see the ray
// they are mixed in the middle of the turn (the old picture alone before, the new one after),
// and each fades out over its last 10 degrees: no seam sweeps across the screen.
// A turn is a move to the next facing on the same spot, or any move by a turn hotspot within
// the location (the stair towers' views carry no position or facing: ESC1's are all 0).
struct Turner {
    static constexpr double kSeconds = 0.35;
    std::vector<uint32_t> from, to;
    int dir = 0;        // +1: to is the next facing (to the right), -1: the previous one
    double step = 45;   // degrees between the two pictures
    double yawDeg = 0;  // how far the frame last drawn had turned
    double F = 222;     // the location's focal length (widescreen::estimateFocal)
    double t = -1;      // seconds into the turn; < 0: none
    std::vector<uint8_t> actorOut;   // where the last frame drew the character
    // The character as the new view places it, past that picture's edges too (argb, 0 clear),
    // for where the new picture doesn't reach (turning away from it); and the old view's
    // overlays nearer than it, which hide it there.
    std::vector<uint32_t> extPx;
    ScreenBox extBox;
    std::vector<uint8_t> extFront;
    // The character as the old view showed it when the turn began (fromWith: that frame, with
    // it; fromActor: where it was; oldExt/oldBox: past that picture's edges too). Each view
    // draws it as a flat picture facing that view, so carried far into the other view it would
    // look squeezed: the turn takes it from the one view that has it nearer its middle
    // (useOld, decided on the first frame), all the way through.
    std::vector<uint32_t> fromWith, oldExt;
    std::vector<uint8_t> fromActor;
    ScreenBox oldBox;
    int useOld = -1;
    bool active() const { return t >= 0; }
    void start(std::vector<uint32_t> f, int d, double deg = 45) {
        from = std::move(f); to.clear(); dir = d; step = deg; t = 0;
        fromWith.clear(); oldExt.clear(); fromActor.clear(); useOld = -1;
    }
    void stop() { t = -1; }
    // `scene` is the frame's scenery alone; where the finished frame `px` differs from it (the
    // weapon, the runes, the bars, the pointer) the interface stays put over the turn.
    // With `bare` (the scenery without the character) and `actor` (where scene shows it), the
    // two pictures are turned without it and the character is drawn once over them, turning
    // with the new picture: in both, the copies don't quite meet, and it looked split.
    void frame(uint32_t* px, const uint32_t* scene, double dt, const uint32_t* bare = nullptr, const uint8_t* actor = nullptr) {
        if (t < 0 || from.size() != size_t(kW * kH)) { t = -1; return; }
        actorOut.assign(actor ? size_t(kW * kH) : 0, 0);
        if (to.empty()) {   // the first frame drawn after the turn
            const uint32_t* src = bare ? bare : scene;
            to.assign(src, src + kW * kH);
        }
        double a = std::min(1.0, t / kSeconds);
        a = a * a * (3 - 2 * a);
        const double D = std::acos(-1.0) / 180, half = std::atan(160 / F), feather = std::min(10 * D, 0.2 * half);
        double yaw = a * step * D * dir;
        yawDeg = a * step * dir;
        // The mix runs over the middle half of the turn, so the two pictures overlap only briefly
        // (near things stand a little apart in them).
        double m = std::clamp((a - 0.25) / 0.5, 0.0, 1.0);
        m = m * m * (3 - 2 * m);
        for (int x = 0; x < kW; x++) {
            double off = std::atan((x - 159.5) / F), ray = yaw + off;
            double dF = ray, dT = ray - step * D * dir;
            double eF = std::clamp((half - std::abs(dF)) / feather, 0.0, 1.0);
            double eT = std::clamp((half - std::abs(dT)) / feather, 0.0, 1.0);
            double wF = (1 - m) * eF, wT = m * eT;
            int w = wF + wT > 0 ? int(256 * wT / (wF + wT)) : (eT > eF ? 256 : 0);   // share of the new picture
            auto col = [&](double da, double& k, bool& in) {
                k = std::cos(off) / std::cos(da);
                int c = int(std::floor(159.5 + F * std::tan(da) + 0.5));
                in = c >= 0 && c < kW;
                return std::clamp(c, 0, kW - 1);
            };
            double kF, kT;
            bool inF, inT;
            int xF = col(dF, kF, inF), xT = col(dT, kT, inT);
            for (int y = 0; y < kH; y++) {
                if (px[size_t(y * kW + x)] != scene[size_t(y * kW + x)]) continue;   // the interface
                int rF = int(std::floor(99.5 + (y - 99.5) * kF + 0.5)), rT = int(std::floor(99.5 + (y - 99.5) * kT + 0.5));
                bool hasF = inF && rF >= 0 && rF < kH, hasT = inT && rT >= 0 && rT < kH;
                if (actor && useOld == 1) {   // the character as the old view had it
                    if (hasF && fromActor.size() == size_t(kW * kH) && fromActor[size_t(rF * kW + xF)]) {
                        px[size_t(y * kW + x)] = fromWith[size_t(rF * kW + xF)];
                        actorOut[size_t(y * kW + x)] = 1;
                        continue;
                    }
                    if (!hasF && oldExt.size() == size_t(oldBox.w) * size_t(oldBox.h) && std::abs(dF) < 1.3) {
                        int ax = int(std::floor(159.5 + F * std::tan(dF) + 0.5)) - oldBox.x;
                        int ay = int(std::floor(99.5 + (y - 99.5) * std::cos(off) / std::cos(dF) + 0.5)) - oldBox.y;
                        if (ax >= 0 && ax < oldBox.w && ay >= 0 && ay < oldBox.h) {
                            uint32_t c = oldExt[size_t(ay * oldBox.w + ax)];
                            bool hidden = hasT && extFront.size() == size_t(kW * kH) && extFront[size_t(rT * kW + xT)];
                            if (c && !hidden) {
                                px[size_t(y * kW + x)] = c;
                                actorOut[size_t(y * kW + x)] = 1;
                                continue;
                            }
                        }
                    }
                }
                if (actor && useOld != 1 && hasT && actor[size_t(rT * kW + xT)]) {   // the character, as it is now
                    px[size_t(y * kW + x)] = scene[size_t(rT * kW + xT)];
                    actorOut[size_t(y * kW + x)] = 1;
                    continue;
                }
                if (actor && useOld != 1 && !hasT && extPx.size() == size_t(extBox.w) * size_t(extBox.h) && std::abs(dT) < 1.3) {
                    // past the new picture: the character where the new view would have it
                    int ax = int(std::floor(159.5 + F * std::tan(dT) + 0.5)) - extBox.x;
                    int ay = int(std::floor(99.5 + (y - 99.5) * std::cos(off) / std::cos(dT) + 0.5)) - extBox.y;
                    if (ax >= 0 && ax < extBox.w && ay >= 0 && ay < extBox.h) {
                        uint32_t c = extPx[size_t(ay * extBox.w + ax)];
                        bool hidden = hasF && extFront.size() == size_t(kW * kH) && extFront[size_t(rF * kW + xF)];
                        if (c && !hidden) {
                            px[size_t(y * kW + x)] = c;
                            actorOut[size_t(y * kW + x)] = 1;
                            continue;
                        }
                    }
                }
                uint32_t p = from[size_t(std::clamp(rF, 0, kH - 1) * kW + xF)], q = to[size_t(std::clamp(rT, 0, kH - 1) * kW + xT)];
                // Past one picture's top or bottom the other gives the pixel, if it has it.
                int ww = hasF == hasT ? w : hasT ? 256 : 0;
                if (ww <= 0) { px[size_t(y * kW + x)] = p; continue; }
                if (ww >= 256) { px[size_t(y * kW + x)] = q; continue; }
                int v = 256 - ww;
                uint32_t r = (((q >> 16) & 255) * ww + ((p >> 16) & 255) * v) >> 8;
                uint32_t g = (((q >> 8) & 255) * ww + ((p >> 8) & 255) * v) >> 8;
                uint32_t b = ((q & 255) * ww + (p & 255) * v) >> 8;
                px[size_t(y * kW + x)] = 0xFF000000u | r << 16 | g << 8 | b;
            }
        }
        t += dt;
        if (t >= kSeconds) t = -1;
    }
};

// Enhanced, not in the original: smooth scaling. The 320x200 picture is enlarged on the CPU to
// 960x720 (x3, with the 4:3 stretch built in) with a Catmull-Rom bicubic filter, separable in
// two passes; the window then shows that with linear filtering. The game's pictures are
// pre-rendered 3D, not pixel art, so a bicubic suits them better than the pixel-art scalers
// (Scale2x, hqx, xBR), which look for runs of equal colours that these pictures rarely have.
template <int N> struct SmoothScalerOf {
    static constexpr int kOutW = kW * N, kOutH = kH * N * 6 / 5;
    struct Taps { int i[4]; int w[4]; };   // weights in 1/1024
    std::vector<Taps> cols, rows;
    std::vector<int32_t> mid;   // after the horizontal pass: kOutW x kH x 3
    std::vector<uint32_t> out = std::vector<uint32_t>(size_t(kOutW) * kOutH);
    static std::vector<Taps> taps(int in, int outN) {
        std::vector<Taps> t;
        t.resize(size_t(outN));
        for (int o = 0; o < outN; o++) {
            double x = (o + 0.5) * in / outN - 0.5;
            int x0 = int(std::floor(x));
            double f = x - x0;
            auto cr = [](double d) {   // Catmull-Rom (a = -0.5)
                d = std::fabs(d);
                return d < 1 ? 1.5 * d * d * d - 2.5 * d * d + 1 : d < 2 ? -0.5 * d * d * d + 2.5 * d * d - 4 * d + 2 : 0.0;
            };
            int sum = 0;
            for (int k = 0; k < 4; k++) {
                t[size_t(o)].i[k] = std::clamp(x0 - 1 + k, 0, in - 1);
                t[size_t(o)].w[k] = int(std::lround(cr(f - (k - 1)) * 1024));
                sum += t[size_t(o)].w[k];
            }
            t[size_t(o)].w[1] += 1024 - sum;   // exactly 1 in total
        }
        return t;
    }
    SmoothScalerOf() : cols(taps(kW, kOutW)), rows(taps(kH, kOutH)), mid(size_t(kOutW) * kH * 3) {}
    // Contrast-adaptive sharpening, after RCAS in AMD's FidelityFX Super Resolution 1.0 (MIT
    // licence): each pixel is pushed away from its 4 neighbours by a negative lobe as large as
    // it can be without leaving the range of those 5 pixels, so edges get crisper without halos.
    static constexpr float kSharpness = 0.4f;   // weaker than FSR's default: it acts on the small picture, so it is magnified 3x
    // Brightness (r + 2g + b), 0..1020, and tables for the divisions: 1 / (4 max + e),
    // 1 / (4 min - 4 - e) by brightness, and 1 / (4 lobe + 1) by the lobe in 1/4096.
    std::vector<uint16_t> luma;
    std::vector<float> rcpMax, rcpMin;
    std::vector<int> rcpLobe;
    void sharpen(const uint32_t* in, int W, int H, uint32_t* res) {
        if (rcpMax.empty()) {
            for (int v = 0; v <= 1020; v++) {
                float f = float(v) / 1020;
                rcpMax.push_back(1.0f / (4.0f * f + 1e-5f));
                rcpMin.push_back(1.0f / (4.0f * f - 4.0f - 1e-5f));
            }
            for (int l = 0; l <= 4096; l++) rcpLobe.push_back(int(4096.0f / (1.0f - 4.0f * float(l) / 4096)));
        }
        luma.resize(size_t(W) * size_t(H));
        for (size_t i = 0; i < luma.size(); i++) {
            uint32_t p = in[i];
            luma[i] = uint16_t(((p >> 16) & 255) + 2 * ((p >> 8) & 255) + (p & 255));
        }
        const float kLimit = (0.25f - 1.0f / 16) * kSharpness;
        for (int y = 0; y < H; y++) {
            size_t row = size_t(y) * size_t(W);
            size_t rowUp = size_t(std::max(y - 1, 0)) * size_t(W), rowDn = size_t(std::min(y + 1, H - 1)) * size_t(W);
            uint32_t* o = &res[row];
            for (int x = 0; x < W; x++) {
                size_t xl = size_t(std::max(x - 1, 0)), xr = size_t(std::min(x + 1, W - 1));
                int b = luma[rowUp + size_t(x)], d = luma[row + xl], e = luma[row + size_t(x)], f = luma[row + xr],
                    h = luma[rowDn + size_t(x)];
                int mn4 = std::min(std::min(b, d), std::min(f, h)), mx4 = std::max(std::max(b, d), std::max(f, h));
                float hitMin = float(std::min(mn4, e)) * (1.0f / 1020) * rcpMax[size_t(mx4)];
                float hitMax = (1.0f - float(std::max(mx4, e)) * (1.0f / 1020)) * rcpMin[size_t(mn4)];
                float lobe = std::min(std::max(-hitMin, hitMax), 0.0f) * kSharpness;   // <= 0
                lobe = std::max(lobe, -kLimit);
                int l = int(-lobe * 4096);   // 0..~670
                int rcp = rcpLobe[size_t(l)];
                uint32_t pb = in[rowUp + size_t(x)], pd = in[row + xl], pe = in[row + size_t(x)], pf = in[row + xr],
                         ph = in[rowDn + size_t(x)];
                uint32_t px = 0xFF000000u;
                for (int sh = 16; sh >= 0; sh -= 8) {
                    int sum = int((pb >> sh) & 255) + int((pd >> sh) & 255) + int((pf >> sh) & 255) + int((ph >> sh) & 255);
                    int t = (((int((pe >> sh) & 255) << 12) - l * sum) >> 12) * rcp >> 12;
                    px |= uint32_t(std::clamp(t, 0, 255)) << sh;
                }
                o[x] = px;
            }
        }
    }
    // Sharpened, the 320x200 picture is sharpened first and then enlarged: a tenth of the
    // work of sharpening the enlarged one, and the bicubic smooths what the sharpening steps up.
    std::vector<uint32_t> sharpSrc = std::vector<uint32_t>(size_t(kW) * kH);
    // wanted: which rows of the result are needed (kOutH of them; null: all).
    const uint32_t* scale(const uint32_t* src, bool sharpened = false, const uint8_t* wanted = nullptr) {
        if (!sharpened) return scaleOnly(src, wanted);
        sharpen(src, kW, kH, sharpSrc.data());
        return scaleOnly(sharpSrc.data(), wanted);
    }
    const uint32_t* scaleOnly(const uint32_t* src, const uint8_t* wanted = nullptr) {
        auto across = [&](int from, int to) { for (int y = from; y < to; y++) {
            const uint32_t* r = src + size_t(y) * kW;
            int32_t* m = &mid[size_t(y) * kOutW * 3];
            for (int x = 0; x < kOutW; x++) {
                const Taps& t = cols[size_t(x)];
                int32_t a = 0, b = 0, c = 0;
                for (int k = 0; k < 4; k++) {
                    uint32_t p = r[t.i[k]];
                    a += int32_t((p >> 16) & 255) * t.w[k];
                    b += int32_t((p >> 8) & 255) * t.w[k];
                    c += int32_t(p & 255) * t.w[k];
                }
                m[3 * x] = a; m[3 * x + 1] = b; m[3 * x + 2] = c;
            }
        } };
        auto down = [&](int from, int to) { for (int y = from; y < to; y++) {
            if (wanted && !wanted[y]) continue;
            const Taps& t = rows[size_t(y)];
            uint32_t* o = &out[size_t(y) * kOutW];
            const int32_t* m[4];
            for (int k = 0; k < 4; k++) m[k] = &mid[size_t(t.i[k]) * kOutW * 3];
            // |sums| stay below 2^31: 255 x 1.25 x 1024 after the first pass, x 1.25 x 1024 here.
            const int w0 = t.w[0], w1 = t.w[1], w2 = t.w[2], w3 = t.w[3];
            for (int x = 0, i = 0; x < kOutW; x++, i += 3) {
                int r = (m[0][i] * w0 + m[1][i] * w1 + m[2][i] * w2 + m[3][i] * w3) >> 20;
                int g = (m[0][i + 1] * w0 + m[1][i + 1] * w1 + m[2][i + 1] * w2 + m[3][i + 1] * w3) >> 20;
                int b = (m[0][i + 2] * w0 + m[1][i + 2] * w1 + m[2][i + 2] * w2 + m[3][i + 2] * w3) >> 20;
                o[x] = 0xFF000000u | uint32_t(std::clamp(r, 0, 255)) << 16 | uint32_t(std::clamp(g, 0, 255)) << 8 |
                       uint32_t(std::clamp(b, 0, 255));
            }
        } };
        if (N > 3) { bigview::inRows(kH, across); bigview::inRows(kOutH, down); }   // (the large one, on a few threads)
        else { across(0, kH); down(0, kOutH); }
        return out.data();
    }
};
using SmoothScaler = SmoothScalerOf<3>;

// ------------------------------------------------------------------ audio
// A few voices of unsigned 8-bit mono, mixed to signed 16-bit at the device rate.
class Mixer {
public:
    bool open() {
        SDL_AudioSpec want{}, have{};
        want.freq = 22050;
        want.format = AUDIO_S16SYS;
        want.channels = 1;
        want.samples = 1024;
        want.callback = &Mixer::callback;
        want.userdata = this;
        dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (!dev_) return false;
        rate_ = have.freq;
        SDL_PauseAudioDevice(dev_, 0);
        return true;
    }
    ~Mixer() {
        if (dev_) SDL_CloseAudioDevice(dev_);
    }
    // Starts a sound; returns an id for playing() / stop() (0 if nothing was started).
    int play(std::shared_ptr<const Pcm> pcm, int volume) {  // volume 0..127
        if (!dev_ || !pcm || pcm->rate <= 0) return 0;
        std::lock_guard<std::mutex> lock(m_);
        Voice v{std::move(pcm), 0.0, std::clamp(volume, 0, 127), ++lastId_, {}};
        for (auto& slot : voices_)
            if (!slot.pcm) { slot = v; return v.id; }
        voices_[next_++ % voices_.size()] = v;  // steal a voice
        return v.id;
    }
    // Plays `pcm` after what voice `id` has queued (0x223e2); if that voice is silent, starts it.
    int queue(int id, std::shared_ptr<const Pcm> pcm, int volume) {
        if (!dev_ || !pcm || pcm->rate <= 0) return 0;
        {
            std::lock_guard<std::mutex> lock(m_);
            for (auto& v : voices_)
                if (v.pcm && v.id == id) { v.queued.push_back({std::move(pcm), std::clamp(volume, 0, 127)}); return id; }
        }
        return play(std::move(pcm), volume);
    }
    size_t queued(int id) {   // pieces waiting after the one playing
        std::lock_guard<std::mutex> lock(m_);
        for (auto& v : voices_)
            if (v.pcm && v.id == id) return v.queued.size();
        return 0;
    }
    bool playing(int id) {
        std::lock_guard<std::mutex> lock(m_);
        for (auto& v : voices_)
            if (v.pcm && v.id == id) return true;
        return false;
    }
    void stop(int id) {
        std::lock_guard<std::mutex> lock(m_);
        for (auto& v : voices_)
            if (v.id == id) { v.pcm.reset(); v.queued.clear(); }
    }
    bool busy() {
        std::lock_guard<std::mutex> lock(m_);
        for (auto& v : voices_)
            if (v.pcm) return true;
        return false;
    }

private:
    struct Voice {
        std::shared_ptr<const Pcm> pcm;
        double pos = 0;
        int volume = 127;
        int id = 0;
        std::deque<std::pair<std::shared_ptr<const Pcm>, int>> queued;   // pieces to follow
    };
    static void callback(void* user, Uint8* stream, int len) {
        auto* self = static_cast<Mixer*>(user);
        auto* out = reinterpret_cast<int16_t*>(stream);
        int n = len / 2;
        std::lock_guard<std::mutex> lock(self->m_);
        for (int i = 0; i < n; i++) {
            int acc = 0;
            for (auto& v : self->voices_) {
                if (!v.pcm) continue;
                size_t idx = size_t(v.pos);
                if (idx >= v.pcm->samples.size()) {
                    if (v.queued.empty()) { v.pcm.reset(); continue; }
                    v.pcm = std::move(v.queued.front().first);   // the next piece, without a gap
                    v.volume = v.queued.front().second;
                    v.queued.pop_front();
                    v.pos = 0;
                    idx = 0;
                    if (v.pcm->samples.empty()) continue;
                }
                acc += (int(v.pcm->samples[idx]) - 128) * 256 * v.volume / 127;
                v.pos += double(v.pcm->rate) / self->rate_;
            }
            out[i] = int16_t(std::clamp(acc, -32768, 32767));
        }
    }
    SDL_AudioDeviceID dev_ = 0;
    int rate_ = 22050;
    std::mutex m_;
    std::array<Voice, 12> voices_{};
    size_t next_ = 0;
    int lastId_ = 0;
};

// Enhanced (Clean body outlines): some pictures were drawn against blue, and keep a fringe
// of bluish pixels along their edges. An edge pixel (next to a transparent one) whose colour is
// mostly blue goes, unless blue lies inside the figure within 2 pixels of it: blue that is part
// of the figure (a cloak, trousers) stays.
static void cleanFringe(Image& im, const Palette& pal) {
    const int W = im.w, H = im.h;
    auto at = [&](int x, int y) -> int { return x < 0 || y < 0 || x >= W || y >= H ? 0 : im.pixels[size_t(y * W + x)]; };
    auto blue = [&](int c) { const uint8_t* q = &pal.rgb[size_t(c) * 3]; return q[2] >= q[0] + 24 && q[2] >= q[1] + 24; };
    auto edge = [&](int x, int y) {
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
                if (!at(x + dx, y + dy)) return true;
        return false;
    };
    std::vector<size_t> fringe;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int p = at(x, y);
            if (!p || !blue(p) || !edge(x, y)) continue;
            bool inside = false;
            for (int dy = -2; dy <= 2 && !inside; dy++)
                for (int dx = -2; dx <= 2; dx++) {
                    int q = at(x + dx, y + dy);
                    if (q && blue(q) && !edge(x + dx, y + dy)) { inside = true; break; }
                }
            if (!inside) fringe.push_back(size_t(y * W + x));
        }
    for (size_t i : fringe) im.pixels[i] = 0;
}

// The scene greyed behind the satchel and a conversation (0x1ee5c: 0x2327f, 0x1ee78): each
// colour becomes the mean of its red, green and blue (0..63), then each pixel the mean of the
// 3 x 3 around it (radius 0x1ca78f = 1, taken along the screen's rows as they lie in memory);
// the top and bottom rows are black. The game puts the 64 greys in slots 96..159; the port
// puts them in 48 greys in slots 144..191 (grey k is k * 63 / 47), free on those screens.
static Bytes greyScene(const Bytes& px, const Palette& pal) {
    uint8_t level[256];
    for (int i = 0; i < 256; i++) {
        const uint8_t* c = &pal.rgb[size_t(i) * 3];
        level[i] = uint8_t(((c[0] >> 2) + (c[1] >> 2) + (c[2] >> 2)) / 3);
    }
    Bytes out(px.size(), 0);
    const int n = int(px.size());
    for (int i = kW; i < n - kW; i++) {
        int sum = 0;
        for (int dy = -kW; dy <= kW; dy += kW)
            for (int dx = -1; dx <= 1; dx++) sum += level[px[size_t(std::clamp(i + dy + dx, 0, n - 1))]];
        out[size_t(i)] = uint8_t(144 + ((sum / 9) * 47 + 31) / 63);
    }
    return out;
}

// Whether the computer has a touch screen. On Windows SDL only learns of one at its first
// touch, so the system is asked (GetSystemMetrics(SM_DIGITIZER): an integrated or external
// touch digitizer, ready); elsewhere SDL lists the touch devices (none without video).
#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall GetSystemMetrics(int);
static bool hasTouchScreen() {
    const int kDigitizer = 94, kIntegratedTouch = 0x01, kExternalTouch = 0x02, kReady = 0x80;
    int d = GetSystemMetrics(kDigitizer);
    return (d & kReady) && (d & (kIntegratedTouch | kExternalTouch));
}
#else
static bool hasTouchScreen() { return SDL_WasInit(SDL_INIT_VIDEO) && SDL_GetNumTouchDevices() > 0; }
#endif

// ------------------------------------------------------------------ modes
struct Mode {
    virtual ~Mode() = default;
    virtual void step() {}                  // advance one tick of animation
    virtual double stepsPerSecond() const { return 0; }
    virtual void key(SDL_Keycode) {}
    virtual void mouseMove(int, int) {}   // screen coordinates, 320x200
    virtual void click(int, int) {}
    virtual void rightClick(int, int) {}
    // Enhanced touch controls: while gestures() is on, the left button (or a finger) goes to
    // the pointer calls instead of click(); ms is a clock in milliseconds.
    virtual bool gestures() const { return false; }
    // Full screen as an option (the port menu): -1 no say, else 0 / 1; told when F11 changes it.
    virtual int fullscreenWanted() const { return -1; }
    virtual void fullscreenNow(bool) {}
    virtual void pointerDown(int, int, uint32_t) {}
    virtual void pointerMove(int, int, uint32_t) {}
    virtual void pointerUp(int, int, uint32_t) {}
    virtual void pointerTick(uint32_t) {}
    virtual void secondFinger() {}
    virtual void touchInput(bool) {}   // the last input came from a finger (no cursor drawn)
    virtual void fingerSeen() {}       // a finger touched the screen (SDL_FINGERDOWN)
    virtual void postProcess(uint32_t*, double) {}   // the frame in colour, before the fade
    virtual bool ownsCursor() const { return false; }  // hide the system cursor
    virtual bool handlesEscape() const { return false; }  // Esc goes to the mode instead of quitting
    // Enhanced fades: while fades() is on, a change of sceneKey() cross-fades the screen.
    virtual bool fades() const { return false; }
    virtual int scaling() const { return 0; }   // enhanced: 1 smooth, 2 smooth and sharp (SmoothScaler), 3 AI upscaled (BigFrame)
    virtual const bigview::Layer* bigLayer(int) { return nullptr; }   // the frame's views enlarged beforehand, e columns of sides
    // Enhanced: what fills a wide screen beside the 4:3 picture (WideSides): 0 black, 1 blurred,
    // 2 decorative, 3 wide view (wideSides() fills them from the neighbouring views, if it can).
    virtual int sides() const { return 0; }
    virtual bool sidesKept() const { return sides() != 0; }   // the sides are part of the frame (black ones too, for the mini-map)
    virtual void miniMap(uint32_t*, int, int) const {}        // over the frame, W wide with the picture at e
    virtual bool wideSides(uint32_t*, int) { return false; }
    virtual void wideSeams(uint32_t*) {}                            // wide view: blend the picture's edges
    virtual void wideActors(uint32_t*, int) {}                       // wide view: characters past the edge
    virtual const uint32_t* sideWall() { return nullptr; }            // decorative: the stone wall
    virtual bool pointerShown(int&, int&) const { return false; }   // where the pointer is drawn
    // Wide screen: the pointer's x as far as the sides reach (-e .. kW+e-1); mouseMove() and
    // the clicks still get it held to the picture. With sides, the pointer is drawn on its own
    // over the picture and the sides (so it isn't cut off at the picture's edge): sidePointer()
    // gives its pixels (argb, 0 transparent, kW x kH) and their shift in x.
    virtual void pointerReach(int) {}
    virtual const std::vector<uint32_t>* sidePointer(int&) const { return nullptr; }
    virtual std::string sceneKey() const { return ""; }
    bool quitRequested = false;
    virtual void render(Screen& s) = 0;
    virtual std::string title() const = 0;
};

namespace WideSides {
using namespace widescreen;
// The sides for the mode's choice; wide view falls back to blurred where it can't be made.
inline void fill(Mode& m, const uint32_t* pic, uint32_t* wide, int e) {
    int c = m.sides();
    int px = 0, py = 0;
    bool ptr = m.pointerShown(px, py);
    if (c == 2) decorative(wide, e, m.sideWall());
    else if (c) blurred(pic, wide, e, px, py, ptr ? 18 : 0);
    if (c == 3) { m.wideSides(wide, e); m.wideActors(wide, e); }   // over the blur, where the views reach
}
// The pointer drawn on its own (Mode::sidePointer), over a frame W wide with the picture at e.
inline void pointer(const Mode& m, uint32_t* buf, int W, int e) {
    int dx = 0;
    if (auto* sp = m.sidePointer(dx))
        for (int y = 0; y < kH; y++)
            for (int x = 0; x < kW; x++) {
                uint32_t v = (*sp)[size_t(y * kW + x)];
                int X = x + dx + e;
                if (v && X >= 0 && X < W) buf[size_t(y * W + X)] = v;
            }
}
// The sides filled, the picture put in the middle, and the whole faded together.
inline void present(Mode& m, Fader& f, uint32_t* argb, std::vector<uint32_t>& wide, int e, bool on, double dt) {
    if (e <= 0) { f.frame(argb, m.sceneKey(), on, dt); m.miniMap(argb, kW, 0); pointer(m, argb, kW, 0); return; }
    int W = kW + 2 * e;
    wide.assign(size_t(W * kH), 0xFF000000u);
    fill(m, argb, wide.data(), e);
    if (m.sides() == 3) m.wideSeams(argb);
    for (int y = 0; y < kH; y++) std::memcpy(&wide[size_t(y * W + e)], &argb[size_t(y * kW)], kW * 4);
    f.frame(wide.data(), m.sceneKey(), on, dt, wide.size());
    m.miniMap(wide.data(), W, e);
    pointer(m, wide.data(), W, e);   // over the picture and the sides, not cut at the edge
    for (int y = 0; y < kH; y++) std::memcpy(&argb[size_t(y * kW)], &wide[size_t(y * W + e)], kW * 4);
}
}  // namespace WideSides

// Enhanced: the whole frame, sides included, 4 times as large (and stretched to 4:3), with the
// views as tools/upscale.py enlarged them where the mode has them, else smooth and sharp.
struct BigFrame {
    static constexpr int N = bigview::N, H = bigview::kBigH;
    SmoothScalerOf<N> scaler;
    Fader fader;
    std::vector<uint32_t> out, last, win;
    unsigned lastStamp = 0;
    bool lastLayer = false, changed = true;
    // frame: (kW + 2e) x kH as WideSides::present leaves it, without its fade. The result is
    // N * (kW + 2e) x H; `changed` says whether it is another than the last one.
    const uint32_t* make(Mode& m, const uint32_t* frame, int e, bool fade, double dt) {
        const int W = kW + 2 * e;
        const size_t n = size_t(W * kH), big = size_t(W * N) * H;
        const bigview::Layer* l = m.bigLayer(e);
        if (l && (l->W != W || l->big.size() != big || l->ref.size() != n)) l = nullptr;
        const std::string key = m.sceneKey();
        changed = out.size() != big || last.size() != n || !std::equal(last.begin(), last.end(), frame) || lastLayer != bool(l) ||
                  (l && l->stamp != lastStamp) || fader.t >= 0 || (fade && !key.empty() && key != fader.key);
        if (!changed) return out.data();
        last.assign(frame, frame + n);
        lastLayer = l != nullptr;
        lastStamp = l ? l->stamp : 0;
        out.resize(big);
        std::vector<uint8_t> over, wanted;
        if (l) {
            over = bigview::covering(*l, frame);
            wanted = bigview::rowsLeft(*l, over);
        }
        // The scaler takes 320 columns at a time: with sides, those at each end (they overlap).
        for (int end = 0; end < (e ? 2 : 1); end++) {
            int from = end ? W - kW : 0;
            win.resize(size_t(kW * kH));
            for (int y = 0; y < kH; y++) std::memcpy(&win[size_t(y * kW)], frame + y * W + from, kW * 4);
            const uint32_t* o = scaler.scale(win.data(), true, l ? wanted.data() : nullptr);
            // the second one from inside the overlap on, where neither is at its edge
            int skip = end ? (2 * kW - W) / 2 : 0;
            for (int y = 0; y < H; y++)
                if (!l || wanted[size_t(y)])
                    std::memcpy(&out[size_t(y) * size_t(W * N) + size_t((from + skip) * N)], o + size_t(y) * (kW * N) + skip * N, size_t((kW - skip) * N) * 4);
        }
        if (l) bigview::put(*l, over, out.data());
        if (fade || fader.t >= 0 || fader.key != key) fader.frame(out.data(), key, fade, dt, big);
        return out.data();
    }
};

struct PlayOld : Mode {
    Hnm hnm;
    std::string name;
    size_t frame = 0;
    bool paused = false, transparent = true, accumulate = false;
    Screen base;  // last full-screen frame
    explicit PlayOld(Bytes d, std::string n) : hnm(std::move(d)), name(std::move(n)) {}
    void step() override {
        if (!paused && hnm.frameCount()) frame = (frame + 1) % hnm.frameCount();
    }
    double stepsPerSecond() const override { return 12.0; }
    void key(SDL_Keycode k) override {
        size_t n = hnm.frameCount();
        if (k == SDLK_SPACE) paused = !paused;
        if (k == SDLK_RIGHT && n) { paused = true; frame = (frame + 1) % n; }
        if (k == SDLK_LEFT && n) { paused = true; frame = (frame + n - 1) % n; }
        if (k == SDLK_t) transparent = !transparent;
        if (k == SDLK_a) accumulate = !accumulate;
    }
    void render(Screen& s) override {
        s.pal = Palette();
        s.pal.merge(hnm.palette());
        if (!accumulate) s.px = base.px;
        if (frame == 0) { s.clear(); base.clear(); }
        Image im = hnm.frame(frame);
        if (im.w == 0) return;
        s.blit(im.pixels.data(), im.x, im.y, im.w, im.h, transparent && !im.fullScreen);
        if (im.fullScreen || (im.w == kW && im.h == kH)) base.px = s.px;
    }
    std::string title() const override {
        return name + "  frame " + std::to_string(frame) + "/" + std::to_string(hnm.frameCount()) +
               (transparent ? "  [T]ransparent" : "  [T]opaque") + (accumulate ? "  [A]ccumulate" : "");
    }
};

// An animation the game plays between scenes: its sound cues and timing come from the
// A4\NAME.GLD file (0x11d69, 0x11f8f), whichever format the pictures are in.
struct PlayAnim : Mode {
    std::string name;
    bool paused = false;
    CueTrack cues;
    bool haveCues = false;
    std::vector<std::shared_ptr<const Pcm>> sounds;  // by cue sound number - 1
    Mixer* mixer;
    bool loop = true;      // false: stop at the last frame and set `finished`
    bool finished = false;
    PlayAnim(std::string n, const std::string& gld, const Resources& res, Mixer* m) : name(std::move(n)), mixer(m) {
        if (auto g = res.tryLoad(gld)) {
            try {
                cues = readCueTrack(*g);
                haveCues = true;
                for (auto& sn : cues.names) {
                    std::shared_ptr<const Pcm> pcm;
                    if (!sn.empty())
                        if (auto b = res.tryLoad("SD\\" + sn)) pcm = std::make_shared<Pcm>(decodeVoc(*b));
                    sounds.push_back(pcm);
                }
            } catch (std::exception& e) {
                std::fprintf(stderr, "%s: %s\n", gld.c_str(), e.what());
            }
        }
    }
    // Each of the 4 tracks has its own channel (5..8, 0x12154..0x121f9).
    int trackVoice[4] = {0, 0, 0, 0};
    uint32_t trackCounter[4] = {0, 0, 0, 0};   // mode 1: the next cue number (0x1ca3ff..)
    bool stopAtEnd = true;   // films keep their own rules for sound (Film)
    ~PlayAnim() override { if (stopAtEnd) stopSounds(); }
    void stopSounds() {   // 0x2205a: the end of an animation silences its 4 channels
        if (mixer)
            for (int& id : trackVoice) { if (id) mixer->stop(id); id = 0; }
    }
    const Cue* cueAt(int t, uint32_t n) const {   // the track's array entry n (0x11f34: the last one wins)
        const Cue* r = nullptr;
        for (auto& c : cues.tracks[t]) if (c.frame == n) r = &c;
        return r;
    }
    void fireCues(uint32_t f) {   // f: the 0-based frame just shown (0x12123, once a frame)
        if (!haveCues || !mixer) return;
        for (int t = 0; t < 4; t++) {
            if (cues.modes[t] == 1) {
                uint32_t n = trackCounter[t];
                if (n > cues.frames) continue;
                const Cue* c = cueAt(t, n);
                if (!c || c->sound < 1 || c->sound > sounds.size() || !sounds[c->sound - 1]) { trackCounter[t]++; continue; }
                bool busy = trackVoice[t] && mixer->playing(trackVoice[t]);
                if (busy && mixer->queued(trackVoice[t]) >= 4) continue;   // full: try again next frame
                trackVoice[t] = busy ? mixer->queue(trackVoice[t], sounds[c->sound - 1], c->volume)
                                     : mixer->play(sounds[c->sound - 1], c->volume);
                trackCounter[t]++;
            } else if (const Cue* c = cueAt(t, f)) {
                if (c->sound < 1 || c->sound > sounds.size()) continue;
                if (trackVoice[t]) mixer->stop(trackVoice[t]);   // 0x223ad: the channel's sound stops
                trackVoice[t] = mixer->play(sounds[c->sound - 1], c->volume);
            }
        }
    }
    // The game's timer runs at 200 Hz (PIT divisor 0x1745, 0x2556a). A frame waits `ticks`
    // ticks (0x2385b): 200 / rate (integer) from the cue file (0x11ddf, 0x11ea4); without one,
    // the last value set: 6 at start-up, 8 for the intro (0x11b3a).
    int defaultTicks = 6;
    int ticksPerFrame() const {
        if (haveCues && cues.rate) return std::max(1, 200 / int(cues.rate));
        return defaultTicks;
    }
    double stepsPerSecond() const override { return 200.0 / ticksPerFrame(); }
};

struct PlayHnm4 : PlayAnim {
    Hnm4 v;
    PlayHnm4(Bytes d, std::string n, const Resources& res, Mixer* m)
        : PlayAnim(n, n.substr(0, n.rfind('.')) + ".GLD", res, m), v(std::move(d)) {
        v.next();
        fireCues(v.frameIndex() - 1);
    }
    void step() override {
        if (paused || finished) return;
        if (!v.next()) {
            if (!loop) { finished = true; return; }
            v.rewind();
            v.next();
        }
        fireCues(v.frameIndex() - 1);
        if (v.outOfRange() && !warnedRange) {   // tolerated, but worth knowing about
            warnedRange = true;
            std::fprintf(stderr, "%s: frame %u refers outside the picture (skipped)\n", name.c_str(), v.frameIndex());
        }
    }
    bool warnedRange = false;
    void key(SDL_Keycode k) override {
        if (k == SDLK_SPACE) paused = !paused;
        if (k == SDLK_RIGHT) { paused = true; if (!v.next()) { v.rewind(); v.next(); } }
    }
    void render(Screen& s) override {
        s.pal = v.palette();
        for (int y = 0; y < std::min(kH, v.height()); y++)
            std::memcpy(&s.px[size_t(y) * kW], &v.image()[size_t(y) * v.width()], size_t(std::min(kW, v.width())));
    }
    std::string title() const override {
        char fps[32];
        std::snprintf(fps, sizeof fps, "  %.1f fps", stepsPerSecond());
        return name + "  frame " + std::to_string(v.frameIndex()) + "/" + std::to_string(v.frameCount()) + fps +
               (haveCues ? "  (with sound cues)" : "");
    }
};

// An animation in the older HNM format, from AM\ (0x20ac1): the game's fallback when A4\NAME is
// not an HNM4, and what it plays in the Spell Book and on the maps (0x11cc0) - the pages
// turning. Its frames are drawn over the picture on screen, its cues are A4\NAME.GLD.
struct PlayAm : PlayAnim {
    Hnm h;
    size_t frame = 0;
    Screen shown;
    Bytes back;   // the scene under the animation, put back before every frame (0x233fc)
    Image im;     // the frame shown
    PlayAm(Bytes d, std::string n, const Resources& res, Mixer* m, const Bytes& backdrop, const Palette& backPal)
        : PlayAnim(n, "A4\\" + n.substr(n.find('\\') + 1, n.rfind('.') - n.find('\\') - 1) + ".GLD", res, m),
          h(std::move(d)) {
        if (backdrop.size() == shown.px.size()) back = backdrop;
        shown.pal = backPal;
        shown.pal.merge(h.palette());
        drawFrame();
        fireCues(0);
    }
    void drawFrame() {
        if (frame >= h.frameCount()) return;
        // A frame that can't be read leaves the one before it (the second of AM\LIGHTNIN.HNM is
        // damaged in the game's own files: the first 10 bytes of its header).
        try { im = h.frame(frame); } catch (std::exception&) {}
        // The original copies the clean scene (0x597f0) to the work screen (0x497f0) and then
        // draws the frame over it with colour 0 transparent (0x23c20), so frames don't pile up.
        if (!back.empty()) shown.px = back;
        else std::fill(shown.px.begin(), shown.px.end(), uint8_t(0));
        if (im.w) shown.blit(im.pixels.data(), im.x, im.y, im.w, im.h, !im.opaque && !im.fullScreen);
    }
    void step() override {
        if (paused || finished) return;
        if (frame + 1 >= h.frameCount()) {
            if (!loop) { finished = true; return; }
            frame = 0;
        } else frame++;
        drawFrame();
        fireCues(uint32_t(frame));
    }
    void render(Screen& s) override { s = shown; }
    std::string title() const override {
        return name + "  frame " + std::to_string(frame + 1) + "/" + std::to_string(h.frameCount()) +
               (haveCues ? "  (with sound cues)" : "");
    }
};

struct LocView : Mode {
    Location loc;
    std::string name;
    size_t node = 0;
    bool overlays = true;
    View cur;
    LocView(Bytes d, std::string n) : loc(std::move(d)), name(std::move(n)) {
        if (!loc.nodeCount()) throw FormatError("location has no views");
        cur = loc.view(0);
    }
    void key(SDL_Keycode k) override {
        size_t n = loc.nodeCount();
        if (k == SDLK_RIGHT) node = (node + 1) % n;
        if (k == SDLK_LEFT) node = (node + n - 1) % n;
        if (k == SDLK_o) overlays = !overlays;
        if (k == SDLK_RIGHT || k == SDLK_LEFT) cur = loc.view(node);
    }
    void render(Screen& s) override {
        s.pal = Palette();
        s.pal.merge(cur.palette);
        s.px = overlays ? cur.composite() : cur.background;
    }
    std::string title() const override {
        return name + "  view " + std::to_string(node + 1) + "/" + std::to_string(loc.nodeCount()) + "  " +
               std::to_string(cur.overlays.size()) + " overlays" + (overlays ? "" : " (hidden)");
    }
};

// FONT.SPR text (0x1638c): glyph = character - 0x20 (with three exceptions),
// lines wrapped at the 320-pixel width at a space, centred.
struct Font {
    std::unique_ptr<SpriteBank> font;
    explicit Font(const Resources& res) {
        if (auto b = res.tryLoad("FONT.SPR")) {
            try { font = std::make_unique<SpriteBank>(Span(*b)); } catch (std::exception&) {}
        }
    }
    explicit operator bool() const { return font != nullptr; }
    int glyphOf(uint8_t ch) const {
        if (ch == 0xE1) return 0x87;
        if (ch == 0xA8) return 0x88;
        if (ch == 0xAD) return 0x89;
        return ch >= 0x20 ? ch - 0x20 : 0;
    }
    int widthOf(const std::string& t) const {
        int w = 0;
        for (unsigned char ch : t) {
            int g = glyphOf(ch);
            if (font && size_t(g) < font->size()) w += (*font)[size_t(g)].w;
        }
        return w;
    }
    std::vector<std::string> wrap(const std::string& t, int width = kW - 8) const {
        std::vector<std::string> out;
        std::string cur, word;
        auto flush = [&]() {
            std::string cand = cur.empty() ? word : cur + " " + word;
            if (!cur.empty() && widthOf(cand) > width) { out.push_back(cur); cur = word; }
            else cur = cand;
            word.clear();
        };
        for (char ch : t) {
            if (ch == ' ') { if (!word.empty()) flush(); }
            else word += ch;
        }
        if (!word.empty()) flush();
        if (!cur.empty()) out.push_back(cur);
        return out;
    }
    // Draws centred lines ending `bottom` pixels from the bottom (0 = at the edge),
    // in palette entries 254 (shadow) and 255 (text, white unless given in 0..63 RGB).
    void draw(Screen& s, const std::string& text, int bottom = 4, int r = 63, int g = 63, int b = 63) const {
        drawAt(s, text, kH - bottom - 12 * int(wrap(text).size()), r, g, b);
    }
    // One line from (x, y), its top left, as the game draws SMALLENG.BIN strings (0x16336).
    void drawLeft(Screen& s, const std::string& text, int x, int y, int r = 63, int g = 63, int b = 63,
                  int index = 255) const {
        if (!font) return;
        s.pal.put(254, 0, 0, 0);
        s.pal.put(index, r, g, b);
        for (unsigned char ch : text) {
            int gl = glyphOf(ch);
            if (size_t(gl) >= font->size()) continue;
            const Sprite& sp = (*font)[size_t(gl)];
            Bytes px(sp.pixels.size());
            for (size_t i = 0; i < px.size(); i++) px[i] = sp.pixels[i] == 0 ? 0 : sp.pixels[i] == 1 ? 254 : uint8_t(index);
            s.blit(px.data(), x, y, sp.w, sp.h, true);
            x += sp.w;
        }
    }
    // The same with the first line's top at y.
    void drawAt(Screen& s, const std::string& text, int y, int r = 63, int g = 63, int b = 63) const {
        if (!font) return;
        s.pal.put(254, 0, 0, 0);
        s.pal.put(255, r, g, b);
        auto rows = wrap(text);
        for (auto& row : rows) {
            int x = (kW - widthOf(row)) / 2;
            for (unsigned char ch : row) {
                int g = glyphOf(ch);
                if (size_t(g) >= font->size()) continue;
                const Sprite& sp = (*font)[size_t(g)];
                Bytes px(sp.pixels.size());
                for (size_t i = 0; i < px.size(); i++)
                    px[i] = sp.pixels[i] == 0 ? 0 : sp.pixels[i] == 1 ? 254 : 255;
                s.blit(px.data(), x, y, sp.w, sp.h, true);
                x += sp.w;
            }
            y += 12;
        }
    }
};

// Conversation: a talking head (LP\*.LIP) driven by the line's lip-sync
// (LE\*.PLS), its voice (LE\*.VOC) and a subtitle in FONT.SPR.
struct Talk : Mode {
    const Resources& res;
    const World& world;
    Mixer* mixer;
    std::vector<std::pair<int, int>> lines;  // (character, line), 1-based
    size_t index = 0;
    // Current line:
    std::unique_ptr<Hnm> head;
    Image base, mouth;
    LipSync sync;
    size_t syncPos = 0;
    int counter = 0;
    size_t silentSteps = 0, silentLength = 0;  // when there is no .PLS
    std::string text;
    bool done = false;
    Font font;
    bool subtitles = true;
    // The scene the conversation started in, drawn in black and white behind the head
    // (as the game does; empty for `dlview talk`).
    Bytes backdrop;
    Palette backdropPal;

    Talk(const Resources& r, const World& w, Mixer* m, std::vector<std::pair<int, int>> ls)
        : res(r), world(w), mixer(m), lines(std::move(ls)), font(r) {
        start();
    }
    ~Talk() { stopVoice(); }
    int voiceId = 0;   // the line's voice in the mixer; a click ends it (as in the game)
    void stopVoice() {
        if (mixer && voiceId) mixer->stop(voiceId);
        voiceId = 0;
    }
    void start() {
        stopVoice();
        head.reset();
        mouth = base = Image();
        sync = LipSync();
        syncPos = 0;
        counter = 0;
        silentSteps = 0;
        silentLength = 0;
        text.clear();
        if (index >= lines.size()) { done = true; return; }
        auto [c, l] = lines[index];
        if (c < 1 || size_t(c) > world.dialogue.size() || l < 1 || size_t(l) > world.dialogue[size_t(c - 1)].size()) {
            text = "(character " + std::to_string(c) + " line " + std::to_string(l) + " not found)";
            silentLength = 30;
            return;
        }
        const DialogueLine& dl = world.dialogue[size_t(c - 1)][size_t(l - 1)];
        text = dl.text;
        if (size_t(c) <= world.heads.size())
            if (auto b = res.tryLoad("LP\\" + world.heads[size_t(c - 1)].lip)) {
                try {
                    head = std::make_unique<Hnm>(std::move(*b));
                    base = head->frame(0);
                } catch (std::exception& e) { std::fprintf(stderr, "head: %s\n", e.what()); head.reset(); }
            }
        if (auto b = res.tryLoad(world.voiceFile(dl.voice, ".PLS"))) {
            try { sync = readLipSync(*b); } catch (std::exception&) {}
        }
        size_t voiceSteps = 0;
        if (auto b = res.tryLoad(world.voiceFile(dl.voice, ".VOC"))) {
            try {
                auto pcm = std::make_shared<Pcm>(decodeVoc(*b));
                if (pcm->rate > 0) voiceSteps = size_t(15.0 * pcm->samples.size() / pcm->rate);
                if (mixer) voiceId = mixer->play(pcm, 127);
            } catch (std::exception& e) { std::fprintf(stderr, "voice: %s\n", e.what()); }
        }
        if (sync.frames.empty()) silentLength = voiceSteps ? voiceSteps : 15 * 3;
    }
    void next() {
        index++;
        start();
    }
    // 0x12588: a lip-sync frame every 200 / fps whole ticks (13 for 15 fps: 15.4 a second);
    // 0x1269b waits for them.
    double stepsPerSecond() const override { return 200.0 / (200 / (sync.fps ? int(sync.fps) : 15)); }
    void step() override {
        if (done) return;
        if (!sync.frames.empty()) {
            if (syncPos >= sync.frames.size()) { next(); return; }
            auto [m, v] = sync.frames[syncPos++];
            int f = (head && size_t(lines[index].first) <= world.heads.size())
                        ? lipFrame(world.heads[size_t(lines[index].first - 1)], uint32_t(m) | uint32_t(v) << 8, counter)
                        : -1;
            if (f >= 0 && head && size_t(f) < head->frameCount()) {
                try { mouth = head->frame(size_t(f)); } catch (std::exception&) {}
            }
        } else if (++silentSteps >= silentLength) {
            next();
        }
    }
    void click(int, int) override { next(); }
    void key(SDL_Keycode k) override {
        if (k == SDLK_SPACE || k == SDLK_RETURN) next();
    }
    void render(Screen& s) override {
        s.clear();
        s.pal = Palette();
        bool behind = backdrop.size() == s.px.size();
        if (behind) {   // greys in 144..191, above the heads' colours
            s.px = greyScene(backdrop, backdropPal);   // 0x155c7: as behind the satchel
            for (int k = 0; k < 48; k++) { int v = k * 63 / 47; s.pal.put(144 + k, v, v, v); }
        }
        if (head) {
            s.pal.merge(head->palette());
            // Only the current frame is drawn (0x16658), each one a whole head: drawing the first
            // frame under it would leave its outline (the ears) around a head that has moved.
            // The scene then shows through colours 0..15 (0x2343c), not only colour 0.
            const Image& f = mouth.w ? mouth : base;
            if (f.w) {
                if (behind) {
                    for (int y = 0; y < f.h; y++) {
                        int sy = f.y + y;
                        if (sy < 0 || sy >= kH) continue;
                        for (int x = 0; x < f.w; x++) {
                            int sx = f.x + x;
                            uint8_t c = f.pixels[size_t(y) * size_t(f.w) + size_t(x)];
                            if (sx >= 0 && sx < kW && c >= 0x10) s.px[size_t(sy) * kW + size_t(sx)] = c;
                        }
                    }
                } else s.blit(f.pixels.data(), f.x, f.y, f.w, f.h, !f.fullScreen && &f == &mouth);
            }
        }
        // The subtitle at the top of the screen, in yellow, as in the game.
        if (subtitles) font.drawAt(s, text, 4, 63, 63, 0);
    }
    std::string title() const override {
        if (done) return "conversation over";
        auto [c, l] = lines[index];
        std::string who = size_t(c) <= world.heads.size() && c >= 1 ? world.heads[size_t(c - 1)].lip : "?";
        return "character " + std::to_string(c) + " (" + who + ") line " + std::to_string(l) + "  (click: next)";
    }
};

// Walk around a location: click hotspots (or use the arrow keys) to move
// between viewpoints and locations, with the game's animated cursors.
// Doors use their starting state from VARIABLE.POR (no scripts run yet).
struct Walk : Mode {
    const Resources& res;
    Mixer* mixer;
    World world;
    std::unique_ptr<Location> loc;
    int locNumber = 0;          // 1-based, 0 if TMP.GAM is not available
    std::string locFile;
    size_t node = 0;
    View cur;
    int mx = 160, my = 100;
    bool showHotspots = false;
    std::string message;
    std::vector<std::unique_ptr<SpriteBank>> cursors;  // by cursor number (may be null)
    size_t tick = 0;
    bool showInventory = false;
    std::vector<SpriteBank> icons;  // CURSOR.BIN: icon for object n is bank n - 1

    // Transition animation played before arriving somewhere.
    struct Pending { int location; int view; };
    std::unique_ptr<PlayAnim> anim;
    Pending pending{0, 0};
    bool arrivedEarly = false;
    bool scriptMoved = false;    // a script's opcode 11 has made its move during the queue   // the move was made before an AM\ animation (special places)
    std::vector<ScriptResult::Event> animQueue;  // animations / speech to play before arriving
    std::unique_ptr<Talk> talk;
    Font font{res};

    // The character of this location (one per location, VARIABLE.MON), if any.
    LocationPaths paths;
    std::optional<Trig> trig;
    std::optional<Actor> actor;
    std::unique_ptr<Hnm> actorHnm;
    ActorDraw actorDraw;   // as last drawn, for clicks
    void loadActor() {
        actor.reset();
        actorHnm.reset();
        actorDraw = ActorDraw();
        paths = LocationPaths();
        try { paths = LocationPaths::read(*loc); } catch (std::exception& e) { message = std::string("paths: ") + e.what(); }
        int type = world.monsterType(locNumber);
        if (!type || size_t(type) > world.monsterTypeRecords.size() || !world.monsterActive(locNumber)) return;
        auto data = res.tryLoad("MO\\" + world.monsterTypes[size_t(type - 1)]);
        if (!data) { message = "(MO\\" + world.monsterTypes[size_t(type - 1)] + " not available)"; return; }
        try {
            actorHnm = std::make_unique<Hnm>(std::move(*data));
            actor = Actor::fromRecord(world.monsters[size_t(locNumber - 1)], paths);
        } catch (std::exception& e) {
            message = world.monsterTypes[size_t(type - 1)] + ": " + e.what();
            actorHnm.reset();
        }
    }
    void storeActor() {
        if (loc && actor && locNumber >= 1 && size_t(locNumber) <= world.monsters.size())
            actor->store(world.monsters[size_t(locNumber - 1)]);
    }
    const Bytes& actorType() const { return world.monsterTypeRecords[size_t(actor->type - 1)]; }
    // Clicking the character runs its CONDCLIC.MON script (0x18ae1 checks it first).
    void clickCharacter() {
        world.cursor = world.held ? world.held + 11 : 1;
        int type = world.monsterType(locNumber);
        int sc = world.monsterClickScript(locNumber);
        if (!type) { message = "nobody here"; return; }
        if (!sc) { message = "no click script for " + world.monsterTypes[size_t(type - 1)]; return; }
        ScriptResult r = runScript(world.clickScripts, sc, world);
        if (r.matched) apply(r, "character script");
        else message = "nothing happens";
    }
    // Where the character is on screen in the current view (actorDraw).
    void placeActor() {
        // All of them, so a location without a character (or a frame that won't load) leaves
        // nothing of the last one behind: a turn would carry actorWide on, in the wrong colours.
        actorDraw = actorDrawn = actorWide = ActorDraw();
        auto nn = navNode();
        if (!actor || !actorHnm || !nn || !trig) return;
        int f = actor->frame(actorType(), nn->facing & 7);
        if (f < 1 || size_t(f) > actorHnm->frameCount()) return;
        Image img;
        try { img = actorHnm->frame(size_t(f - 1)); } catch (std::exception&) { return; }
        actorDraw = dl::drawActor(*actor, img, *trig, cameraFor(*nn, paths));
        actorDrawn = actorDraw;   // as drawn (the overlays in front are drawn over it after)
        // Wide view: the character as far as the sides reach (only drawn there, wideActors();
        // the game's own actorDraw, for clicks and fights, stays as the game has it).
        actorWide = optSides == 3 || optTurn ? dl::drawActor(*actor, img, *trig, cameraFor(*nn, paths), kW) : ActorDraw();
        for (auto& o : cur.overlays)
            if (overlayInFront(o, paths, actorDraw.depth)) occlude(actorDraw, o);
    }
    ActorDraw actorDrawn, actorWide, actorTurnOld;   // actorTurnOld: as the view a turn left had it
    Palette actorPalOld;
    static std::vector<uint32_t> argbOf(const ActorDraw& d, const Palette& pal) {
        std::vector<uint32_t> o(d.pixels.size(), 0);
        for (size_t i = 0; i < o.size(); i++)
            if (uint8_t c = d.pixels[i]) {
                const uint8_t* rgb = &pal.rgb[size_t(c) * 3];
                o[i] = 0xFF000000u | uint32_t(rgb[0]) << 16 | uint32_t(rgb[1]) << 8 | rgb[2];
            }
        return o;
    }
    Palette actorPal;                   // the screen's colours as the character was drawn
    std::vector<uint8_t> sideActorMask;   // wide view: where the sides show the character (W x kH)
    int sideActorE = 0;
    // Wide view: the character's part past the picture's edges, drawn into the sides with their
    // projection (as if the picture carried on), also while turning. The side pictures' own
    // overlays that stand nearer than it (in their views) hide it, as the game's do in the
    // picture; the rest of what they show has no depth, and doesn't.
    double actorAng = 0, actorDy = 0;   // the view the character is drawn in, as wideSides() placed it
    std::map<size_t, std::vector<Overlay>> wideOverlays;
    int overlaysGen = -1;
    // The pixels of view n's overlays nearer than the character, seen from view n.
    std::vector<uint8_t> frontMask(int n) {
        std::vector<uint8_t> m;
        const auto& nav = loc->navigation();
        if (n < 0 || size_t(n) >= nav.size()) return m;
        if (overlaysGen != locGen || wideOverlays.size() > 32) { wideOverlays.clear(); overlaysGen = locGen; }
        auto it = wideOverlays.find(size_t(n));
        if (it == wideOverlays.end()) it = wideOverlays.emplace(size_t(n), loc->view(size_t(n)).overlays).first;
        int depth = dl::drawActor(*actor, Image(), *trig, cameraFor(nav[size_t(n)], paths)).depth;
        m.assign(size_t(kW * kH), 0);
        for (auto& o : it->second) {
            if (!overlayInFront(o, paths, depth)) continue;
            for (int j = 0; j < o.h; j++)
                for (int i = 0; i < o.w; i++) {
                    int x = o.x + i, y = o.y + j;
                    if (x >= 0 && x < kW && y >= 0 && y < kH && o.pixels[size_t(j * o.w + i)]) m[size_t(y * kW + x)] = 1;
                }
        }
        return m;
    }
    void wideActors(uint32_t* wide, int e) override {
        sideActorMask.clear();
        bool oldSrc = turner.active() && turner.useOld == 1 && actorTurnOld.visible;
        if (optSides != 3 || (!actorWide.visible && !oldSrc) || !actor || !trig || !loc || anim || talk || menuPage || ownPage() ||
            showInventory || zooming() || world.specialPlace || seamPics.empty())
            return;
        const double D = std::acos(-1.0) / 180;
        // while turning, as smooth turning draws it: from the view that has it nearer its middle
        bool old = turner.active() && turner.useOld == 1 && actorTurnOld.visible;
        const ActorDraw& src = old ? actorTurnOld : actorWide;
        const Palette& pal = old ? actorPalOld : actorPal;
        double srcAng = old ? 0 : actorAng, srcDy = old ? 0 : actorDy;
        const ScreenBox& b = src.box;
        double F = locationFocal().F;
        std::map<int, std::vector<uint8_t>> front;
        for (auto& p : seamPics)
            if (!front.count(p.id)) front[p.id] = frontMask(p.id);
        int W = kW + 2 * e;
        sideActorMask.assign(size_t(W * kH), 0);
        sideActorE = e;
        for (int x = 0; x < W; x++) {
            if (x >= e && x < e + kW) continue;
            double rowK = 1, ray = seamYaw * D + widescreen::sideRay(x - e, F, rowK);
            double da = ray - srcAng * D;
            if (std::abs(da) > 1.3) continue;
            int ax = int(std::floor(159.5 + F * std::tan(da) + 0.5)) - b.x;
            if (ax < 0 || ax >= b.w) continue;
            // the side picture this column shows (as widescreen::fromPictures picks it)
            const widescreen::Pic* best = nullptr;
            double bestD = 1e9, bestDa = 0;
            int bestC = 0;
            for (auto& p : seamPics) {
                double pa = ray - p.ang * D;
                if (std::abs(pa) >= 80 * D || std::abs(pa) >= bestD) continue;
                int c = int(std::floor(159.5 + F * std::tan(pa) + 0.5));
                if (c < 0 || c >= kW) continue;
                best = &p; bestD = std::abs(pa); bestDa = pa; bestC = c;
            }
            const std::vector<uint8_t>* fm = best ? &front[best->id] : nullptr;
            if (fm && fm->size() != size_t(kW * kH)) fm = nullptr;
            double k = rowK / std::cos(da), kb = best ? rowK / std::cos(bestDa) : 1;
            for (int y = 0; y < kH; y++) {
                int ay = int(std::floor(99.5 + (y - 99.5) * k + srcDy + 0.5)) - b.y;
                if (ay < 0 || ay >= b.h) continue;
                const uint8_t* row = &src.pixels[size_t(ay * b.w)];
                uint8_t c = row[ax];
                if (!c) continue;
                if (fm) {   // behind something standing in front of it there
                    int r = int(std::floor(99.5 + (y - 99.5) * kb + best->dy + 0.5));
                    if (r >= 0 && r < kH && (*fm)[size_t(r * kW + bestC)]) continue;
                }
                // the outline blended with what's behind, as the game smooths it (half at the
                // edge, a quarter one further in)
                auto clear = [&](int i) { return i < 0 || i >= b.w || !row[i]; };
                int mix = clear(ax - 1) || clear(ax + 1) ? 128 : clear(ax - 2) || clear(ax + 2) ? 192 : 256;
                const uint8_t* rgb = &pal.rgb[size_t(c) * 3];
                uint32_t& out = wide[size_t(y * W + x)];
                auto ch = [&](int sh, uint8_t v) { return uint32_t((v * mix + int((out >> sh) & 255) * (256 - mix)) >> 8) << sh; };
                out = 0xFF000000u | ch(16, rgb[0]) | ch(8, rgb[1]) | ch(0, rgb[2]);
                sideActorMask[size_t(y * W + x)] = 1;
            }
        }
    }
    // The view's colour table for smoothing the character's edges (0x1c80b), per view.
    Bytes smoothTable;
    size_t smoothNode = size_t(-1);
    int smoothType = -1;
    const Bytes& smoothing() {
        int t = actor ? actor->type : 0;
        if (node != smoothNode || t != smoothType) {
            smoothNode = node;
            smoothType = t;
            smoothTable.clear();
            if (loc && t >= 1 && size_t(t) <= world.monsterTypes.size() && optSmooth)
                smoothTable = loc->smoothingTable(node, world.monsterTypes[size_t(t - 1)]);
        }
        return smoothTable;
    }
    bool optSmooth = true;   // --no-smooth: hard edges (for comparing)
    // Draws the character between the overlays behind it and those in front (0x1861b).
    void drawActor(Bytes& scr) {
        placeActor();
        if (!actorDraw.visible) return;
        blitActorSmooth(scr, actorDrawn, smoothing(), optSides == 3);   // wide view: no outline at the screen's edge
        for (auto& o : cur.overlays)
            if (overlayInFront(o, paths, actorDraw.depth)) View::drawOverlay(scr, o);
    }

    Walk(const Resources& r, const std::string& name, Mixer* m, const SaveGame* save = nullptr)
        : res(r), mixer(m), world(World::load(r)) {
        for (int c = 0; c < kCursorCount; c++) {
            std::unique_ptr<SpriteBank> bank;
            if (auto b = res.tryLoad(cursorSpriteFile(c))) {
                try { bank = std::make_unique<SpriteBank>(Span(*b)); } catch (std::exception&) {}
            }
            cursors.push_back(std::move(bank));
        }
        if (auto b = res.tryLoad("CURSOR.BIN")) {
            try { icons = SpriteBank::loadCollection(*b); } catch (std::exception&) {}
        }
        auto t = res.tryLoad("TRIG");
        trig.emplace(t ? &*t : nullptr);
        base = save ? *save : SaveGame::newGame(res);
        if (save) {
            world.applySave(*save);
            if (save->vars.size() >= 0x8f) {   // the options saved with it (0x1cb02d..)
                optSound = save->vars[0x8b] != 0;
                optMusic = save->vars[0x8c] != 0;
                optSubtitles = save->vars[0x8d] == 0;
                optSpeech = save->vars[0x8e] != 0;
            }
            std::string kfg = name.empty() ? world.kfgName(save->location()) : name;
            if (kfg.empty()) throw std::runtime_error("save: unknown location " + std::to_string(save->location()) +
                                                     " (TMP.GAM not loaded)");
            loadLocation(kfg);
            restoreActorVars(save->vars);
            go(size_t(std::max(save->view(), 1) - 1));
            autoLoc = locNumber;
            autoPending = false;
            message = "from save";
            return;
        }
        loadLocation(name);
        go(0);
        autoLoc = locNumber;   // (no game has begun yet)
        autoPending = false;
    }

    // ---- Saving (F5) and loading (F9). The save starts from the one the session was
    // started from (or a new game's), so what the port does not track is kept as it was.
    SaveGame base;
    std::string savePath = "DLVIEW.S1";
    void saveGame() { saveGameTo(savePath); }
    void loadGame() { loadGameFrom(savePath); }
    // The variables the game keeps besides the world (0x1cafa2.., 144 bytes), set as TALES.EXE
    // has them when a game is saved from its menu (0x19599 keeps the main-loop mode, weapon
    // class and cursor on opening the menu; 0x1ac1a puts them back on leaving it). Without
    // these the original restarts from its logo (mode 0), loses the weapon, turns sound off,
    // or crashes on a null cursor pointer.
    static constexpr uint32_t kLoadBase = 0x15b000;   // where DOS/4GW put TALES.EXE in most saves seen
    void fillGameVars(SaveGame& g) const {
        Bytes& v = g.vars;
        v.resize(144, 0);
        auto put16 = [&](size_t o, int x) { v[o] = uint8_t(x); v[o + 1] = uint8_t(x >> 8); };
        auto put32 = [&](size_t o, uint32_t x) { for (int i = 0; i < 4; i++) v[o + size_t(i)] = uint8_t(x >> (8 * i)); };
        const Bytes* rec = locNumber >= 1 && size_t(locNumber) <= world.monsters.size() ? &world.monsters[size_t(locNumber - 1)] : nullptr;
        v[0x04] = rec && rec->size() > 0x2b && ((*rec)[0x2b] & 1) ? 0 : 1;   // 0x1cafa6 (0x13181)
        put32(0x13, 1);                               // 0x1cafb5: main-loop mode 1, playing
        put32(0x17, uint32_t(world.weaponClass));     // 0x1cafb9: the weapon class, restored on leaving the menu
        // 0x1cafbd / 0x1cafbf: the cursor before the menu and its animation (table 0x1c4583). As
        // when the menu is opened from its corner: cursor 11, replaced as soon as the mouse is
        // elsewhere, so a different load base in the original does no harm.
        put16(0x1b, world.held ? world.held + 11 : 11);
        put32(0x1d, kLoadBase + (world.held ? 0x1c45b3u : 0x1c4726u));
        put16(0x37, world.startView ? world.startView : 69);                    // 0x1cafd9 (TMP.GAM)
        put16(0x39, int(world.locations.empty() ? 124 : world.locations.size()));   // 0x1cafdb: locations
        put16(0x4d, 10);                              // 0x1cafef: the menu's cursor
        if (actor) {   // 0x1cb008.. as the character's step leaves them (0x13290, 0x20142)
            put16(0x66, actor->pointCount);
            put16(0x68, actor->path);
            put16(0x6a, actor->point);
            if (actor->mode == 6 || actor->mode == 7 || actor->mode == 8) {
                uint32_t ax = 0x1ca848, az = 0x1ca84c;   // the camera
                if (actor->aimKind == 1) { ax = 0x1ca61d; az = 0x1ca61f; }
                if (actor->aimKind == 2) { ax = 0x1c2f59 + 16u * uint32_t(actor->aimIndex) + 2; az = ax + 4; }
                put32(0x6c, kLoadBase + ax);
                put32(0x70, kLoadBase + az);
            }
            put16(0x74, actor->dropping);             // 0x1cb016
            v[0x76] = uint8_t(actor->fetch);          // 0x1cb018
            v[0x77] = uint8_t(actor->arrived);        // 0x1cb019
            put16(0x78, actor->aimX);
            put16(0x7a, actor->aimZ);
            put16(0x7c, actor->mode);
        }
        // 0x1cb02d..: sound, music, subtitles (1 = off), speech; 0x1cb031 in a special place.
        v[0x8b] = optSound ? 1 : 0;
        v[0x8c] = optMusic ? 1 : 0;
        v[0x8d] = optSubtitles ? 0 : 1;
        v[0x8e] = optSpeech ? 1 : 0;
        v[0x8f] = world.specialPlace ? 1 : 0;
    }
    // The character's part of those variables, back from a save (its record has the rest).
    void restoreActorVars(const Bytes& v) {
        if (!actor || v.size() < 0x7e) return;
        auto u16 = [&](size_t o) { return int(v[o] | v[o + 1] << 8); };
        uint32_t ptr = uint32_t(v[0x6c] | v[0x6d] << 8 | v[0x6e] << 16) | uint32_t(v[0x6f]) << 24;
        if (ptr) {   // what 0x1cb00e points at, whatever the load base was (a multiple of 0x1000)
            if (((ptr - 0x1ca848u) & 0xfff) == 0) actor->aimKind = 0;
            else if (((ptr - 0x1ca61du) & 0xfff) == 0) actor->aimKind = 1;
            else { actor->aimKind = 2; actor->aimIndex = int(((ptr - 0x1c2f5bu) & 0xfff) / 16); }
        }
        actor->dropping = u16(0x74);
        actor->fetch = v[0x76];
        actor->arrived = v[0x77];
        actor->aimX = int16_t(uint16_t(u16(0x78)));
        actor->aimZ = int16_t(uint16_t(u16(0x7a)));
    }
    bool saveGameTo(const std::string& path, bool quiet = false) {
        storeActor();   // 0x1aa24
        SaveGame g = base;
        world.storeInto(g);
        fillGameVars(g);
        Bytes b = g.serialize();
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
        if (!out) { say("could not write " + path); return false; }
        out.close();
        base = g;
        if (optMap) seen.write(path + ".MAP", automap::hashOf(b.data(), b.size()));
        if (!quiet) say("saved to " + path);
        return true;
    }
    bool loadGameFrom(const std::string& path) {
        std::ifstream in(path, std::ios::binary);
        if (!in) { say("no save at " + path); return false; }
        Bytes b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        try {
            SaveGame g = SaveGame::parse(b);
            std::string kfg = world.kfgName(g.location());
            if (kfg.empty() || !res.tryLoad(kfg)) { say("can't load: location " + std::to_string(g.location()) + " not available"); return false; }
            world = World::load(res);
            world.applySave(g);
            base = g;
            if (g.vars.size() >= 0x8f) {   // the options saved with it (0x1cb02d..)
                optSound = g.vars[0x8b] != 0;
                optMusic = g.vars[0x8c] != 0;
                optSubtitles = g.vars[0x8d] == 0;
                optSpeech = g.vars[0x8e] != 0;
            }
            seen.read(path + ".MAP", automap::hashOf(b.data(), b.size()));
            actor.reset();
            swing = Swing();
            splash = Splash();
            cast = SpellCast();
            runeWeapon = -1;   // 0x1809e again for the loaded weapon
            showInventory = searching = playerDead = false;
            locNumber = 0;
            loadLocation(kfg);
            restoreActorVars(g.vars);
            go(size_t(std::max(g.view(), 1) - 1));
            autoLoc = locNumber;   // where the save was isn't entered anew
            autoPending = false;
            say("loaded " + path);
            return true;
        } catch (std::exception& e) {
            say(path + ": " + e.what());
            return false;
        }
    }

    void loadLocation(const std::string& file) {
        storeActor();   // 0x13168 -> 0x13065: the character as it is, into its record
        loc = std::make_unique<Location>(res.load(file));
        locGen++;
        turnFrom = 0;
        locFile = Resources::normalize(file);
        locNumber = world.locationNumber(locFile);
        loadActor();
        enterAmbience();
        if (optSides == 3 || optTurn) startFocal();   // ready by the time it's wanted
    }
    std::map<int, PlacedSprite> objectSprites;
    std::map<int, std::vector<PlacedSprite>> obstacleSprites;
    void go(size_t n) {
        if (n >= loc->nodeCount()) n = 0;
        turner.stop();
        int hint = turnHint;
        turnHint = 0;
        if (optTurn && loc && n != node && plainShot.size() == size_t(kW * kH) && !anim && !talk && !showInventory) {
            const auto& nav = loc->navigation();
            if (node < nav.size() && n < nav.size()) {
                int d = ((nav[n].facing - nav[node].facing) % 8 + 8) % 8;
                bool spot = nav[node].x == nav[n].x && nav[node].z == nav[n].z;
                int dir = 0;
                double deg = 45;
                if (spot && (d == 1 || d == 7)) dir = d == 1 ? 1 : -1;   // the next facing either way
                else if (hint) {
                    // A turn hotspot whose views don't line up exactly (the stair towers): the
                    // facings' difference gives the angle when it agrees with the cursor.
                    dir = hint;
                    int steps = hint > 0 ? d : (8 - d) % 8;
                    if (steps >= 1 && steps <= 3) deg = 45.0 * steps;
                }
                if (dir) {
                    Screen was;
                    was.px = bareActorShot.size() == plainShot.size() ? bareActorShot : plainShot;   // without the character
                    was.pal = plainPal;
                    std::vector<uint32_t> f(size_t(kW * kH));
                    was.toArgb(f.data());
                    turner.start(std::move(f), dir, deg);
                    turner.F = locationFocal().F;
                    if (bareActorShot.size() == plainShot.size()) {   // the character as this view has it
                        Screen w;
                        w.px = plainShot;
                        w.pal = plainPal;
                        turner.fromWith.resize(size_t(kW * kH));
                        w.toArgb(turner.fromWith.data());
                        turner.fromActor.resize(size_t(kW * kH));
                        for (size_t i = 0; i < turner.fromActor.size(); i++) turner.fromActor[i] = bareActorShot[i] != plainShot[i];
                        if (actorWide.visible) {
                            turner.oldBox = actorWide.box;
                            turner.oldExt = argbOf(actorWide, actorPal);
                        }
                        actorTurnOld = actorWide;
                        actorPalOld = actorPal;
                    }
                    turnFrom = node;
                }
            }
        }
        node = n;
        {
            Bytes before = std::move(cur.background);
            cur = loc->view(node);
            // A picture that decodes short leaves the rest of the engine's buffer (0x597f0) as
            // the previous view had it.
            if (cur.decoded < cur.background.size() && before.size() == cur.background.size())
                std::copy(before.begin() + long(cur.decoded), before.end(), cur.background.begin() + long(cur.decoded));
        }
        if (!isSpecial(locNumber)) {
            if (world.location && world.location != locNumber && !isSpecial(world.location) && seen.view(world.location, world.view))
                seen.ways.insert({world.location, world.view, locNumber});
            seen.views[locNumber].insert(int(node) + 1);
            if (locNumber != autoLoc) { autoLoc = locNumber; autoPending = true; }
        }
        world.location = locNumber;
        world.view = int(node) + 1;
        objectSprites = loc->objectSprites(node);
        obstacleSprites = loc->obstacleSprites(node);
    }
    // Objects and obstacles drawn over the view, as the engine does (0x1b5dc, 0x1b643).
    void drawPlaced(Bytes& scr) const {
        if (auto nn = navNode()) drawPlaced(scr, *nn, objectSprites, obstacleSprites);
    }
    // Those of any view (the wide view's side pictures draw their own as the game would).
    void drawPlaced(Bytes& scr, const NavNode& nn, const std::map<int, PlacedSprite>& objects,
                    const std::map<int, std::vector<PlacedSprite>>& obstacles) const {
        for (auto& h : nn.hotspots) {
            if (h.kind() == Hotspot::kObject && world.objectState(h.entry()) == 3) {
                auto it = objects.find(h.entry());
                if (it != objects.end()) View::draw(scr, it->second);
            } else if (h.kind() == Hotspot::kBlock && active(h)) {
                auto it = obstacles.find(h.entry());
                if (it == obstacles.end() || it->second.empty()) continue;
                if (const PlacedSprite* sp = obstacleFrame(h, it->second)) View::draw(scr, *sp);
            }
        }
    }
    const PlacedSprite* obstacleFrame(const Hotspot& h, const std::vector<PlacedSprite>& frames) const {
        const Bytes* r = world.record(world.blocks, locNumber, h.entry());
        if (!r || frames.empty()) return nullptr;
        size_t f = (*r)[4];  // 0x1ba34: 1-based; 0 or out of range = frame 1
        if (f == 0 || f > frames.size()) f = 1;
        return frames[f - 1].w ? &frames[f - 1] : nullptr;
    }
    // What view n shows over its picture just now, so a side picture is redrawn when it changes.
    std::string placedKey(size_t n) const {
        std::string k;
        if (!loc || n >= loc->navigation().size()) return k;
        for (auto& h : loc->navigation()[n].hotspots) {
            if (h.kind() == Hotspot::kObject) k += world.objectState(h.entry()) == 3 ? 'o' : '-';
            else if (h.kind() == Hotspot::kBlock) {
                const Bytes* r = world.record(world.blocks, locNumber, h.entry());
                k += active(h) && r ? char('A' + ((*r)[4] & 31)) : '-';
            }
        }
        return k;
    }
    // Moves to `view` (1-based) in `location` (0 = here), after `animations`.
    void travel(int location, int view, std::vector<int> animations) {
        std::vector<ScriptResult::Event> ev;
        for (int a : animations) ev.push_back({'A', a, 0});
        travelEvents(location, view, std::move(ev));
    }
    void travelEvents(int location, int view, std::vector<ScriptResult::Event> events) {
        pending = {location, view};
        arrivedEarly = false;
        scriptMoved = false;
        animQueue = std::move(events);
        nextAnimation();
    }
    void travel(int location, int view, int animation) {
        travel(location, view, animation ? std::vector<int>{animation} : std::vector<int>{});
    }
    // Starts the next playable animation in the queue, or arrives.
    void nextAnimation() {
        while (!animQueue.empty()) {
            if (animQueue.front().kind == 'S') {  // consecutive lines form one conversation
                std::vector<std::pair<int, int>> ls;
                while (!animQueue.empty() && animQueue.front().kind == 'S') {
                    ls.push_back({animQueue.front().a, animQueue.front().b});
                    animQueue.erase(animQueue.begin());
                }
                if (!anim && !menuPage && !showInventory) { Screen scene; render(scene); }   // the scene behind the head
                talk = std::make_unique<Talk>(res, world, optSpeech ? mixer : nullptr, std::move(ls));
                talk->subtitles = optSubtitles;
                talk->backdrop = sceneShot;
                talk->backdropPal = scenePal;
                return;
            }
            if (animQueue.front().kind == 'M') {   // opcode 11 moves at once (0x1b3b8)
                auto m = animQueue.front();
                animQueue.erase(animQueue.begin());
                arrive(m.a, m.b ? m.b : int(node) + 1);
                scriptMoved = true;
                continue;
            }
            int a = animQueue.front().a;
            animQueue.erase(animQueue.begin());
            std::string file = world.animationFile(a);
            // 0x21edb: A4\NAME if it is an HNM4, else the older AM\NAME (0x20ac1); in the Spell
            // Book and on the maps only AM\NAME (0x11cc0).
            bool special = world.specialPlace != 0;
            auto data = file.empty() || special ? std::nullopt : res.tryLoad(file);
            try {
                if (data && Hnm4::detect(*data)) {
                    anim = std::make_unique<PlayHnm4>(std::move(*data), Resources::normalize(file), res, optSound ? mixer : nullptr);
                    anim->loop = false;
                    return;
                }
                std::string am = file.empty() ? file : "AM\\" + file.substr(3);
                auto old = am.empty() ? std::nullopt : res.tryLoad(am);
                if (old && !Hnm4::detect(*old)) {
                    // In the special places the destination is loaded first (0x11cc0: 0x1c70a,
                    // 0x24a3f) when its view is not before the one left (0x1ca830, kept by
                    // opcode 37 at 0x150ca): a Spell Book page turned forward curls away over
                    // the new page; turned back, the page left stays under the one curling in.
                    if (special && !arrivedEarly && int(node) + 1 <= pending.view) {
                        arrive(pending.location, pending.view);
                        arrivedEarly = true;
                    }
                    // drawn over the picture on screen: render() keeps it without the cursor
                    { Screen tmp; render(tmp); }
                    anim = std::make_unique<PlayAm>(std::move(*old), Resources::normalize(am), res, optSound ? mixer : nullptr,
                                                    sceneShot, scenePal);
                    anim->loop = false;
                    return;
                }
            } catch (std::exception& e) {
                message = file + ": " + e.what();
                continue;
            }
            message = "(animation " + (file.empty() ? std::to_string(a) : file) + " not available)";
        }
        // (already there when the script's own move came last)
        bool there = scriptMoved && (pending.location == 0 || pending.location == locNumber) && pending.view == int(node) + 1;
        if (!arrivedEarly && !there) arrive(pending.location, pending.view);
        scriptMoved = false;
        arrivedEarly = false;
        if (menuAfterAnim) { int p = menuAfterAnim; menuAfterAnim = 0; openMenu(p); if (deathOffer && optAuto) openAutosaves(true); deathOffer = false; }
    }
    int menuAfterAnim = 0;   // open this menu page once the animations have played
    // An animation ended (skipped = by a click or key).
    void finishAnimation(bool skipped = false) {
        anim.reset();
        if (filmGroup) {
            if (skipped) {
                stopFilmSounds();
                while (!films.empty() && films.front().group == filmGroup) films.erase(films.begin());
            }
            nextFilm();
            return;
        }
        nextAnimation();
    }
    // Applies what a script asked for: animations, then a move (if any).
    void apply(const ScriptResult& r, const char* what) {
        for (auto& l : r.log)
            if (l.rfind("unsupported", 0) == 0) std::fprintf(stderr, "%s: %s\n", what, l.c_str());
        if (!r.events.empty() || r.gotoLocation || r.gotoView)
            travelEvents(r.gotoLocation, r.gotoView ? r.gotoView : int(node) + 1, r.events);
        handleRequests();
    }

    // ---- Combat (combat.h). The rolls and damage follow TALES.EXE; how the
    // character moves during a fight (approach, steps) is approximated.
    Rng& rng = world.rng;
    // Combat messages go to the title bar and the console.
    void say(const std::string& m) { message = m; std::fprintf(stderr, "combat: %s\n", m.c_str()); }
    Swing swing;
    Splash splash;
    // Magic (combat.h): the rune bar, the runes chosen so far, and a spell on its way.
    std::vector<std::unique_ptr<SpriteBank>> runeBanks;   // MN\\ARUNE01..03.SPR: the runes for symbols 1..3
    int runeSlot = 0, runeFlip = 0;                       // 0x1ca68e, 0x1ca694
    // 0x1ca690 (table 0x1c4259): 0 / 2 / 4 waiting for the 1st / 2nd / 3rd rune, 1 / 3 / 5 the
    // bar flipping to the next set, 6 three runes chosen (the bar is gone until the cast).
    int runePhase = 0;
    int runeWeapon = -1;   // the weapon class the bar was last set up for
    int runeSavedPhase = 0, runeSavedSlot = 0;            // 0x1ca696, 0x1ca698
    void syncRuneWeapon() {   // 0x1809e: taking up the Spell Book starts the bar afresh
        if (world.weaponClass == runeWeapon) return;
        runeWeapon = world.weaponClass;
        if (magic()) resetRunes();
    }
    void resetRunes() {                                   // 0x17b26 / 0x1810a
        runes[0] = runes[1] = runes[2] = 0;
        runeSlot = runeFlip = runePhase = runeSavedPhase = runeSavedSlot = 0;
    }
    int runes[3] = {0, 0, 0};                             // 0x1ca684..688
    SpellCast cast;
    std::unique_ptr<Hnm> spellHnm;
    int spellBias = 256;                                  // 0x1ca66f
    ActorDraw spellDraw;
    bool magic() const { return world.weaponClass == kMagicClass; }
    void loadRunes() {
        if (!runeBanks.empty()) return;
        for (const char* f : {"MN\\ARUNE01.SPR", "MN\\ARUNE02.SPR", "MN\\ARUNE03.SPR"}) {
            std::unique_ptr<SpriteBank> b;
            if (auto d = res.tryLoad(f)) {
                try { b = std::make_unique<SpriteBank>(Span(*d)); } catch (std::exception&) {}
            }
            runeBanks.push_back(std::move(b));
        }
    }
    // The 4 runes at y 170, x 5 + 38 k (0x17c05); each bank has 10 flip frames per rune.
    const Sprite* runeSprite(int k) const {
        if (runePhase >= 6) return nullptr;   // 0x179c9: no bar once three runes are chosen
        if (size_t(runeSlot) >= runeBanks.size() || !runeBanks[size_t(runeSlot)]) return nullptr;
        const SpriteBank& b = *runeBanks[size_t(runeSlot)];
        size_t i = size_t(k * 10 + runeFlip);
        return i < b.size() ? &b[i] : nullptr;
    }
    int runeAt(int x, int y) const {   // 0x18ba1
        for (int k = 0; k < 4; k++)
            if (const Sprite* sp = runeSprite(k); sp && x >= 5 + 38 * k && x <= 5 + 38 * k + sp->w && y >= 170 && y <= 170 + sp->h)
                return k;
        return -1;
    }
    // The runes chosen so far, top left at y 5, x 5 + 38 i, each from its own set at flip
    // frame 0; up to the first empty one (0x17cae).
    const Sprite* chosenRune(int i) const {
        if (i < 0 || i > 2 || !runes[i] || size_t(i) >= runeBanks.size() || !runeBanks[size_t(i)]) return nullptr;
        const SpriteBank& b = *runeBanks[size_t(i)];
        size_t f = size_t((runes[i] - 1) * 10);
        return f < b.size() ? &b[f] : nullptr;
    }
    // 0x175fa: a rune costs 5 mana and fills the next symbol; the bar flips to the next set.
    // Clicked while the bar is flipping, the flip ends at once and the rune is not kept (the
    // mana is still spent).
    void pickRune(int k) {
        if (world.mana < 5) { say("not enough mana"); return; }
        world.mana -= 5;
        if (runeFlip) {
            runePhase = runeSavedPhase + 2;
            runeSlot = runeSavedSlot + 1;
            runeFlip = 0;
            return;
        }
        runes[runeSlot] = k + 1;
        runePhase++;
        say("rune " + std::to_string(k + 1) + " (" + std::to_string(runes[0]) + " " + std::to_string(runes[1]) + " " +
            std::to_string(runes[2]) + ")");
    }
    // 0x1768d: a click away from the runes casts the spell the runes spell out, if known.
    void castSpell() {
        int n = recogniseSpell(world, runes[0], runes[1], runes[2]);
        resetRunes();
        if (!n) { say("the runes make no spell you know"); return; }
        if (!paySpell(rng, world, n)) { say("not enough mana for " + world.spells[size_t(n - 1)].name.substr(0, 4)); return; }
        spellHnm.reset();
        if (auto d = res.tryLoad("MN\\" + world.spells[size_t(n - 1)].name)) {
            try { spellHnm = std::make_unique<Hnm>(std::move(*d)); } catch (std::exception&) {}
        }
        Camera c = camera();
        cast = SpellCast::launch(world, n, c.x, c.z, c.facing, spellBias);
        say("casting " + world.spells[size_t(n - 1)].name.substr(0, 4));
    }
    void magicTick(bool runeDue) {
        syncRuneWeapon();
        if (magic() && !world.specialPlace) {   // 0x17951
            if (runePhase < 6 && runePhase % 2 == 0) {   // 0x17976: waiting for a rune
                runeSavedPhase = runePhase;
                runeSavedSlot = runeSlot;
                runeFlip = 0;
            } else if (runePhase < 6 && runeDue) {       // 0x17ba3, every 8 ticks: the flip
                int f = runeFlip + 1;
                bool done = false;
                if (f == 5 && ++runeSlot >= 3) { runeSlot = 2; runePhase++; done = true; }   // to 6
                if (!done) {
                    if (f >= 10) { f = 0; runePhase++; }
                    runeFlip = f;
                }
            } else if (runePhase == 6) runeSlot = 0;     // 0x179c9
        }
        if (!cast.active()) return;
        int n = cast.spell;
        bool foe = actor && !actor->dead() && world.monsterActive(locNumber) && actor->state != 18;
        bool over = cast.step(world, *trig, foe, foe ? actor->x : 0, foe ? actor->z : 0,
                              paths.minX, paths.maxX, paths.minZ, paths.maxZ);
        if (cast.hitPending) { cast.hitPending = false; spellStrikes(n); }
        if (!over) return;
        spellHnm.reset();
        // 0x14668: the spell's COND.MAN script (VARIABLE.MAN +6).
        if (size_t(n) <= world.spellTable.size() && world.spellTable[size_t(n - 1)][3]) {
            ScriptResult r = runScript(world.manScripts, world.spellTable[size_t(n - 1)][3], world);
            if (r.matched) apply(r, "spell script");
        }
    }
    // A spell reached the character (0x13895 with magic in hand): 0x1fac5, then damage.
    void spellStrikes(int n) {
        if (!actor || actor->dead()) return;
        ActorWorld w = actorWorld();
        actor->startFight(w);
        actor->hitFlag = 2;
        bool hurt = spellHits(rng, world, locNumber);
        if (hurt) {
            Foe f = Foe::of(world, locNumber);
            int d = spellDamage(rng, world, n);
            f.life = std::max(0, f.life - d);
            f.store(world, locNumber);
            say(world.spells[size_t(n - 1)].name.substr(0, 4) + " hits " + foeName() + ": -" + std::to_string(d));
        } else {
            say(foeName() + " resists the spell");
        }
        actor->struck(hurt);   // its death, if any, follows on its next step (0x13856)
    }
    std::unique_ptr<Hnm> weaponHnm;   // AR\ animation of the weapon in hand, if available
    int weaponHnmClass = -1;
    bool playerDead = false;

    // ---- Menus (MENU0001.HNM, 0x1107c). Pages (0x1cacc2) list {frame, action}; each
    // button's frames f..f+3 brighten while the mouse is on it, at the frame's own place.
    // 1 main, 2 load, 3 save, 4 in game (Esc, or right-click in the top-left corner,
    // 0x19575), 5 options. Death returns to the main menu (main-loop mode 7, 0x1aa45).
    enum MenuAction { mIntro, mStart, mLoadPage, mOptions, mQuit, mLoadSlot, mSaveSlot, mBack,
                      mContinue, mSavePage, mRestart, mSound, mMusic, mSpeech, mSubtitles };
    struct MenuButton { int frame; MenuAction action; int slot; };
    std::unique_ptr<Hnm> menuHnm;
    int menuPage = 0, menuPrev = 0, menuHover = -1, menuGlow = 0;
    bool optSound = true, optMusic = true, optSpeech = true, optSubtitles = true;
    // ---- The Enhancement Options menu (F1): enhancements, none in the original, all off by default. They
    // are kept in DLPORT.CFG next to the saves (not in the saves, which stay the game's own).
    bool optBars = false;      // life and mana bars (--bars)
    bool optSteady = false;    // characters keep fighting (--steady-foes; see actors.h)
    bool optNoDamage = false;  // nothing lowers your life (--no-damage)
    bool optFade = false;      // cross-fades between scenes (--fade)
    int optScaling = 0;        // 0 square pixels, 1 smooth, 2 smooth and sharp (SmoothScaler), 3 AI upscaled (BigFrame)
    bool optTouch = false;     // touch controls: taps, holds, drags and swipes (--touch)
    // Until switched in the Enhancement Options menu (then kept in DLPORT.CFG), touch controls follow the
    // computer: on with a touch screen (hasTouchScreen, or the first touch), else off.
    bool touchChosen = false;
    bool optOutlines = false;  // bodies in the satchel without their blue fringe (--clean-outlines)
    int turnHint = 0;          // a turn hotspot is being followed: +1 right, -1 left
    int optSides = 0;          // widescreen sides: 0 black, 1 blurred, 2 decorative, 3 wide view
    bool optTurn = false;      // turning on the spot rotates (--smooth-turning)
    bool optFullscreen = false;   // the window fills the screen (F11, Alt+Enter, --fullscreen)
    bool optRestart = false;      // after the ending, start again from the logos (the original quits)
    bool optAuto = false;         // the game saves by itself on entering a location (--autosave)
    int optMap = 0;               // the automatic map: 1 on M (--map), 2 and a mini-map (--mini-map)
    int fullscreenWanted() const override { return optFullscreen ? 1 : 0; }
    void fullscreenNow(bool on) override {
        if (on == optFullscreen) return;
        optFullscreen = on;
        savePortOptions();
    }
    Turner turner;
    // An option is on/off (flag) or one of several values (choice, Enter steps through them).
    struct PortOption {
        const char* name;
        const char* text;
        bool Walk::*flag;
        int Walk::*choice;
        std::vector<const char*> values;
        std::vector<const char*> texts = {};   // of each value, in place of text
        const char* says(int v) const { return texts.empty() ? text : texts[size_t(v)]; }
    };
    static const std::vector<PortOption>& portOptions() {
        static const std::vector<PortOption> o = {
            {"Life and mana bars",
             "Bars at the top of the screen: your life (and mana with the Spell Book), and the "
             "life of the character you fight.", &Walk::optBars, nullptr, {}},
            {"Enemy improvements",
             "Fixes for the original's fighting characters: one that keeps side-stepping into walls "
             "beside you no longer forgets that it was fighting (and stays idle, never striking "
             "back) or freezes on the spot.",
             &Walk::optSteady, nullptr, {}},
            {"No damage",
             "Nothing lowers your life: blows, traps and deadly scripts leave it as it is. For "
             "playing through without dying.", &Walk::optNoDamage, nullptr, {}},
            {"Touch controls",
             "Tap: move, take, use; again: into the satchel. Hold and drag: carry an object. "
             "Swipe: strike (or cast). Hold: right button. Top corners: satchel, menu (hold: "
             "this one).",
             &Walk::optTouch, nullptr, {}},
            {"Autosave",
             "The game saves by itself when you enter a location, beside your own four saves. If "
             "you die you can carry on from there.", &Walk::optAuto, nullptr, {}},
            {"Automatic map", "", nullptr, &Walk::optMap, {"off", "M key", "M key and mini-map"},
             {"A map of where you are, drawn as you explore.",
              "M shows a map of where you are, drawn as you explore. Touch: hold the top left corner.",
              "The map on M (touch: hold the top left corner), and a small one of what is around you at the bottom right."}},
            {"Clean body outlines",
             "Searching a body, its picture loses the blue fringe some have along their edges "
             "(drawn against blue in the original), keeping blue that belongs to them.",
             &Walk::optOutlines, nullptr, {}},
            {"Fade between scenes",
             "Moving to another view, an animation or a conversation cross-fades the picture "
             "instead of cutting.", &Walk::optFade, nullptr, {}},
            {"Full screen",
             "The game fills the screen instead of a window (as F11 or Alt+Enter do, for a "
             "screen with no keyboard).", &Walk::optFullscreen, nullptr, {}},
            {"Restart after the ending",
             "When the ending has played, the game starts again from the logos instead of "
             "quitting as the original does.", &Walk::optRestart, nullptr, {}},
            {"Smooth turning",
             "Turning left or right rotates the view instead of cutting. The two pictures don't "
             "always line up exactly, so a few spots may look off during the turn.",
             &Walk::optTurn, nullptr, {}},
            {"Scaling", "", nullptr, &Walk::optScaling, {"square pixels", "smooth", "smooth and sharp", "AI upscaled"},
             {"As the original: every pixel is a block.",
              "No blocks: soft, like a photograph.",
              "As smooth, then sharpened where there is contrast.",
              "The scenes as an AI model enlarged them on your computer; the rest smooth and sharp."}},
            {"Wide screen", "", nullptr, &Walk::optSides, {"black", "blurred", "decorative", "wide view"},
             {"What is beside the picture on a wide screen: nothing, as the original.",
              "What is beside the picture on a wide screen: the picture itself, softly blurred.",
              "What is beside the picture on a wide screen: a stone border.",
              "What is beside the picture on a wide screen: the scene, carried on from the views either side."}},
        };
        return o;
    }
    int portValue(const PortOption& o) const { return o.flag ? int(this->*o.flag) : this->*o.choice; }
    void setPortValue(const PortOption& o, int v) {
        if (o.flag) this->*o.flag = v != 0;
        else this->*o.choice = std::clamp(v, 0, int(o.values.size()) - 1);
    }
    // The menu's pages: a first one that leads to the others, by what the options are for.
    struct PortRow {
        enum Kind { option, page, autosaves, first, game } kind;
        const char* name;    // an option's as above
        const char* text;    // what it does (an option has its own)
        int to;              // page
    };
    struct PortPage { const char* title; std::vector<PortRow> rows; };
    static const std::vector<PortPage>& portPages() {
        static const PortRow back{PortRow::first, "Back", "Esc does that too. F1 goes back to the game.", 0};
        auto opt = [](const char* name) { return PortRow{PortRow::option, name, "", 0}; };
        static const std::vector<PortPage> p = {
            {"ENHANCEMENT OPTIONS",
             {{PortRow::page, "Picture...", "Scaling, wide and full screen, smooth turning, fades.", 1},
              {PortRow::page, "Help in the game...", "Bars, a map, and easier fights.", 2},
              {PortRow::page, "Saves and controls...", "Autosave, touch controls, and what comes after the ending.", 3},
              {PortRow::game, "Back to the game", "F1 or Esc do that too.", 0}}},
            {"PICTURE",
             {opt("Scaling"), opt("Wide screen"), opt("Full screen"), opt("Smooth turning"), opt("Fade between scenes"),
              opt("Clean body outlines"), back}},
            {"HELP IN THE GAME", {opt("Life and mana bars"), opt("Automatic map"), opt("Enemy improvements"), opt("No damage"), back}},
            {"SAVES AND CONTROLS",
             {opt("Autosave"),
              {PortRow::autosaves, "Load an autosave...", "The last two autosaves, with where and when they were made.", 0},
              opt("Restart after the ending"), opt("Touch controls"), back}},
        };
        return p;
    }
    static int optionNamed(const char* name) {
        const auto& o = portOptions();
        for (size_t i = 0; i < o.size(); i++)
            if (!std::strcmp(o[i].name, name)) return int(i);
        return 0;
    }
    bool portMenu = false;
    int portPage = 0, portSel = 0;
    const std::vector<PortRow>& portRows() const { return portPages()[size_t(portPage)].rows; }
    std::vector<uint8_t> pageBack;   // how light the picture behind the menu is, 0..31
    void openPortMenu(int page = 0, int row = 0) {
        if (!bigThere()) bigThere(true);   // made meanwhile?
        // The game's picture as it stands, without the pointer.
        int x = mx, y = my;
        mx = my = -1000;
        portMenu = false;
        Screen s;
        render(s);
        mx = x;
        my = y;
        pageBack.resize(s.px.size());
        std::vector<uint32_t> argb(s.px.size());
        s.toArgb(argb.data());
        for (size_t i = 0; i < argb.size(); i++)
            pageBack[i] = uint8_t(((argb[i] >> 16 & 255) * 2 + (argb[i] >> 8 & 255) * 5 + (argb[i] & 255)) >> 6);
        portMenu = true;
        portPage = page;
        portSel = row;
    }
    void toPage(int n) {   // back to the first page: to the row one came from
        portSel = n ? 0 : portPage - 1;
        portPage = n;
    }
    std::string portFile() const { return saveDir + "/DLPORT.CFG"; }
    static std::string portKeyName(const PortOption& o) {
        std::string key = o.name;
        for (auto& c : key) c = c == ' ' ? '_' : char(std::tolower(static_cast<unsigned char>(c)));
        return key;
    }
    void loadPortOptions() {
        std::ifstream in(portFile());
        std::string name;
        int v = 0, version = 1;
        while (in >> name >> v) {
            if (name == "version") { version = v; continue; }
            if (name == "steady_characters") name = "enemy_improvements";   // its earlier name
            // Before version 2 every option was written, touch controls (off) included,
            // chosen or not: that line is left to the computer.
            if (name == "touch_controls" && version < 2) continue;
            for (const auto& o : portOptions())
                if (portKeyName(o) == name) setPortValue(o, v);
            if (name == "touch_controls") touchChosen = true;
        }
        if (!touchChosen) optTouch = hasTouchScreen();
    }
    void fingerSeen() override { if (!touchChosen) optTouch = true; }
    void savePortOptions() const {
        std::ofstream out(portFile());
        out << "version 2\n";
        for (const auto& o : portOptions())
            if (o.flag != &Walk::optTouch || touchChosen) out << portKeyName(o) << ' ' << portValue(o) << '\n';
    }
    static constexpr int kPortTop = 40, kPortRow = 13, kPortHelp = 142, kPortFoot = 182;
    static constexpr int kPanelL = 10, kPanelT = 4, kPanelR = 309, kPanelB = 195;
    int portRowY(int r) const {   // with a gap before those that lead away
        auto k = portRows()[size_t(r)].kind;
        return kPortTop + r * kPortRow + (k == PortRow::first || k == PortRow::game ? 6 : 0);
    }
    int portRowAt(int x, int y) const {
        if (x < kPanelL || x > kPanelR) return -1;
        for (int r = 0; r < int(portRows().size()); r++)
            if (y >= portRowY(r) - 2 && y <= portRowY(r) + 10) return r;
        return -1;
    }
    void portChange(int i, int by) {
        const PortOption& o = portOptions()[size_t(i)];
        int n = o.flag ? 2 : int(o.values.size());
        setPortValue(o, (portValue(o) + by + n) % n);
        if (o.flag == &Walk::optTouch) touchChosen = true;
        world.noDamage = optNoDamage;
        savePortOptions();
    }
    void portChoose() {
        const PortRow& row = portRows()[size_t(portSel)];
        switch (row.kind) {
        case PortRow::option: portChange(optionNamed(row.name), 1); break;
        case PortRow::page: toPage(row.to); break;
        case PortRow::autosaves: portMenu = false; openAutosaves(false); break;
        case PortRow::first: toPage(0); break;
        case PortRow::game: portMenu = false; break;
        }
    }
    void portLeave() { if (portPage) toPage(0); else portMenu = false; }
    void portKey(SDL_Keycode k) {
        int n = int(portRows().size());
        if (k == SDLK_F1) portMenu = false;
        else if (k == SDLK_ESCAPE) portLeave();
        else if (k == SDLK_UP) portSel = (portSel + n - 1) % n;
        else if (k == SDLK_DOWN) portSel = (portSel + 1) % n;
        else if (k == SDLK_RETURN || k == SDLK_SPACE) portChoose();
        else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
            const PortRow& row = portRows()[size_t(portSel)];
            if (row.kind == PortRow::option) portChange(optionNamed(row.name), k == SDLK_LEFT ? -1 : 1);
        }
    }
    // A framed panel over the game's picture, darkened and without its colours.
    void panelStart(Screen& s, const std::string& title) const {
        s.pal = Palette();
        s.pal.put(0, 0, 0, 0);
        for (int i = 0; i < 32; i++) s.pal.put(200 + i, i * 5 / 8, i * 5 / 8, i * 6 / 8);
        s.pal.put(253, 4, 5, 9);
        s.pal.put(246, 28, 24, 14);
        s.pal.put(245, 63, 52, 20);
        for (size_t i = 0; i < s.px.size(); i++) s.px[i] = i < pageBack.size() ? uint8_t(200 + pageBack[i]) : 253;
        auto box = [&](int l, int t, int r, int b, uint8_t c) {
            for (int y = t; y <= b; y++)
                for (int x = l; x <= r; x++) s.px[size_t(y * kW + x)] = c;
        };
        box(kPanelL, kPanelT, kPanelR, kPanelB, 253);
        for (int in : {0, 3}) {
            box(kPanelL + in, kPanelT + in, kPanelR - in, kPanelT + in, 246);
            box(kPanelL + in, kPanelB - in, kPanelR - in, kPanelB - in, 246);
            box(kPanelL + in, kPanelT + in, kPanelL + in, kPanelB - in, 246);
            box(kPanelR - in, kPanelT + in, kPanelR - in, kPanelB - in, 246);
        }
        for (int x : {kPanelL - 1, kPanelR - 4})
            for (int y : {kPanelT - 1, kPanelB - 4}) box(x, y, x + 5, y + 5, 245);
        font.drawLeft(s, title, (kW - font.widthOf(title)) / 2, 12, 63, 52, 20, 252);
    }
    void drawPortMenu(Screen& s) {
        panelStart(s, portPages()[size_t(portPage)].title);
        const std::string credit = "Port by Djlpap 2027";
        if (!portPage) font.drawLeft(s, credit, (kW - font.widthOf(credit)) / 2, 23, 36, 36, 40, 248);
        const auto& rows = portRows();
        for (int r = 0; r < int(rows.size()); r++) {
            bool sel = r == portSel;
            std::string line = rows[size_t(r)].name;
            if (rows[size_t(r)].kind == PortRow::option) {
                const PortOption& o = portOptions()[size_t(optionNamed(rows[size_t(r)].name))];
                line = o.flag ? (portValue(o) ? "[x] " : "[ ] ") + line : line + ": " + o.values[size_t(portValue(o))];
            }
            if (sel) font.drawLeft(s, line, 38, portRowY(r), 63, 63, 63, 255);
            else font.drawLeft(s, line, 38, portRowY(r), 42, 40, 36, 251);
            if (sel) font.drawLeft(s, ">", 26, portRowY(r), 63, 52, 20, 252);
        }
        const PortRow& row = rows[size_t(portSel)];
        int y = kPortHelp;
        const PortOption& chosen = portOptions()[size_t(optionNamed(row.name))];
        const char* says = row.kind == PortRow::option ? chosen.says(portValue(chosen)) : row.text;
        if (row.kind == PortRow::option && chosen.choice == &Walk::optScaling && optScaling == 3 && !bigThere())
            says = "No enlarged scenes found: upscale.py makes them (see the README). Until then as smooth and sharp.";
        for (const auto& t : font.wrap(says, 276)) {
            font.drawLeft(s, t, 22, y, 50, 50, 54, 250);
            y += 10;
        }
        pageFoot(s, optTouch ? (portPage ? "Tap: change. Tap here: back." : "Tap: choose. Tap here: to the game.")
                             : portPage ? "Click or Enter: change. Esc: back." : "Click or Enter: choose. Esc: to the game.");
    }
    bool ownPage() const { return portMenu || autoPage || mapOpen; }   // one of the port's own pages is up
    static bool isSpecial(int location) { return location == 41 || location == 121 || location == 123; }   // the maps, the Spell Book
    void pageStart(Screen& s, const std::string& title) const {
        s.pal = Palette();
        s.pal.put(0, 0, 0, 0);
        s.pal.put(253, 4, 5, 9);
        std::fill(s.px.begin(), s.px.end(), uint8_t(253));
        font.drawLeft(s, title, (kW - font.widthOf(title)) / 2, 4, 63, 52, 20, 252);
    }
    void pageFoot(Screen& s, const std::string& text) const {
        font.drawLeft(s, text, (kW - font.widthOf(text)) / 2, mapOpen ? kH - 11 : kPortFoot, 32, 32, 36, 249);
    }

    // ---- Autosave (enhanced): on entering a location, once you can act there. DRAGON.AUT and the one
    // before it, DRAGON.AU2 (should you have come in with no chance to live), are saves as any
    // other: renamed to DRAGON.S1 the original loads them.
    int autoLoc = 0;             // the location last entered, the maps and the Spell Book aside
    bool autoPending = false;
    std::string autoFile(int i) const { return saveDir + (i ? "/DRAGON.AU2" : "/DRAGON.AUT"); }
    void autosave() {
        autoPending = false;
        const std::string made = saveDir + "/DRAGON.TMP";   // written whole before the others are touched
        if (!saveGameTo(made, true)) { std::remove(made.c_str()); return; }
        for (const char* ext : {"", ".MAP"}) {
            std::remove((autoFile(1) + ext).c_str());
            std::rename((autoFile(0) + ext).c_str(), (autoFile(1) + ext).c_str());
            std::rename((made + ext).c_str(), (autoFile(0) + ext).c_str());
        }
    }
    struct AutoRow { std::string file, name, when; };
    std::vector<AutoRow> autoRows;
    bool autoPage = false, autoDied = false;
    bool deathOffer = false;     // the film of the game's end is playing: then offer the autosaves
    int autoSel = 0;
    int autoWait = 0;            // steps to go before it listens: the clicks of a lost fight aren't meant for it
    void openAutosaves(bool died) {
        autoRows.clear();
        for (int i = 0; i < 2; i++) {
            std::ifstream in(autoFile(i), std::ios::binary);
            if (!in) continue;
            Bytes b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            try {
                AutoRow row{autoFile(i), automap::placeName(world.kfgName(SaveGame::parse(b).location())), ""};
                struct stat st;
                if (stat(row.file.c_str(), &st) == 0)
                    if (const std::tm* t = std::localtime(&st.st_mtime)) {
                        char text[40];
                        std::strftime(text, sizeof text, "%Y-%m-%d  %H:%M", t);
                        row.when = text;
                    }
                autoRows.push_back(row);
            } catch (std::exception&) {}   // not a save: not offered
        }
        if (died && autoRows.empty()) return;
        if (died) { openPortMenu(); portMenu = false; }   // (the picture behind it)
        autoDied = died;
        autoWait = died ? 100 : 0;
        autoSel = 0;
        autoPage = true;
    }
    static constexpr int kAutoTop = 62, kAutoRow = 26;
    int autoRowAt(int y) const {
        int r = (y - kAutoTop + 6) / kAutoRow;
        return y >= kAutoTop - 6 && r <= int(autoRows.size()) ? r : -1;
    }
    void autoChoose(int i) {
        if (i < 0 || autoWait > 0) return;
        if (i >= int(autoRows.size())) { autoLeave(); return; }
        if (!loadGameFrom(autoRows[size_t(i)].file)) return;
        // it may have been asked for in the middle of a film or a conversation
        anim.reset();
        talk.reset();
        animQueue.clear();
        films.clear();
        filmGroup = 0;
        stopFilmSounds();
        quitAfterFilms = deathOffer = arrivedEarly = scriptMoved = false;
        menuAfterAnim = menuPage = menuPrev = 0;
        openBag = 0;
        zoomDepths.clear();
        zoomAt = 0;
        autoPage = false;
    }
    void autoLeave() {   // after a death to the main menu, else to the options it was asked for in
        autoPage = false;
        if (!autoDied) { portMenu = true; portPage = 3; portSel = 1; }
    }
    void autoKey(SDL_Keycode k) {
        int n = int(autoRows.size()) + 1;
        if (autoWait > 0) return;
        if (k == SDLK_F1) autoPage = false;
        else if (k == SDLK_ESCAPE) autoLeave();
        else if (k == SDLK_UP) autoSel = (autoSel + n - 1) % n;
        else if (k == SDLK_DOWN) autoSel = (autoSel + 1) % n;
        else if (k == SDLK_RETURN || k == SDLK_SPACE) autoChoose(autoSel);
    }
    void drawAutosaves(Screen& s) const {
        panelStart(s, autoDied ? "CARRY ON FROM AN AUTOSAVE?" : "LOAD AN AUTOSAVE");
        if (autoRows.empty()) {
            const std::string none = optAuto ? "There is none yet: the next is made when you enter a location."
                                             : "There is none: switch on Autosave first.";
            int y = 32;
            for (const auto& row : font.wrap(none, 276)) { font.drawLeft(s, row, (kW - font.widthOf(row)) / 2, y, 50, 50, 54, 250); y += 10; }
        }
        for (int i = 0; i <= int(autoRows.size()); i++) {
            bool last = i == int(autoRows.size()), sel = i == autoSel;
            int y = kAutoTop + kAutoRow * i;
            std::string line = last ? (autoDied ? "Main menu" : "Back") : autoRows[size_t(i)].name;
            if (sel) { font.drawLeft(s, line, 60, y, 63, 63, 63, 255); font.drawLeft(s, ">", 48, y, 63, 52, 20, 252); }
            else font.drawLeft(s, line, 60, y, 40, 40, 44, 251);
            if (!last) font.drawLeft(s, autoRows[size_t(i)].when, 60, y + 10, 36, 36, 40, 248);
        }
        pageFoot(s, optTouch ? "Tap one to choose it." : "Up/Down, Enter or click: choose. Esc: back.");
    }

    // ---- The automatic map (enhanced; M, or touch: a hold on the top left corner). The navigation table has
    // where every view stands and which way it faces, and its hotspots the steps between them: the map
    // shows those of the views seen so far, and the ways out of the location they show.
    automap::Seen seen;
    bool mapOpen = false;
    void openMap() { if (optMap && inScene() && !world.specialPlace && !isSpecial(locNumber)) mapOpen = true; }
    using Spot = std::pair<int, int>;
    struct Way { int to; Spot at; int dir; bool closed; };
    struct MapData {
        std::vector<Way> ways;
        std::set<std::pair<Spot, Spot>> steps, ahead;   // between spots stood on; to one not yet
        std::set<Spot> all, been;
        bool placed = false;
    };
    MapData mapData() const {
        const auto& nav = loc->navigation();
        auto spotOf = [&](size_t n) { return Spot(nav[n].x, nav[n].z); };
        MapData m;
        auto& [ways, steps, ahead, all, been, placed] = m;
        for (size_t i = 0; i < nav.size(); i++)
            if (seen.view(locNumber, int(i) + 1)) been.insert(spotOf(i));
        for (size_t i = 0; i < nav.size(); i++)
            for (const auto& h : nav[i].hotspots) {
                int to = 0, view = 0;
                bool closed = false;
                Door d;
                if (h.kind() == Hotspot::kMove) { to = h.moveLocation(); view = h.moveView(); }
                else if (h.kind() == Hotspot::kDoor && world.door(locNumber, h.door(), d)) { to = d.location; view = d.view; closed = d.state != 0; }
                else continue;
                if (to == 0 || to == locNumber) {
                    if (view < 1 || size_t(view) > nav.size() || spotOf(size_t(view - 1)) == spotOf(i)) continue;
                    Spot a = spotOf(i), b = spotOf(size_t(view - 1));
                    all.insert(a);
                    all.insert(b);   // (all of them: so the map keeps its scale as it fills)
                    if (seen.view(locNumber, int(i) + 1)) (been.count(b) ? steps : ahead).insert({a, b});
                } else if (seen.view(locNumber, int(i) + 1) && !isSpecial(to))
                    ways.push_back({to, spotOf(i), (nav[i].facing + (h.cursor == kBack ? 4 : 0)) & 7, closed});
            }
        for (const auto& [l, v, to] : seen.ways)   // and those a script led through
            if (l == locNumber && v >= 1 && size_t(v) <= nav.size() &&
                std::none_of(ways.begin(), ways.end(), [&, to = to](const Way& w) { return w.to == to; }))
                ways.push_back({to, spotOf(size_t(v - 1)), nav[size_t(v - 1)].facing & 7, false});
        const NavNode* me = navNode();
        if (me) all.insert({me->x, me->z});
        for (const auto& w : ways) all.insert(w.at);
        // Some locations (the stair towers, under water) have no positions or facings: only the list there.
        placed = std::any_of(nav.begin(), nav.end(), [&](const NavNode& v) {
            return v.x != nav[0].x || v.z != nav[0].z || v.facing != nav[0].facing; });
        return m;
    }
    void drawMap(Screen& s) const {
        pageStart(s, automap::placeName(locFile));
        const auto [ways, steps, ahead, all, been, placed] = mapData();
        const NavNode* me = navNode();
        if (all.empty()) { pageFoot(s, "There is nothing to draw here."); return; }

        constexpr int kLeft = 20, kRight = 176, kTop = 30, kBottom = 172, kList = 200;
        int x0 = all.begin()->first, x1 = x0, z0 = all.begin()->second, z1 = z0;
        for (const auto& p : all) {
            x0 = std::min(x0, p.first); x1 = std::max(x1, p.first);
            z0 = std::min(z0, p.second); z1 = std::max(z1, p.second);
        }
        const double kWide = 1.2;   // the picture's pixels are taller than wide
        double k = std::min((kRight - kLeft) / kWide / std::max(x1 - x0, 1), double(kBottom - kTop) / std::max(z1 - z0, 1));
        auto at = [&](Spot p) {
            return std::pair<double, double>((kLeft + kRight) / 2.0 + (p.first - (x0 + x1) / 2.0) * k * kWide,
                                             (kTop + kBottom) / 2.0 - (p.second - (z0 + z1) / 2.0) * k);
        };
        auto disc = [&](double x, double y, double rad, uint8_t c) {
            for (int j = int(y - rad - 1); j <= int(y + rad + 1); j++)
                for (int i = int(x - rad * kWide - 1); i <= int(x + rad * kWide + 1); i++)
                    if (i >= 0 && i < kW && j >= 0 && j < kH && std::hypot((i - x) / kWide, j - y) <= rad) s.px[size_t(j * kW + i)] = c;
        };
        auto line = [&](Spot a, Spot b, double rad, uint8_t c) {
            auto [ax, ay] = at(a);
            auto [bx, by] = at(b);
            int n = std::max(1, int(std::hypot(bx - ax, by - ay)));
            for (int i = 0; i <= n; i++) disc(ax + (bx - ax) * i / n, ay + (by - ay) * i / n, rad, c);
        };
        s.pal.put(240, 13, 14, 20);   // steps not taken yet
        s.pal.put(241, 26, 20, 13);   // ground walked
        s.pal.put(242, 45, 37, 25);   // spots stood on
        s.pal.put(243, 63, 52, 20);   // you
        s.pal.put(244, 20, 40, 52);   // ways out
        for (const auto& [a, b] : ahead) line(a, b, 1.5, 240);
        for (const auto& [a, b] : ahead) { auto [x, y] = at(b); disc(x, y, 2.5, 240); }
        for (const auto& [a, b] : steps) line(a, b, 4, 241);
        for (const auto& p : been) if (all.count(p)) { auto [x, y] = at(p); disc(x, y, 4, 241); }   // (not where only films look from)
        for (const auto& p : been) if (all.count(p)) { auto [x, y] = at(p); disc(x, y, 1.5, 242); }

        // The ways out: a letter each place they lead to, where they are and in the list.
        std::vector<int> places;
        for (const auto& w : ways)
            if (std::find(places.begin(), places.end(), w.to) == places.end()) places.push_back(w.to);
        std::set<std::tuple<int, int, int>> drawn;
        for (const auto& w : ways) {
            if (!placed) break;
            int n = int(std::find(places.begin(), places.end(), w.to) - places.begin());
            auto [x, y] = at(w.at);
            double a = w.dir * 3.14159265358979 / 4;
            x = std::clamp(x + std::sin(a) * 13 * kWide, 7.0, 188.0);
            y = std::clamp(y - std::cos(a) * 13, 22.0, 180.0);
            if (!drawn.insert({n, int(x) / 8, int(y) / 8}).second) continue;
            disc(x, y, 5.5, 244);
            const std::string letter(1, char('A' + n % 26));
            font.drawLeft(s, letter, int(std::lround(x - font.widthOf(letter) / 2.0)), int(y) - 4, 63, 63, 63, 255);
        }
        int y = 24;
        for (size_t n = 0; n < places.size() && y < kH - 23; n++) {
            bool closed = true;
            for (const auto& w : ways) if (w.to == places[n] && !w.closed) closed = false;
            std::string name = seen.visited(places[n]) ? automap::placeName(world.kfgName(places[n])) : "Not visited yet";
            if (closed) name += " (closed)";
            font.drawLeft(s, std::string(1, char('A' + n % 26)), kList, y, 32, 52, 63, 247);
            std::string row, word;
            std::istringstream words(name);
            auto put = [&]() { font.drawLeft(s, row, kList + 12, y, 50, 50, 54, 250); y += 10; };
            while (words >> word) {
                std::string longer = row.empty() ? word : row + " " + word;
                if (!row.empty() && font.widthOf(longer) > kW - 4 - (kList + 12)) { put(); row = word; }
                else row = longer;
            }
            put();
            y += 3;
        }
        if (me && !placed) { auto [x, yy] = at({me->x, me->z}); disc(x, yy, 5, 243); }
        else if (me) {   // you: an arrow the way you face
            auto [x, yy] = at({me->x, me->z});
            double a = me->facing * 3.14159265358979 / 4;
            for (int j = -9; j <= 9; j++)
                for (int i = -11; i <= 11; i++) {
                    double u = i / kWide, along = u * std::sin(a) - j * std::cos(a), side = std::abs(u * std::cos(a) + j * std::sin(a));
                    int px = int(std::lround(x)) + i, py = int(std::lround(yy)) + j;
                    if (px < 0 || px >= kW || py < 0 || py >= kH) continue;
                    bool in = along <= 8 && along >= -5 && side <= (8 - along) * .5 && along >= -5 + (5 - side) * .5;
                    if (in) s.px[size_t(py * kW + px)] = 243;
                }
        }
        pageFoot(s, optTouch ? "Tap: back." : "Any key or click: back.");
    }
    // The mini-map: the same around you, north up, over the scene's bottom right corner; on a wide screen
    // beside the picture where there is room, and with the wide view in the screen's corner. Drawn in colour, over
    // the finished frame W wide with the picture at e.
    static constexpr int kMiniW = 48, kMiniH = 40;
    // The panel as drawn: each pixel keeps `keep` of what is under it and adds a colour. Drawn again when
    // you move or turn, and now and then (a script may have opened a way).
    struct MiniPixel { double keep = 1, r = 0, g = 0, b = 0; };
    mutable std::vector<MiniPixel> mini;
    mutable bool miniShown = false;
    mutable std::tuple<int, size_t, double> miniKey;
    mutable int miniAge = 0;
    void miniMap(uint32_t* px, int W, int e) const override {
        if (optMap != 2 || !inScene() || showInventory || world.specialPlace || isSpecial(locNumber)) return;
        const NavNode* me = navNode();
        if (!me) return;
        double facing = me->facing * 45.0;
        if (bigTurn.on) {   // smooth turning: the arrow turns along
            double a = std::min(1.0, bigTurn.t / Turner::kSeconds);
            a = a * a * (3 - 2 * a);
            facing -= bigTurn.dir * bigTurn.step * (1 - a);
        }
        const std::tuple<int, size_t, double> key(locGen, node, facing);
        if (mini.empty() || key != miniKey || ++miniAge > 30) {
            miniKey = key;
            miniAge = 0;
            const MapData m = mapData();
            miniShown = m.placed;
            if (miniShown) drawMini(m, *me, facing);
        }
        if (!miniShown) return;
        const int x0 = e >= kMiniW + 4 && optSides != 3 ? e + kW + (e - kMiniW) / 2 : (optSides == 3 ? W : e + kW) - kMiniW - 4;
        const int y0 = kH - kMiniH - 4;
        for (int j = 0; j < kMiniH; j++)
            for (int i = 0; i < kMiniW; i++) {
                if (x0 + i < 0 || x0 + i >= W) continue;
                uint32_t& p = px[size_t((y0 + j) * W + x0 + i)];
                const MiniPixel& q = mini[size_t(j * kMiniW + i)];
                auto on = [&](int shift, double add) { return uint32_t(std::lround((p >> shift & 255) * q.keep + add)) << shift; };
                p = 0xFF000000u | on(16, q.r) | on(8, q.g) | on(0, q.b);
            }
    }
    void drawMini(const MapData& m, const NavNode& you, double facing) const {
        const NavNode* me = &you;
        const double kWide = 1.2, cx = kMiniW / 2.0, cy = kMiniH / 2.0;
        // The scale: the location's usual step is 9 pixels.
        std::vector<double> lengths;
        for (const auto* set : {&m.steps, &m.ahead})
            for (const auto& [a, b] : *set) lengths.push_back(std::hypot(a.first - b.first, a.second - b.second));
        double k = 1;
        if (!lengths.empty()) {
            std::nth_element(lengths.begin(), lengths.begin() + long(lengths.size() / 2), lengths.end());
            k = 9 / std::max(lengths[lengths.size() / 2], 1.0);
        }
        // In pixels as high as the picture's, from you.
        struct Shape { double ax, ay, bx, by; };
        auto at = [&](Spot p) { return std::pair<double, double>((p.first - me->x) * k, (me->z - p.second) * k); };
        std::vector<Shape> ahead, walked, spots, outs;
        auto add = [&](std::vector<Shape>& to, std::pair<double, double> a, std::pair<double, double> b) {
            const double r = 32;   // (further away than the panel shows)
            if (std::max(a.first, b.first) > -r && std::min(a.first, b.first) < r && std::max(a.second, b.second) > -r && std::min(a.second, b.second) < r)
                to.push_back({a.first, a.second, b.first, b.second});
        };
        for (const auto& [a, b] : m.ahead) add(ahead, at(a), at(b));
        for (const auto& [a, b] : m.steps) add(walked, at(a), at(b));
        for (const auto& p : m.been) if (m.all.count(p)) add(spots, at(p), at(p));
        for (const auto& w : m.ways) {
            double a = w.dir * 3.14159265358979 / 4;
            auto [x, y] = at(w.at);
            add(outs, {x + std::sin(a) * 7, y - std::cos(a) * 7}, {x + std::sin(a) * 7, y - std::cos(a) * 7});
        }
        auto cover = [](const std::vector<Shape>& of, double x, double y, double rad) {   // 0..1, soft at the edge
            double best = 1e9;
            for (const auto& l : of) {
                double dx = l.bx - l.ax, dy = l.by - l.ay, n = dx * dx + dy * dy;
                double t = n > 0 ? std::clamp(((x - l.ax) * dx + (y - l.ay) * dy) / n, 0.0, 1.0) : 0;
                best = std::min(best, std::hypot(x - l.ax - dx * t, y - l.ay - dy * t));
            }
            return std::clamp(rad + .5 - best, 0.0, 1.0);
        };
        const double sn = std::sin(facing * 3.14159265358979 / 180), cs = std::cos(facing * 3.14159265358979 / 180);
        mini.assign(size_t(kMiniW * kMiniH), {});
        for (int j = 0; j < kMiniH; j++)
            for (int i = 0; i < kMiniW; i++) {
                MiniPixel& p = mini[size_t(j * kMiniW + i)];
                auto mix = [&](double a, double r, double g, double b) {
                    p = {p.keep * (1 - a), p.r + (r - p.r) * a, p.g + (g - p.g) * a, p.b + (b - p.b) * a};
                };
                const bool edge = i == 0 || j == 0 || i == kMiniW - 1 || j == kMiniH - 1;
                if (edge) mix(.8, 120, 96, 48);
                else {
                    const double x = (i + .5 - cx) / kWide, y = j + .5 - cy;
                    mix(.62, 8, 8, 14);
                    mix(cover(ahead, x, y, .7), 90, 90, 112);
                    mix(cover(walked, x, y, 1.9), 124, 94, 58);
                    mix(cover(spots, x, y, 1.9), 124, 94, 58);
                    mix(cover(spots, x, y, .8), 196, 160, 106);
                    mix(cover(outs, x, y, 2), 80, 180, 230);
                    const double along = x * sn - y * cs, side = std::abs(x * cs + y * sn);
                    mix(std::clamp(std::min((7.5 - along) * .36 - side, along + 4.5 - (4.2 - side) * .7) + .5, 0.0, 1.0), 255, 214, 60);
                }
            }
    }
    bool fades() const override { return optFade; }
    std::vector<uint8_t> overlayMask;   // wide view: the frame's pixels that aren't the view itself
    Bytes bareShot;                     // the view itself, as last drawn
    // Scaling "AI upscaled": the views' large pictures, in the file tools/upscale.py made (or the
    // folder, as its first version did). Looked for again in each location: it may still be growing.
    int bigLooked = -1;
    bigview::Pack bigPack, bigPack2;
    std::string bigFolderPath;
    bool bigThere(bool again = false) {
        if (again || bigLooked != locGen) {
            bigLooked = locGen;
            bigPack.read(res.findBeside(bigview::kPack, false, {saveDir, "."}));
            bigPack2.read(res.findBeside(bigview::kPack2, false, {saveDir, "."}));
            bigFolderPath = res.findBeside(bigview::kFolder, true, {saveDir, "."});
        }
        return !bigPack.pictures.empty() || !bigPack2.pictures.empty() || !bigFolderPath.empty();
    }
    using BigPicture = std::shared_future<std::shared_ptr<const bigview::Picture>>;
    std::map<size_t, BigPicture> bigPictures;   // of this location, each read on a thread of its own
    int bigGen = -1;
    // The view's own picture and the large one. Only asked for, not waited for: null.
    std::shared_ptr<const bigview::Picture> bigPicture(size_t n, bool wait = true) {
        if (bigGen != locGen) { bigPictures.clear(); bigGen = locGen; }
        auto it = bigPictures.find(n);
        if (it == bigPictures.end()) {
            View view = loc->view(n);
            Screen v;
            v.pal = Palette();
            v.pal.merge(view.palette);
            v.px = view.composite();
            auto p = std::make_shared<bigview::Picture>();
            p->small.resize(size_t(kW * kH));
            if (v.px.size() == size_t(kW * kH)) v.toArgb(p->small.data());
            // (a picture that decodes short shows part of the view before it: as the game has it)
            bigview::Place place;
            if (view.decoded == size_t(kW * kH) && bigThere()) {
                place = bigPack2.find(locFile, n);
                if (place.file.empty()) place = bigPack.find(locFile, n);
                if (place.file.empty() && !bigFolderPath.empty()) place = bigview::inFolder(bigFolderPath, locFile, n);
            }
            it = bigPictures.emplace(n, std::async(std::launch::async, [p, place]() -> std::shared_ptr<const bigview::Picture> {
                if (!place.file.empty()) p->big = bigview::load(place, p->small);
                return p;
            }).share()).first;
        }
        return wait ? it->second.get() : nullptr;
    }
    bool bareView = false;   // the frame last drawn has the view in its place
    struct { bool on = false; double t = 0, F = 222, step = 45; int dir = 0; } bigTurn;   // the turn as last drawn
    bigview::Layer bigNow;
    std::string bigKey;   // what bigNow was made from
    const bigview::Layer* bigLayer(int e) override {
        if (optScaling != 3 || !bareView || !loc || node >= loc->nodeCount() || !bigThere()) return nullptr;
        const bool turning = bigTurn.on && turnFrom < loc->nodeCount();
        const bool sides = e > 0 && optSides == 3 && !seamPics.empty();
        const bool seams = sides && !locationFocal().edgeToEdge && overlayMask.size() == size_t(kW * kH);
        std::vector<widescreen::Pic> pics;
        if (sides) pics = seamPics;
        std::string key = std::to_string(locGen) + " " + std::to_string(node) + " " + std::to_string(e) + " " + std::to_string(seams);
        for (auto& p : pics) key += " " + std::to_string(p.id) + "," + std::to_string(p.ang) + "," + std::to_string(p.dy);
        if (!turning && key == bigKey) return &bigNow;
        // all asked for before any is waited for, and the next ones a turn may want ahead of time
        if (bigGen == locGen && bigPictures.size() > 16) bigPictures.clear();
        bigPicture(node, false);
        if (turning) bigPicture(turnFrom, false);
        for (auto& p : pics) if (p.id >= 0) bigPicture(size_t(p.id), false);
        for (int d : {-1, 1})
            if (int n = turnNeighbour(node, d); n >= 0 && size_t(n) < loc->nodeCount()) bigPicture(size_t(n), false);
        std::vector<std::shared_ptr<const bigview::Picture>> held;   // while their pixels are in use
        auto to = bigPicture(node), from = turning ? bigPicture(turnFrom) : nullptr;
        bigKey.clear();
        if (to->big.empty() || (from && from->big.empty())) return nullptr;
        std::vector<widescreen::Pic> small = pics;
        for (size_t i = 0; i < pics.size(); i++) {
            auto p = pics[i].id >= 0 ? bigPicture(size_t(pics[i].id)) : nullptr;
            pics[i].px = p && !p->big.empty() ? p->big.data() : nullptr;
            if (p) small[i].px = p->small.data();
            held.push_back(p);
        }
        // The frame as it would be with nothing over the views, made in the same way.
        const double F = locationFocal().F, yaw = sides ? seamYaw : 0;
        const int W = kW + 2 * e;
        bigNow.ref.assign(size_t(W * kH), 0);
        std::vector<uint32_t> middle = to->small;
        bigview::Middle m;
        m.to = to->big.data();
        if (turning) {
            Turner t;
            t.start(from->small, bigTurn.dir, bigTurn.step);
            t.F = bigTurn.F;
            t.t = bigTurn.t;
            t.to = to->small;
            std::vector<uint32_t> scene = middle;
            t.frame(middle.data(), scene.data(), 0);
            m.from = from->big.data();
            m.F = bigTurn.F;
            m.dir = bigTurn.dir;
            m.step = bigTurn.step;
            m.a = std::min(1.0, bigTurn.t / Turner::kSeconds);
            m.a = m.a * m.a * (3 - 2 * m.a);
        }
        if (sides) widescreen::fromPictures(bigNow.ref.data(), e, yaw, small, F);
        if (seams) widescreen::blendSeams(middle.data(), small, F, 16, overlayMask.data(), yaw);
        for (int y = 0; y < kH; y++) std::memcpy(&bigNow.ref[size_t(y * W + e)], &middle[size_t(y * kW)], kW * 4);
        bigview::compose(bigNow, e, m, pics, F, yaw, seams);
        bigNow.stamp++;
        if (!turning) bigKey = key;
        return &bigNow;
    }
    void postProcess(uint32_t* px, double dt) override {
        overlayMask.clear();
        bigTurn.on = false;
        bool turning = turner.active();
        if (turning && (anim || talk || menuPage || ownPage() || showInventory || zooming() || plainShot.size() != size_t(kW * kH))) {
            turner.stop();
            turning = false;
        }
        if (!turning && optSides != 3) return;
        if (plainShot.size() != size_t(kW * kH)) return;
        Screen plain;
        plain.px = plainShot;
        plain.pal = plainPal;
        std::vector<uint32_t> scene(size_t(kW * kH));
        plain.toArgb(scene.data());
        if (optSides == 3 && bareShot.size() == size_t(kW * kH)) {
            // all that isn't the view itself: characters, bodies, objects, weapon, interface
            Screen bare;
            bare.px = bareShot;
            bare.pal = plainPal;
            std::vector<uint32_t> view(size_t(kW * kH));
            bare.toArgb(view.data());
            overlayMask.resize(size_t(kW * kH));
            for (size_t i = 0; i < overlayMask.size(); i++) overlayMask[i] = px[i] != view[i];
        }
        if (turning) {
            bigTurn = {true, turner.t, turner.F, turner.step, turner.dir};
            if (bareActorShot.size() == size_t(kW * kH)) {   // the character drawn once, over the turn
                Screen b;
                b.px = bareActorShot;
                b.pal = plainPal;
                std::vector<uint32_t> bare(size_t(kW * kH));
                b.toArgb(bare.data());
                std::vector<uint8_t> am(size_t(kW * kH));
                for (size_t i = 0; i < am.size(); i++) am[i] = bareActorShot[i] != plainShot[i];
                turner.extPx.clear();
                turner.extFront.clear();
                if (turner.useOld < 0) {   // which view has the character nearer its middle
                    auto off = [&](const ScreenBox& b) { return std::abs(std::atan((b.x + b.w / 2.0 - 159.5) / turner.F)); };
                    bool o = !turner.oldExt.empty(), n = actorWide.visible;
                    turner.useOld = o && (!n || off(turner.oldBox) <= off(actorWide.box)) ? 1 : 0;
                }
                if (actor && trig) {
                    if (turner.useOld == 1) turner.extFront = frontMask(int(node));
                    else if (actorWide.visible) {
                        turner.extBox = actorWide.box;
                        turner.extPx = argbOf(actorWide, actorPal);
                        turner.extFront = frontMask(int(turnFrom));
                    }
                }
                turner.frame(px, scene.data(), dt, bare.data(), am.data());
                if (overlayMask.size() == turner.actorOut.size())   // the edge blend leaves it alone where it is now
                    for (size_t i = 0; i < overlayMask.size(); i++) overlayMask[i] |= turner.actorOut[i];
            } else
                turner.frame(px, scene.data(), dt);
        }
    }
    // Wide view: the picture's edges blended into the pictures the sides were made from (also
    // while turning, at the turn's angle).
    std::vector<widescreen::Pic> seamPics;   // as wideSides() last used them, this frame
    double seamYaw = 0;
    void wideSeams(uint32_t* px) override {
        if (optSides != 3 || seamPics.empty() || overlayMask.size() != size_t(kW * kH) || locationFocal().edgeToEdge)
            return;   // pictures that only meet edge to edge have nothing to blend
        widescreen::blendSeams(px, seamPics, locationFocal().F, 16, overlayMask.data(), seamYaw);
    }
    int scaling() const override { return optScaling; }
    int sides() const override { return optSides; }
    bool sidesKept() const override { return optSides != 0 || optMap == 2; }
    std::vector<uint32_t> wallPic;
    bool wallTried = false;
    const uint32_t* sideWall() override {
        if (!wallTried) {
            wallTried = true;
            try {
                if (auto d = res.tryLoad("ENTR.KFG")) {
                    Location l(std::move(*d));
                    View v = l.view(0);
                    Screen sc;
                    sc.pal = Palette();
                    sc.pal.merge(v.palette);
                    sc.px = v.composite();
                    if (sc.px.size() == size_t(kW * kH)) { wallPic.resize(size_t(kW * kH)); sc.toArgb(wallPic.data()); }
                }
            } catch (std::exception&) { wallPic.clear(); }
        }
        return wallPic.empty() ? nullptr : wallPic.data();
    }
    bool pointerShown(int& x, int& y) const override {
        if (optTouch && fingerInput && !(handShown() && !ownPage())) return false;
        if (sidePtrOn) return false;   // drawn on its own, over the sides
        x = mx; y = my;
        return true;
    }
    // Wide view: the pictures of the views a turn left or right leads to from node n (same
    // place, no animation), as smooth turning would show them.
    std::map<size_t, std::vector<uint32_t>> widePics;
    std::map<size_t, std::string> widePicKeys;   // placedKey() each was drawn with
    int locGen = 0, wideGen = -1;   // which location the wide view's pictures are from
    size_t turnFrom = 0;   // the node a smooth turn started from
    int turnNeighbour(size_t n, int dir) const {
        const auto& nav = loc->navigation();
        if (n >= nav.size()) return -1;
        for (auto& h : nav[n].hotspots)
            if (h.cursor == (dir > 0 ? kTurnRight : kTurnLeft) && h.kind() == Hotspot::kMove && !h.moveAnimation() &&
                (!h.moveLocation() || h.moveLocation() == locNumber) && h.moveView() >= 1 && size_t(h.moveView()) <= nav.size())
                return h.moveView() - 1;
        return -1;
    }
    const uint32_t* widePic(int n) {
        if (n < 0 || !loc || size_t(n) >= loc->nodeCount()) return nullptr;
        if (wideGen != locGen) { widePics.clear(); widePicKeys.clear(); wideFits.clear(); wideGen = locGen; }
        std::string key = placedKey(size_t(n));
        auto it = widePics.find(size_t(n));
        if (it != widePics.end() && widePicKeys[size_t(n)] == key) return it->second.data();
        Screen v;
        View view = loc->view(size_t(n));
        v.pal = Palette();
        v.pal.merge(view.palette);
        v.px = view.composite();
        if (v.px.size() != size_t(kW * kH)) return nullptr;
        // its objects and obstacles too: carried on past the edge, the current view's would
        // otherwise stop there (the game draws them over the view, 0x1b5dc)
        if (!key.empty() && key.find_first_not_of('-') != std::string::npos)
            drawPlaced(v.px, loc->navigation()[size_t(n)], loc->objectSprites(size_t(n)), loc->obstacleSprites(size_t(n)));
        widePicKeys[size_t(n)] = key;
        auto& out = widePics[size_t(n)];
        out.resize(size_t(kW * kH));
        v.toArgb(out.data());
        return out.data();
    }
    // The location's focal length, worked out from its views. That takes the best part of a
    // second, so it runs on a thread of its own from when the location loads: the game doesn't
    // stand still (a tap held up that long counted as a hold). Until it is known the sides stay
    // as without the wide view and a turn takes the usual 222; each location's is kept.
    struct FocalJob {
        std::atomic<bool> done{false};
        widescreen::Focal result;
    };
    std::shared_ptr<FocalJob> focalJob;
    std::string focalJobFile;
    std::map<std::string, widescreen::Focal> focalKnown;
    int focalGen = -1;
    widescreen::Focal focal;
    widescreen::Focal focalDefault;
    void startFocal() {
        if (!loc || focalKnown.count(locFile) || (focalJob && focalJobFile == locFile)) return;
        const auto& nav = loc->navigation();
        std::vector<std::pair<size_t, size_t>> ids;
        size_t stepN = std::max<size_t>(1, nav.size() / 8);
        for (size_t n = 0; n < nav.size() && ids.size() < 8; n += stepN) {
            int t = turnNeighbour(n, 1);
            if (t >= 0) ids.push_back({n, size_t(t)});
        }
        auto job = std::make_shared<FocalJob>();
        auto where = std::make_shared<Location>(*loc);
        focalJob = job;
        focalJobFile = locFile;
        std::thread([job, where, ids]() {
            try {
                std::map<size_t, std::vector<uint32_t>> pics;
                auto pic = [&](size_t n) -> const uint32_t* {
                    auto it = pics.find(n);
                    if (it != pics.end()) return it->second.empty() ? nullptr : it->second.data();
                    auto& out = pics[n];
                    if (n >= where->nodeCount()) return nullptr;
                    View view = where->view(n);
                    Screen v;
                    v.pal.merge(view.palette);
                    v.px = view.composite();
                    if (v.px.size() != size_t(kW * kH)) return nullptr;
                    out.resize(size_t(kW * kH));
                    v.toArgb(out.data());
                    return out.data();
                };
                for (auto& [a, b] : ids) { pic(a); pic(b); }   // all decoded before pointers are taken
                std::vector<std::pair<const uint32_t*, const uint32_t*>> pairs;
                for (auto& [a, b] : ids) {
                    const uint32_t *pa = pic(a), *pb = pic(b);
                    if (pa && pb) pairs.push_back({pa, pb});
                }
                job->result = widescreen::estimateFocal(pairs);
            } catch (std::exception&) {}
            job->done = true;
        }).detach();
    }
    bool focalReady() {
        if (focalGen == locGen) return true;
        if (!loc) return false;
        if (auto it = focalKnown.find(locFile); it != focalKnown.end()) {
            focal = it->second;
            focalGen = locGen;
            return true;
        }
        startFocal();
        if (!focalJob || focalJobFile != locFile) return false;
        if (gWaitForFocal) while (!focalJob->done) std::this_thread::yield();   // shots: as it will be
        if (!focalJob->done) return false;
        focal = focalKnown[locFile] = focalJob->result;
        focalJob.reset();
        focalGen = locGen;
        return true;
    }
    const widescreen::Focal& locationFocal() { return focalReady() ? focal : focalDefault; }
    // How view b, a turn `dir` from view a, lines up with it (cached); err 255 if it can't be told.
    std::map<std::pair<int, int>, widescreen::Fit> wideFits;
    widescreen::Fit wideFit(int a, int b, int dir) {
        auto key = std::make_pair(a, b);
        auto it = wideFits.find(key);
        if (it != wideFits.end()) return it->second;
        widescreen::Fit f;
        f.err = 255;
        const uint32_t *pa = widePic(a), *pb = widePic(b);
        if (pa && pb) {
            const auto& fo = locationFocal();
            if (fo.edgeToEdge) {
                f = dir > 0 ? widescreen::edgeFit(pa, pb) : widescreen::edgeFit(pb, pa);
                if (dir < 0) f.dy = -f.dy;
            } else f = widescreen::align(pa, pb, 45.0 * dir, fo.F);
        }
        return wideFits[key] = f;
    }
    // Sides the wide view leaves blurred: there the neighbouring view doesn't carry the scene on
    // well enough (in TOUR a door beside you comes out wrong). {location, view (1-based), left, right}
    struct WideSkip { const char* loc; int view; bool left, right; };
    bool wideSkipped(int n, int dir) const {
        static const WideSkip kSkip[] = {
            {"TOUR.KFG", 27, false, true},
            {"TOUR.KFG", 29, true, true},
            {"TOUR.KFG", 32, true, false},
        };
        for (const WideSkip& k : kSkip)
            if (n + 1 == k.view && (dir < 0 ? k.left : k.right) && SDL_strcasecmp(locFile.c_str(), k.loc) == 0) return true;
        return false;
    }
    bool wideSides(uint32_t* wide, int e) override {
        seamPics.clear();
        if (optSides != 3 || !loc || anim || talk || menuPage || ownPage() || showInventory || zooming() ||
            world.specialPlace || playerDead)
            return false;
        if (widePics.size() > 32) { widePics.clear(); wideFits.clear(); }   // only between frames
        if (!focalReady()) return false;
        const auto& fo = locationFocal();
        // A picture that matches worse than this is left out (its side stays blurred): the turn
        // leads somewhere the view doesn't carry on.
        const double kMaxErr = fo.edgeToEdge ? 16 : 22;
        std::vector<widescreen::Pic> pics;
        // n, seen from base (at angle ang0, shift dy0) by a turn dir
        auto add = [&](int base, int n, int dir, double ang0, double dy0) -> bool {
            if (n < 0 || wideSkipped(base, dir)) return false;
            widescreen::Fit f = wideFit(base, n, dir);
            if (f.err > kMaxErr) return false;
            if (const uint32_t* p = widePic(n)) { pics.push_back({p, ang0 + 45.0 * dir + f.yaw, dy0 + f.dy, n}); return true; }
            return false;
        };
        bool turning = turner.active() && turner.from.size() == size_t(kW * kH) && turnFrom < loc->nodeCount();
        for (int n : {int(node), turnNeighbour(node, -1), turnNeighbour(node, 1)}) widePic(n);   // decoded before pointers are taken
        if (turning)
            for (int n : {int(turnFrom), turnNeighbour(turnFrom, -1), turnNeighbour(turnFrom, 1)}) widePic(n);
        double yaw = 0;
        actorAng = actorDy = 0;
        if (turning) {
            yaw = turner.yawDeg;
            int dir = turner.dir;
            pics.push_back({turner.from.data(), 0, 0, int(turnFrom)});
            add(int(turnFrom), turnNeighbour(turnFrom, -1), -1, 0, 0);
            add(int(turnFrom), turnNeighbour(turnFrom, 1), 1, 0, 0);
            widescreen::Fit tf = wideFit(int(turnFrom), int(node), dir);
            double toAng = turner.step * dir + (tf.err <= kMaxErr && turner.step == 45 ? tf.yaw : 0);
            double toDy = tf.err <= kMaxErr ? tf.dy : 0;
            if (const uint32_t* p = widePic(int(node))) pics.push_back({p, toAng, toDy, int(node)});
            actorAng = turner.step * dir;   // as smooth turning turns it in the picture
            actorDy = 0;
            add(int(node), turnNeighbour(node, -1), -1, toAng, toDy);
            add(int(node), turnNeighbour(node, 1), 1, toAng, toDy);
        } else {
            add(int(node), turnNeighbour(node, -1), -1, 0, 0);
            add(int(node), turnNeighbour(node, 1), 1, 0, 0);
        }
        if (pics.empty()) return false;
        widescreen::fromPictures(wide, e, yaw, pics, fo.F);
        seamPics = pics;
        seamYaw = yaw;
        return true;
    }
    std::string sceneKey() const override {
        // Menus, the satchel and the port menu are not scenes: no fade into or out of them.
        if (ownPage() || menuPage || showInventory) return "";
        if (talk) return "talk";
        if (anim) return "anim " + std::to_string(reinterpret_cast<uintptr_t>(anim.get()));
        // With smooth turning a turn on the spot is not a new scene: the turn shows it.
        if (optTurn)
            if (auto nn = navNode()) return locFile + " " + std::to_string(nn->x) + "," + std::to_string(nn->z);
        return locFile + " " + std::to_string(node);
    }
    std::string saveDir = ".";
    std::string slotFile(int i) const { return saveDir + "/DRAGON.S" + std::to_string(i + 1); }
    bool slotUsed(int i) const { std::ifstream f(slotFile(i), std::ios::binary); return bool(f); }   // 0x119ea
    std::vector<MenuButton> menuButtons() const {
        std::vector<MenuButton> b;
        auto add = [&](int frame, MenuAction a, int slot = 0) { b.push_back(MenuButton{frame, a, slot}); };
        switch (menuPage) {
        case 1: add(1, mIntro); add(5, mStart); add(9, mLoadPage); add(13, mOptions); add(17, mQuit); break;
        case 2: case 3:   // slots: "Saved Game n" if DRAGON.Sn exists, else "Empty" (0x118d4, 0x1198d)
            for (int i = 0; i < 4; i++) add(slotUsed(i) ? 41 + 4 * i : 21 + 4 * i, menuPage == 2 ? mLoadSlot : mSaveSlot, i);
            add(37, mBack);
            break;
        case 4: add(57, mContinue); add(61, mLoadPage); add(65, mSavePage); add(69, mOptions); add(73, mRestart); add(17, mQuit); break;
        case 5:   // on frames 77.., off frames 93.. (0x117f3..0x11862)
            add(optSound ? 77 : 93, mSound); add(optMusic ? 81 : 97, mMusic); add(optSpeech ? 85 : 101, mSpeech);
            add(optSubtitles ? 89 : 105, mSubtitles); add(37, mBack);
            break;
        }
        return b;
    }
    Image menuFrame(int index) const {   // 0-based
        if (!menuHnm || index < 0 || size_t(index) >= menuHnm->frameCount()) return Image();
        try { return menuHnm->frame(size_t(index)); } catch (std::exception&) { return Image(); }
    }
    int menuButtonAt(int x, int y) const {
        auto b = menuButtons();
        for (size_t i = 0; i < b.size(); i++) {
            Image f = menuFrame(b[i].frame);
            if (f.w && x >= f.x && x < f.x + f.w && y >= f.y && y < f.y + f.h) return int(i);
        }
        return -1;
    }
    void openMenu(int page) {
        if (!menuHnm)
            if (auto d = res.tryLoad("MENU0001.HNM")) {
                try { menuHnm = std::make_unique<Hnm>(std::move(*d)); } catch (std::exception&) {}
            }
        if (!menuHnm) { say("MENU0001.HNM not available"); return; }
        if (page != menuPage) menuPrev = menuPage;
        menuPage = page;
        menuHover = -1;
        showInventory = searching = false;
    }
    // A new game started somewhere else (--goto, for testing and for saves to use in the
    // original): no intro film, straight to `location` view `view` (1-based).
    void startNewGameAt(int location, int view) {
        resetNewGame();
        std::string kfg = world.kfgName(location);
        if (kfg.empty() || !res.tryLoad(kfg)) { say("can't go to location " + std::to_string(location) + ": " + (kfg.empty() ? "unknown" : kfg + " not available")); return; }
        menuPage = 0;
        films.clear();
        filmGroup = 0;
        travel(location, std::max(view, 1), std::vector<int>{});
        say("new game at " + kfg + " view " + std::to_string(std::max(view, 1)));
    }
    void startNewGame() {
        resetNewGame();
        int l = world.startLocation ? world.startLocation : 54, v = world.startView ? world.startView : 1;
        std::string kfg = world.kfgName(l);
        if (kfg.empty() || !res.tryLoad(kfg)) { say("can't start: " + (kfg.empty() ? "location " + std::to_string(l) : kfg) + " not available"); return; }
        menuPage = 0;
        say("new game");
        travel(l, v, std::vector<int>{0x6f});   // INTROTES.HNM: the door and the firewood, then the farm
    }
    void resetNewGame() {
        world = World::load(res);
        base = SaveGame::newGame(res);
        seen.clear();
        autoLoc = 0;
        autoPending = false;
        actor.reset();
        swing = Swing();
        splash = Splash();
        cast = SpellCast();
        playerDead = false;
        locNumber = 0;
    }
    void menuClick(int x, int y) {
        int i = menuButtonAt(x, y);
        if (i < 0) return;
        MenuButton b = menuButtons()[size_t(i)];
        switch (b.action) {
        case mIntro: playIntro(); break;
        case mStart: case mRestart: startNewGame(); break;
        case mLoadPage: openMenu(2); break;
        case mSavePage: openMenu(3); break;
        case mOptions: openMenu(5); break;
        case mQuit: quitRequested = true; break;
        case mContinue: menuPage = 0; break;
        case mBack: menuPage = menuPrev; menuPrev = 0; break;   // Exit: to the page that opened this one
        case mLoadSlot:
            if (!slotUsed(b.slot)) { say("slot " + std::to_string(b.slot + 1) + " is empty"); break; }
            if (loadGameFrom(slotFile(b.slot))) menuPage = 0;
            break;
        case mSaveSlot:
            if (saveGameTo(slotFile(b.slot))) menuPage = menuPrev;   // 0x118ad: back to the page before
            break;
        case mSound: optSound = !optSound; restartAmbience(); break;
        case mMusic: optMusic = !optMusic; restartAmbience(); break;
        case mSpeech: optSpeech = !optSpeech; break;
        case mSubtitles: optSubtitles = !optSubtitles; break;
        }
    }
    bool introPlaying = false;
    // The intro (A4\\INTRO.HNM with SD\\INTROE.VOC), then the main menu; a key or click skips it.
    // ---- Films (the game's own sequences, played before the menu or the game):
    // {A4\\ video, sound played with it, frame delay in 200 Hz ticks, group}. A click or key
    // skips the rest of the film's group (0x11acd: each logo alone; 0x11b2e: the whole intro).
    struct Film { std::string video; std::vector<std::string> sounds; int ticks; int group; };
    std::vector<Film> films;
    std::vector<int> filmSounds;   // sounds started by the current group
    bool quitAfterFilms = false;   // the end of the game
    void stopFilmSounds() {
        if (mixer) for (int id : filmSounds) mixer->stop(id);
        filmSounds.clear();
    }
    int filmGroup = 0;
    void playFilms(std::vector<Film> list, int menuAfter) {
        menuAfterAnim = menuAfter;
        pending = {0, int(node) + 1};
        animQueue.clear();
        films = std::move(list);
        nextFilm();
    }
    void nextFilm() {
        while (!films.empty()) {
            Film f = films.front();
            films.erase(films.begin());
            auto d = res.tryLoad("A4\\" + f.video);
            if (!d || !Hnm4::detect(*d)) { say("A4\\" + f.video + " not available"); continue; }
            anim = std::make_unique<PlayHnm4>(std::move(*d), "A4\\" + f.video, res, optSound ? mixer : nullptr);
            anim->loop = false;
            anim->stopAtEnd = false;
            anim->defaultTicks = f.ticks;
            if (f.group != filmGroup) stopFilmSounds();   // a group's sounds end with it
            filmGroup = f.group;
            if (mixer && optSound)
                for (auto& sn : f.sounds)
                    if (auto v = res.tryLoad("SD\\" + sn)) {
                        try { filmSounds.push_back(mixer->play(std::make_shared<const Pcm>(decodeVoc(*v)), 127)); } catch (std::exception&) {}
                    }
            introPlaying = true;
            return;
        }
        filmGroup = 0;
        stopFilmSounds();  // the intro's music stops with the intro, not at the menu
        if (quitAfterFilms) {
            quitAfterFilms = false;
            if (!optRestart) { quitRequested = true; return; }
            resetNewGame();   // enhanced: from the logos again, as when the game is first opened
            playBoot();
            return;
        }
        nextAnimation();   // arrives and opens the menu asked for
    }
    // As the game starts (0x11acd, then 0x11b2e): the Cryo and Mindscape logos, then the intro:
    // the title sequence in the game's language with its narration (SD\\INTROE.VOC), music
    // (SD\\DRAG01.VOC, 0x21fa6) starting with it and going on over the castle (INTRO.HNM).
    static std::vector<Film> introFilms() {
        return {{"INTENG.HNM", {"INTROE.VOC", "DRAG01.VOC"}, 8, 3}, {"INTRO.HNM", {}, 8, 3}};
    }
    void playBoot() {
        std::vector<Film> f = {{"CRYO.HNM", {}, 6, 1}, {"MIND.HNM", {}, 6, 2}};
        for (auto& x : introFilms()) f.push_back(x);
        playFilms(f, 1);
    }
    void playIntro() { playFilms(introFilms(), 1); }

    // ---- Ambience (AMBI.BIN, ambience.h): each location's music and background sounds,
    // started on entering it (0x20459) and run while sound is on (0x231a7). Music (.MUS)
    // plays only with Music on, the other sounds only with Sound on (0x20521).
    std::vector<AmbienceLocation> ambience;
    bool ambienceLoaded = false;
    AmbiencePlayer ambiencePlayer;
    std::map<std::string, std::shared_ptr<const Pcm>> soundCache;
    int ambienceTicks = 0, ambienceLocation = -1;
    AmbienceHost ambienceHost() {
        AmbienceHost h;
        h.random = [this](int n) { return rng.next(n); };
        h.playing = [this](int id) { return mixer && mixer->playing(id); };
        h.stop = [this](int id) { if (mixer) mixer->stop(id); };
        h.play = [this](int snd, int vol) {
            const AmbienceLocation* L = ambiencePlayer.current();
            if (!mixer || !L || snd < 1 || snd > 48) return 0;
            const std::string& name = L->names[size_t(snd - 1)];
            bool music = name.size() > 4 && name.compare(name.size() - 4, 4, ".MUS") == 0;
            if (name.empty() || (music ? !optMusic : !optSound)) return 0;
            auto it = soundCache.find(name);
            if (it == soundCache.end()) {
                std::shared_ptr<const Pcm> pcm;
                if (auto d = res.tryLoad("SD\\" + name)) {
                    try { pcm = std::make_shared<const Pcm>(decodeVoc(*d)); } catch (std::exception&) {}
                }
                it = soundCache.emplace(name, pcm).first;
            }
            int id = it->second ? mixer->play(it->second, vol) : 0;
            if (id && std::getenv("DLVIEW_SOUNDLOG")) std::fprintf(stderr, "ambience: %s volume %d\n", name.c_str(), vol);
            return id;
        };
        return h;
    }
    // After the Sound or Music option changes: stop what plays and start the channels again.
    void restartAmbience() {
        if (const AmbienceLocation* L = ambiencePlayer.current()) {
            AmbienceLocation copy = *L;
            AmbienceHost h = ambienceHost();
            ambiencePlayer.enter(copy, h);
        }
    }
    void enterAmbience() {
        if (!ambienceLoaded) {
            ambienceLoaded = true;
            if (auto d = res.tryLoad("AMBI.BIN")) {
                try { ambience = parseAmbience(*d); } catch (std::exception& e) { std::fprintf(stderr, "AMBI.BIN: %s\n", e.what()); }
            }
        }
        if (locNumber == ambienceLocation) return;   // 0x1ca82a against 0x1ca82c
        ambienceLocation = locNumber;
        if (locNumber < 1 || size_t(locNumber) > ambience.size()) return;
        AmbienceHost h = ambienceHost();
        bool changed = ambiencePlayer.enter(ambience[size_t(locNumber - 1)], h);
        if (std::getenv("DLVIEW_SOUNDLOG")) std::fprintf(stderr, "ambience: location %d%s (mixer %s)\n", locNumber, changed ? "" : " has none, keeping the last", mixer ? "on" : "off");
        if (changed) soundCache.clear();
    }
    void drawMenu(Screen& s) {
        s.pal = Palette();
        if (menuHnm) s.pal.merge(menuHnm->palette());
        std::fill(s.px.begin(), s.px.end(), uint8_t(0));
        Image bg = menuFrame(0);
        if (bg.w) s.blit(bg.pixels.data(), bg.x, bg.y, bg.w, bg.h, false);
        auto b = menuButtons();
        for (size_t i = 0; i < b.size(); i++) {
            int f = b[i].frame + (int(i) == menuHover ? std::min(menuGlow, 3) : 0);
            Image img = menuFrame(f);
            if (img.w) s.blit(img.pixels.data(), img.x, img.y, img.w, img.h, false);
        }
    }
    int hurtFlash = 0;
    Camera camera() const { auto nn = navNode(); return nn ? cameraFor(*nn, paths) : Camera(); }
    std::string foeName() const {
        int t = world.monsterType(locNumber);
        return t >= 1 && size_t(t) <= world.monsterTypes.size() ? world.monsterTypes[size_t(t - 1)].substr(0, 4) : "?";
    }
    // 0x192df: the character's type is one that talks (table 0x1c4469).
    bool talkerType() const {
        static const uint8_t kTalks[32] = {0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1, 1, 1,
                                           1, 1, 0, 0, 0, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1};
        return actor && actor->type >= 1 && actor->type <= 32 && kTalks[actor->type - 1];
    }
    // 0x191c9..0x1928e: a left click on the character gives it the object held, or with an
    // empty hand talks to it if its type talks and it is near enough; never while it fights.
    // Otherwise the hotspots under it count.
    bool characterInteracts() const {
        // 0x192df: with an object in hand any character is clicked (to give it); with an
        // empty hand only those that talk, and only near enough (0x13754).
        return actor && !actor->dead() && !actor->fighting() && (world.held || (talkerType() && canTalk()));
    }
    bool canTalk() const {
        if (!talkerType()) return false;
        Camera c = camera();
        int reach = 4 * rd16(&actorType()[0xd]);
        return std::abs(int16_t(uint16_t(actor->x - c.x))) <= reach && std::abs(int16_t(uint16_t(actor->z - c.z))) <= reach;
    }
    bool armed() const { return world.weaponClass >= 1 && size_t(world.weaponClass) <= world.weaponRecords.size(); }
    bool foeWithin(int reach) const {
        Camera c = camera();
        return actor && std::abs(int16_t(uint16_t(actor->x - c.x))) <= reach && std::abs(int16_t(uint16_t(actor->z - c.z))) <= reach;
    }
    void runMonsterScript(const std::vector<Script>& sc, size_t field, const char* what) {
        int n = world.monsterField(locNumber, field);
        if (!n) return;
        ScriptResult r = runScript(sc, n, world);
        if (r.matched) apply(r, what);
        else handleRequests();
    }
    // Requests left by scripts: opcodes 59 (attack), 46 (die), 23 / 24 (come / go), life.
    void handleRequests() {
        if (bool want = world.monsterActive(locNumber) && world.monsterType(locNumber); want != bool(actor)) {
            std::string keep = message;
            loadActor();
            if (message.empty()) message = keep;
        } else if (actor && want && world.monsterType(locNumber) != actor->type) {
            // Opcode 27 changed who is here (0x153a7): the game loads the new type's MO\ file
            // and header (0x141df) but keeps the character where it is and what it is doing.
            int type = world.monsterType(locNumber);
            if (size_t(type) <= world.monsterTypeRecords.size()) {
                if (auto data = res.tryLoad("MO\\" + world.monsterTypes[size_t(type - 1)])) {
                    try {
                        actorHnm = std::make_unique<Hnm>(std::move(*data));
                        actor->type = type;
                    } catch (std::exception& e) { message = world.monsterTypes[size_t(type - 1)] + ": " + e.what(); }
                } else message = "(MO\\" + world.monsterTypes[size_t(type - 1)] + " not available)";
            }
        }
        if (world.requestPath) {   // opcode 15 (0x1568a, 0x13290): to the first point of the new path
            int p = world.requestPath;
            world.requestPath = 0;
            if (locNumber >= 1 && size_t(locNumber) <= world.monsters.size()) {
                Bytes& rec = world.monsters[size_t(locNumber - 1)];
                rec[2] = uint8_t(p);
                rec[3] = 1;
                if (actor && !actor->dead()) actor->followPath(p, paths);
            }
        }
        if (world.requestAttack) {
            world.requestAttack = false;
            if (actor && actor->state != 13) actor->startFight(actorWorld());   // 0x14806
        }
        if (world.requestKill) {
            world.requestKill = false;
            if (actor && !actor->dead()) {   // combat event 7: its life goes to 0; it dies on its next step
                Foe f = Foe::of(world, locNumber);
                f.life = 0;
                f.store(world, locNumber);
            }
        }
        if (world.life <= 0) { world.life = 0; playerDead = true; }
    }
    // One tick of the character: animation, its blows and its next move.
    // What the character's behaviour (actors.h) sees and does to the rest of the game.
    bool blowLanded = false;      // combat event 5 waiting: the player's blow does damage
    int splashX = 0, splashY = 0; // where the swing struck, for the blood
    Bytes& foeRecord() { return world.monsters[size_t(locNumber - 1)]; }
    ActorWorld actorWorld() {
        ActorWorld w;
        w.type = &actorType();
        w.paths = &paths;
        w.trig = trig ? &*trig : nullptr;
        Camera c = camera();
        w.camX = int16_t(uint16_t(c.x));
        w.camZ = int16_t(uint16_t(c.z));
        w.camFacing = c.facing;
        w.life = Foe::of(world, locNumber).life;
        w.thief = actorType().size() >= 0x3f && rd16(&actorType()[0x3d]) != 0;
        w.random = [this](int n) { return rng.next(n); };
        w.rollPlayerBlow = [this]() {
            bool hit = playerHits(rng, world, Foe::of(world, locNumber));
            if (hit) blowLanded = true; else say(foeName() + " parries");
            return hit;
        };
        w.blow = [this](int) { foeStrikes(); };
        w.died = [this]() {
            say(foeName() + " is dead");
            runMonsterScript(world.deadScripts, 0x29, "death script");
        };
        w.firstDropped = [this]() {
            auto* l = world.droppedAt(locNumber);
            if (l) for (size_t k = 0; k < l->size(); k++) if ((*l)[k].used == 1) return int(k);
            return -1;
        };
        w.droppedAt = [this](int k, int& x, int& z) {
            auto* l = world.droppedAt(locNumber);
            if (!l || k < 0 || size_t(k) >= l->size()) return false;
            x = (*l)[size_t(k)].x;
            z = (*l)[size_t(k)].z;
            return true;
        };
        w.carriesFour = [this]() { return foeRecord()[0x1e] == 4; };
        w.pickUp = [this](int k) {   // 0x1341a: into its first free hand (+0x1f..+0x22), state 5
            auto* l = world.droppedAt(locNumber);
            Bytes& r = foeRecord();
            if (!l || k < 0 || size_t(k) >= l->size() || (*l)[size_t(k)].used != 1 || r[0x1e] == 4) return;
            int obj = (*l)[size_t(k)].object;
            l->erase(l->begin() + k);
            if (size_t(obj) <= world.objects.size()) world.objects[size_t(obj - 1)][0] = 5;
            for (int i = 1; i <= 4; i++)
                if (!r[size_t(0x1e + i)]) { r[size_t(0x1e + i)] = uint8_t(obj); r[0x1e]++; break; }
            say(foeName() + " takes " + world.itemName(obj));
        };
        w.dropCarried = [this]() {   // 0x13d8c: its first object whose details +6 are 0
            Bytes& r = foeRecord();
            if (!r[0x1e]) return 0;
            for (int i = 1; i <= 4; i++) {
                int obj = r[size_t(0x1e + i)];
                if (!obj) continue;
                const Bytes* d = size_t(obj) <= world.objectDetails.size() ? &world.objectDetails[size_t(obj - 1)] : nullptr;
                if (d && d->size() > 6 && (*d)[6] != 0) continue;
                r[size_t(0x1e + i)] = 0;
                r[0x1e]--;
                return obj;
            }
            return 0;
        };
        w.throwObject = [this](int obj) {   // 0x16af1
            auto* l = world.droppedAt(locNumber);
            if (!obj || !l || l->size() >= 15) return;
            if (size_t(obj) <= world.objects.size()) world.objects[size_t(obj - 1)][0] = 4;
            Image f = objeFrame(obj);
            l->push_back(throwFrom(obj, actor->x, actor->z, actor->facing, f.w ? f.w : 32, f.h ? f.h : 32));
            say(foeName() + " throws " + world.itemName(obj));
        };
        return w;
    }
    // ---- Character sounds (0x203a0 loads, 0x23066 plays): its type's sounds from
    // SD\<4 letters>.SND, played on channel 5 when its animation reaches a cue's frame, louder
    // the nearer it is: (|dx| + |dz|) x 8 = d, volume = (65535 - d) / 2 (0x100 past 65535) >> 8.
    std::vector<std::shared_ptr<const Pcm>> actorSounds;
    int actorSoundType = -1;
    int actorVoice = 0;   // the mixer id on channel 5
    void loadActorSounds() {
        int type = actor ? actor->type : 0;
        if (type == actorSoundType) return;
        actorSoundType = type;
        actorSounds.clear();
        if (!type || size_t(type) > world.typeSounds.size() || size_t(type) > world.monsterTypes.size()) return;
        std::string bankName = "SD\\" + world.monsterTypes[size_t(type - 1)].substr(0, 4) + ".SND";
        auto b = res.tryLoad(bankName);
        if (!b) return;
        std::vector<Bytes> bank;
        try { bank = readSoundBank(Span(*b)); } catch (std::exception&) { return; }
        // From the CD's bank, sound k is the bank's entry k (0x2098d, counter 0x1ca78b); the
        // numbers in the type's list name loose files instead (0x2088f), for an installed game.
        size_t n = world.typeSounds[size_t(type - 1)].bankEntries.size();
        for (size_t k = 0; k < n; k++) {
            std::shared_ptr<const Pcm> pcm;
            if (k < bank.size())
                try { pcm = std::make_shared<const Pcm>(decodeVoc(Span(bank[k]))); } catch (std::exception&) {}
            actorSounds.push_back(pcm);
        }
    }
    int actorVolume() const {
        Camera c = camera();
        int d = (std::abs(int(int16_t(uint16_t(actor->x - c.x)))) + std::abs(int(int16_t(uint16_t(actor->z - c.z))))) * 8;
        int v = d >= 0x10000 ? 0x100 : ((~d) & 0xFFFF) >> 1;
        return std::min(v, 0x7fff) >> 8;
    }
    void actorSound() {   // 0x23071
        if (!actor || !mixer || !optSound || !world.monsterActive(locNumber)) return;
        loadActorSounds();
        int type = actor->type, anim = animationForState(actor->state);
        if (type < 1 || size_t(type) > world.typeSounds.size() || anim < 1 || anim > 18) return;
        for (const auto& cue : world.typeSounds[size_t(type - 1)].anims[size_t(anim - 1)]) {
            if (cue.frame != actor->counter || cue.sounds.empty()) continue;
            // n < 0 was meant to pick one of |n| at random, but 0x23141 tests the count byte
            // after zero-extending it (or ebx, ebx; jns), so the game always plays the first.
            int snd = cue.sounds[0];
            if (snd < 1 || size_t(snd) > actorSounds.size() || !actorSounds[size_t(snd - 1)]) return;
            if (actorVoice) mixer->stop(actorVoice);   // 0x223ad: channel 5 holds one sound
            actorVoice = mixer->play(actorSounds[size_t(snd - 1)], actorVolume());
            if (std::getenv("DLVIEW_SOUNDLOG"))
                std::fprintf(stderr, "character: animation %d frame %d sound %d volume %d\n", anim, actor->counter, snd, actorVolume());
            return;
        }
    }
    // One step of the character (0x12854): its behaviour, then the damage of a blow that
    // landed (combat event 5, 0x1f966).
    void actorTick() {
        if (!actor || playerDead || showInventory || !trig) return;
        actor->steady = optSteady;
        actor->update(actorWorld());
        actorSound();
        if (std::getenv("DLVIEW_ACTORLOG")) {
            Camera c = camera();
            std::fprintf(stderr, "actor: tick %d type %d mode %d state %d counter %d at %d,%d to %d,%d facing %d near %d stack %zu life %d | cam %d,%d\n",
                         int(tick), actor->type, actor->mode, actor->state, actor->counter, actor->x, actor->z, actor->tx, actor->tz,
                         actor->facing, int(actor->near), actor->stack.size(), Foe::of(world, locNumber).life,
                         int(int16_t(uint16_t(c.x))), int(int16_t(uint16_t(c.z))));
        }
    }
    void landBlow() {
        if (blowLanded && actor) {
            blowLanded = false;
            Foe f = Foe::of(world, locNumber);
            int d = playerDamage(rng, world);
            f.life = std::max(0, f.life - d);
            f.store(world, locNumber);
            say("you hit " + foeName() + ": -" + std::to_string(d));
            if (d > 0 && armed()) splash = Splash::start(world, splashX, splashY);
        }
    }
    // The character's blow (events 1..3, 0x1f975): roll, damage, then its CONDTAPE script.
    void foeStrikes() {
        Foe f = Foe::of(world, locNumber);
        if (!foeHits(rng, world, f)) { say(foeName() + " misses you"); return; }
        int d = foeDamage(rng, world, f, locNumber);
        if (world.noDamage) d = 0;   // enhanced: the port menu's "No damage"
        world.life -= d;
        hurtFlash = 6;
        jolt = 3;
        say(foeName() + " hits you: " + (world.noDamage ? std::string("no damage") : "-" + std::to_string(d)));
        runMonsterScript(world.tapeScripts, 0x23, "CONDTAPE script");
        if (world.life <= 0) { world.life = 0; playerDead = true; }
    }
    // The player's weapon reached the character (0x184ce): its CONDHIT script runs at once
    // and the blow is flagged (0x1cafa9); the character's next step rolls for it (0x13895).
    void playerStrikes() {
        runMonsterScript(world.hitScripts, 0x25, "CONDHIT script");
        if (actor && !actor->dead()) actor->hitFlag = 1;
    }
    void swingTick() {
        if (!swing.active()) return;
        if (!swing.step()) {   // 0x18451: the swing is over: the weapon's COND.ARM script (0x1442e)
            int wc = world.weaponClass;
            if (wc >= 1 && size_t(wc) <= world.weapons.size() && world.weapons[size_t(wc - 1)][0]) {
                ScriptResult r = runScript(world.armScripts, world.weapons[size_t(wc - 1)][0], world);
                if (r.matched) apply(r, "weapon script");
            }
            return;
        }
        if (!swing.atHit()) return;
        placeActor();
        if (!actor || actor->dead() || !actorDraw.visible) return;
        const ScreenBox& b = actorDraw.box;
        int x0 = std::max(b.x, 0), x1 = std::min(b.x + b.w, kW), y0 = std::max(b.y, 0), y1 = std::min(b.y + b.h, kH);
        if (!(x1 > swing.hx && x0 < swing.hx + swing.hw && y1 > swing.hy && y0 < swing.hy + swing.hh)) return;
        if (!foeWithin(weaponReach(world))) { say(foeName() + " is out of reach"); return; }
        hitPoint(swing, x0, x1, y0, y1, splashX, splashY);
        playerStrikes();
    }
    // A right-click leaves the Spell Book (121) or a map (41, 123): back to the position remembered
    // by opcode 33 (0x15269); from the book or location 41, its object is on the cursor again in the
    // satchel (0x194ee).
    void leaveSpecialPlace() {
        int place = world.specialPlace;
        world.specialPlace = 0;
        travel(world.savedLocation, world.savedView, std::vector<int>{});
        if (place == 121 || place == 41) {
            world.hold(place == 121 ? 43 : 138);
            openSatchel(false);
        }
        if (place == 123) cast = SpellCast();
    }
    void restart() {
        std::string file = locFile;
        world = World::load(res);
        playerDead = false;
        swing = Swing();
        splash = Splash();
        cast = SpellCast();
        resetRunes();
        loadLocation(file);
        go(0);
        say("new game");
    }
    void loadWeapon() {
        if (weaponHnmClass == world.weaponClass) return;
        weaponHnmClass = world.weaponClass;
        weaponHnm.reset();
        if (!armed()) return;
        std::string name = "AR\\" + world.weaponNames[size_t(world.weaponClass - 1)];
        if (auto d = res.tryLoad(name)) {
            try { weaponHnm = std::make_unique<Hnm>(std::move(*d)); } catch (std::exception&) {}
        }
    }
    // The nearest colour already in the palette (16..255), so overlays need no slots of their own.
    static uint8_t nearest(const Palette& p, int r, int g, int b) {
        int best = 16, bd = 1 << 30;
        for (int i = 16; i < 256; i++) {
            if (!p.set[size_t(i)]) continue;
            int dr = p.rgb[size_t(i) * 3] - r, dg = p.rgb[size_t(i) * 3 + 1] - g, db = p.rgb[size_t(i) * 3 + 2] - b;
            int d = dr * dr + dg * dg + db * db;
            if (d < bd) { bd = d; best = i; }
        }
        return uint8_t(best);
    }
    void drawBar(Screen& s, int x, int y0, int value, int max, uint8_t col) const {
        uint8_t frame = nearest(s.pal, 0, 0, 0), empty = nearest(s.pal, 70, 70, 70);
        const int w = 60;
        int f = max > 0 ? std::clamp(value * w / max, 0, w) : 0;
        for (int y = y0; y < y0 + 4; y++)
            for (int i = 0; i < w + 2; i++)
                s.px[size_t(y) * kW + size_t(x + i)] = (i == 0 || i == w + 1 || y == y0 || y == y0 + 3) ? frame : (i - 1 < f ? col : empty);
    }

    Bytes sceneShot;   // the scene as last drawn, before the interface
    Bytes plainShot;   // smooth turning: the scenery alone, before the weapon and the interface
    Bytes bareActorShot;   // the same without the location's character
    Palette plainPal;
    Palette scenePal;
    // ---- Screen zooms (0x1e9cd): the whole screen drawn as if at `depth` (220 = as it is),
    // centred, like a character with no camera height (0x236b7).
    static void zoomScreen(Bytes& dst, const Bytes& src, int depth) {
        if (depth <= 0 || src.size() < size_t(kW * kH) || dst.size() < size_t(kW * kH)) return;
        int w = kW * kFocal / depth, h = kH * kFocal / depth;
        int x0 = kW / 2 - w / 2, y0 = (kH / 2 - kH) * kFocal / depth + kH / 2;
        std::vector<int> cols = scaleColumns(depth, w, kW), rows = scaleRows(depth, h, kH);
        for (size_t j = 0; j < rows.size(); j++) {
            int y = y0 + int(j);
            if (y < 0 || y >= kH) continue;
            for (size_t i = 0; i < cols.size(); i++) {
                int x = x0 + int(i);
                if (x < 0 || x >= kW) continue;
                uint8_t c = src[size_t(rows[j] * kW + cols[i])];
                if (c) dst[size_t(y * kW + x)] = c;
            }
        }
    }
    // Leaving a location forward (0x1edd0): each frame clears the screen and draws the scene at
    // depth 220, 204, ... 12; the 15th, at -4, draws nothing: a black screen, then the move.
    // A recording shows the whole zoom in about 70 ms.
    std::vector<int> zoomDepths;
    size_t zoomAt = 0;
    Bytes zoomSrc;
    Palette zoomPal;
    std::function<void()> zoomThen;
    void startZoom(std::function<void()> then) {
        zoomDepths.clear();
        for (int d = 220; d > -20; d -= 16) zoomDepths.push_back(d);   // 15 frames; the last (-4) is black
        zoomAt = 0;
        zoomSrc = sceneShot;
        zoomPal = scenePal;
        zoomThen = std::move(then);
    }
    bool zooming() const { return zoomAt < zoomDepths.size(); }
    // A blow that lands on you (0x249ec, 0x1ec89, flag 0x1cafa8, set only when it hits): the screen
    // at depth 220, 212, 204, 212, then back to normal. The game draws them back to back (a
    // recording catches one torn frame at about 208); here one per frame shown, so it is seen.
    int jolt = 0;
    // ---- Objects dropped into the scene (right-click while holding one, 0x168ce).
    struct DroppedHit { ScreenBox box; size_t index; };
    std::vector<DroppedHit> droppedHits;   // resting objects on screen (0x1687c), for clicks
    Image objeFrame(int object) {
        loadInterface();
        if (!objeHnm || object < 1 || size_t(object) > objeHnm->frameCount()) return Image();
        try { return objeHnm->frame(size_t(object - 1)); } catch (std::exception&) { return Image(); }
    }
    bool dropHeld() {
        int n = world.held;
        auto* list = world.droppedAt(locNumber);
        if (!n || !list || list->size() >= 15) return false;          // at most 15 a location
        if (World::noDrop(locNumber, world.view) && !std::getenv("DLVIEW_DROP_ANYWHERE")) return false;   // 0x16a04
        if (n != 108) {   // object 108 is just let go of
            Image f = objeFrame(n);
            int w = f.w ? f.w : 32, h = f.h ? f.h : 32;
            if (size_t(n) <= world.objects.size()) world.objects[size_t(n - 1)][0] = 4;
            // The game's cursor is drawn from the mouse position; ours is centred on it.
            list->push_back(dropObject(n, mx - w / 2, my - h / 2, w, h, camera()));
        }
        world.held = 0;
        return true;
    }
    void droppedTick() {
        auto* list = world.droppedAt(locNumber);
        if (!list || showInventory || !trig || !navNode()) return;   // 0x15c09
        bool foe = actor && !actor->dead() && actor->state != 18 && world.monsterType(locNumber) != 0;
        if (std::getenv("DLVIEW_DROPLOG"))
            for (auto& o : *list)
                std::fprintf(stderr, "drop: obj %d kind %d x %d z %d h %d facing %d | cam %d %d bounds x %d..%d z %d..%d\n",
                             o.object, o.kind, o.x, o.z, o.height, o.facing, camera().x, camera().z,
                             paths.minX, paths.maxX, paths.minZ, paths.maxZ);
        for (auto& o : *list)
            if (o.used == 1 && stepDropped(o, *trig, paths, camera(), foe, actor ? actor->x : 0, actor ? actor->z : 0) &&
                actor && actor->hitFlag == 0)
                actor->hitFlag = 1;   // 0x15dbc: a thrown object that hits the character is a blow
    }
    // Draws the dropped objects behind the character (first pass) or in front of it.
    void drawDropped(Screen& s, bool behind) {
        if (behind) droppedHits.clear();
        auto* list = world.droppedAt(locNumber);
        auto nn = navNode();
        if (!list || list->empty() || !trig || !nn) return;
        loadInterface();
        if (!objeHnm) return;
        uint8_t remap[256];   // the icons' colours, to the nearest already on screen
        for (int i = 0; i < 256; i++) {
            const uint8_t* c = &objeHnm->palette().rgb[size_t(i) * 3];
            remap[i] = nearest(s.pal, c[0], c[1], c[2]);
        }
        Camera cam = cameraFor(*nn, paths);
        for (size_t k = 0; k < list->size(); k++) {
            const DroppedObject& o = (*list)[k];
            if (o.used != 1) continue;
            Image f = objeFrame(o.object);
            ActorDraw d = dl::drawDropped(o, f, *trig, cam);
            if (!d.visible) continue;
            bool back = !actorDraw.visible || d.depth > actorDraw.depth;
            if (back != behind) continue;
            for (auto& p : d.pixels) if (p) p = remap[p];
            for (auto& ov : cur.overlays)
                if (overlayInFront(ov, paths, d.depth)) occlude(d, ov);
            blitActor(s.px, d);
            if (o.kind == 2) droppedHits.push_back({d.box, k});
        }
    }
    int droppedUnder(int x, int y) const {
        for (auto it = droppedHits.rbegin(); it != droppedHits.rend(); ++it)
            if (x >= it->box.x && x <= it->box.x + it->box.w && y >= it->box.y && y <= it->box.y + it->box.h)
                return int(it->index);
        return -1;
    }
    // 0x19304: a click on a resting object picks it up; holding one, the two swap (0x188a4).
    bool pickDropped(int x, int y) {
        int k = droppedUnder(x, y);
        auto* list = world.droppedAt(locNumber);
        if (k < 0 || !list || size_t(k) >= list->size()) return false;
        DroppedObject& o = (*list)[size_t(k)];
        int n = o.object;
        if (world.held) {
            int mine = world.held;
            if (size_t(mine) <= world.objects.size()) world.objects[size_t(mine - 1)][0] = 4;
            o.object = mine;
            Image f = objeFrame(mine);
            if (f.w) { o.w = f.w; o.h = f.h; }
            world.held = 0;
        } else {
            list->erase(list->begin() + k);
        }
        world.hold(n);
        message = "you take " + world.itemName(n);
        return true;
    }

    void arrive(int location, int view) {
        if (location && location != locNumber) {
            std::string kfg = world.kfgName(location);
            if (kfg.empty() || !res.tryLoad(kfg)) {
                message = "can't enter " + (kfg.empty() ? "location " + std::to_string(location) : kfg) +
                          (kfg.empty() ? " (TMP.GAM not loaded)" : " (file not available)");
                world.location = locNumber;   // a script's move (opcode 11) set it already
                world.view = int(node) + 1;
                return;
            }
            loadLocation(kfg);
        }
        go(size_t(std::max(view, 1) - 1));
    }

    const NavNode* navNode() const {
        const auto& nav = loc->navigation();
        return node < nav.size() ? &nav[node] : nullptr;
    }
    // Whether the engine would offer this hotspot, given the starting state.
    bool active(const Hotspot& h) const {
        if (h.kind() == Hotspot::kObject) {
            // 0x19172: only while the object lies in its location (state 3).
            int st = world.objectState(h.entry());
            return st < 0 || st == 3;
        }
        if (h.kind() == Hotspot::kBlock) {
            const Bytes* r = world.record(world.blocks, locNumber, h.entry());
            return r && (*r)[0] != 0;
        }
        if (h.kind() == Hotspot::kVideo) {   // 0x18e3b: only while its VARIABLE.VID state is 0
            const Bytes* r = world.record(world.videos, locNumber, h.entry());
            return !r || (*r)[0] == 0;
        }
        return true;
    }
    // Cursor shown over a hotspot (0x18d96 .. 0x19092); -1 = leave the cursor as it is.
    int cursorFor(const Hotspot& h) const {
        switch (h.kind()) {
        case Hotspot::kDoor: {   // 0x18f7c: a door in state 1 shows the default cursor
            Door d;
            if (world.door(locNumber, h.door(), d) && d.state != 0) return kDefault;
            return h.cursor;
        }
        case Hotspot::kVideo:    // 0x18e54: not the hotspot's own cursor but look, use or back
            if (locNumber == 0x51 || locNumber == 0x59) return kDefault;
            return h.cursor == kBack ? kBack : h.cursor == kTalk ? kUse : kLook;
        default:
            return h.cursor;
        }
    }

    // 0x16ba8: in the Spell Book (location 121) and the maps (41, 123) the object stays held
    // (0x1cafed) but the cursor is the plain dragon and the game acts as if the hand were
    // empty (0x1cafa2 = 0); leaving puts it back on the cursor (0x194ee).
    int handShown() const {
        bool special = locNumber == 121 || locNumber == 41 || locNumber == 123;
        return special ? 0 : world.held;
    }
    const Hotspot* hotspotAt(int x, int y) const {
        // The engine tries hotspot kinds in this order and takes the first hit.
        static const Hotspot::Kind order[] = {Hotspot::kVideo, Hotspot::kObject, Hotspot::kBlock,
                                              Hotspot::kDoor, Hotspot::kMove};
        if (auto nn = navNode())
            for (auto k : order)
                for (auto& h : nn->hotspots)
                    // 0x19077: with nothing in hand an obstacle is passed over (the hotspots
                    // behind it count); it only takes an object used on it.
                    if (h.kind() == k && h.contains(x, y) && active(h) && (k != Hotspot::kBlock || handShown())) return &h;
        return nullptr;
    }
    const Hotspot* moveWithCursor(int c) const {
        if (auto nn = navNode())
            for (auto& h : nn->hotspots)
                if (h.cursor == c && (h.kind() == Hotspot::kMove || h.kind() == Hotspot::kDoor)) return &h;
        return nullptr;
    }
    std::string describe(const Hotspot& h) const {
        std::string t = std::string(cursorName(h.cursor)) + " ";
        switch (h.kind()) {
        case Hotspot::kMove:
            if (h.moveLocation() && h.moveLocation() != locNumber) {
                std::string n = world.locationName(h.moveLocation());
                t += "-> " + (n.empty() ? "location " + std::to_string(h.moveLocation()) : n) + " view " +
                     std::to_string(h.moveView());
            } else {
                t += "-> view " + std::to_string(h.moveView());
            }
            if (h.moveAnimation()) t += " via " + world.animationFile(h.moveAnimation());
            break;
        case Hotspot::kDoor: {
            Door d;
            t += "door " + std::to_string(h.door());
            if (world.door(locNumber, h.door(), d))
                t += d.state ? " (closed)" : " -> " + world.locationName(d.location) + " view " + std::to_string(d.view);
            else
                t += " (VARIABLE.POR not loaded)";
            break;
        }
        case Hotspot::kObject: {
            std::string item = world.itemName(h.entry());
            t += "object " + std::to_string(h.entry()) + (item.empty() ? "" : " (" + item + ")");
            if (h.cursor != kTake) t += " (needs scripts)";
            break;
        }
        default:
            t += std::string(hotspotKindName(h.kind())) + " " + std::to_string(h.entry());
        }
        return t;
    }
    void follow(const Hotspot& h) {
        message.clear();
        world.cursor = handShown() ? world.held + 11 : cursorFor(h);
        switch (h.kind()) {
        case Hotspot::kMove:
            // 0x19763 / 0x1edd0: a forward move into another location (below 47) with no
            // animation first zooms into the scene, 15 frames from depth 220 down by 16.
            if (h.cursor == kForward && h.moveLocation() && h.moveLocation() < 0x2f && !h.moveAnimation()) {
                { Screen scene; render(scene); }   // the scene as it is now, into sceneShot
                int l = h.moveLocation(), v = h.moveView();
                startZoom([this, l, v]() { travel(l, v, 0); });
                break;
            }
            if ((h.cursor == kTurnLeft || h.cursor == kTurnRight) && !h.moveAnimation() &&
                (!h.moveLocation() || h.moveLocation() == locNumber))
                turnHint = h.cursor == kTurnRight ? 1 : -1;
            travel(h.moveLocation(), h.moveView(), h.moveAnimation());
            turnHint = 0;
            break;
        case Hotspot::kDoor: {  // 0x1980e: the door's script first (0x1453c), then the default move
            ScriptResult r = runScript(world.doorScripts, world.doorScript(locNumber, h.door()), world);
            if (r.matched && r.skipDefault) { apply(r, "door script"); break; }
            // The script's animations and move happen whether or not the door then opens (the
            // game runs them inside the script): a closed door crossed by a script, like the
            // tree in CARN with the grappling hook (COND.POR 9), still moves you.
            Door d;
            bool have = world.door(locNumber, h.door(), d);
            if (have && d.state == 0) {
                if (!r.matched) { travel(d.location, d.view, d.animation); break; }
                // then the door's own move, which wins over the script's
                std::vector<ScriptResult::Event> ev = r.events;
                if (d.animation) ev.push_back({'A', d.animation, 0});
                travelEvents(d.location, d.view, std::move(ev));
                handleRequests();
            } else if (r.matched) apply(r, "door script");
            else message = have ? "door " + std::to_string(h.door()) + " is closed" : "door " + std::to_string(h.door()) + ": no VARIABLE.POR";
            break;
        }
        case Hotspot::kBlock: {  // 0x18872 -> 0x1458b (only reached with an object in hand)
            ScriptResult r = runScript(world.blockScripts, world.blockScript(locNumber, h.entry()), world);
            if (r.matched) apply(r, "obstacle script");
            else message = handShown() ? "nothing happens" : describe(h);
            break;
        }
        case Hotspot::kVideo: {  // 0x146d5
            ScriptResult r = runScript(world.videoScripts, world.videoScript(locNumber, h.entry()), world);
            if (r.matched) apply(r, "VID script");
            else message = handShown() ? "nothing happens" : describe(h);
            break;
        }
        case Hotspot::kObject: {  // take: 0x196eb -> the object's script (0x143e2), then 0x174b8
            int n = h.entry();
            ScriptResult r = runScript(world.objectScripts, world.objectScript(n), world);
            if (r.matched) apply(r, "object script");
            if (r.matched && r.skipDefault) break;
            if (h.cursor == kTake && !world.held && world.objectState(n) == 3) {
                world.hold(n);
                message = "holding " + world.itemName(n) + " (I: satchel, E: equip)";
            } else if (!r.matched) {
                message = handShown() ? "nothing happens" : describe(h);
            }
            break;
        }
        default:
            message = describe(h);
        }
    }

    // ---- Timing. The game counts a 200 Hz timer (0x256d0) and runs its main loop
    // (0x10fa8) as fast as the machine allows; some parts wait for their own number of
    // ticks since they last ran: characters 8 (0x23988), swings 6 (0x238b5), the rune bar
    // and the cursor 8 (0x2395b, 0x23888), regeneration 150 (0x238e2). The rest - the dice,
    // combat events, dropped objects, spells in flight, the blood, the ambience - runs on
    // every pass. Here a step is one timer tick with kPassesPerTick passes of the loop:
    // a thrown object lands within 0.1 s in a recording, so the loop ran several hundred
    // times a second there.
    static constexpr int kPassesPerTick = 2;
    struct Gate {   // 0x23988 and its kin: due once `period` ticks have passed
        int last = 0;
        bool due(int now, int period) {
            if (now - last < period) return false;
            last = now;
            return true;
        }
    };
    Gate actorGate, swingGate, runeGate, cursorGate, regenGate;
    int cursorFrame = 0;
    int specialSeen = 0;   // the special place the last step was in
    void step() override {
        if (autoPage && autoWait > 0) autoWait--;
        if (ownPage()) return;   // the game stands still behind the port's own pages
        world.noDamage = optNoDamage;
        tick++;
        if (specialSeen == 123 && !world.specialPlace) cast = SpellCast();   // the teleport is over, however it was left
        specialSeen = world.specialPlace;
        if (talk) {
            // The conversation runs at its own rate (the .PLS frame rate).
            talkAcc += talk->stepsPerSecond() / 200.0;
            while (talkAcc >= 1.0 && talk) {
                talkAcc -= 1.0;
                talk->step();
                if (talk->done) { talk.reset(); nextAnimation(); }
            }
            return;
        }
        if (anim) {
            anim->step();
            if (anim->finished) finishAnimation();
            return;
        }
        if (cursorGate.due(int(tick), 8)) cursorFrame++;
        if (zooming()) {   // no timer in the game's loop: one frame a tick here (15 in 75 ms)
            if (++zoomAt >= zoomDepths.size()) { zoomDepths.clear(); zoomAt = 0; if (zoomThen) zoomThen(); }
            return;
        }
        // Characters: one animation frame per step, about 20 a second (measured in a recording).
        if (!talk && !anim && animQueue.empty() && world.endAfterTalk) {   // the trial's verdict (opcode 51)
            int e = world.endAfterTalk;
            world.endAfterTalk = 0;
            say(e == 1 ? "the trial is lost: the game is over" : "the end: you are cleared");
            if (e == 2) {   // 0x22bac: the ending, then GREETING.HNM (a click skips each), then the
                            // game quits to DOS (0x14f0a sets 0x1ca433; 0x11024)
                quitAfterFilms = true;
                playFilms({{"ENDING.HNM", {"DRAGMUS2.VOC"}, 8, 4}, {"GREETING.HNM", {}, 8, 5}}, 1);
            }
            else { menuAfterAnim = 1; deathOffer = true; travel(0, int(node) + 1, std::vector<int>{0xd6}); }   // DOLCUT.HNM (0x14eb9)
            return;
        }
        if (playerDead && !talk && !anim) {   // main-loop mode 7 (0x1aa45): MORT01.HNM, then the main menu
            playerDead = false;
            say("you are dead");
            menuAfterAnim = 1;
            deathOffer = true;
            travel(0, int(node) + 1, std::vector<int>{0xb1});
            return;
        }
        if (menuPage) {   // the game stands still behind the menus
            if (menuHover >= 0 && menuGlow < 3 && tick % 8 == 0) menuGlow++;
            return;
        }
        if (autoPending && optAuto && inScene() && !showInventory && !world.specialPlace && world.life > 0 && !swing.active() && !cast.active()) autosave();
        ambienceTicks = int(tick);
        if (hurtFlash > 0 && tick % 10 == 0) hurtFlash--;
        for (int pass = 0; pass < kPassesPerTick; pass++) mainLoopPass();
    }
    void mainLoopPass() {   // 0x10fa8 .. 0x11001
        int now = int(tick);
        rng.next(0xFFFF);
        if (regenGate.due(now, 150)) world.regenerate();   // 0x1ab9c
        landBlow();                                         // combat event 5 (0x1f90a)
        droppedTick();                                      // 0x15c09
        if (actorGate.due(now, 8)) actorTick();             // 0x12854 (and its sounds, 0x23066)
        if (optSound) { AmbienceHost h = ambienceHost(); ambiencePlayer.update(ambienceTicks, h); }
        magicTick(runeGate.due(now, 8));                    // 0x179df spells, 0x17951 the rune bar
        if (splash.active()) splash.step();                 // 0x18422
        if (swingGate.due(now, 6)) swingTick();             // 0x1843a
    }
    double stepsPerSecond() const override { return anim ? anim->stepsPerSecond() : 200.0; }
    double talkAcc = 0;
    bool ownsCursor() const override { return true; }
    // Out in the sides the pointer acts as at the picture's edge, on the nearest hotspot within
    // 32 columns of it (a turn's hotspot doesn't always reach the very edge).
    int reachX(int x, int y) const {
        bool left = mxReach < 0, right = mxReach >= kW;
        if (!(left || right) || ownPage() || menuPage || talk || anim || showInventory) return x;
        // on the character drawn out there: on its part in the picture, if it has one in this row
        int W = kW + 2 * sideActorE, X = mxReach + sideActorE;
        if (sideActorMask.size() == size_t(W * kH) && X >= 0 && X < W && y >= 0 && y < kH && sideActorMask[size_t(y * W + X)])
            for (int d = 0; d < kW; d++) {
                int xx = left ? d : kW - 1 - d;
                if (actorDraw.hit(xx, y)) return xx;
            }
        for (int d = 0; d < 32; d++) {
            int xx = left ? d : kW - 1 - d;
            if (hotspotAt(xx, y)) return xx;
        }
        return x;
    }
    void mouseMove(int x, int y) override {
        x = reachX(x, y);
        mx = x; my = y;
        if (portMenu) { if (int r = portRowAt(x, y); r >= 0) portSel = r; return; }
        if (autoPage) { if (int r = autoRowAt(y); r >= 0) autoSel = r; return; }
        if (mapOpen) return;
        if (menuPage) {
            int h = menuButtonAt(x, y);
            if (h != menuHover) { menuHover = h; menuGlow = 0; }
        }
    }
    bool handlesEscape() const override { return true; }
    void click(int x, int y) override {
        x = reachX(x, y);
        mx = x; my = y;
        if (mapOpen) { mapOpen = false; return; }
        if (autoPage) { autoChoose(autoRowAt(y)); return; }
        if (portMenu) {
            if (y >= kPortFoot - 2) portLeave();   // the footer: back
            else if (int r = portRowAt(x, y); r >= 0) { portSel = r; portChoose(); }
            return;
        }
        world.noDamage = optNoDamage;
        if (talk) { talk->click(x, y); if (talk->done) { talk.reset(); nextAnimation(); } return; }
        if (anim) { finishAnimation(true); return; }  // click skips
        if (menuPage) { menuClick(x, y); return; }
        if (showInventory) { satchelClick(x, y); return; }
        if (playerDead) return;
        placeActor();
        bool onActor = actorDraw.hit(x, y);
        if (onActor && actor->state == 13) { openSatchel(true); return; }
        if (x < 0x30 && y < 0x20 && !world.specialPlace) { openSatchel(false); return; }   // 0x18b10 / 0x18b83: the satchel corner (not in the book or a map, 0x18b29)
        if (pickDropped(x, y)) return;   // an object lying where it was dropped
        if (onActor && actor->state == 12) return;
        // The left button moves and interacts; the right one fights and casts (rightClick).
        if (magic()) {   // choosing the runes (0x175fa)
            loadRunes();
            syncRuneWeapon();
            if (int k = runeAt(x, y); k >= 0 && !cast.active()) { pickRune(k); return; }
        }
        // 0x19269 / 0x192df / 0x13754: over a character of a type that talks (table 0x1c4469),
        // within 4 x its type's +0xd (3200 units) on both axes, or holding an object for it,
        // a click talks (or gives) - even with a weapon drawn.
        if (onActor && characterInteracts()) { message.clear(); clickCharacter(); return; }
        if (const Hotspot* h = hotspotAt(x, y)) follow(*h);
    }
    void key(SDL_Keycode k) override {
        if (mapOpen) { mapOpen = false; return; }
        if (autoPage) { autoKey(k); return; }
        if (portMenu) { portKey(k); return; }
        if (k == SDLK_F1) { openPortMenu(); return; }   // enhanced: the Enhancement Options menu
        if (talk) {
            talk->key(k);
            if (talk->done) { talk.reset(); nextAnimation(); }
            return;
        }
        if (anim) {
            if (k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_ESCAPE) finishAnimation(true);
            return;
        }
        if (k == SDLK_ESCAPE) {   // scan code 1 (0x25609): the in-game menu; Esc again leaves it
            if (menuPage == 4) menuPage = 0;
            else if (menuPage) menuPage = menuPrev;
            else openMenu(4);
            return;
        }
        if (menuPage) return;
        if (k == SDLK_F9) { loadGame(); return; }
        if (playerDead) {
            if (k == SDLK_RETURN) restart();
            return;
        }
        if (k == SDLK_F5) { saveGame(); return; }
        int want = k == SDLK_LEFT ? kTurnLeft : k == SDLK_RIGHT ? kTurnRight : k == SDLK_UP ? kForward
                 : k == SDLK_DOWN ? kBack : -1;
        if (want >= 0) {
            if (auto h = moveWithCursor(want)) follow(*h);
        }
        if (k == SDLK_m) { openMap(); return; }   // enhanced: the automatic map
        if (k == SDLK_h) showHotspots = !showHotspots;
        if (k == SDLK_i) { if (showInventory) showInventory = searching = false; else openSatchel(false); }
        if (k == SDLK_e && world.held) message = world.equipHeld();
        if (k == SDLK_t) clickCharacter();  // shortcut: same as clicking the character
        if (k == SDLK_PAGEDOWN) go((node + 1) % loc->nodeCount());
        if (k == SDLK_PAGEUP) go((node + loc->nodeCount() - 1) % loc->nodeCount());
    }
    // Wide screen: the pointer may go out into the sides (mxReach outside the picture; mx is held
    // at its edge, so it acts as there: on a turn, the turn). With sides it is drawn on its own,
    // put over the picture and the sides by WideSides::present.
    int mxReach = 160;
    std::vector<uint32_t> sidePtr;
    bool sidePtrOn = false;
    int sidePtrDx = 0;
    void pointerReach(int x) override { mxReach = x; }
    bool pointerOut() const { return sidesKept(); }   // (and so over the mini-map)
    const std::vector<uint32_t>* sidePointer(int& dx) const override {
        dx = sidePtrDx;
        return sidePtrOn ? &sidePtr : nullptr;
    }
    // Draws the pointer with draw(s): in the picture, or (with sides) on its own.
    template <class F> void drawPointer(Screen& s, F draw) {
        if (!pointerOut()) { draw(s); return; }
        Screen t;
        t.pal = s.pal;
        int keep = mx;
        mx = kW / 2;
        draw(t);
        mx = keep;
        sidePtr.assign(size_t(kW * kH), 0);
        t.toArgb(sidePtr.data());
        for (size_t i = 0; i < sidePtr.size(); i++)
            if (!t.px[i]) sidePtr[i] = 0;
        sidePtrDx = mxReach - kW / 2;
        sidePtrOn = true;
    }
    void render(Screen& s) override {
        sidePtrOn = false;
        bareView = false;
        if (portMenu) { drawPortMenu(s); drawArrow(s); return; }
        if (autoPage) { drawAutosaves(s); drawArrow(s); return; }
        if (mapOpen) { drawMap(s); return; }
        if (talk) { talk->render(s); return; }
        if (anim) { anim->render(s); return; }
        if (menuPage) { drawMenu(s); drawCursor(s, kDefault); return; }
        if (zooming() && zoomSrc.size() == size_t(kW * kH)) {
            s.pal = zoomPal;
            s.px.assign(size_t(kW * kH), 0);
            zoomScreen(s.px, zoomSrc, zoomDepths[zoomAt]);
            return;
        }
        s.pal = Palette();
        s.pal.merge(cur.palette);
        s.px = cur.composite();
        bareShot = s.px;   // the view alone: what the edge blend may change
        bareView = true;
        if (actorHnm) s.pal.merge(actorHnm->palette());   // colours 16..63
        // Objects lying in the view are part of the scenery (0x1b5dc): the character
        // walks in front of them. Dropped objects are drawn by depth around the character.
        drawPlaced(s.px);
        placeActor();
        drawDropped(s, true);
        Bytes beforeActor = s.px;
        drawActor(s.px);
        Bytes withActor = s.px;
        actorPal = s.pal;
        drawDropped(s, false);
        if (!showInventory) {
            plainShot = s.px;
            plainPal = s.pal;
            // where the character still shows, what was there before it
            bareActorShot = plainShot;
            for (size_t i = 0; i < bareActorShot.size(); i++)
                if (beforeActor[i] != withActor[i] && plainShot[i] == withActor[i]) bareActorShot[i] = beforeActor[i];
        }
        loadWeapon();
        // The weapon (AR\\*.HNM, colours 64..95): the swing, and the blood where a blow
        // landed, centred on the hit point. Frame numbers are 1-based (index = number - 1).
        if (weaponHnm) {
            auto drawWeapon = [&](int number, bool centred, int cx, int cy) {
                if (number < 1 || size_t(number) > weaponHnm->frameCount()) return;
                try {
                    Image f = weaponHnm->frame(size_t(number - 1));
                    if (!f.w) return;
                    int x = centred ? cx - f.w / 2 : f.x, y = centred ? cy - f.h / 2 : f.y;
                    s.blit(f.pixels.data(), x, y, f.w, f.h, true);
                } catch (std::exception&) {}
            };
            s.pal.merge(weaponHnm->palette());
            if (splash.active()) drawWeapon(splash.frame(), true, splash.x, splash.y);
            if (swing.active()) drawWeapon(swing.frame(), false, 0, 0);
            // With no swing the weapon's first frame is drawn (0x18199): empty for real
            // weapons, but class 32 (AR\VACH0001.HNM) is the cow on its rope, led along
            // until a script (COND.VID) takes the rope back.
            // The Spell Book and the maps don't show it (the swing alone is drawn there).
            else if (!world.specialPlace) drawWeapon(1, false, 0, 0);
        }
        // A spell on its way, drawn like a character (0x17ad2), and the rune bar.
        spellDraw = ActorDraw();
        if (cast.active() && spellHnm && trig) {
            int f = cast.frame(world);
            if (f >= 1 && size_t(f) <= spellHnm->frameCount()) {
                try {
                    Image img = spellHnm->frame(size_t(f - 1));
                    if (auto nn = navNode()) spellDraw = drawAt(cast.x, cast.z, cast.height, cast.depthBias, img, *trig, cameraFor(*nn, paths));
                } catch (std::exception&) {}
            }
            if (spellDraw.visible) {
                s.pal.merge(spellHnm->palette());
                blitActor(s.px, spellDraw);
                if (cast.phase == 1)
                    for (auto& o : cur.overlays)
                        if (overlayInFront(o, paths, spellDraw.depth)) View::drawOverlay(s.px, o);
            }
        }
        if (jolt > 0) {   // one jolt frame per frame shown: 212, 204, 212 (the 220 one is the plain view)
            static const int kJolt[4] = {0, 212, 204, 212};
            Bytes src = s.px;
            zoomScreen(s.px, src, kJolt[std::min(jolt, 3)]);
            bareView = false;
            jolt--;
        }
        if (!showInventory) { sceneShot = s.px; scenePal = s.pal; }   // for conversations
        if (magic() && !cast.active() && !world.specialPlace) {   // 0x17951: not in a special place
            loadRunes();
            if (size_t(runeSlot) < runeBanks.size() && runeBanks[size_t(runeSlot)])
                s.pal.merge(runeBanks[size_t(runeSlot)]->palette());
            s.pal.put(0, 0, 0, 0);   // the rune banks' colour 0 (green) is only their transparency
            for (int k = 0; k < 4; k++)
                if (const Sprite* sp = runeSprite(k))
                    s.blit(sp->pixels.data(), 5 + 38 * k, 170, sp->w, sp->h, true);
            for (int i = 0; i < 3; i++) {   // 0x17cae: the runes chosen, top left
                const Sprite* sp = chosenRune(i);
                if (!sp) break;
                s.blit(sp->pixels.data(), 5 + 38 * i, 5, sp->w, sp->h, true);
            }
        }
        // Life bars while fighting: yours on the left, the character's on the right.
        if (optBars && !showInventory && actor && (actor->fighting() || actor->state == 12 || hurtFlash > 0 || world.life < world.maxLife)) {
            drawBar(s, 4, 3, world.life, world.maxLife, nearest(s.pal, 200, 24, 24));
            if (actor->fighting() || actor->state == 12) {
                Foe f = Foe::of(world, locNumber);
                drawBar(s, kW - 66, 3, f.life, world.monsters[size_t(locNumber - 1)][0x12], nearest(s.pal, 40, 180, 40));
            }
        }
        if (optBars && magic() && !showInventory) drawBar(s, 4, 8, world.mana, world.maxMana, nearest(s.pal, 40, 60, 220));   // mana
        if (playerDead) {
            font.draw(s, "You are dead.", 90);
            return;
        }
        if (showHotspots)
            if (auto nn = navNode()) {
                uint8_t on = nearest(s.pal, 255, 255, 0), off = nearest(s.pal, 255, 80, 80);
                for (auto& h : nn->hotspots) {
                    uint8_t col = active(h) ? on : off;
                    for (int x = h.x; x < h.x + h.w; x++)
                        for (int y : {h.y, h.y + h.h - 1})
                            if (x >= 0 && x < kW && y >= 0 && y < kH) s.px[size_t(y) * kW + x] = col;
                    for (int y = h.y; y < h.y + h.h; y++)
                        for (int x : {h.x, h.x + h.w - 1})
                            if (x >= 0 && x < kW && y >= 0 && y < kH) s.px[size_t(y) * kW + x] = col;
                }
            }
        if (showInventory) drawInventory(s);
        // Cursor: the hotspot's animated sprite, with its 15 colours in palette slots 1..15
        // (views use 96..255, characters 16..63, weapons, runes and spells 64..95).
        // Only the Wind spell's animation also uses low slots; no cursor while it plays.
        if (cast.active() && spellHnm)
            for (int i = 1; i < 16; i++)
                if (spellHnm->palette().set[size_t(i)]) return;
        if (handShown() && size_t(world.held) <= icons.size() && icons[size_t(world.held - 1)].size()) {
            const SpriteBank& b = icons[size_t(world.held - 1)];
            const Sprite& sp = b[0];
            for (int i = 1; i < 16; i++)
                if (b.palette().set[size_t(i)]) {
                    const uint8_t* rgb = &b.palette().rgb[size_t(i) * 3];
                    s.pal.put(i, rgb[0] >> 2, rgb[1] >> 2, rgb[2] >> 2);
                }
            Bytes px(sp.pixels.size());
            for (size_t p = 0; p < px.size(); p++) px[p] = sp.pixels[p] ? uint8_t(sp.pixels[p] & 15) : 0;
            drawPointer(s, [&](Screen& t) { t.blit(px.data(), mx - sp.w / 2, my - sp.h / 2, sp.w, sp.h, true); });
            return;
        }
        const Hotspot* h = showInventory ? nullptr : hotspotAt(mx, my);
        int c = h ? cursorFor(*h) : kDefault;
        if (!showInventory && actorDraw.hit(mx, my)) {
            // Only characters that talk take the cursor (0x1928e); over others the hotspot
            // underneath shows, as for the cow.
            if (actor && actor->state == 13) c = kTake;
            else if (characterInteracts()) c = kTalk;
            else if (!h && armed()) c = kSword;
        }
        if (!showInventory && droppedUnder(mx, my) >= 0) c = kTake;   // 0x193a1: a resting dropped object
        if (!showInventory && mx < 0x30 && my < 0x20 && !world.specialPlace) c = kSatchel;   // 0x18b3c: the menu corner
        drawPointer(s, [&](Screen& t) { drawCursor(t, c); });
    }
    // The Enhancement Options menu: a plain arrow pointer, its tip at the mouse (the game's own
    // cursor there is a small dragon, hard to aim with).
    void drawArrow(Screen& s) const {
        if (optTouch && fingerInput) return;
        static const char* kArrow[] = {
            "X", "XX", "X.X", "X..X", "X...X", "X....X", "X.....X", "X......X", "X.......X",
            "X........X", "X.....XXXX", "X..X..X", "X.X X..X", "XX  X..X", "X    X..X", "     X..X", "      XX",
        };
        s.pal.put(1, 0, 0, 0);
        s.pal.put(2, 63, 63, 63);
        for (int y = 0; y < int(sizeof kArrow / sizeof *kArrow); y++)
            for (int x = 0; kArrow[y][x]; x++) {
                char c = kArrow[y][x];
                int px = mx + x, py = my + y;
                if (c == ' ' || px < 0 || px >= kW || py < 0 || py >= kH) continue;
                s.px[size_t(py * kW + px)] = c == 'X' ? 1 : 2;
            }
    }
    // The animated cursor sprite (colours 1..15) at the mouse.
    void drawCursor(Screen& s, int c) const {
        if (optTouch && fingerInput) return;   // touch: no pointer to show (a carried object still is)
        if (c < 0 || c >= kCursorCount || !cursors[size_t(c)]) c = kDefault;
        if (!cursors[size_t(c)] || cursors[size_t(c)]->size() == 0) return;
        const SpriteBank& bank = *cursors[size_t(c)];
        size_t n = bank.size();
        size_t f = size_t(cursorFrame) % (2 * n - 1);
        if (f >= n) f = 2 * n - 2 - f;  // ping-pong through the frames
        const Sprite& sp = bank[f];
        for (int i = 1; i < 16; i++)
            if (bank.palette().set[size_t(i)]) {
                const uint8_t* rgb = &bank.palette().rgb[size_t(i) * 3];
                s.pal.put(i, rgb[0] >> 2, rgb[1] >> 2, rgb[2] >> 2);
            }
        Bytes px(sp.pixels.size());
        for (int y = 0; y < sp.h; y++)
            for (int x = 0; x < sp.w; x++) {
                uint8_t v = sp.pixels[size_t(y) * sp.w + (cursorMirrored(c) ? sp.w - 1 - x : x)];
                px[size_t(y) * sp.w + x] = v ? uint8_t(v & 15) : 0;
            }
        s.blit(px.data(), mx - sp.w / 2, my - sp.h / 2, sp.w, sp.h, true);
    }
    // ---- Satchel screen (the top-left corner, 0x19a74; or I). As the game draws it: your figure
    // from INVE0001.HNM with what you wear (0x1a891), and the 20 satchel slots in 5 rows of 4
    // (0x19ee1), each object drawn at half size from OBJE0001.HNM (0x17105). Opened on a dead
    // character (0x19afb), its body and the objects it carried replace your figure (0x19f36).
    std::unique_ptr<Hnm> inveHnm, objeHnm;
    bool interfaceLoaded = false;
    bool searching = false;
    void loadInterface() {
        if (interfaceLoaded) return;
        interfaceLoaded = true;
        for (auto [name, ptr] : {std::pair{"INVE0001.HNM", &inveHnm}, std::pair{"OBJE0001.HNM", &objeHnm}})
            if (auto d = res.tryLoad(name)) {
                try { *ptr = std::make_unique<Hnm>(std::move(*d)); } catch (std::exception&) {}
            }
    }
    static int slotX(int i) { return 140 + 50 * (i % 4); }
    static int slotY(int i) { return 20 + 40 * (i / 4); }
    static int bodyY(int j) { return 60 + 40 * j; }
    static bool near(int x, int y, int cx, int cy) { return std::abs(x - cx) <= 25 && std::abs(y - cy) <= 20; }
    // 0x19b77 / 0x19e12: right of x 120 the satchel, in cells 50 wide and 40 high.
    int slotAt(int x, int y) const {
        if (x < 120 || x >= kW || y < 0 || y >= 200) return -1;
        return std::min((x - 120) / 50, 3) + 4 * std::min(y / 40, 4);
    }
    // 0x19cb8 / 0x19d3b: left of it, a body's or an open bag's 4 rows of 40 under the top box.
    int bodySlotAt(int x, int y) const {
        if (x < 0 || x >= 120 || y < 40 || y >= 200) return -1;
        return std::min((y - 40) / 40, 3);
    }
    // An object that holds others (a bag, the Gold Chest): details +0xc, its 4 objects at +0xe.
    bool isBag(int n) const { return n >= 1 && size_t(n) <= world.objectDetails.size() && world.objectDetails[size_t(n - 1)][0xc]; }
    int openBag = 0;   // 0x1ca6cc: the bag shown open in the satchel (a right-click on it, 0x19fea)
    uint8_t* bagSlot(int j) { return isBag(openBag) ? &world.objectDetails[size_t(openBag - 1)][0xe + size_t(j)] : nullptr; }
    void openSatchel(bool body) {
        loadInterface();
        statsScreen = false;
        satchelText = -1;
        searching = body;
        showInventory = true;
        message.clear();
    }
    // 0x1a718: LIFE and MANA gauges, and the balance between VIOLENCE and WISDOM, over the
    // satchel's scene and your figure, until a click. 0x1a679: an object's name, until a click.
    bool statsScreen = false;
    int satchelText = -1;   // SMALLENG.BIN string shown (World::labels index), -1 none
    static constexpr int kFire = 108;   // object 108, "Fire": cannot be kept in the satchel
    void satchelClick(int x, int y) {
        if (statsScreen || satchelText >= 0) { statsScreen = false; satchelText = -1; return; }
        if (int i = slotAt(x, y); i >= 0) {
            int there = world.inventory[size_t(i)];
            if (world.held) {   // 0x1a194: put the held object here, taking what was there
                int h = world.held;
                if (there) {
                    // 0x1a29e: first the slot's object's COND.OBJ script, with the held object
                    // still on the cursor (a spell page on the Spell Book, script 12, teaches the
                    // spell); if a rule ran, that is all.
                    ScriptResult r = runScript(world.objectScripts, world.objectScript(there), world);
                    if (r.matched) {
                        apply(r, "object script");
                        if (message.empty() || message == "object script") message = "used " + world.itemName(h) + " on " + world.itemName(there);
                        return;
                    }
                }
                if (h == kFire) {   // 0x1a1d1 / 0x1a2b8: Fire (108) never goes into a slot
                    if (!there) world.held = 0;   // an empty slot lets go of it
                    return;
                }
                world.inventory[size_t(i)] = uint8_t(h);
                world.objects[size_t(h - 1)][0] = 1;
                world.held = 0;
                if (there) world.hold(there);
                message = "put " + world.itemName(h) + " in the satchel" + (there ? ", holding " + world.itemName(there) : "");
            } else if (there) {
                world.hold(there);
                message = "holding " + world.itemName(there);
            }
            return;
        }
        if (searching) {   // 0x1a129 / 0x1a24d: +0x1e counts the body's objects, +0x1f.. are they
            if (int j = bodySlotAt(x, y); j >= 0) {
                Bytes& r = world.monsters[size_t(locNumber - 1)];
                uint8_t& slot = r[0x1f + size_t(j)];
                if (!world.held) {
                    if (int o = slot) {
                        slot = 0;
                        r[0x1e]--;
                        world.hold(o);
                        message = "took " + world.itemName(o);
                    }
                } else {
                    int h = world.held, o = slot;
                    slot = uint8_t(h);
                    world.objects[size_t(h - 1)][0] = 5;
                    world.held = 0;
                    if (o) world.hold(o);
                    else r[0x1e]++;
                    message = "left " + world.itemName(h) + (o ? ", holding " + world.itemName(o) : "");
                }
            }
            return;
        }
        if (openBag && x < 120) {   // 0x1a0c7 / 0x1a1fc: the open bag's objects
            int j = bodySlotAt(x, y);
            uint8_t* slot = j >= 0 ? bagSlot(j) : nullptr;
            if (!slot) return;
            if (!world.held) {
                if (int o = *slot) {
                    *slot = 0;
                    world.hold(o);
                    message = "holding " + world.itemName(o);
                }
            } else if (world.held != openBag) {
                int h = world.held, o = *slot;
                *slot = uint8_t(h);
                world.objects[size_t(h - 1)][0] = 5;
                world.held = 0;
                if (o) world.hold(o);
                message = "put " + world.itemName(h) + " in " + world.itemName(openBag) + (o ? ", holding " + world.itemName(o) : "");
            }
            return;
        }
        // Your figure (0x1a38a): five zones, each {x, y, w, h, drop, take} at 0x1c482d. With an object
        // in hand it goes there; with an empty hand, what is worn there comes back to the cursor.
        static const int kZones[5][5] = {{89, 43, 28, 50, 0}, {12, 43, 35, 54, 1}, {52, 12, 30, 31, 2},
                                         {48, 44, 40, 44, 4}, {48, 90, 42, 53, 3}};
        for (auto& z : kZones) {
            if (x < z[0] || x > z[0] + z[2] || y < z[1] || y > z[1] + z[3]) continue;
            int slot = z[4];
            if (!world.held) {
                // 0x1a6bb: nothing worn on the head: the stats screen (0x1a718)
                if (slot == 2 && !world.equipObject[2]) { statsScreen = true; return; }
                message = world.takeOff(slot);
                return;
            }
            if (slot == 2) { useOnSelf(); return; }
            message = world.wear(slot);
            return;
        }
    }
    // The head zone (0x1a5ed): the COND.INV script for anywhere (VARIABLE.INV entry 0), else
    // the one for this location; then, unless the script used the object up (opcode 19), it is
    // worn on the head if it can be, else its name is shown.
    void useOnSelf() {
        world.objectUsed = false;
        int obj = world.held;
        bool moved = false;
        auto run = [&](size_t entry) -> bool {
            if (entry >= world.invScripts.size() || !world.invScripts[entry]) return false;
            ScriptResult r = runScript(world.invScripts2, world.invScripts[entry], world);
            if (r.matched) {
                moved = moved || r.gotoLocation || r.gotoView || world.specialPlace;
                apply(r, "COND.INV script");
            }
            return r.matched;
        };
        // 0x1a5ed: the script for anywhere; if it matched, a special place (the map, the Spell
        // Book) or object 95 ends it there; if not, the location's script. Going elsewhere
        // leaves the satchel.
        auto leave = [&]() { if (moved) { showInventory = false; searching = false; } };
        if (run(0)) {
            if (world.specialPlace || obj == 95) { leave(); return; }
        } else if (locNumber >= 0 && run(size_t(locNumber))) { leave(); return; }
        if (moved) { leave(); return; }
        if (!world.held || world.held != obj) return;   // the script took or changed it
        if (world.objectUsed || size_t(obj) > world.objectDetails.size() || !world.objectDetails[size_t(obj - 1)][0x21]) {
            message = world.itemName(obj);
            satchelText = obj + 3;   // 0x1a679: its name on screen until a click (0x1a6a9)
            return;
        }
        message = world.wear(2);
    }
    void drawIcon(Screen& s, int obj, int cx, int cy) const {
        if (!objeHnm || obj < 1 || size_t(obj) > objeHnm->frameCount()) return;
        Image f;
        try { f = objeHnm->frame(size_t(obj - 1)); } catch (std::exception&) { return; }
        int w = f.w / 2, h = f.h / 2;
        if (w <= 0 || h <= 0) return;
        Bytes px(size_t(w) * size_t(h));
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                uint8_t v = f.pixels[size_t(2 * y) * size_t(f.w) + size_t(2 * x)];
                px[size_t(y) * size_t(w) + size_t(x)] = v ? uint8_t(std::min(v + 15, 191)) : 0;   // colours 1..128 -> 16..143
            }
        s.blit(px.data(), cx - f.w / 4, cy - f.h / 4, w, h, true);
    }
    void drawInventory(Screen& s) {
        loadInterface();
        // Behind it, the scene greyed and blurred (greyScene).
        s.px = greyScene(s.px, s.pal);
        s.pal = Palette();
        s.pal.put(0, 0, 0, 0);
        for (int k = 0; k < 48; k++) { int v = k * 63 / 47; s.pal.put(144 + k, v, v, v); }
        if (objeHnm)   // the object icons' colours, moved up past the cursor's 1..15
            for (int i = 1; i <= 128; i++)
                if (objeHnm->palette().set[size_t(i)]) {
                    const uint8_t* c = &objeHnm->palette().rgb[size_t(i) * 3];
                    s.pal.put(i + 15, c[0] >> 2, c[1] >> 2, c[2] >> 2);
                }
        if (inveHnm) s.pal.merge(inveHnm->palette());   // 192..255
        auto inve = [&](int number, bool body = false) {
            if (!inveHnm || number < 1 || size_t(number) > inveHnm->frameCount()) return;
            try {
                Image f = inveHnm->frame(size_t(number - 1));
                if (body && optOutlines) cleanFringe(f, inveHnm->palette());
                if (f.w) s.blit(f.pixels.data(), f.x, f.y, f.w, f.h, true);
            } catch (std::exception&) {}
        };
        // 0x19e8f: the panel of a body or an open bag: a bar down at x 100 and one across at
        // y 40, greys 32 and 48 (palette 0x80 and 0x90 over the greyed scene).
        auto panel = [&]() {
            const uint8_t g32 = 144 + 24, g48 = 144 + 36;
            const uint8_t bar[4] = {g32, g48, g48, g32};
            for (int y = 1; y < 199; y++)
                for (int i = 0; i < 4; i++) s.px[size_t(y * kW + 100 + i)] = bar[i];
            for (int i = 0; i < 4; i++)
                for (int x = 0; x < (i == 0 || i == 3 ? 100 : 101); x++) s.px[size_t((40 + i) * kW + x)] = bar[i];
        };
        if (searching) {
            inve(world.monsterType(locNumber) + 0x26, true);   // the body (0x19b38)
            panel();   // 0x19e36
            const Bytes& r = world.monsters[size_t(locNumber - 1)];
            if (r[0x1e])
                for (int j = 0; j < 4; j++) drawIcon(s, r[0x1f + size_t(j)], 50, bodyY(j));
        } else if (isBag(openBag)) {   // 0x1a8f8: the bag instead of you, then its objects (0x19f36)
            drawIcon(s, openBag, 50, 20);
            panel();
            for (int j = 0; j < 4; j++) drawIcon(s, *bagSlot(j), 50, bodyY(j));
        } else {
            inve(1);   // 0x1a891: you, then what you wear, then a bare hand if nothing is in it
            for (size_t k : {3u, 4u, 0u, 2u, 1u}) inve(k == 0 ? world.weaponValue : world.equipFrame[k]);
            if (!world.weaponValue) inve(0x26);
        }
        if (statsScreen) { drawStats(s); return; }
        for (int i = 0; i < 20; i++) drawIcon(s, world.inventory[size_t(i)], slotX(i), slotY(i));
        if (satchelText >= 0 && size_t(satchelText) < world.labels.size()) {
            const auto& l = world.labels[size_t(satchelText)];
            font.drawLeft(s, l.text, l.x, l.y, 63, 63, 0);   // yellow, as in the game
        }
    }
    // 0x2290b. Colours: the palette's nearest to white (fills) and black (frames), 0x1728d.
    void drawStats(Screen& s) {
        uint8_t fill = nearest(s.pal, 255, 255, 255), frame = nearest(s.pal, 0, 0, 0);
        auto put = [&](int x, int y, uint8_t c) { if (x >= 0 && x < kW && y >= 0 && y < kH) s.px[size_t(y * kW + x)] = c; };
        auto gauge = [&](int x, int value, int max) {   // 0x22b54, 0x229ec, 0x22ac4
            for (int i = 0; i < 14; i++) { put(x + i, 15, frame); put(x + i, 80, frame); }
            for (int y = 16; y < 80; y++) { put(x, y, frame); put(x + 13, y, frame); }
            int h = 0;
            if (max > 64) { int q = max / 64; h = value / q; }
            else if (max > 0) { int q = 64 / max; h = value * q; }
            h = std::clamp(h, 0, 64);
            for (int y = 80 - h; y < 80; y++)
                for (int i = 1; i <= 12; i++) put(x + i, y, fill);
        };
        gauge(0x91, world.life, world.maxLife);
        gauge(0x104, world.mana, world.maxMana);
        // 0x22afb, 0x22a46, 0x22a8f: the balance, 128 in the middle (x 209)
        for (int i = 0; i < 129; i++) { put(144 + i, 140, frame); put(144 + i, 153, frame); }
        for (int y = 141; y < 153; y++) { put(144, y, frame); put(272, y, frame); }
        int b = world.balance, w = 0, x0 = 0xd1;
        if (b > 128) { w = (b - 128) >> 1; if (!w) w = 1; }
        else { w = (128 - b) >> 1; if (!w) w = 1; x0 = 0xd1 - w; }
        for (int y = 141; y < 153; y++)
            for (int i = 0; i < w; i++) put(x0 + i, y, fill);
        for (size_t k = 0; k < 4 && k < world.labels.size(); k++)
            font.drawLeft(s, world.labels[k].text, world.labels[k].x, world.labels[k].y, 63, 63, 0);   // yellow (screenshot)
    }
    // 0x1942a: the right button. In the satchel it closes it; in the top-left corner it
    // opens the menu; in a special place it goes back; holding an object it drops it into
    // the scene (0x168ce); on a dead character it searches the body; with the Spell Book it
    // casts the runes chosen; with a weapon it swings it (0x18385), where the click was.
    void rightClick(int x, int y) override {
        x = reachX(x, y);
        mx = x; my = y;
        if (mapOpen) { mapOpen = false; return; }
        if (portMenu) { portLeave(); return; }
        if (autoPage) { if (!autoWait) autoLeave(); return; }
        if (talk || anim || playerDead || menuPage) return;
        if (statsScreen || satchelText >= 0) { statsScreen = false; satchelText = -1; return; }   // any button
        if (showInventory) {   // 0x195d6: mode 3/5 -> 4/6
            if (openBag) { openBag = 0; return; }   // 0x1963a: first the open bag closes
            if (!searching && !world.held && x >= 120) {   // 0x19fea: a right-click on a bag opens it
                int i = slotAt(x, y), o = i >= 0 ? world.inventory[size_t(i)] : 0;
                if (isBag(o)) { openBag = o; return; }
            }
            showInventory = false;
            searching = false;
            return;
        }
        if (world.specialPlace) { leaveSpecialPlace(); return; }
        if (x < 0x30 && y < 0x20) { openMenu(4); return; }   // 0x18b10: the top-left corner
        if (world.held) { dropHeld(); return; }
        placeActor();
        bool onActor = actorDraw.hit(x, y);
        if (onActor && actor->state == 13) { openSatchel(true); return; }
        if (magic()) {
            if (!cast.active() && (runes[0] || runes[1])) castSpell();
            return;
        }
        if (armed() && !swing.active() && Swing::start(world, x, y, swing)) message.clear();
    }

    // ---- Touch controls (enhanced, the Enhancement Options menu). One finger, or the left button:
    //   tap: a click. Tapping again at once where an object was just taken puts it in the
    //   satchel. Top-left corner: the satchel (closes it too); top-right: the game menu.
    //   hold on an object, then drag: carry it, and let go where it goes (a click there).
    //   hold elsewhere: the right button (drops, leaves a map, closes the satchel);
    //   on the top-right corner: the Enhancement Options menu.
    //   swipe: a blow toward that side (a right-click in the weapon's zone there,
    //   0x18385), or with the Spell Book the runes chosen are cast.
    //   two fingers: the right button.
    struct Pointer {
        bool down = false, moved = false, holding = false, dragging = false, took = false, multi = false;
        bool deferred = false;   // in the satchel: held, carried once the finger moves
        int x0 = 0, y0 = 0, x = 0, y = 0;
        uint32_t t0 = 0;
    } ptr;
    uint32_t lastTapMs = 0;
    int lastTapX = -100, lastTapY = -100;
    bool lastTapTook = false, fingerInput = false;
    static constexpr int kTapSlop = 8, kSwipeMin = 24;
    static constexpr uint32_t kHoldMs = 400, kDoubleTapMs = 400, kSwipeMs = 700;
    bool gestures() const override { return optTouch; }
    void touchInput(bool f) override { fingerInput = f; }
    bool inScene() const { return !ownPage() && !menuPage && !talk && !anim && !playerDead && !zooming(); }
    static bool topLeft(int x, int y) { return x < 0x30 && y < 0x20; }
    static bool topRight(int x, int y) { return x >= kW - 0x30 && y < 0x20; }
    // What a hold may start carrying: an object lying here, or anything in the satchel.
    bool carriable(int x, int y) const {
        if (!inScene() || world.held) return false;
        if (showInventory) return !statsScreen && satchelText < 0;
        if (droppedUnder(x, y) >= 0) return true;
        const Hotspot* h = hotspotAt(x, y);
        return h && h->kind() == Hotspot::kObject && h->cursor == kTake && world.objectState(h->entry()) == 3;
    }
    void pointerDown(int x, int y, uint32_t ms) override {
        ptr = Pointer();
        ptr.down = true;
        ptr.x0 = ptr.x = x; ptr.y0 = ptr.y = y;
        ptr.t0 = ms;
        mouseMove(x, y);
    }
    void pointerMove(int x, int y, uint32_t ms) override {
        mouseMove(x, y);
        if (!ptr.down) return;
        ptr.x = x; ptr.y = y;
        if (std::abs(x - ptr.x0) > kTapSlop || std::abs(y - ptr.y0) > kTapSlop) ptr.moved = true;
        if (ptr.deferred && ptr.moved) {   // the drag begins: take what the hold started on
            ptr.deferred = false;
            click(ptr.x0, ptr.y0);
            ptr.dragging = ptr.took = world.held != 0;
            mouseMove(x, y);
        }
        pointerTick(ms);
    }
    void pointerTick(uint32_t ms) override {
        if (!ptr.down || ptr.moved || ptr.holding || ptr.multi || ms - ptr.t0 < kHoldMs) return;
        ptr.holding = true;
        if (inScene() && world.held) ptr.dragging = true;   // carry what is in hand already
        else if (showInventory && carriable(ptr.x0, ptr.y0)) ptr.deferred = true;   // let go: the right button (a bag opens)
        else if (carriable(ptr.x0, ptr.y0)) {
            click(ptr.x0, ptr.y0);
            ptr.dragging = ptr.took = world.held != 0;
        }
    }
    void secondFinger() override { if (ptr.down) ptr.multi = true; }
    void pointerUp(int x, int y, uint32_t ms) override {
        if (!ptr.down) return;
        pointerMove(x, y, ms);
        Pointer p = ptr;
        ptr = Pointer();
        if (p.multi) { rightClick(p.x0, p.y0); return; }
        if (p.dragging && (p.moved || p.took)) {   // let go: a click where it was carried to,
            if (!p.moved) return;                  // into the satchel on its corner, or down
            if (inScene() && !showInventory && !world.specialPlace && world.held) {   // on bare ground
                if (topLeft(x, y)) { stashHeld(); return; }
                placeActor();
                if (!hotspotAt(x, y) && droppedUnder(x, y) < 0 && !actorDraw.hit(x, y)) { rightClick(x, y); return; }
            }
            click(x, y);
            return;
        }
        if (p.holding) {
            if (p.moved) return;
            if (topRight(p.x0, p.y0) && !ownPage()) { openPortMenu(); return; }
            if (topLeft(p.x0, p.y0) && optMap && inScene() && !showInventory) { openMap(); if (mapOpen) return; }
            rightClick(p.x0, p.y0);
            return;
        }
        if (p.moved) {
            int dx = x - p.x0, dy = y - p.y0;
            if (ms - p.t0 <= kSwipeMs && std::max(std::abs(dx), std::abs(dy)) >= kSwipeMin) swipe(dx, dy);
            return;
        }
        tap(p.x0, p.y0, ms);
    }
    void stashHeld() {   // the first free slot (as a click on it, 0x1a194); never the fire
        if (world.held == kFire) { message = "the fire can't go in the satchel"; return; }
        message = world.stow();
    }
    void tap(int x, int y, uint32_t ms) {
        bool again = ms - lastTapMs <= kDoubleTapMs && std::abs(x - lastTapX) <= 16 && std::abs(y - lastTapY) <= 16;
        bool took = lastTapTook;
        lastTapMs = ms; lastTapX = x; lastTapY = y; lastTapTook = false;
        if (again && !took && (anim || talk)) return;   // the second tap of a double tap never skips a scene
        if (inScene()) {
            if (again && took && world.held && !showInventory) {   // double tap: into the satchel
                stashHeld();
                lastTapMs = 0;
                return;
            }
            if (showInventory && topLeft(x, y) && slotAt(x, y) < 0 && !statsScreen && satchelText < 0) {
                showInventory = searching = false;
                return;
            }
            if (!showInventory && !world.specialPlace && topRight(x, y)) { openMenu(4); return; }
        }
        int before = world.held;
        click(x, y);
        lastTapTook = !before && world.held && inScene();
    }
    void swipe(int dx, int dy) {
        if (!inScene() || showInventory || world.specialPlace || world.held) return;
        if (magic()) { rightClick(kW / 2, kH / 2); return; }
        if (!armed()) return;
        // The weapons' zones (0xd in their records) are a left and a right side and a middle,
        // most split in an upper and a lower half: a point well inside the one on that side.
        int tx = kW / 2, ty = kH / 2;
        if (std::abs(dx) >= std::abs(dy)) tx = dx > 0 ? 270 : 50;
        else ty = dy < 0 ? 40 : 160;
        rightClick(tx, ty);
    }

    std::string title() const override {
        if (talk) return talk->title();
        if (anim) return anim->title() + "  (click or Space skips)";
        if (menuPage) {
            static const char* names[] = {"", "main menu", "load a game", "save the game", "game menu", "options"};
            std::string t = std::string("Dragon Lore: ") + names[menuPage];
            if (menuPage == 2 || menuPage == 3) t += " (" + saveDir + "/DRAGON.S1..S4)";
            if (!message.empty()) t += "  " + message;
            return t + "  (Esc goes back)";
        }
        if (showInventory) {
            std::string t = "satchel:";
            for (int i = 0; i < 20; i++)
                if (world.inventory[size_t(i)]) t += " [" + std::to_string(i + 1) + "] " + world.itemName(world.inventory[size_t(i)]);
            if (world.weapon) t += "  | equipped: " + world.itemName(world.weapon);
            if (world.held) t += "  | holding: " + world.itemName(world.held);
            if (!message.empty()) t += "  " + message;
            return t + (searching ? "  (click its objects to take them; right-click closes)"
                                  : "  (click a slot; drop a weapon on yourself to wear it; right-click or I closes)");
        }
        std::string t = locFile;
        if (locNumber) t += " (#" + std::to_string(locNumber) + ")";
        t += "  view " + std::to_string(node + 1) + "/" + std::to_string(loc->nodeCount());
        if (auto nn = navNode()) t += "  facing " + std::to_string(nn->facing);
        if (world.held) t += "  holding " + world.itemName(world.held);
        if (int type = world.monsterType(locNumber); type && size_t(type) <= world.monsterTypes.size())
            t += "  [" + world.monsterTypes[size_t(type - 1)].substr(0, 4) +
                 (actorDraw.visible ? " ahead, depth " + std::to_string(actorDraw.depth) : " not in view") + "; T talks]";
        t += "  life " + std::to_string(world.life) + "/" + std::to_string(world.maxLife);
        if (magic()) t += "  mana " + std::to_string(world.mana) + "/" + std::to_string(world.maxMana);
        else if (armed()) t += "  weapon " + std::to_string(world.weaponClass);
        if (magic() && runeAt(mx, my) >= 0 && !cast.active()) t += "  [rune " + std::to_string(runeAt(mx, my) + 1) + "]";
        else if (actorDraw.hit(mx, my))
            t += actor && actor->state == 13 ? "  [search the body]" : armed() ? "  [attack]"
               : magic() && (runes[0] || runes[1]) ? "  [cast]" : "  [talk to the character]";
        else if (auto h = hotspotAt(mx, my)) t += "  [" + describe(*h) + "]";
        if (!message.empty()) t += "  " + message;
        return t;
    }
};

struct SprView : Mode {
    std::vector<SpriteBank> banks;
    std::string name;
    size_t page = 0;
    std::vector<std::pair<size_t, size_t>> items;  // (bank, sprite)
    SprView(const Bytes& d, std::string n) : name(std::move(n)) {
        std::string up = Resources::normalize(name);
        if (up.size() >= 4 && up.substr(up.size() - 4) == ".BIN") banks = SpriteBank::loadCollection(d);
        else banks.emplace_back(Span(d));
        for (size_t b = 0; b < banks.size(); b++)
            for (size_t i = 0; i < banks[b].size(); i++) items.push_back({b, i});
    }
    size_t perPage = 1;
    void key(SDL_Keycode k) override {
        if (k == SDLK_RIGHT && (page + 1) * perPage < items.size()) page++;
        if (k == SDLK_LEFT && page) page--;
    }
    // Small banks (palette entries 0..15 only, as in CURSOR.BIN) each get their
    // own 16-colour slot so their palettes don't overwrite one another.
    static bool smallPalette(const SpriteBank& b) {
        for (int i = 16; i < 256; i++)
            if (b.palette().set[size_t(i)]) return false;
        return true;
    }
    void render(Screen& s) override {
        s.clear();
        s.pal = Palette();
        int x = 2, y = 2, rowH = 0, slots = 0;
        size_t count = 0;
        std::vector<int> base(banks.size(), -1);
        Bytes tmp;
        for (size_t k = page * perPage; k < items.size(); k++) {
            auto [b, i] = items[k];
            const Sprite& sp = banks[b][i];
            if (x + sp.w > kW - 2) { x = 2; y += rowH + 2; rowH = 0; }
            if (y + sp.h > kH - 2) break;
            const uint8_t* px = sp.pixels.data();
            if (banks.size() > 1 && smallPalette(banks[b])) {
                if (base[b] < 0) {
                    if (slots == 15) break;  // palette full: rest goes on the next page
                    base[b] = 16 * ++slots;
                    for (int c = 1; c < 16; c++)
                        if (banks[b].palette().set[size_t(c)]) {
                            const uint8_t* rgb = &banks[b].palette().rgb[size_t(c) * 3];
                            s.pal.put(base[b] + c, rgb[0] >> 2, rgb[1] >> 2, rgb[2] >> 2);
                        }
                }
                tmp = sp.pixels;
                for (auto& v : tmp) v = v ? uint8_t(base[b] + (v & 15)) : 0;
                px = tmp.data();
            } else {
                s.pal.merge(banks[b].palette());
            }
            s.blit(px, x, y, sp.w, sp.h, true);
            x += sp.w + 2;
            rowH = std::max(rowH, sp.h);
            count++;
        }
        s.pal.put(0, 8, 8, 12);  // page background
        if (page == 0) perPage = std::max<size_t>(count, 1);
    }
    std::string title() const override {
        return name + "  " + std::to_string(items.size()) + " sprites, page " + std::to_string(page + 1);
    }
};

struct SoundView : Mode {
    std::string name;
    std::vector<std::shared_ptr<const Pcm>> clips;
    size_t idx = 0;
    Mixer* mixer;
    SoundView(const Bytes& d, std::string n, Mixer* m) : name(std::move(n)), mixer(m) {
        if (d.size() >= 20 && std::memcmp(d.data(), "Creative", 8) == 0) clips.push_back(std::make_shared<Pcm>(decodeVoc(d)));
        else
            for (auto& b : readSoundBank(d)) clips.push_back(std::make_shared<Pcm>(decodeVoc(b)));
        if (mixer && !clips.empty()) mixer->play(clips[0], 127);
    }
    void key(SDL_Keycode k) override {
        if (clips.empty()) return;
        if (k == SDLK_RIGHT) idx = (idx + 1) % clips.size();
        if (k == SDLK_LEFT) idx = (idx + clips.size() - 1) % clips.size();
        if (mixer && (k == SDLK_RIGHT || k == SDLK_LEFT || k == SDLK_SPACE)) mixer->play(clips[idx], 127);
    }
    void render(Screen& s) override { s.clear(); }
    std::string title() const override {
        if (clips.empty()) return name;
        const Pcm& p = *clips[idx];
        char buf[128];
        std::snprintf(buf, sizeof buf, "  clip %zu/%zu  %d Hz  %.2f s  (Space replays)", idx + 1, clips.size(), p.rate,
                      double(p.samples.size()) / p.rate);
        return name + buf;
    }
};

void usage() {
    std::fprintf(stderr,
                 "usage: dlview [--archive DRAGON1]... [--data DIR]... [--scale N]\n"
                 "              [--shot FILE.bmp --after N] COMMAND [NAME]\n"
                 "              [--click X,Y]... [--key NAME]... COMMAND [NAME]\n"
                 "              [--save DRAGON.Sn]\n"
                 "commands: game | list [TEXT] | play NAME | loc NAME | walk [NAME] | talk C [L] | spr NAME | sound NAME |\n"
                 "          save FILE | run COND.xxx N | actors LOC.KFG | fight LOC.KFG [--weapon N | --spell N]\n");
}

}  // namespace

// dlview's main; with gameMode (the dragonlore program) the window is the game's: a fixed
// title, and fullscreen if asked.
int dlviewMain(int argc, char** argv, bool gameMode, bool fullscreen) {
    Resources res;
    int scale = 3, after = 0;
    std::string shot, cmd, arg, arg2, savePath;
    int holdObject = 0;
    int weaponOption = -1, spellsOption = -1, spellOption = 0;
    std::string saveTo, saveDir;
    bool startMenu = false;
    bool barsOption = false;
    bool steadyOption = false, noDamageOption = false, fadeOption = false, touchOption = false, outlinesOption = false, turnOption = false, autoOption = false;
    int mapOption = 0;
    int sidesOption = -1;
    int scaleOption = 0;
    bool smoothOption = true;
    std::string gotoOption;   // --goto LOCATION[:VIEW]
    std::vector<int> giveOptions;   // --give OBJECT (with --goto)
    std::vector<std::pair<int, int>> globalOptions;   // --global N=V (test: a script variable, 1-based)
    struct Input { bool isKey; int x, y; std::string key; int wait = -1; char gesture = 0; int x2 = 0, y2 = 0; };   // wait >= 0: run steps
    std::vector<Input> inputs;  // --click / --key / --wait, applied in order (headless)
    try {
        for (int i = 1; i < argc; i++) {
            std::string a = argv[i];
            auto value = [&]() -> std::string {
                if (i + 1 >= argc) throw std::runtime_error("missing value for " + a);
                return argv[++i];
            };
            if (a == "--archive") res.addArchive(value());
            else if (a == "--data") res.addDirectory(value());
            else if (a == "--scale") scale = std::max(1, std::atoi(value().c_str()));
            else if (a == "--shot") shot = value();
            else if (a == "--save") savePath = value();
            else if (a == "--hold") holdObject = std::atoi(value().c_str());
            else if (a == "--weapon") weaponOption = std::atoi(value().c_str());
            else if (a == "--spells") spellsOption = int(std::strtol(value().c_str(), nullptr, 0));
            else if (a == "--spell") spellOption = std::atoi(value().c_str());
            else if (a == "--save-to") saveTo = value();
            else if (a == "--save-dir") saveDir = value();
            else if (a == "--menu") startMenu = true;
            else if (a == "--bars") barsOption = true;
            else if (a == "--better-enemies" || a == "--steady-foes") steadyOption = true;
            else if (a == "--no-damage") noDamageOption = true;
            else if (a == "--fade") fadeOption = true;
            else if (a == "--touch") touchOption = true;
            else if (a == "--clean-outlines") outlinesOption = true;
            else if (a == "--autosave") autoOption = true;
            else if (a == "--map") mapOption = std::max(mapOption, 1);
            else if (a == "--mini-map") mapOption = 2;
            else if (a == "--smooth-turning") turnOption = true;
            else if (a == "--wide-screen") {
                std::string v = value();
                sidesOption = v == "black" ? 0 : v == "blurred" ? 1 : v == "decorative" ? 2 : v == "wide" || v == "wide-view" ? 3 : -2;
                if (sidesOption == -2) { std::fprintf(stderr, "--wide-screen: black, blurred, decorative or wide\n"); return 1; }
            }
            else if (a == "--smooth-scaling") scaleOption = 1;
            else if (a == "--sharp-scaling") scaleOption = 2;
            else if (a == "--ai-scaling") scaleOption = 3;
            else if (a == "--no-smooth") smoothOption = false;
            else if (a == "--goto") gotoOption = value();
            else if (a == "--give") giveOptions.push_back(std::atoi(value().c_str()));
            else if (a == "--global") {
                int n = 0, v = 0;
                if (std::sscanf(value().c_str(), "%d=%d", &n, &v) != 2) throw std::runtime_error("--global wants N=V");
                globalOptions.push_back({n, v});
            }
            else if (a == "--after") after = std::max(0, std::atoi(value().c_str()));
            else if (a == "--click") {
                int x = 0, y = 0;
                if (std::sscanf(value().c_str(), "%d,%d", &x, &y) != 2) throw std::runtime_error("--click wants X,Y");
                inputs.push_back({false, x, y, {}});
            } else if (a == "--rclick") {
                int x = 0, y = 0;
                if (std::sscanf(value().c_str(), "%d,%d", &x, &y) != 2) throw std::runtime_error("--rclick wants X,Y");
                inputs.push_back({true, x, y, "\x01right"});
            } else if (a == "--tap" || a == "--dtap" || a == "--press") {
                int x = 0, y = 0;
                if (std::sscanf(value().c_str(), "%d,%d", &x, &y) != 2) throw std::runtime_error(a + " wants X,Y");
                Input in{false, x, y, {}};
                in.gesture = a == "--tap" ? 't' : a == "--dtap" ? 'd' : 'p';
                inputs.push_back(in);
            } else if (a == "--swipe" || a == "--drag") {
                Input in{false, 0, 0, {}};
                if (std::sscanf(value().c_str(), "%d,%d,%d,%d", &in.x, &in.y, &in.x2, &in.y2) != 4)
                    throw std::runtime_error(a + " wants X,Y,X2,Y2");
                in.gesture = a == "--swipe" ? 's' : 'g';
                inputs.push_back(in);
            } else if (a == "--key") {
                inputs.push_back({true, 0, 0, value()});
            } else if (a == "--wait") {
                inputs.push_back({false, 0, 0, {}, std::max(0, std::atoi(value().c_str()))});
            }
            else if (cmd.empty()) cmd = a;
            else if (arg.empty()) arg = a;
            else arg2 = a;
        }
    } catch (std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 2;
    }
    if (cmd.empty()) { usage(); return 2; }

    std::unique_ptr<SaveGame> save;
    if (!savePath.empty() || cmd == "save") {
        std::string path = savePath.empty() ? arg : savePath;
        std::ifstream in(path, std::ios::binary);
        if (!in) { std::fprintf(stderr, "cannot open %s\n", path.c_str()); return 1; }
        Bytes b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        try {
            save = std::make_unique<SaveGame>(SaveGame::parse(b));
        } catch (std::exception& e) {
            std::fprintf(stderr, "%s: %s\n", path.c_str(), e.what());
            return 1;
        }
    }
    if (cmd == "save") {
        World w = World::load(res);
        std::printf("location %d %s, view %d\n", save->location(), w.locationName(save->location()).c_str(), save->view());
        std::printf("equipped %d %s (value %d, class %d)\n", save->weapon(), w.itemName(save->weapon()).c_str(),
                    save->weaponValue(), save->weaponClass());
        std::printf("satchel:");
        for (size_t i = 0; i < save->inventory.size(); i++)
            if (save->inventory[i]) std::printf(" [%zu] %s", i + 1, w.itemName(save->inventory[i]).c_str());
        std::printf("\n%zu objects, %zu globals\n", save->objects.size(), save->globals.size());
        return 0;
    }
    if (cmd == "objects") {
        World w = World::load(res);
        for (size_t i = 0; i < w.items.size(); i++) std::printf("%3zu %s\n", i + 1, w.items[i].c_str());
        return 0;
    }
    if (cmd == "locations") {
        // Every location: number, name, its character, and how many views if its KFG is here
        // (the names --goto takes).
        World w = World::load(res);
        for (size_t i = 0; i < w.locations.size(); i++) {
            int l = int(i) + 1;
            std::string kfg = w.kfgName(l), name = kfg.substr(0, kfg.find('.'));
            int t = w.monsterType(l);
            std::string who = t >= 1 && size_t(t) <= w.monsterTypes.size() ? w.monsterTypes[size_t(t - 1)].substr(0, 4) : "";
            std::string views = "not here";
            if (auto d = res.tryLoad(kfg)) {
                try { views = std::to_string(Location(std::move(*d)).nodeCount()) + " views"; } catch (std::exception&) { views = "unreadable"; }
            }
            std::printf("%3d %-5s %-5s %s\n", l, name.c_str(), who.c_str(), views.c_str());
        }
        return 0;
    }
    if (cmd == "ambience") {
        // A location's music and background sounds, then which play over the first seconds
        // (same report as tools/ambience.py): the game's dice, 10 ticks of the 200 Hz timer a step.
        World w = World::load(res);
        auto ab = res.tryLoad("AMBI.BIN");
        if (!ab) { std::printf("AMBI.BIN not available\n"); return 1; }
        auto all = parseAmbience(*ab);
        int ln = w.locationNumber(Resources::normalize(arg));
        if (ln < 1 || size_t(ln) > all.size()) { std::printf("unknown location %s\n", arg.c_str()); return 1; }
        const AmbienceLocation& L = all[size_t(ln - 1)];
        std::printf("location %d: %s\n", ln, L.empty() ? "no sounds (keeps the previous ambience)" : "");
        std::vector<int> lengths(48, -1);   // ticks, -1 = not available
        for (size_t i = 0; i < 48; i++) {
            if (L.names[i].empty()) continue;
            std::string f = "SD\\" + L.names[i];
            auto d = res.tryLoad(f);
            if (d) try { Pcm p = decodeVoc(*d); lengths[i] = int(int64_t(p.samples.size()) * 200 / p.rate); } catch (std::exception&) {}
            std::printf("  sound %zu %s %s\n", i + 1, L.names[i].c_str(),
                        lengths[i] < 0 ? "(not available)" : (std::to_string(lengths[i]) + " ticks").c_str());
        }
        for (int c = 0; c < 4; c++) {
            const auto& ch = L.channels[c];
            std::printf("  channel %d: %s, handler %d, off %d, every %d ticks, bytes %d %d:", c + 1,
                        ch.kind == 1 ? "random" : "sequence", ch.handler, ch.off, ch.interval, ch.flag1, ch.byte4);
            for (size_t k = 0; k < ch.entries.size(); k++)
                if (ch.entries[k].sound) std::printf(" %zu:%d/%d/%d", k, ch.entries[k].sound, ch.entries[k].volume, ch.entries[k].extra);
            std::printf("\n");
        }
        if (L.empty()) return 0;
        int seconds = arg2.empty() ? 60 : std::atoi(arg2.c_str());
        Rng rng;
        int now = 0, lastId = 0;
        std::map<int, int> ends;   // id -> end tick
        AmbienceHost host;
        host.random = [&](int n) { return rng.next(n); };
        host.play = [&](int snd, int vol) {
            if (snd < 1 || snd > 48 || lengths[size_t(snd - 1)] < 0) return 0;
            ends[++lastId] = now + lengths[size_t(snd - 1)];
            std::printf("  tick %d: %s volume %d\n", now, L.names[size_t(snd - 1)].c_str(), vol);
            return lastId;
        };
        host.playing = [&](int id) { auto it = ends.find(id); return it != ends.end() && now < it->second; };
        host.stop = [&](int id) { ends.erase(id); };
        AmbiencePlayer player;
        player.enter(L, host);
        for (now = 0; now <= seconds * 200; now++) player.update(now, host);   // every tick: the game updates it on each pass of its main loop
        return 0;
    }
    if (cmd == "fight") {
        // Blow-by-blow fight with the location's character, using the game's dice
        // (same report as tools/combat.py).
        World w = World::load(res);
        if (save) w.applySave(*save);
        if (weaponOption >= 0) w.weaponClass = weaponOption;
        int ln = w.locationNumber(Resources::normalize(arg));
        if (!w.monsterType(ln)) { std::printf("nobody to fight in %s\n", arg.c_str()); return 0; }
        Foe f = Foe::of(w, ln);
        Rng rng;
        int wc = w.weaponClass;
        bool hasW = wc >= 1 && size_t(wc) <= w.weapons.size();
        std::printf("player life %d/%d skill %d weapon %d (damage %d, reach %d); %s life %d skill %d\n", w.life,
                    w.maxLife, w.skill, wc, hasW ? w.weapons[size_t(wc - 1)][1] : 0, hasW ? w.weapons[size_t(wc - 1)][3] : 0,
                    w.monsterTypes[size_t(w.monsterType(ln) - 1)].c_str(), f.life, f.skill);
        for (int round = 1; round <= 30; round++) {
            std::printf("round %d:", round);
            if (spellOption) {
                // Runes (5 mana each), the spell's cost, then the spell's roll and damage.
                auto rn = spellRunes(spellOption);
                int runeCost = 5 * int((rn[0] != 0) + (rn[1] != 0) + (rn[2] != 0));
                if (w.mana < runeCost) { std::printf(" out of mana\n"); break; }
                w.mana -= runeCost;
                if (!paySpell(rng, w, spellOption)) {
                    std::printf(" not enough mana (mana %d)", w.mana);
                } else if (spellHits(rng, w, ln)) {
                    int d = spellDamage(rng, w, spellOption);
                    f.life = std::max(0, f.life - d);
                    std::printf(" spell hits -%d (foe %d, mana %d)", d, f.life, w.mana);
                } else {
                    std::printf(" resisted (mana %d)", w.mana);
                }
            } else if (playerHits(rng, w, f)) {
                int d = playerDamage(rng, w);
                f.life = std::max(0, f.life - d);
                std::printf(" you hit -%d (foe %d)", d, f.life);
            } else {
                std::printf(" you miss");
            }
            if (f.life <= 0) { std::printf("; the foe dies\n"); break; }
            if (foeHits(rng, w, f)) {
                int d = foeDamage(rng, w, f, ln);
                w.life -= d;
                std::printf(", foe hits -%d (life %d)", d, w.life);
            } else {
                std::printf(", foe misses");
            }
            if (w.life <= 0) { std::printf("; you die\n"); break; }
            std::printf("\n");
        }
        std::printf("rng seed %u, maximum life %d, maximum skill %d, mana %d/%d\n", rng.seed, w.maxLife, w.maxSkill,
                    w.mana, w.maxMana);
        return 0;
    }
    if (cmd == "actors") {
        // Where the location's character stands in each view (same report as tools/actors.py).
        World w = World::load(res);
        Location loc(res.load(arg));
        std::string base = Resources::normalize(arg);
        if (base.find_last_of("\\/") != std::string::npos) base = base.substr(base.find_last_of("\\/") + 1);
        base = base.substr(0, base.find('.'));
        int ln = w.locationNumber(Resources::normalize(arg));
        LocationPaths paths = LocationPaths::read(loc);
        std::printf("%s: location %d, scale %d, paths [", base.c_str(), ln, paths.scale);
        for (int k = 0; k < 5; k++) std::printf("%s%zu", k ? ", " : "", paths.paths[k].size());
        std::printf("]\n");
        int type = w.monsterType(ln);
        if (!type || size_t(type) > w.monsterTypeRecords.size()) return 0;
        auto t = res.tryLoad("TRIG");
        Trig trig(t ? &*t : nullptr);
        const Bytes& rec = w.monsterTypeRecords[size_t(type - 1)];
        Actor a = Actor::fromRecord(w.monsters[size_t(ln - 1)], paths);
        std::printf(" type %d %s at %d,%d height %d state %d anim %d facing %d\n", type,
                    w.monsterTypes[size_t(type - 1)].c_str(), a.x, a.z, a.height, a.state,
                    animationForState(a.state), a.facing);
        std::unique_ptr<Hnm> hnm;
        if (auto d = res.tryLoad("MO\\" + w.monsterTypes[size_t(type - 1)])) hnm = std::make_unique<Hnm>(std::move(*d));
        const auto& nav = loc.navigation();
        for (size_t n = 0; n < nav.size(); n++) {
            Camera cam = cameraFor(nav[n], paths);
            int lat, depth;
            toCamera(trig, cam, a.x, a.z, lat, depth);
            if (!(depth > kNear && depth <= kFar)) continue;
            int fr = a.frame(rec, cam.facing);
            std::printf("  view %zu: camera (%d, %d, %d, %d) lateral %d depth %d frame %d", n + 1, cam.x, cam.z,
                        cam.height, cam.facing, lat, depth, fr);
            if (hnm && fr >= 1 && size_t(fr) <= hnm->frameCount()) {
                Image f = hnm->frame(size_t(fr - 1));
                ScreenBox b = project(lat, depth, a.height, cam.height, f.x, f.y, f.w, f.h);
                auto cols = scaleColumns(depth, b.w, f.w), rows = scaleRows(depth, b.h, f.h);
                uint32_t h = 0x811c9dc5;
                for (int r : rows)
                    for (int c : cols) h = (h ^ f.pixels[size_t(r * f.w + c)]) * 0x01000193u;
                std::printf(" box (%d, %d, %zu, %zu) %08x", b.x, b.y, cols.size(), rows.size(), h);
            }
            std::printf("\n");
        }
        return 0;
    }
    if (cmd == "run") {
        // Run one script against the starting state (or a save) and report what changed.
        World w = World::load(res);
        if (save) w.applySave(*save);
        for (auto& x : w.scriptWarnings) std::printf("note: %s\n", x.c_str());
        std::string f = Resources::normalize(arg);
        std::vector<Script> other;
        const std::vector<Script>* scripts = f == "COND.POR" ? &w.doorScripts : f == "COND.BLK" ? &w.blockScripts
                                           : f == "COND.VID" ? &w.videoScripts : f == "COND.OBJ" ? &w.objectScripts : nullptr;
        if (!scripts)
            if (auto b = res.tryLoad(f)) {  // other script files (COND.ARM, COND*.MON, ...)
                other = parseScripts(*b);
                scripts = &other;
            }
        int n = std::atoi(arg2.c_str());
        if (!scripts || n < 1 || size_t(n) > scripts->size()) {
            std::fprintf(stderr, "usage: dlview [--save F] [--hold OBJECT] run COND.POR|COND.BLK|COND.VID|COND.OBJ NUMBER\n"
                                 "(%s has %zu scripts)\n", arg.c_str(), scripts ? scripts->size() : size_t(0));
            return 2;
        }
        if (holdObject) w.hold(holdObject);
        std::printf("%s script %d:\n", f.c_str(), n);
        for (auto& rule : (*scripts)[size_t(n - 1)]) {
            std::printf("  if %s:\n", describeOp(rule.cond, false).c_str());
            for (auto& a : rule.actions) std::printf("      %s\n", describeOp(a, true).c_str());
        }
        World before = w;
        ScriptResult r = runScript(*scripts, n, w);
        std::printf("result: %s%s\n", r.matched ? "a rule ran" : "no rule ran", r.skipDefault ? ", default action skipped" : "");
        for (auto& l : r.log) std::printf("  did: %s\n", l.c_str());
        for (auto& e : r.events) {
            if (e.kind == 'A') std::printf("  animation %d %s\n", e.a, w.animationFile(e.a).c_str());
            else {
                std::string t = e.a >= 1 && size_t(e.a) <= w.dialogue.size() && e.b >= 1 && size_t(e.b) <= w.dialogue[size_t(e.a - 1)].size()
                                    ? w.dialogue[size_t(e.a - 1)][size_t(e.b - 1)].text : "?";
                std::string who = e.a >= 1 && size_t(e.a) <= w.heads.size() ? w.heads[size_t(e.a - 1)].lip : "?";
                std::printf("  character %d (%s) says line %d:%s\n", e.a, who.c_str(), e.b, t.c_str());
            }
        }
        if (r.gotoLocation || r.gotoView)
            std::printf("  go to location %d %s view %d\n", r.gotoLocation, w.locationName(r.gotoLocation).c_str(), r.gotoView);
        for (size_t i = 0; i < w.objects.size(); i++)
            if (w.objects[i][0] != before.objects[i][0])
                std::printf("  object %zu %s: state %d -> %d\n", i + 1, w.itemName(int(i + 1)).c_str(), before.objects[i][0], w.objects[i][0]);
        auto tableDiff = [&](const char* what, const StateTable& a, const StateTable& b) {
            for (size_t l = 0; l < a.size() && l < b.size(); l++)
                for (size_t e = 0; e < a[l].size() && e < b[l].size(); e++)
                    if (a[l][e][0] != b[l][e][0] || (a[l][e].size() > 4 && a[l][e][4] != b[l][e][4]))
                        std::printf("  %s %zu of location %zu %s: state %d -> %d\n", what, e + 1, l + 1,
                                    w.locationName(int(l + 1)).c_str(), a[l][e][0], b[l][e][0]);
        };
        tableDiff("door", before.doors, w.doors);
        tableDiff("obstacle", before.blocks, w.blocks);
        tableDiff("VID", before.videos, w.videos);
        for (size_t i = 0; i < w.globals.size(); i++)
            if (w.globals[i] != before.globals[i]) std::printf("  global %zu: %d -> %d\n", i + 1, before.globals[i], w.globals[i]);
        if (w.held != before.held) std::printf("  on the cursor: object %d -> %d\n", before.held, w.held);
        if (w.inventory != before.inventory) std::printf("  satchel changed\n");
        if (w.life != before.life) std::printf("  life %d -> %d\n", before.life, w.life);
        if (w.balance != before.balance) std::printf("  balance? %d -> %d\n", before.balance, w.balance);
        return 0;
    }
    if (cmd == "list") {
        std::string filter = Resources::normalize(arg);
        for (auto& n : res.list())
            if (filter.empty() || n.find(filter) != std::string::npos) std::printf("%s\n", n.c_str());
        return 0;
    }
    if (arg.empty() && !(cmd == "walk" && save) && cmd != "game") { usage(); return 2; }

    bool headless = !shot.empty();
    gWaitForFocal = headless;
    if (headless) SDL_SetHint(SDL_HINT_AUDIODRIVER, "dummy");
    if (SDL_Init(headless ? (std::getenv("SDL_AUDIODRIVER") ? SDL_INIT_AUDIO : 0) : (SDL_INIT_VIDEO | SDL_INIT_AUDIO)) != 0) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    std::unique_ptr<Mixer> mixer;
    if (!headless || std::getenv("SDL_AUDIODRIVER")) {   // headless: only with a driver named (tests)
        mixer = std::make_unique<Mixer>();
        if (!mixer->open()) { std::fprintf(stderr, "no audio: %s\n", SDL_GetError()); mixer.reset(); }
    }

    std::unique_ptr<Mode> mode;
    try {
        Bytes data = (arg.empty() || cmd == "talk") ? Bytes() : res.load(arg);
        std::string name = Resources::normalize(arg);
        if (cmd == "play") {
            if (Hnm4::detect(data)) mode = std::make_unique<PlayHnm4>(std::move(data), name, res, mixer.get());
            else mode = std::make_unique<PlayOld>(std::move(data), name);
        } else if (cmd == "loc") mode = std::make_unique<LocView>(std::move(data), name);
        else if (cmd == "game") {   // as the game starts: the intro, then the main menu
            World tmp = World::load(res);
            std::string kfg = tmp.kfgName(tmp.startLocation ? tmp.startLocation : 54);
            auto w = std::make_unique<Walk>(res, kfg, mixer.get(), nullptr);
            if (!saveDir.empty()) w->saveDir = saveDir;
            if (!saveTo.empty()) w->savePath = saveTo;
            w->loadPortOptions();   // DLPORT.CFG, then the command line's switches on top
            if (barsOption) w->optBars = true;
            if (steadyOption) w->optSteady = true;
            if (noDamageOption) w->optNoDamage = true;
            if (fadeOption) w->optFade = true;
            if (touchOption) w->optTouch = true;
            if (outlinesOption) w->optOutlines = true;
            if (autoOption) w->optAuto = true;
            if (mapOption) w->optMap = mapOption;
            if (turnOption) w->optTurn = true;
            if (sidesOption >= 0) w->optSides = sidesOption;
            if (scaleOption) w->optScaling = scaleOption;
            if (!gotoOption.empty()) {   // --goto: a new game there, no intro or menu
                int l = 0, v = 0;
                std::string g = gotoOption, view;
                if (auto c = g.find(':'); c != std::string::npos) { view = g.substr(c + 1); g = g.substr(0, c); }
                for (auto& ch : g) ch = char(std::toupper(static_cast<unsigned char>(ch)));
                if (!g.empty() && std::all_of(g.begin(), g.end(), ::isdigit)) l = std::atoi(g.c_str());
                else l = tmp.locationNumber(g.find('.') == std::string::npos ? g + ".KFG" : g);
                v = view.empty() ? 1 : std::atoi(view.c_str());
                if (!l) { std::fprintf(stderr, "--goto: unknown location %s\n", gotoOption.c_str()); return 2; }
                w->startNewGameAt(l, v);
                for (int o : giveOptions) {   // --give: into the first free satchel slot, state 1
                    if (o < 1 || size_t(o) > w->world.objects.size()) continue;
                    for (auto& slot : w->world.inventory)
                        if (!slot) { slot = uint8_t(o); w->world.objects[size_t(o - 1)][0] = 1; break; }
                }
                if (weaponOption >= 0) w->world.weaponClass = weaponOption;   // test: a weapon in hand
                if (holdObject) w->world.hold(holdObject);   // test: an object on the cursor
                for (auto [n, v] : globalOptions)
                    if (n >= 1 && size_t(n) <= w->world.globals.size()) w->world.globals[size_t(n - 1)] = uint16_t(v);
            } else {
                w->openMenu(1);
                w->playBoot();
            }
            mode = std::move(w);
        }
        else if (cmd == "walk") {
            auto w = std::make_unique<Walk>(res, name, mixer.get(), save.get());
            if (weaponOption >= 0) w->world.weaponClass = weaponOption;   // test: a weapon in hand
            if (spellsOption >= 0) w->world.globals[14] = uint16_t(spellsOption);   // test: known spells
            for (auto [n, v] : globalOptions)
                if (n >= 1 && size_t(n) <= w->world.globals.size()) w->world.globals[size_t(n - 1)] = uint16_t(v);
            if (!saveTo.empty()) w->savePath = saveTo;
            if (!saveDir.empty()) w->saveDir = saveDir;
            w->loadPortOptions();   // DLPORT.CFG, then the command line's switches on top
            if (barsOption) w->optBars = true;
            if (steadyOption) w->optSteady = true;
            if (noDamageOption) w->optNoDamage = true;
            if (fadeOption) w->optFade = true;
            if (touchOption) w->optTouch = true;
            if (outlinesOption) w->optOutlines = true;
            if (autoOption) w->optAuto = true;
            if (mapOption) w->optMap = mapOption;
            if (turnOption) w->optTurn = true;
            if (sidesOption >= 0) w->optSides = sidesOption;
            if (scaleOption) w->optScaling = scaleOption;
            w->optSmooth = smoothOption;
            if (holdObject) w->world.hold(holdObject);   // test: an object on the cursor
            if (startMenu) w->openMenu(1);
            mode = std::move(w);
        }
        else if (cmd == "talk") {
            static World tw;  // outlives the mode
            tw = World::load(res);
            int c = std::atoi(arg.c_str()), l = std::atoi(arg2.c_str());
            std::vector<std::pair<int, int>> ls;
            if (c >= 1 && size_t(c) <= tw.dialogue.size())
                for (size_t i = 0; i < tw.dialogue[size_t(c - 1)].size(); i++)
                    if (l == 0 || int(i + 1) == l) ls.push_back({c, int(i + 1)});
            if (ls.empty()) throw std::runtime_error("no such character/line (" + std::to_string(tw.dialogue.size()) + " characters)");
            mode = std::make_unique<Talk>(res, tw, mixer.get(), std::move(ls));
        }
        else if (cmd == "spr") mode = std::make_unique<SprView>(data, name);
        else if (cmd == "sound") mode = std::make_unique<SoundView>(data, name, mixer.get());
        else { usage(); return 2; }
    } catch (std::exception& e) {
        std::fprintf(stderr, "%s: %s\n", arg.empty() ? cmd.c_str() : arg.c_str(), e.what());
        return 1;
    }

    Screen screen;
    std::vector<uint32_t> argb(kW * kH);
    Fader fader;

    if (headless) {
        int shotE = 0;   // test: DLVIEW_ASPECT=16:9 shoots as wide as that screen would show
        std::vector<uint32_t> shotWide;
        if (const char* asp = std::getenv("DLVIEW_ASPECT"); asp && mode->sidesKept()) {
            int aw = 16, ah = 9;
            std::sscanf(asp, "%d:%d", &aw, &ah);
            shotE = std::max(0, (int(std::lround(double(kH * 6 / 5) * aw / ah)) - kW) / 2);
        }
        // With fades on, every step is rendered so the fade runs as it would in the window.
        std::unique_ptr<BigFrame> bigFrame;
        if (mode->scaling() == 3) bigFrame = std::make_unique<BigFrame>();
        auto stepShown = [&]() {
            mode->step();
            if (!mode->fades()) return;
            mode->render(screen);
            screen.toArgb(argb.data());
            double sps = mode->stepsPerSecond();
            if (bigFrame) {
                mode->postProcess(argb.data(), sps > 0 ? 1.0 / sps : 0.0);
                WideSides::present(*mode, fader, argb.data(), shotWide, shotE, false, 0);
                bigFrame->make(*mode, shotE ? shotWide.data() : argb.data(), shotE, true, sps > 0 ? 1.0 / sps : 0.0);
                return;
            }
            WideSides::present(*mode, fader, argb.data(), shotWide, shotE, true, sps > 0 ? 1.0 / sps : 0.0);
        };
        try {
            for (auto& in : inputs) {
                if (in.wait >= 0) { for (int i = 0; i < in.wait; i++) stepShown(); continue; }
                if (in.gesture) {   // touch gestures, on a pretend clock in milliseconds
                    static uint32_t ms = 10000;
                    ms += 1000;
                    int x = in.x, y = in.y;
                    switch (in.gesture) {
                    case 'd': mode->pointerDown(x, y, ms); mode->pointerUp(x, y, ms + 60); ms += 150; [[fallthrough]];
                    case 't': mode->pointerDown(x, y, ms); mode->pointerUp(x, y, ms + 60); break;
                    case 'p': mode->pointerDown(x, y, ms); mode->pointerTick(ms + 500); mode->pointerUp(x, y, ms + 550); break;
                    case 's':
                        mode->pointerDown(x, y, ms);
                        mode->pointerMove((x + in.x2) / 2, (y + in.y2) / 2, ms + 60);
                        mode->pointerUp(in.x2, in.y2, ms + 120);
                        break;
                    case 'g':
                        mode->pointerDown(x, y, ms);
                        mode->pointerTick(ms + 500);
                        mode->pointerMove((x + in.x2) / 2, (y + in.y2) / 2, ms + 600);
                        mode->pointerUp(in.x2, in.y2, ms + 700);
                        break;
                    }
                    continue;
                }
                if (!in.isKey) { mode->click(in.x, in.y); continue; }
                if (in.key == "\x01right") { mode->rightClick(in.x, in.y); continue; }
                SDL_Keycode k = SDL_GetKeyFromName(in.key.c_str());
                if (k == SDLK_UNKNOWN) throw std::runtime_error("unknown key name: " + in.key);
                mode->key(k);
            }
            for (int i = 0; i < after; i++) stepShown();
            if (const char* r = std::getenv("DLVIEW_REACH"); r && shotE > 0)   // test: the pointer this far out
                mode->pointerReach(std::clamp(std::atoi(r), -shotE, kW + shotE - 1));
            mode->render(screen);
        } catch (std::exception& e) {
            std::fprintf(stderr, "%s\n", e.what());
            return 1;
        }
        screen.toArgb(argb.data());
        if (const char* tt = std::getenv("DLVIEW_TURN_T")) {   // test: a turn this far in (seconds)
            mode->postProcess(argb.data(), std::atof(tt));
            mode->render(screen);
            screen.toArgb(argb.data());
            mode->postProcess(argb.data(), 0);
        }
        if (bigFrame) {
            if (!std::getenv("DLVIEW_TURN_T")) mode->postProcess(argb.data(), 0);
            WideSides::present(*mode, fader, argb.data(), shotWide, shotE, false, 0);
            int W = (kW + 2 * shotE) * BigFrame::N;
            const uint32_t* px = bigFrame->make(*mode, shotE ? shotWide.data() : argb.data(), shotE, mode->fades(), 0);
            SDL_Surface* bs = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<uint32_t*>(px), W, BigFrame::H, 32, W * 4, SDL_PIXELFORMAT_ARGB8888);
            int rc = SDL_SaveBMP(bs, shot.c_str());
            SDL_FreeSurface(bs);
            std::printf("%s\n", mode->title().c_str());
            SDL_Quit();
            return rc == 0 ? 0 : 1;
        }
        if (shotE > 0) {
            if (!std::getenv("DLVIEW_TURN_T")) mode->postProcess(argb.data(), 0);   // as each frame in the window
            if (fader.t >= 0) WideSides::present(*mode, fader, argb.data(), shotWide, shotE, mode->fades(), 0);
            else {
                Fader none;
                WideSides::present(*mode, none, argb.data(), shotWide, shotE, false, 0);
            }
            int W = kW + 2 * shotE;
            SDL_Surface* ws = SDL_CreateRGBSurfaceWithFormatFrom(shotWide.data(), W, kH, 32, W * 4, SDL_PIXELFORMAT_ARGB8888);
            int rc = SDL_SaveBMP(ws, shot.c_str());
            SDL_FreeSurface(ws);
            std::printf("%s\n", mode->title().c_str());
            SDL_Quit();
            return rc == 0 ? 0 : 1;
        }
        if (fader.t >= 0) fader.frame(argb.data(), mode->sceneKey(), mode->fades(), 0);
        mode->miniMap(argb.data(), kW, 0);
        WideSides::pointer(*mode, argb.data(), kW, 0);
        std::unique_ptr<SmoothScaler> big;
        if (mode->scaling()) big = std::make_unique<SmoothScaler>();   // the shot as the window shows it
        SDL_Surface* surf = big ? SDL_CreateRGBSurfaceWithFormatFrom(const_cast<uint32_t*>(big->scale(argb.data(), mode->scaling() >= 2)),
                                      SmoothScaler::kOutW, SmoothScaler::kOutH, 32, SmoothScaler::kOutW * 4, SDL_PIXELFORMAT_ARGB8888)
                                : SDL_CreateRGBSurfaceWithFormatFrom(argb.data(), kW, kH, 32, kW * 4, SDL_PIXELFORMAT_ARGB8888);
        int rc = SDL_SaveBMP(surf, shot.c_str());
        SDL_FreeSurface(surf);
        std::printf("%s\n", mode->title().c_str());
        SDL_Quit();
        return rc == 0 ? 0 : 1;
    }

    int winW = kW * scale, winH = kH * scale * 6 / 5;   // 6/5: original 4:3 aspect
    // test: DLVIEW_WINDOW=WxH opens the window at that size; DLVIEW_WINDOW_SHOT=FILE saves what
    // it shows after 60 frames (as a BMP) and quits
    if (const char* ws = std::getenv("DLVIEW_WINDOW")) std::sscanf(ws, "%dx%d", &winW, &winH);
    const char* windowShot = std::getenv("DLVIEW_WINDOW_SHOT");
    int framesShown = 0;
    SDL_Window* win = SDL_CreateWindow(gameMode ? "Dragon Lore" : "dlview", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       winW, winH,
                                       SDL_WINDOW_RESIZABLE | (fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    SDL_Renderer* ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC) : nullptr;
    if (!ren) { std::fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_RenderSetLogicalSize(ren, kW, kH * 6 / 5);
    if (mode->ownsCursor()) SDL_ShowCursor(SDL_DISABLE);
    SDL_Texture* tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, kW, kH);
    SDL_Texture* bigTex = nullptr;   // smooth scaling: the x3 picture, shown with linear filtering
    std::unique_ptr<SmoothScaler> scaler;
    int sideE = 0;                   // wide screen: game pixels beside the picture on each side
    SDL_Texture* sideTex = nullptr;  // and what fills them
    int sideTexW = 0;
    SDL_ScaleMode sideTexMode = SDL_ScaleModeNearest;
    std::vector<uint32_t> sideBig;   // smooth scaling: the sides scaled
    std::vector<uint32_t> wide;
    std::unique_ptr<BigFrame> bigFrame;   // scaling "AI upscaled": the whole frame, sides included
    SDL_Texture* bigFrameTex = nullptr;
    int bigFrameW = 0;

    Uint64 freq = SDL_GetPerformanceFrequency(), last = SDL_GetPerformanceCounter();
    double acc = 0;
    bool running = true;
    std::string lastTitle;
    if (fullscreen) mode->fullscreenNow(true);   // --fullscreen wins over what was kept
    while (running) {
        if (int want = mode->fullscreenWanted(); want >= 0) {   // the port menu's Full screen
            bool fs = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
            if (bool(want) != fs) SDL_SetWindowFullscreen(win, want ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
        }
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_F11 || (k == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT))) {   // fullscreen on/off
                    bool fs = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(win, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                    mode->fullscreenNow(!fs);
                    continue;
                }
                if (e.key.keysym.sym == SDLK_ESCAPE && !mode->handlesEscape()) running = false;
                try { mode->key(e.key.keysym.sym); }
                catch (std::exception& ex) { std::fprintf(stderr, "%s\n", ex.what()); }
            }
            if (e.type == SDL_FINGERDOWN) {
                mode->fingerSeen();
                if (SDL_GetNumTouchFingers(e.tfinger.touchId) >= 2) mode->secondFinger();
            }
            bool press = e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP;
            if (e.type == SDL_MOUSEMOTION || (press && (e.button.button == SDL_BUTTON_LEFT || e.button.button == SDL_BUTTON_RIGHT))) {
                int lx = e.type == SDL_MOUSEMOTION ? e.motion.x : e.button.x;
                int ly = e.type == SDL_MOUSEMOTION ? e.motion.y : e.button.y;
                int sx = std::clamp(lx - sideE, 0, kW - 1), sy = std::clamp(ly * 5 / 6, 0, kH - 1);  // undo 4:3 stretch
                mode->pointerReach(std::clamp(lx - sideE, -sideE, kW + sideE - 1));
                // Fingers come as the left button (SDL's touch mouse); with touch controls on,
                // the left button goes through the gestures (a mouse can try them too).
                mode->touchInput((e.type == SDL_MOUSEMOTION ? e.motion.which : e.button.which) == SDL_TOUCH_MOUSEID);
                // when it happened, not when it is handled: after a slow frame (a new location
                // being set up) a quick tap would otherwise look like a hold, a right-click
                Uint32 ms = e.type == SDL_MOUSEMOTION ? e.motion.timestamp : e.button.timestamp;
                bool left = press && e.button.button == SDL_BUTTON_LEFT;
                try {
                    if (mode->gestures() && e.type == SDL_MOUSEMOTION) mode->pointerMove(sx, sy, ms);
                    else if (mode->gestures() && left) {
                        if (e.type == SDL_MOUSEBUTTONDOWN) mode->pointerDown(sx, sy, ms);
                        else mode->pointerUp(sx, sy, ms);
                    }
                    else if (e.type == SDL_MOUSEBUTTONUP) {}
                    else if (e.type == SDL_MOUSEMOTION) mode->mouseMove(sx, sy);
                    else if (e.button.button == SDL_BUTTON_RIGHT) mode->rightClick(sx, sy);
                    else mode->click(sx, sy);
                } catch (std::exception& ex) { std::fprintf(stderr, "%s\n", ex.what()); }
            }
        }
        Uint64 now = SDL_GetPerformanceCounter();
        double frameDt = std::min(double(now - last) / freq, 0.1);   // for the fade
        acc += double(now - last) / freq;
        last = now;
        if (acc > 0.25) acc = 0.25;   // after a stall (loading), don't race to catch up
        double sps = mode->stepsPerSecond();
        try {
            mode->pointerTick(SDL_GetTicks());   // touch: a hold
            if (sps > 0)
                while (acc >= 1.0 / sps) { mode->step(); acc -= 1.0 / sps; }
            else acc = 0;
            mode->render(screen);
        } catch (std::exception& ex) {
            std::fprintf(stderr, "%s\n", ex.what());
            running = false;
        }
        if (mode->quitRequested) running = false;
        std::string t = mode->title();
        if (gameMode) t = "Dragon Lore";
        if (t != lastTitle) { SDL_SetWindowTitle(win, t.c_str()); lastTitle = t; }
        screen.toArgb(argb.data());
        mode->postProcess(argb.data(), frameDt);
        {   // a wide screen: the logical width follows the window's shape, the picture centred
            int ow = 0, oh = 0, e = 0;
            SDL_GetRendererOutputSize(ren, &ow, &oh);
            if (mode->sidesKept() && oh > 0) {
                int wl = int(std::lround(double(kH * 6 / 5) * ow / oh));
                if (wl > kW) e = (wl - kW) / 2;
            }
            if (e != sideE) {
                sideE = e;
                SDL_RenderSetLogicalSize(ren, kW + 2 * e, kH * 6 / 5);
                if (sideTex) { SDL_DestroyTexture(sideTex); sideTex = nullptr; }
            }
        }
        const bool whole = mode->scaling() == 3 && sideE <= kW / 2;   // (a screen wider still: as smooth and sharp)
        WideSides::present(*mode, fader, argb.data(), wide, sideE, mode->fades() && !whole, frameDt);
        SDL_RenderClear(ren);
        if (whole) {
            if (!bigFrame) bigFrame = std::make_unique<BigFrame>();
            const int W = (kW + 2 * sideE) * BigFrame::N;
            const uint32_t* px = bigFrame->make(*mode, sideE ? wide.data() : argb.data(), sideE, mode->fades(), frameDt);
            bool fresh = bigFrame->changed;
            if (!bigFrameTex || bigFrameW != W) {
                if (bigFrameTex) SDL_DestroyTexture(bigFrameTex);
                bigFrameTex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, W, BigFrame::H);
                if (bigFrameTex) SDL_SetTextureScaleMode(bigFrameTex, SDL_ScaleModeLinear);
                bigFrameW = W;
                fresh = true;
            }
            if (bigFrameTex && fresh) SDL_UpdateTexture(bigFrameTex, nullptr, px, W * 4);
            if (bigFrameTex) SDL_RenderCopy(ren, bigFrameTex, nullptr, nullptr);
        } else if (bigFrame) {
            bigFrame.reset();
            if (bigFrameTex) SDL_DestroyTexture(bigFrameTex);
            bigFrameTex = nullptr;
        }
        if (whole && bigFrameTex) {}
        else if (sideE > 0) {
            // The sides scaled up as the picture is (so they're as sharp): square pixels, or with
            // smooth scaling the same scaler, run over the 320 columns at each end. Blurred:
            // filtered, it's a blur anyway.
            int W = kW + 2 * sideE;
            bool big = mode->scaling() && mode->sides() != 1 && sideE <= kW;
            int tw = big ? W * 3 : W, th = big ? SmoothScaler::kOutH : kH;
            SDL_ScaleMode sm = mode->sides() == 1 || big ? SDL_ScaleModeLinear : SDL_ScaleModeNearest;
            if (sideTex && (sideTexW != tw || sideTexMode != sm)) { SDL_DestroyTexture(sideTex); sideTex = nullptr; }
            if (!sideTex) {
                sideTex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, tw, th);
                if (sideTex) SDL_SetTextureScaleMode(sideTex, sm);
                sideTexW = tw;
                sideTexMode = sm;
            }
            if (sideTex && big) {
                if (!scaler) scaler = std::make_unique<SmoothScaler>();
                sideBig.resize(size_t(tw) * th);
                std::vector<uint32_t> win(size_t(kW * kH));
                for (int end = 0; end < 2; end++) {
                    int from = end ? W - kW : 0;   // the window's first column in wide
                    for (int y = 0; y < kH; y++) std::memcpy(&win[size_t(y * kW)], &wide[size_t(y * W + from)], kW * 4);
                    const uint32_t* o = scaler->scale(win.data(), mode->scaling() >= 2);
                    // all of it, the picture's columns too: filtering at the side's edge then
                    // blends with the picture, not with nothing (a dark line)
                    for (int y = 0; y < th; y++)
                        std::memcpy(&sideBig[size_t(y) * tw + size_t(3 * from)], o + size_t(y) * SmoothScaler::kOutW, size_t(SmoothScaler::kOutW) * 4);
                }
                SDL_UpdateTexture(sideTex, nullptr, sideBig.data(), tw * 4);
                SDL_RenderCopy(ren, sideTex, nullptr, nullptr);
            } else if (sideTex) {
                SDL_UpdateTexture(sideTex, nullptr, wide.data(), W * 4);
                SDL_RenderCopy(ren, sideTex, nullptr, nullptr);
            }
        }
        SDL_Rect pictureAt{sideE, 0, kW, kH * 6 / 5};
        if (mode->scaling()) {
            if (!scaler) scaler = std::make_unique<SmoothScaler>();
            if (!bigTex) {
                bigTex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                           SmoothScaler::kOutW, SmoothScaler::kOutH);
                if (bigTex) SDL_SetTextureScaleMode(bigTex, SDL_ScaleModeLinear);
            }
        }
        if (whole && bigFrameTex) {}
        else if (mode->scaling() && bigTex) {
            SDL_UpdateTexture(bigTex, nullptr, scaler->scale(argb.data(), mode->scaling() >= 2), SmoothScaler::kOutW * 4);
            SDL_RenderCopy(ren, bigTex, nullptr, &pictureAt);
        } else {
            SDL_UpdateTexture(tex, nullptr, argb.data(), kW * 4);
            SDL_RenderCopy(ren, tex, nullptr, &pictureAt);
        }
        if (windowShot && ++framesShown == 60) {
            int ow = 0, oh = 0;
            SDL_GetRendererOutputSize(ren, &ow, &oh);
            SDL_Surface* sh = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ARGB8888);
            if (sh && SDL_RenderReadPixels(ren, nullptr, SDL_PIXELFORMAT_ARGB8888, sh->pixels, sh->pitch) == 0)
                SDL_SaveBMP(sh, windowShot);
            if (sh) SDL_FreeSurface(sh);
            running = false;
        }
        SDL_RenderPresent(ren);
        SDL_Delay(1);
    }
    if (bigTex) SDL_DestroyTexture(bigTex);
    if (bigFrameTex) SDL_DestroyTexture(bigFrameTex);
    if (sideTex) SDL_DestroyTexture(sideTex);
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    mixer.reset();
    SDL_Quit();
    return 0;
}

#ifndef DL_GAME
int main(int argc, char** argv) { return dlviewMain(argc, argv, false, false); }
#else
#include <filesystem>
// dragonlore: the game itself, as the original starts (the intro, then the main menu).
//   dragonlore [--archive DRAGON1] [--archive DRAGON2] [--data DIR] [--save-dir DIR]
//              [--scale N] [--fullscreen] [--bars] [--better-enemies] [--no-damage] [--fade]
//              [--smooth-scaling | --sharp-scaling | --ai-scaling]
// F1 opens the Enhancement Options menu (not in the original): life and mana bars, enemy
// improvements, no damage, fades between scenes, smooth scaling; the switches above turn them on.
// --goto LOC[:VIEW]: a new game starting at that location (e.g. PONT, or PONT:5, or 3), with no
//   intro; save from the game menu and the save works in the original too.
// With no --archive or --data it looks for DRAGON1 and DRAGON2 next to the program, in the
// current folder and at the root of drives D: to Z: (a mounted CD), and uses the folder it
// found them in for loose files (an installed game's SD\ and others) and the saves.
int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    std::vector<std::string> args = {argv[0]};
    bool haveData = false, fullscreen = false, haveSaveDir = false;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--fullscreen") { fullscreen = true; continue; }
        if (a == "--archive" || a == "--data") haveData = true;
        if (a == "--save-dir") haveSaveDir = true;
        args.push_back(a);
    }
    auto findIn = [](const fs::path& dir, const std::string& name) -> std::string {
        std::error_code ec;
        for (auto& e : fs::directory_iterator(dir, ec)) {
            std::string n = e.path().filename().string();
            std::string up = n;
            for (auto& c : up) c = char(std::toupper(static_cast<unsigned char>(c)));
            if (up == name && e.is_regular_file(ec)) return e.path().string();
        }
        return "";
    };
    std::string foundDir;
    if (!haveData) {
        std::vector<fs::path> dirs;
        std::error_code ec;
        fs::path exe = fs::absolute(fs::path(argv[0]), ec).parent_path();
        dirs.push_back(exe);
        dirs.push_back(fs::current_path(ec));
#ifdef _WIN32
        for (char d = 'D'; d <= 'Z'; d++) dirs.push_back(fs::path(std::string(1, d) + ":\\"));
#endif
        for (auto& d : dirs) {
            bool any = false;
            for (const char* n : {"DRAGON1", "DRAGON2"}) {
                std::string f = findIn(d, n);
                if (f.empty()) continue;
                args.insert(args.begin() + 1, {"--archive", f});
                any = true;
                if (foundDir.empty()) foundDir = d.string();
            }
            (void)any;
        }
        // Loose files win over the archives, as in the game: the program's folder and the
        // current folder (an installed game's files, the saves).
        for (auto& d : {exe, fs::current_path(ec)}) args.insert(args.begin() + 1, {"--data", d.string()});
        if (foundDir.empty() && findIn(exe, "TMP.GAM").empty() && findIn(fs::current_path(ec), "TMP.GAM").empty()) {
            const char* msg = "Dragon Lore's data was not found.\n\n"
                              "Put dragonlore next to the CD archives DRAGON1 and DRAGON2 (or an installed game's "
                              "files), or start it with --archive PATH/DRAGON1 --archive PATH/DRAGON2.";
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Dragon Lore", msg, nullptr);
            std::fprintf(stderr, "%s\n", msg);
            return 1;
        }
    }
    if (!haveSaveDir) {
        std::error_code ec;
        args.push_back("--save-dir");
        args.push_back(fs::current_path(ec).string());
    }
    args.push_back("game");
    std::vector<char*> av;
    for (auto& a : args) av.push_back(a.data());
    return dlviewMain(int(av.size()), av.data(), true, fullscreen);
}
#endif
