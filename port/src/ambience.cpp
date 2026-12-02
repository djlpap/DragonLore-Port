#include "ambience.h"

namespace dl {

bool AmbienceLocation::empty() const {
    for (auto& n : names)
        if (!n.empty()) return false;
    return true;
}

std::vector<AmbienceLocation> parseAmbience(Span s) {
    std::vector<AmbienceLocation> out;
    size_t p = 0;
    while (p < s.n) {
        AmbienceLocation L;
        for (int i = 0; i < 48; i++) {
            std::string n;
            for (uint8_t c; (c = s.u8(p++)) != 0;) n += char(c);
            L.names.push_back(n);
        }
        for (auto& ch : L.channels) {
            ch.kind = s.u8(p); ch.flag1 = s.u8(p + 1); ch.off = s.u8(p + 2); ch.handler = s.u8(p + 3);
            ch.byte4 = s.u8(p + 4); ch.interval = s.u8(p + 5);
            p += 6;
            int n = ch.kind == 1 ? 16 : 64;
            for (int k = 0; k < n; k++) {
                AmbienceChannel::Entry e;
                e.sound = s.u8(p++);
                if (e.sound) { e.volume = s.u8(p); e.extra = s.u8(p + 1); p += 2; }
                ch.entries.push_back(e);
            }
        }
        out.push_back(std::move(L));
    }
    return out;
}

bool AmbiencePlayer::enter(const AmbienceLocation& loc, AmbienceHost& host) {
    if (loc.empty()) return false;
    for (auto& l : live_) {
        if (l.voice) host.stop(l.voice);
        l = Live();
    }
    loc_ = loc;
    have_ = true;
    return true;
}

void AmbiencePlayer::update(int now, AmbienceHost& host) {
    if (!have_) return;
    for (int c = 0; c < 4; c++) {
        Live& l = live_[c];
        // handler 1: when the playing sound ends, the next queued one starts
        if (l.voice && !host.playing(l.voice)) {
            l.voice = 0;
            if (!l.queue.empty()) {
                auto [snd, vol] = l.queue.front();
                l.queue.erase(l.queue.begin());
                l.voice = host.play(snd, vol);
            }
        }
        const AmbienceChannel& ch = loc_.channels[c];
        if (ch.off == 1) continue;
        // 0x1229c: a step every `interval` ticks (the difference is taken as one byte)
        int d = now - l.last;
        if (d >= 0 && d < 256 && d < ch.interval) continue;
        l.last = now;
        stepChannel(c, host);
    }
}

void AmbiencePlayer::stepChannel(int c, AmbienceHost& host) {
    Live& l = live_[c];
    const AmbienceChannel& ch = loc_.channels[c];
    if (ch.kind == 1) {   // 0x1248f: the first sound whose chance beats random(100) plays
        for (auto& e : ch.entries) {
            if (!e.sound) continue;
            if (host.random(100) < e.extra) {   // played through handler 1 (0x124b7 -> 0x223e2)
                if (!l.voice) l.voice = host.play(e.sound, e.volume);
                else if (l.queue.size() < 4) l.queue.push_back({e.sound, e.volume});
                return;
            }
        }
        return;
    }
    const AmbienceChannel::Entry& e = ch.entries[size_t(l.step)];   // 0x12450
    bool advance = true;
    if (e.sound) {
        if (ch.handler == 0) {   // 0x223ad: cut and play
            if (l.voice) host.stop(l.voice);
            l.voice = host.play(e.sound, e.volume);
        } else {                 // 0x223e2: play if idle, else queue (4 at most)
            if (!l.voice) l.voice = host.play(e.sound, e.volume);
            else if (l.queue.size() < 4) l.queue.push_back({e.sound, e.volume});
            else advance = false;
        }
    }
    if (advance && ++l.step >= 64) l.step = 0;   // 0x12481
}

}  // namespace dl
