#pragma once
// Enhanced, not in the original: the sides of a wide screen (see main.cpp, WideSides::fill).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

// Enhanced, not in the original: the sides of a wide screen. The picture is 4:3; on a wider
// screen the room left and right of it (e columns of game pixels each side) is black in the
// original's way, or filled here. The wide buffer is (kW + 2e) x kH; its middle kW columns are
// the picture's place and aren't touched.
namespace widescreen {
constexpr int kW = 320, kH = 200;   // the picture
inline uint32_t rgb(int r, int g, int b) {
    return 0xFF000000u | uint32_t(std::clamp(r, 0, 255)) << 16 | uint32_t(std::clamp(g, 0, 255)) << 8 | uint32_t(std::clamp(b, 0, 255));
}
// The picture itself, much enlarged, blurred and darkened: its colours carry on past its edges.
// `hide` (x, y, radius; radius 0: none) is the pointer, left out so it isn't smeared across.
inline void blurred(const uint32_t* pic, uint32_t* wide, int e, int hx = 0, int hy = 0, int hr = 0) {
    constexpr int gw = 64, gh = 40, cell = kW / gw;   // 5x5 blocks
    static float g[3][gh][gw], t[3][gh][gw], wt[gh][gw], wt2[gh][gw];
    for (int gy = 0; gy < gh; gy++)
        for (int gx = 0; gx < gw; gx++) {
            int sr = 0, sg = 0, sb = 0, n = 0;
            for (int y = gy * cell; y < gy * cell + cell; y++)
                for (int x = gx * cell; x < gx * cell + cell; x++) {
                    if (hr && std::abs(x - hx) <= hr && std::abs(y - hy) <= hr) continue;
                    uint32_t p = pic[size_t(y * kW + x)];
                    sr += (p >> 16) & 255; sg += (p >> 8) & 255; sb += p & 255; n++;
                }
            if (n) { g[0][gy][gx] = float(sr) / n; g[1][gy][gx] = float(sg) / n; g[2][gy][gx] = float(sb) / n; }
            wt[gy][gx] = n ? 1.f : 0.f;
        }
    // Blocks under the pointer take the colours around them, filled in from the edge inwards.
    for (bool holes = true; holes;) {
        holes = false;
        std::memcpy(wt2, wt, sizeof wt);
        for (int y = 0; y < gh; y++)
            for (int x = 0; x < gw; x++) {
                if (wt[y][x] > 0) continue;
                float sum[3] = {0, 0, 0};
                int n = 0;
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++) {
                        int yy = y + dy, xx = x + dx;
                        if (yy < 0 || yy >= gh || xx < 0 || xx >= gw || wt[yy][xx] <= 0) continue;
                        for (int c = 0; c < 3; c++) sum[c] += g[c][yy][xx];
                        n++;
                    }
                if (!n) { holes = true; continue; }
                for (int c = 0; c < 3; c++) g[c][y][x] = sum[c] / n;
                wt2[y][x] = 1;
            }
        bool any = false;
        for (int y = 0; y < gh && !any; y++)
            for (int x = 0; x < gw; x++) if (wt2[y][x] > wt[y][x]) { any = true; break; }
        std::memcpy(wt, wt2, sizeof wt);
        if (!any) break;   // nothing left to fill from (the whole picture hidden)
    }
    for (int pass = 0; pass < 3; pass++) {   // 3x3 box blurs
        for (int c = 0; c < 3; c++) {
            float (*a)[gw] = g[c];
            float (*o)[gw] = t[c];
            for (int y = 0; y < gh; y++)
                for (int x = 0; x < gw; x++) {
                    float sum = 0; int n = 0;
                    for (int dy = -1; dy <= 1; dy++)
                        for (int dx = -1; dx <= 1; dx++) {
                            int yy = y + dy, xx = x + dx;
                            if (yy < 0 || yy >= gh || xx < 0 || xx >= gw) continue;
                            sum += a[yy][xx]; n++;
                        }
                    o[y][x] = sum / float(n);
                }
            std::memcpy(a, o, sizeof(float) * gh * gw);
        }
    }
    int W = kW + 2 * e;
    double sc = 2.0;   // enlarged twice over, as a video's sides often are
    for (int y = 0; y < kH; y++)
        for (int x = 0; x < W; x++) {
            if (x >= e && x < e + kW) continue;
            double u = ((x + 0.5 - W / 2.0) / sc + kW / 2.0) / cell - 0.5, v = ((y + 0.5 - kH / 2.0) / sc + kH / 2.0) / cell - 0.5;
            u = std::clamp(u, 0.0, gw - 1.001); v = std::clamp(v, 0.0, gh - 1.001);
            int u0 = int(u), v0 = int(v);
            double fu = u - u0, fv = v - v0;
            int out[3];
            for (int c = 0; c < 3; c++) {
                double a = g[c][v0][u0] * (1 - fu) + g[c][v0][u0 + 1] * fu, b = g[c][v0 + 1][u0] * (1 - fu) + g[c][v0 + 1][u0 + 1] * fu;
                out[c] = int((a * (1 - fv) + b * fv) * 0.7);
            }
            wide[size_t(y * W + x)] = rgb(out[0], out[1], out[2]);
        }
}
// A stone border: dressed blocks, darker away from the picture, with a gilt edge beside it.
// Dressed stone blocks drawn here, darker away from the picture, with a gilt edge beside it.
// Their colours are the game's stone: the average of `wall` (a kW x kH picture: ENTR's first
// view, its left side a stone wall the full height of the picture) if given, else its brown.
inline void decorative(uint32_t* wide, int e, const uint32_t* wall = nullptr) {
    static std::vector<uint32_t> cache;
    static int cachedE = -1;
    static const uint32_t* cachedWall = nullptr;
    int W = kW + 2 * e;
    if (cachedE != e || cachedWall != wall) {
        cachedE = e;
        cachedWall = wall;
        cache.assign(size_t(W * kH), 0xFF000000u);
        double br = 66, bg = 52, bb = 38;   // the game's warm stone, when ENTR isn't there
        if (wall) {
            double sr = 0, sg = 0, sb = 0;
            int n = 0;
            for (int y = 0; y < kH; y++)
                for (int x = 4; x < 136; x++) {
                    uint32_t p = wall[size_t(y * kW + x)];
                    sr += (p >> 16) & 255; sg += (p >> 8) & 255; sb += p & 255; n++;
                }
            // brought to a comfortable brightness, keeping its hue
            double lum = (sr + sg + sb) / (3.0 * n), k = lum > 1 ? 52.0 / lum : 1;
            br = sr / n * k; bg = sg / n * k; bb = sb / n * k;
        }
        auto hash = [](int a, int b) {
            uint32_t h = uint32_t(a) * 374761393u + uint32_t(b) * 668265263u;
            h = (h ^ (h >> 13)) * 1274126177u;
            return int((h ^ (h >> 16)) & 255);
        };
        const int bw = 32, bh = 18;
        for (int y = 0; y < kH; y++)
            for (int d = 0; d < e; d++) {   // d: distance out from the picture's edge
                int x = d - 3;              // the blocks start past the gilt edge
                uint32_t c;
                if (d < 1) c = rgb(16, 11, 6);
                else if (d < 3) c = d == 1 ? rgb(150, 116, 56) : rgb(90, 66, 30);
                else {
                    int row = y / bh, off = (row & 1) * (bw / 2);
                    int bx = (x + off) / bw, lx = (x + off) % bw, ly = y % bh;
                    bool mortar = lx == 0 || ly == 0;
                    int hb = hash(bx, row);
                    double v = mortar ? 0.35 : 0.88 + (hb % 25) / 100.0 + (hash(x * 7 + y, y * 13 + x) % 17 - 8) / 100.0 +
                                              (lx == 1 || ly == 1 ? 0.12 : 0) - (lx == bw - 1 || ly == bh - 1 ? 0.12 : 0);
                    double tint = (hash(row, bx) % 17 - 8) / 100.0;   // some blocks warmer, some greyer
                    double fade = 1.0 - 0.55 * std::min(1.0, double(d) / std::max(e, 1));
                    c = rgb(int(br * v * (1 + tint) * fade), int(bg * v * fade), int(bb * v * (1 - tint) * fade));
                }
                cache[size_t(y * W + e - 1 - d)] = c;        // left side, out from the picture
                cache[size_t(y * W + e + kW + d)] = c;       // right side
            }
    }
    for (int y = 0; y < kH; y++) {
        std::memcpy(wide + size_t(y * W), cache.data() + size_t(y * W), size_t(e) * 4);
        std::memcpy(wide + size_t(y * W + e + kW), cache.data() + size_t(y * W + e + kW), size_t(e) * 4);
    }
}
// Columns of the sides as rays (game pixels, focal 222 as smooth turning): ray angle of side
// column x of a picture seen at yaw 0.
inline double rayOff(double x, double F = 222) { return std::atan((x - 159.5) / F); }
// The sides, gentler: past the picture's edge the rays don't keep spreading out as a flat view's
// do (which sweeps the far sides past ever faster while turning); they go on as at the edge, a
// steady step per column, and the rows keep the edge's height. Joins the picture smoothly.
// x is in picture columns (< 0 left of it, >= kW right); `rowK` gets the edge's cos.
inline double sideRay(double x, double F, double& rowK) {
    double u = x - 159.5, ue = u < 0 ? -160.0 : 160.0;
    double offE = std::atan(ue / F);
    rowK = std::cos(offE);
    return offE + (u - ue) * F / (F * F + ue * ue);
}
// A picture for the sides: seen `ang` degrees right of the view, shifted down `dy` rows.
struct Pic {
    const uint32_t* px;
    double ang, dy;
    int id = -1;   // which view it is (for the caller)
};
// Fills the sides from pictures (argb, kW x kH), the view turned `yaw` degrees: each column
// from the picture facing its ray most nearly; columns no picture sees are left as they are.
// Returns whether every column was filled.
inline bool fromPictures(uint32_t* wide, int e, double yaw, const std::vector<Pic>& pics, double F = 222) {
    const double D = std::acos(-1.0) / 180;
    int W = kW + 2 * e;
    bool all = true;
    for (int x = 0; x < W; x++) {
        if (x >= e && x < e + kW) continue;
        double rowK = 1, off = sideRay(x - e, F, rowK), ray = yaw * D + off;
        const Pic* best = nullptr;
        double bestD = 1e9, bestDa = 0;
        int bestC = 0;
        for (auto& p : pics) {
            double da = ray - p.ang * D;
            if (std::abs(da) >= 80 * D || std::abs(da) >= bestD) continue;
            int c = int(std::floor(159.5 + F * std::tan(da) + 0.5));
            if (c < 0 || c >= kW) continue;
            best = &p; bestD = std::abs(da); bestDa = da; bestC = c;
        }
        if (!best) { all = false; continue; }
        double k = rowK / std::cos(bestDa);
        for (int y = 0; y < kH; y++) {   // rows past the picture's top or bottom stay as they were
            int r = int(std::floor(99.5 + (y - 99.5) * k + best->dy + 0.5));
            if (r >= 0 && r < kH) wide[size_t(y * W + x)] = best->px[size_t(r * kW + bestC)];
        }
    }
    return all;
}
// The seam: the last `band` columns either side of the picture as the side pictures see them,
// faded in towards the edge (smoothly, all of it at the edge itself) over the picture's own
// scenery, so the change from one to the other is a blend, not a cut. `keep` marks the
// picture's pixels to leave alone (characters, the weapon, the interface).
inline void blendSeams(uint32_t* pic, const std::vector<Pic>& pics, double F, int band, const uint8_t* keep, double yaw = 0) {
    const double D = std::acos(-1.0) / 180;
    for (int side = 0; side < 2; side++)
        for (int i = 0; i < band; i++) {
            int x = side ? kW - band + i : band - 1 - i;   // i: 0 inside .. band-1 at the edge
            double off = rayOff(x, F), ray = off + yaw * D;
            const Pic* best = nullptr;
            double bestD = 1e9, bestDa = 0;
            int bestC = 0;
            for (auto& p : pics) {
                double rel = p.ang - yaw;   // this side's pictures (not the middle one, or the two turned between)
                if (side ? rel < 20 : rel > -20) continue;
                double da = ray - p.ang * D;
                if (std::abs(da) >= 80 * D || std::abs(da) >= bestD) continue;
                int c = int(std::floor(159.5 + F * std::tan(da) + 0.5));
                if (c < 0 || c >= kW) continue;
                best = &p; bestD = std::abs(da); bestDa = da; bestC = c;
            }
            if (!best) continue;
            double t = (i + 1.0) / band;
            int w = int(256 * t * t * (3 - 2 * t)), v = 256 - w;
            double k = std::cos(off) / std::cos(bestDa);
            for (int y = 0; y < kH; y++) {
                size_t at = size_t(y * kW + x);
                if (keep && keep[at]) continue;
                int r = int(std::floor(99.5 + (y - 99.5) * k + best->dy + 0.5));
                if (r < 0 || r >= kH) continue;
                uint32_t p = pic[at], q = best->px[size_t(r * kW + bestC)];
                uint32_t rr = (((q >> 16) & 255) * w + ((p >> 16) & 255) * v) >> 8;
                uint32_t gg = (((q >> 8) & 255) * w + ((p >> 8) & 255) * v) >> 8;
                uint32_t bb = ((q & 255) * w + (p & 255) * v) >> 8;
                pic[at] = 0xFF000000u | rr << 16 | gg << 8 | bb;
            }
        }
}
// How picture `nb`, a turn of about `ang` degrees from `cur`, lines up with it where the two
// see the same things: the angle (yaw, degrees) and the row shift (dy) that match them best, and
// how far apart they still are there (err: the mean difference of the colours, 0..255). The
// views were rendered one by one, and a few were turned or tilted a little; where a turn leads
// somewhere else (a step as well), nothing matches.
struct Fit { double yaw = 0, dy = 0, err = 1e9; };
inline Fit align(const uint32_t* cur, const uint32_t* nb, double ang, double F = 222, double yawRange = 5, int dyRange = 14) {
    const double D = std::acos(-1.0) / 180;
    Fit best;
    auto score = [&](double yaw, double dy) {
        long sum = 0, n = 0;
        for (int x = 0; x < kW; x += 2) {
            double off = rayOff(x, F), da = off - (ang + yaw) * D;
            if (std::abs(da) >= 80 * D) continue;
            int c = int(std::floor(159.5 + F * std::tan(da) + 0.5));
            if (c < 4 || c >= kW - 4) continue;
            double k = std::cos(off) / std::cos(da);
            for (int y = 16; y < kH - 16; y += 3) {
                int r = int(std::floor(99.5 + (y - 99.5) * k + dy + 0.5));
                if (r < 0 || r >= kH) continue;
                uint32_t p = cur[size_t(y * kW + x)], q = nb[size_t(r * kW + c)];
                sum += std::abs(int((p >> 16) & 255) - int((q >> 16) & 255)) + std::abs(int((p >> 8) & 255) - int((q >> 8) & 255)) +
                       std::abs(int(p & 255) - int(q & 255));
                n++;
            }
        }
        return n > 400 ? double(sum) / (3.0 * n) : 1e9;
    };
    for (double yaw = -yawRange; yaw <= yawRange + 0.01; yaw += 0.5)
        for (int dy = -dyRange; dy <= dyRange; dy += 2) {
            double s = score(yaw, dy);
            if (s < best.err) best = {yaw, double(dy), s};
        }
    Fit coarse = best;   // then finer, around it
    for (double yaw = coarse.yaw - 0.4; yaw <= coarse.yaw + 0.41; yaw += 0.2)
        for (int dy = int(coarse.dy) - 1; dy <= int(coarse.dy) + 1; dy++) {
            double s = score(yaw, dy);
            if (s < best.err) best = {yaw, double(dy), s};
        }
    best.err = std::min(best.err, 255.0);
    return best;
}
// Pictures that only meet (each sees exactly its 45 degrees, as in BAR1): how `right`, the
// next one to the right of `left`, carries on from its last column: the row shift and how far
// the colours across the join still differ.
inline Fit edgeFit(const uint32_t* left, const uint32_t* right) {
    Fit best;
    for (int dy = -10; dy <= 10; dy++) {
        long sum = 0, n = 0;
        for (int y = 16; y < kH - 16; y++) {
            int r = y + dy;
            if (r < 0 || r >= kH) continue;
            uint32_t p = left[size_t(y * kW + kW - 1)], q = right[size_t(r * kW)];
            sum += std::abs(int((p >> 16) & 255) - int((q >> 16) & 255)) + std::abs(int((p >> 8) & 255) - int((q >> 8) & 255)) +
                   std::abs(int(p & 255) - int(q & 255));
            n++;
        }
        double err = double(sum) / (3.0 * n);
        if (err < best.err) best = {0, double(dy), err};
    }
    return best;
}
// The focal length a location's views were rendered with, from pairs of views a right turn
// apart: most use about 220 (72 degrees across), some more or less (FEG1 about 190, ENTR and
// TUNE about 265); a few only meet edge to edge, 45 degrees across (BAR1: 160 / tan 22.5).
struct Focal { double F = 222; bool edgeToEdge = false; };
inline Focal estimateFocal(const std::vector<std::pair<const uint32_t*, const uint32_t*>>& rightPairs) {
    Focal out;
    if (rightPairs.empty()) return out;
    auto mean = [&](double F) {
        double tot = 0;
        for (auto& [a, b] : rightPairs) tot += align(a, b, 45, F, 3, 8).err;
        return tot / double(rightPairs.size());
    };
    double bestF = 222, bestE = 1e9;
    for (double F = 170; F <= 340; F += 10) {
        double e = mean(F);
        if (e < bestE) { bestE = e; bestF = F; }
    }
    for (double F = bestF - 6; F <= bestF + 6; F += 3) {
        double e = mean(F);
        if (e < bestE) { bestE = e; bestF = F; }
    }
    out.F = bestF;
    if (bestE > 11) {   // little in common where they should overlap: do they meet edge to edge?
        double tot = 0;
        for (auto& [a, b] : rightPairs) tot += edgeFit(a, b).err;
        if (tot / double(rightPairs.size()) < 13) out = {160 / std::tan(22.5 * std::acos(-1.0) / 180), true};
    }
    return out;
}
}  // namespace widescreen
