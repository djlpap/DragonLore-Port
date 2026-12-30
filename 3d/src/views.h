// The game's views of a place, as pictures to paint its model from.
#pragma once
#include "bake.h"
#include "bigview.h"
#include "kfg.h"
#include "resources.h"

class Views {
public:
    // place: the name of its .KFG.
    Views(const dl::Resources& res, const std::string& place, const Room& room);
    std::vector<Shot> shots;                   // their cameras; without the pictures
    Picture picture(size_t shot, bool* large = nullptr) const;   // large: whether it is one the AI upscaler made (UPSCALED2.DAT, UPSCALED.DAT)
    int readAll();                             // all their pictures; returns how many are large
    std::vector<Shot> things(const Room& room) const;   // the views that pieces of the room's things are cut from, with those in them
    void forget();                             // the pictures
    void mark(struct Mark& m) const;           // what the pictures are

private:
    std::string place_;
    dl::Bytes file_;
    dl::Location here_;
    bigview::Pack packs_[2];
};
