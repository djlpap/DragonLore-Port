// Enhanced, not in the original: the views enlarged beforehand by an AI model (tools/upscale.py),
// 4 times as wide and high, shown in place of the game's own where a frame shows the bare view.
#pragma once
#include "widesides.h"
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace bigview {
using widescreen::kH;
using widescreen::kW;
constexpr int N = 4, kFileW = kW * N, kFileH = kH * N;   // as the files have them
constexpr int kBigW = kW * N, kBigH = kH * N * 6 / 5;    // as shown, with the 4:3 stretch
constexpr const char* kFolder = "UPSCALED";              // UPSCALED/CAB1/007.jpg: CAB1.KFG, view 7

// Runs f(from, to) over rows 0..n, on a few threads.
template <class F> void inRows(int n, F f) {
    static const int workers = std::clamp(int(std::thread::hardware_concurrency()), 1, 4);
    std::vector<std::thread> t;
    for (int i = 1; i < workers; i++) t.emplace_back(f, n * i / workers, n * (i + 1) / workers);
    f(0, n / workers);
    for (auto& x : t) x.join();
}

// A view: its picture as the game has it, and the large one (empty if there is none).
struct Picture { std::vector<uint32_t> small, big; };
std::string fileOf(const std::string& folder, const std::string& location, size_t node);
// Reads a large picture for the view `small`; empty if there is none, or it isn't of this view.
std::vector<uint32_t> load(const std::string& file, const std::vector<uint32_t>& small);

// What the large pictures give for a frame, sides included (W game pixels wide).
struct Layer {
    int W = 0;
    std::vector<uint32_t> big;   // W * N x kBigH; 0 where there is nothing
    std::vector<uint32_t> ref;   // W x kH: the frame as it is where nothing is drawn over the views
    unsigned stamp = 0;          // another number whenever they change
};
// The picture's middle: one view, or two on the way from one to the other (as Turner has it).
struct Middle {
    const uint32_t *from = nullptr, *to = nullptr;   // large; from: null unless turning
    double a = 0, F = 222, step = 45;
    int dir = 0;
};
// Fills layer.big. pics: the views beside it (large; px null: none), as widescreen::fromPictures
// and blendSeams (if `seams`) take them.
void compose(Layer& layer, int e, const Middle& m, const std::vector<widescreen::Pic>& pics, double F, double yaw, bool seams);
// Puts layer.big over `out` (the frame enlarged) where the frame is layer.ref. rows: which rows of
// the frame, enlarged, are wanted from `out` at all; first call covering(), then enlarge, then put().
std::vector<uint8_t> covering(const Layer& layer, const uint32_t* frame);
std::vector<uint8_t> rowsLeft(const Layer& layer, const std::vector<uint8_t>& over);
void put(const Layer& layer, const std::vector<uint8_t>& over, uint32_t* out);
}  // namespace bigview
