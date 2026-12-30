// Talking to people, in the game's words and by its script: which line comes when is in its files (CONDCLIC.MON), what they
// say in DRAGENG.BIN, the voices and how the mouth moves with them in LE\.
#pragma once
#include "farmer.h"
#include "sound.h"
#include "sprite.h"
#include "world.h"
#include <SDL3/SDL.h>
#include <deque>
#include <memory>
#include <string>

// One sound at a time. The loudspeaker stays open from the start to the end: to open it anew can hold up the whole
// program for a good part of a second.
class Voice {
public:
    Voice();
    ~Voice();
    Voice(const Voice&) = delete;
    Voice& operator=(const Voice&) = delete;
    void play(const dl::Pcm& p);                  // instead of what is still heard
    void stop();
    void gain(float g);

private:
    SDL_AudioStream* out_ = nullptr;
};

// What an animal is heard to do: the sounds that the game plays with what it does (SD\*.SND).
class Growls {
public:
    Growls(const dl::Resources& res, const dl::World& world, int type);
    // anim: which of its animations it is in, 0: it is quiet; gain: how loud it is from here; rest: how many seconds
    // it pauses at the most before it does the same again.
    void step(double seconds, int anim, float gain, float rest);
    float loud() const { return loud_; }          // now, 0 to 1

private:
    std::vector<dl::Pcm> sounds_;
    std::vector<std::vector<std::pair<int, int>>> cues_;     // of each animation: the frame, the sound
    double clock_ = 0, at_ = 0;                   // since its animation began, and since the sound did
    double rest_ = 0;
    uint32_t dice_ = 4242;
    int anim_ = 0, frame_ = -1, now_ = 0;
    float loud_ = 0;
    Voice voice_;
};

// What has happened so far. It goes with the player from place to place.
class Story {
public:
    explicit Story(const dl::Resources& res);
    ~Story();
    bool can(int location) const;         // whether somebody there talks, and the game's files for it are here
    void begin(int location);             // speaks to whoever is there: the script says what comes
    void say(int who, int line);          // for tests: just this
    void skip();                          // to the next line
    void stop();
    // Things to take along, by their number in the game.
    bool lies(int n) const;               // still where it lay
    void take(int n) { world_.hold(n); }
    int held() const { return world_.held; }          // what one carries; 0: nothing
    SDL_Surface* icon(int n) const;       // the game's small picture of it; null: there is none. The caller destroys it
    bool locked(int location, int door) const;
    std::unique_ptr<Growls> growls(int location) const;       // of whoever is there
    bool talking() const { return !lines_.empty(); }

    void step(double seconds, float gain);    // gain: how loud he is from here
    // While somebody talks: the words, the picture of the talking head for now (-1: as before), how loud it is (0 to 1), and whether the lips are closed.
    std::string words() const;
    int picture() const { return picture_; }
    float loud() const { return loud_; }
    bool closed() const { return closed_; }

    // Words in the game's own letters, for the lower edge of the screen. The caller destroys it.
    SDL_Surface* write(const std::string& text, bool bright) const;

private:
    struct Line { int who, line; };
    const dl::Resources& res_;
    dl::World world_;
    std::unique_ptr<dl::SpriteBank> font_;
    std::deque<Line> lines_;
    dl::LipSync lips_;
    std::vector<float> levels_;           // of the voice, 60 a second
    double at_ = 0, length_ = 0;
    size_t next_ = 0;                     // of the mouth's steps
    int counter_ = 0, picture_ = -1;
    float loud_ = 0;
    bool closed_ = true;
    Voice voice_;
    void start();
};
