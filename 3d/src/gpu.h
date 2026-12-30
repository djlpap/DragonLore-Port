// Draws the room with SDL3's GPU calls (Vulkan).
#pragma once
#include "bake.h"
#include "farmer.h"
#include <SDL3/SDL.h>
#include <memory>

struct Look {                      // the camera, and what is on
    V3 eye;
    float yaw = 0, pitch = 0;      // to the right and up, in radians; 0: to the door
    float tall = 0.52f;            // the view's half height, a unit away
    float fresh = 1;               // the new light: 0 the room as the game's pictures have it
    float fire = 1;
    float shadows = 1;
    float bright = 1.5f;
    double seconds = 0;
    float compare = 0;             // how much of the original picture is laid over it
};

class Gpu {
public:
    // window may be null: then only shot() has the picture. Throws std::runtime_error with what is wrong.
    Gpu(SDL_Window* window, const Room& room, const Atlas& atlas);
    ~Gpu();
    // Out of doors: the farmer or the dog, to be drawn wherever his points are now; none: he isn't there. places must stay.
    // second: one that may be there with him, the cow.
    void figure(const std::vector<Farmer::Place>& places, const std::vector<uint32_t>& tri, const Atlas& atlas, bool second = false);
    void stand(const std::vector<Farmer::Point>& points, V3 at, float yaw = 0, bool second = false);
    void mouth(const Farmer::Mouth& m, int n);             // the farmer's: the n-th
    void caption(const SDL_Surface* s);                    // drawn in the middle, at the bottom; null: none
    void original(const Picture& p);                       // the picture `compare` shows
    void things(bool there);                               // whether what can be taken along lies there
    void carry(const SDL_Surface* s);                      // drawn at the bottom right; null: none
    void text(const SDL_Surface* s);                       // drawn at the bottom left; null: none
    void draw(const Look& look);                           // to the window
    SDL_Surface* shot(const Look& look, int w, int h);     // a picture of it
    const char* card() const;

private:
    struct Parts;
    std::unique_ptr<Parts> p_;
};
