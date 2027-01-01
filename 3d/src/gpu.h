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
    float dark = 0, hurt = 0;      // how far it has got dark; how red its edges are
};

struct Pose { V3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, at; };       // a point p goes to at + x p.x + y p.y + z p.z

class Gpu {
public:
    // window may be null: then only shot() has the picture. Throws std::runtime_error with what is wrong.
    Gpu(SDL_Window* window, const Room& room, const Atlas& atlas);
    ~Gpu();
    // The farmer, the dog or the skeleton, to be drawn wherever his points are now; none: he isn't there. places must stay.
    // who: which of those that may be there at once: he, the cow, one's own arm and what it holds (its points are as one sees them:
    // to the right, up, ahead; nothing is ever before it), or what lies about out of doors (once it stands, it keeps lying there).
    enum Who { HE, COW, HAND, LYING, FIGURES };
    void figure(const std::vector<Farmer::Place>& places, const std::vector<uint32_t>& tri, const Atlas& atlas, Who who = HE);
    void stand(const std::vector<Farmer::Point>& points, V3 at, float yaw = 0, Who who = HE);
    void mouth(const Farmer::Mouth& m, int n);             // the farmer's: the n-th
    void caption(const SDL_Surface* s);                    // drawn in the middle, at the bottom; null: none
    void original(const Picture& p);                       // the picture `compare` shows
    // Indoors: one of the room's moving parts (Patch::part): whether it is there, and where it has moved from where the model has it.
    static Pose turned(V3 about, V3 axis, float angle, V3 moved = {});
    void part(int n, bool there, const Pose& pose = {});
    // Fire that flies about: each a square that faces one (half as wide and as high), or with its own four corners (wide, high: then how
    // far across those are); own: a number of its own, bright: 0 to 1. And the light it gives, four at the most. Until it is given anew.
    struct Flare { enum Kind { BALL = 5, BLADE, SPARK, TRAIL } kind; V3 at; float wide, high; int own; float bright; V3 corner[4]; float from = 0, to = 1; };
    struct Glow { V3 at, colour; float reach; };
    void fire(const std::vector<Flare>& all, const std::vector<Glow>& lights);
    void things(int n, bool there);                        // whether the n-th of what can be taken along lies there
    void bars(const SDL_Surface* s);                       // drawn in the middle, at the top; null: none
    void carry(const SDL_Surface* s);                      // drawn at the bottom right; null: none
    void text(const SDL_Surface* s);                       // drawn at the bottom left; null: none
    void draw(const Look& look);                           // to the window
    SDL_Surface* shot(const Look& look, int w, int h);     // a picture of it
    const char* card() const;

private:
    struct Parts;
    std::unique_ptr<Parts> p_;
};
