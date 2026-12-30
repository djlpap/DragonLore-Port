// The game's views of a place, as pictures to paint its model from.
#pragma once
#include "bake.h"
#include "bigview.h"
#include "kfg.h"
#include "resources.h"
#include <memory>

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
    struct File {
        std::string place;
        dl::Bytes bytes;
        dl::Location here;
        size_t first;                          // its views are numbered on from here
        File(const std::string& p, dl::Bytes b, size_t f) : place(p), bytes(std::move(b)), here(bytes), first(f) {}
    };
    std::vector<std::unique_ptr<File>> files_;     // the place's, and that of a spot next to it, if there is one
    const File& of(int number) const { return *files_[files_.size() > 1 && size_t(number) > files_[1]->first ? 1 : 0]; }
    bigview::Pack packs_[2];
};
