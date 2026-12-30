// Keeps a painted place on the player's own computer, so that it needs painting only once.
#pragma once
#include "bake.h"
#include <string>

// What it was painted from and with, in one number: another, and it's painted anew.
struct Mark {
    uint64_t n = 14695981039346656037u;
    void add(const void* data, size_t bytes);
    template <class T> void add(const T& v) { add(&v, sizeof v); }
};
Mark programMark();   // the parts of this program that a painting hangs on

// file: UTF-8. load: false if there is none, it is of something else, or it is damaged.
// more: whatever else belongs to it.
bool loadPainting(const std::string& file, uint64_t mark, Atlas& atlas, int& large, std::vector<uint8_t>* more = nullptr);
bool savePainting(const std::string& file, uint64_t mark, const Atlas& atlas, int large, const std::vector<uint8_t>& more = {});
