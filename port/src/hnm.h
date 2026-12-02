// Video formats: the older Cryo HNM (also used for .LIP, menus, sprites banks
// like OBJE/INVE) and HNM4 (A4\*.HNM cutscenes and location animations).
#pragma once
#include "bytes.h"

namespace dl {

struct Image {
    int x = 0, y = 0, w = 0, h = 0;  // position on the 320x200 screen
    Bytes pixels;                    // w*h palette indices
    bool fullScreen = false;         // header flag 0x400: no x,y prefix
    bool opaque = true;              // mode 0xFE: blit opaque; otherwise colour 0 is transparent
};

// Older HNM: u16 header_size, palette block, u32 frame offsets.
class Hnm {
public:
    explicit Hnm(Bytes data);
    size_t frameCount() const { return offsets_.size(); }
    const Palette& palette() const { return palette_; }
    Image frame(size_t i) const;  // empty Image (w == 0) for placeholder frames

private:
    Bytes d_;
    Palette palette_;
    std::vector<uint32_t> offsets_;
    size_t headerSize_ = 0;
};

// HNM4: frames of chunks PL / IZ / IU / IB. Decodes sequentially.
class Hnm4 {
public:
    explicit Hnm4(Bytes data);
    static bool detect(const Bytes& data) { return data.size() >= 4 && std::string(data.begin(), data.begin() + 4) == "HNM4"; }

    int width() const { return w_; }
    int height() const { return h_; }
    uint32_t frameCount() const { return nframes_; }

    void rewind();
    // Out-of-range references and writes in IU chunks, ignored (the game does not check).
    size_t outOfRange() const { return outOfRange_; }
    // Decodes the next frame. Returns false at the end of the file.
    bool next();
    // The current frame as linear w*h palette indices, and the current palette.
    const Bytes& image() const { return image_; }
    const Palette& palette() const { return palette_; }
    uint32_t frameIndex() const { return frame_; }

private:
    size_t outOfRange_ = 0;
    void decodeIU(size_t p, Bytes& cur, const Bytes& prev);
    void decodeIULines(size_t p, Bytes& cur, const Bytes& prev);

    Bytes d_;
    int w_ = 0, h_ = 0;
    uint32_t nframes_ = 0;
    size_t pos_ = 64;
    uint32_t frame_ = 0;
    Bytes buf_[2];
    Bytes image_;
    Palette palette_;
    bool linear_ = false;
};

}  // namespace dl
