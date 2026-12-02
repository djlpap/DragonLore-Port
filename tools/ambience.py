#!/usr/bin/env python3
"""Location ambience (AMBI.BIN): music and background sounds per location.
TALES.EXE loader 0x1be00, location change 0x20459, sequencer 0x122bf.
Reference for port/src/ambience.cpp; prints the same report as `dlview ambience`.

usage: ambience.py AMBI.BIN TMP.GAM SOUND_DIR LOCATION [SECONDS]
SOUND_DIR holds the SD\\ files (missing ones are reported as not available)."""
import os, sys
import world
from combat import Rng


def parse(d):
    """Per location (124): 48 NUL-terminated names, then 4 channels: a 6-byte header
    (u8 kind: 1 = random, u8 -, u8 off, u8 handler, u8 -, u8 interval in timer ticks; the - bytes are never read) and
    16 (random) or 64 entries, each a single 0 byte or {u8 sound, u8 volume, u8 extra}
    (extra = chance in % for a random channel)."""
    p, out = 0, []
    while p < len(d):
        names = []
        for _ in range(48):
            e = d.index(b'\0', p)
            names.append(d[p:e].decode('latin1'))
            p = e + 1
        channels = []
        for _ in range(4):
            kind, flag1, off, handler, byte4, interval = d[p:p + 6]
            p += 6
            entries = []
            for _ in range(16 if kind == 1 else 64):
                snd = d[p]; p += 1
                if snd:
                    entries.append((snd, d[p], d[p + 1])); p += 2
                else:
                    entries.append((0, 0, 0))
            channels.append(dict(kind=kind, flag1=flag1, off=off, handler=handler, byte4=byte4,
                                 interval=interval, entries=entries))
        out.append(dict(names=names, channels=channels))
    return out


def voc_ticks(d):
    """Length of a VOC file in ticks of the game's 200 Hz timer (as port/src/sound.cpp decodes it)."""
    p = d[20] | d[21] << 8
    rate, n = 0, 0
    while p < len(d) and d[p]:
        t = d[p]; size = d[p + 1] | d[p + 2] << 8 | d[p + 3] << 16; b = p + 4
        if t == 1:
            rate = 1000000 // (256 - d[b]); n += size - 2
        elif t == 2:
            n += size
        p = b + size
    return n * 200 // rate if rate else -1


class Player:
    """0x122bf: four channels; a step every `interval` ticks. Random channels play the first
    entry whose chance beats random(100); sequences step through 64 slots. Handler 0 cuts
    and plays; handler 1 (and random channels) queue up to 4 sounds behind the playing one,
    and a sequence does not advance while that queue is full."""
    def __init__(self, loc, host):
        self.loc, self.host = loc, host
        self.live = [dict(last=0, step=0, voice=0, queue=[]) for _ in range(4)]

    def update(self, now):
        h = self.host
        for c in range(4):
            l = self.live[c]
            if l['voice'] and not h.playing(l['voice']):
                l['voice'] = 0
                if l['queue']:
                    snd, vol = l['queue'].pop(0)
                    l['voice'] = h.play(snd, vol)
            ch = self.loc['channels'][c]
            if ch['off'] == 1:
                continue
            d = now - l['last']
            if 0 <= d < 256 and d < ch['interval']:
                continue
            l['last'] = now
            self.step(c)

    def queued(self, l, snd, vol):
        if not l['voice']:
            l['voice'] = self.host.play(snd, vol)
            return True
        if len(l['queue']) < 4:
            l['queue'].append((snd, vol))
            return True
        return False

    def step(self, c):
        l, ch, h = self.live[c], self.loc['channels'][c], self.host
        if ch['kind'] == 1:
            for snd, vol, chance in ch['entries']:
                if snd and h.random(100) < chance:
                    self.queued(l, snd, vol)
                    return
            return
        snd, vol, _ = ch['entries'][l['step']]
        advance = True
        if snd:
            if ch['handler'] == 0:
                if l['voice']:
                    h.stop(l['voice'])
                l['voice'] = h.play(snd, vol)
            else:
                advance = self.queued(l, snd, vol)
        if advance:
            l['step'] = (l['step'] + 1) % 64


def main():
    d = open(sys.argv[1], 'rb').read()
    w = world.parse(open(sys.argv[2], 'rb').read())
    sound_dir, name = sys.argv[3], sys.argv[4].upper().split('.')[0]
    seconds = int(sys.argv[5]) if len(sys.argv) > 5 else 60
    ln = [n.split('.')[0] for n in w['locations']].index(name) + 1
    L = parse(d)[ln - 1]
    empty = not any(L['names'])
    print(f"location {ln}: {'no sounds (keeps the previous ambience)' if empty else ''}")
    lengths = [-1] * 48
    for i, n in enumerate(L['names']):
        if not n:
            continue
        path = os.path.join(sound_dir, n)
        if os.path.exists(path):
            lengths[i] = voc_ticks(open(path, 'rb').read())
        print(f"  sound {i + 1} {n} {'(not available)' if lengths[i] < 0 else f'{lengths[i]} ticks'}")
    for c, ch in enumerate(L['channels'], 1):
        ents = ''.join(f" {k}:{s}/{v}/{x}" for k, (s, v, x) in enumerate(ch['entries']) if s)
        print(f"  channel {c}: {'random' if ch['kind'] == 1 else 'sequence'}, handler {ch['handler']}, "
              f"off {ch['off']}, every {ch['interval']} ticks, bytes {ch['flag1']} {ch['byte4']}:{ents}")
    if empty:
        return

    class Host:
        now, last_id, ends = 0, 0, {}
        rng = Rng()
        def random(self, n): return self.rng.next(n)
        def play(self, snd, vol):
            if not 1 <= snd <= 48 or lengths[snd - 1] < 0:
                return 0
            self.last_id += 1
            self.ends[self.last_id] = self.now + lengths[snd - 1]
            print(f"  tick {self.now}: {L['names'][snd - 1]} volume {vol}")
            return self.last_id
        def playing(self, i): return i in self.ends and self.now < self.ends[i]
        def stop(self, i): self.ends.pop(i, None)

    host = Host()
    p = Player(L, host)
    for now in range(0, seconds * 200 + 1):   # every tick: the game updates it on each main-loop pass (0x23066)
        host.now = now
        p.update(now)


if __name__ == '__main__':
    main()
