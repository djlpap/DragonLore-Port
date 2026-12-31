// Talking to people, in the game's words and by its script: which line comes when is in its files (CONDCLIC.MON), what they
// say in DRAGENG.BIN, the voices and how the mouth moves with them in LE\.
#pragma once
#include "farmer.h"
#include "save.h"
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
    // it pauses at the most before it does the same again; frames: how many the animation has, 25 a second.
    void step(double seconds, int anim, float gain, float rest, int frames = 40);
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
    // All that has happened, as a save of the game itself; nothing: its files aren't here. restore: false, and nothing is
    // changed, if it isn't one of the game as it is here.
    dl::Bytes saved() const;
    bool restore(const dl::Bytes& b);
    bool can(int location) const;         // whether somebody there talks, and the game's files for it are here
    void begin(int location);             // speaks to whoever is there: the script says what comes
    void say(int who, int line);          // for tests: just this
    void skip();                          // to the next line
    void stop();
    // Things to take along, by their number in the game.
    bool lies(int n) const;               // still where it lay
    void take(int n) { if (held() != n) world_.stow(), world_.hold(n); }
    bool has(int n) const { return world_.held == n || world_.objectState(n) == 1; }      // in one's hand or in the bag
    void ready(int n) { if (has(n)) take(n); }        // into the hand, for a script that asks for it
    void next();                          // of what one has, another thing into the hand; after the last: none
    std::string name(int n) const;        // as the game calls it
    // The dog by the standing stones, by the script of the road: whether he still keeps one from going on; whistle: with
    // the whistle that one has, he goes away.
    bool barred() const;
    void whistle();
    dl::Pcm sound(const std::string& name) const;     // one of the game's; nothing in it: it isn't here
    // The cow, by the scripts of the places: 0: she stands by the road; 1: she comes along; 2: she has come to the pasture; 3 and more: she is tied there.
    int cow() const { return world_.globals[COW]; }
    bool canLead() const;                 // whether the game's files for that are here
    void lead();                          // with the rope that one holds; tie: to the tree
    void tie();
    void toPasture();                     // she comes there with you; fromPasture: if she isn't tied she goes back
    void fromPasture();
    bool given() const { return has(31); }        // whether the farmer gave what he gives for it
    void setCow(int n) { world_.globals[COW] = n; }       // for tests
    int held() const { return world_.held; }          // what one carries; 0: nothing
    SDL_Surface* icon(int n) const;       // the game's small picture of it; null: there is none. The caller destroys it
    bool locked(int location, int door) const;
    // The catacombs (the place's number is 58), by its scripts: its gates, of which each wants its key in one's hand, the stone
    // plate that lets the ball go, and whoever keeps watch there.
    static constexpr int DEEP = 58, OLD_KEY = 18, KEY = 19;
    bool open(int door);                  // with what one has: whether it is open now
    bool press();                         // whether the ball rolls now
    bool sprung() const;                  // whether it has
    bool roused();                        // whether a script just set him on you; once
    bool guarded() const { return DEEP <= int(world_.monsters.size()) && world_.monsterType(DEEP) && world_.monsters[DEEP - 1][0x11]; }
    void broken() { if (guarded()) world_.monsters[DEEP - 1][0x11] = 0; }
    bool scripted() const { return !world_.objects.empty() && world_.doorScript(DEEP, 1) && world_.doorScript(DEEP, 2) && world_.doorScript(DEEP, 3); }
    std::unique_ptr<Growls> growls(int location) const;       // of whoever is there
    // The tomb of the Dragon Knight (80), and the door to it from the hall under the catacombs (79), which wants the farmer's ring.
    static constexpr int CRYPT = 80, HALL = 79, RING = 31, PAGE = 92;
    bool sealed() const { return !scripted() || locked(HALL, 1); }
    bool fits();                          // with the ring, if one has it: whether the door is open now
    bool touch();                         // the ruby on his coffin: whether somebody says something to that
    bool talking() const { return !lines_.empty(); }
    // Fighting, by the game's own rules and dice (combat.h). The weapon in one's hand, by its number; 0: none.
    int weapon() const { return world_.weapon; }
    int another();                           // of the weapons one has, the next into the hand; after the last: none. Returns which
    bool wears(int n) const { return world_.equipObject[1] == n || world_.equipObject[4] == n; }
    int put(int n);                          // takes what lies there, or somebody had: a weapon into the hand, shield and armour on; 1: it is worn or in the hand now
    int strike(int location, bool open);     // one's blow at whoever is there; open: he can't parry it. What it does to him, 0: nothing
    int struck(int location);                // his at you, the same; -1: it misses
    float life() const { return world_.maxLife > 0 ? std::max(0.f, float(world_.life) / float(world_.maxLife)) : 0; }
    float life(int location) const;          // his, of what he had when all began
    void heal(int n) { world_.life = std::min(world_.life + n, world_.maxLife); }
    void again(int location);                // you were beaten: you are whole again, and so is he
    void slain(int location);                // the game's script for that
    bool alive(int location) const { return life(location) > 0; }
    // What somebody who is dead still has with him.
    std::vector<int> carried(int location) const;
    std::vector<int> search(int location);   // takes all of it
    bool arms(int n) const;                  // whether it is a weapon

    void step(double seconds, float gain);    // gain: how loud he is from here
    // While somebody talks: the words, the picture of the talking head for now (-1: as before), how loud it is (0 to 1), and whether the lips are closed.
    std::string words() const;
    int picture() const { return picture_; }
    float loud() const { return loud_; }
    bool closed() const { return closed_; }

    // Words in the game's own letters, for the lower edge of the screen. The caller destroys it.
    SDL_Surface* write(const std::string& text, bool bright) const;

private:
    std::vector<uint8_t> whole_;             // everybody's life when all begins
    void stowAway();
    static constexpr size_t COW = 1;     // (the scripts' global 2)
    void run(const std::vector<dl::Script>& scripts, int location, int number);
    struct Line { int who, line; };
    void hear(const dl::ScriptResult& r);
    const dl::Resources& res_;
    dl::World world_;
    dl::SaveGame new_;                    // as a new game has it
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
