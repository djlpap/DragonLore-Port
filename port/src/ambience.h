// Location ambience: music and background sounds (AMBI.BIN). TALES.EXE loader 0x1be00,
// location change 0x20459, sequencer 0x122bf (run while sound is on, 0x231a7).
// Python reference: tools/ambience.py (`dlview ambience` prints the same report).
#pragma once
#include "bytes.h"
#include <functional>
#include <string>

namespace dl {

struct AmbienceChannel {
    // Header (6 bytes): u8 kind (1 = random), u8 (never read), u8 off (1 = silent), u8 handler
    // (0 = cut and play, 1 = queue behind the playing sound), u8 (never read), u8 interval (timer ticks).
    int kind = 0, flag1 = 0, off = 0, handler = 0, byte4 = 0, interval = 0;
    struct Entry { int sound = 0, volume = 0, extra = 0; };   // sound 1-based, 0 = empty slot
    std::vector<Entry> entries;   // 16 for a random channel (extra = chance in %), 64 steps otherwise
};

struct AmbienceLocation {
    std::vector<std::string> names;   // 48 sound files (.MUS music or .VOC), "" = unused
    AmbienceChannel channels[4];
    bool empty() const;               // no names: the previous location's ambience goes on (0x206af)
};

// AMBI.BIN: per location (124), 48 NUL-terminated names, then 4 channels of a 6-byte
// header and 16 (random) or 64 entries, each a single 0 byte or {u8 sound, u8 volume, u8 extra}.
std::vector<AmbienceLocation> parseAmbience(Span s);

// Plays an ambience. The host supplies the sounds: play(sound, volume) returns an id
// (0 if it could not play, e.g. music is off), playing(id), stop(id).
struct AmbienceHost {
    std::function<int(int sound, int volume)> play;
    std::function<bool(int id)> playing;
    std::function<void(int id)> stop;
    std::function<int(int n)> random;   // the game's random(n), 0..n
};

class AmbiencePlayer {
public:
    // Entering a location (0x20459): a location with sounds replaces the ambience (all its
    // sounds stop, every channel restarts); one without keeps the current one.
    // Returns true if the ambience changed.
    bool enter(const AmbienceLocation& loc, AmbienceHost& host);
    // Advances to timer tick `now` (200 per second: the game programs the PIT to 200 Hz).
    void update(int now, AmbienceHost& host);
    const AmbienceLocation* current() const { return have_ ? &loc_ : nullptr; }

private:
    struct Live {
        int last = 0;        // tick of the channel's last step (0x1c8e52..)
        int step = 0;        // sequence position 0..63 (0x1c8e42..)
        int voice = 0;       // sound playing on this channel
        std::vector<std::pair<int, int>> queue;   // handler 1: up to 4 {sound, volume} waiting
    };
    void stepChannel(int c, AmbienceHost& host);
    AmbienceLocation loc_;
    bool have_ = false;
    Live live_[4];
};

}  // namespace dl
