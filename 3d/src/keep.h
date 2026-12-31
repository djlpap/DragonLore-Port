// What one has done so far, kept from one time to the next in a file beside the program: lore3d.save.
#pragma once
#include "bytes.h"
#include <string>

struct Progress {
    std::string place;                            // its name (main.cpp)
    float x = 0, z = 0, yaw = 0, pitch = 0;       // where in it, and looking where (degrees)
    float cowX = 0, cowZ = 0, cowYaw = 0;         // the cow, if she is on the rope (yaw: as she has it)
    dl::Bytes story;                              // what has happened, as a save of the game itself has it; nothing: its files weren't there
};
enum class Kept { NONE, WHOLE, DAMAGED };

class Keeper {
public:
    explicit Keeper(std::string file = "") : file_(std::move(file)) {}
    bool on() const { return !file_.empty(); }
    void off() { file_.clear(); }                 // from now on nothing is written
    Kept load(Progress& p);
    // Writes it, unless it is as it was the last time; false: that can't be done here.
    bool save(const Progress& p);
    bool aside(const char* ending);               // gives the file another name, so that nothing is lost

private:
    std::string file_;
    dl::Bytes last_;
};
