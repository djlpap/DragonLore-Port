#!/usr/bin/env python3
"""Make the files of the X16 test from your own copy of Dragon Lore.

    python3 convert.py GAME [OUTDIR]

GAME is the game's first CD: its drive or folder, an image of it (.iso or .bin), its file DRAGON1, or a
folder with files that came out of that. OUTDIR (build, if left out) then has all that the test needs:
FARM.PRG, which holds none of the game, and PAL.BIN, FONT.BIN, SCENE.BIN, ANIM.BIN, SOUND.BIN, HEAD.BIN,
TALK*.BIN, DOORIN.BIN, DOOROUT.BIN and VIEWS/*.BIN, which are made of it: they are yours, not to be shared.
Without CAB1.KFG, FARM0001.HNM or TMP.GAM there is no test; of the rest, what is missing is left out.
Needs numpy.

Both the pictures and the character are cut into 8x8 tiles of 4 bits a pixel, 0 and 15 colours, each
tile choosing one of a few sets of 15: half the size of 8 bits, and hardly to be told from it.

SCENE.BIN  the numbers the program needs about all this: main.c's `scene`.
PAL.BIN    colours 0-63, the counter's and the character's, as VERA has them (12 bits: the PC's have 18).
ANIM.BIN   for RAM banks 1 up: his walk in 8 directions. A frame starts on a page: 23 rows of 18 tile
           numbers (0 is empty), how many of its tiles use each of the 8 sets, then at 448 the tiles in
           that order. The sets are picks of his own 47 colours: the program makes 8 bits a pixel of
           them again as it copies them to VERA (FX's affine helper can't change palettes by the tile).
SOUND.BIN  signed samples, 11063 a second, for the RAM banks after those: in the first bank every value at
           32 volumes, then his two steps and what is heard in the doors' films, and from a new bank the farm's sounds, mixed into one loop.
DOORIN.BIN, DOOROUT.BIN  the doors' films, 160x96: a sector with VERA's 12 palettes and at 384 the number of
           frames, then FRAME bytes for each: 240 tiles and two of them to a byte their palettes.
HEAD.BIN   for the RAM banks after the sounds: colours 0-63 while he talks and else, his head's frames, each
           two bytes for every tile, and from a new bank the tiles (pack_head() below).
TALK01.BIN up  a line he says: a sector with how many pictures it has, its samples / 128 and at 4 which frame
           each picture is; the words as 5 sprites of 64x64; the voice, 11063 samples a second.
VIEWS      one file a view, V001.BIN up, for a run of RAM banks. The picture with its overlays drawn in:
           1000 tiles; in the fifth bank the high bytes of its tile map (VERA's 12 palettes from the
           fourth), at $A400 those palettes, at $A600 the view's record (view_file() below), and from
           $A800 the overlays' masks. In a mask a byte covers 4 pixels, 2 bits each, 00 where the overlay
           is and 11 elsewhere: VERA FX's write mask, so a byte written with an empty cache clears just
           the hidden pixels of the character.
"""
import concurrent.futures
import os
import shutil
import struct
import sys

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")     # a process a view is enough
try:
    import numpy as np   # noqa: E402
except ImportError:
    sys.exit('This needs numpy: python3 -m pip install numpy   (on Windows: py -m pip install numpy)')

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import actors, ambience, combat, cryo, dialogue, hnm4, world   # noqa: E402
from game import Game   # noqa: E402

START = 81                   # the view it opens on (1-based)
TYPE = 8                     # the farmer
HEIGHT = 150                 # his VARIABLE.MON record's
FAR = 2420                   # nothing further is drawn
W, H = 320, 200
BANK = 8192
PICTURE = 4                  # banks of tiles, before the one with the record
MASKS = 0x800                # where in that one the masks start
SETS = 8                     # of 15 colours, for the character
PALETTES, FIRST_PALETTE = 12, 4   # VERA's, for a view
MAP_W, MAP_H, HEADER = 18, 23, 448
MAX_ITEMS = 48
VERSION = 1                  # of SCENE.BIN: main.c has it too
MAX_FRAMES, MAX_HEADS, MAX_LINES = 136, 45, 16
RATE = 48828.125 * 29 / 128  # samples a second (sound.s has the 29)
LOOP = 44                    # seconds of the farm's sounds, at least: enough for all of them to be heard
DOORS = {2: 119, 3: 66}      # the views they lead to (VARIABLE.POR): into the cabin (locked, when the
                             # game starts) and out. Door 1, the gate, leads to the road: another place
FILMS = (('DOORIN.BIN', 'CABAANI4'), ('DOOROUT.BIN', 'CABAANI1'))
FRAME = 7808                 # bytes of a film's frame
FARMER = 1                   # his number in the dialogue
TALKS = ((1,), (2,), (3,), (4,), (5, 6, 10), (7,), (8,), (9,))   # his lines, as CONDCLIC.MON's script 1 has them
LINES = 11
VOICE_BANKS = 4              # what of a line's voice is in RAM at a time: 3 seconds
INDOORS = (113, 128)         # the cabin's views. His round can't be seen from them, windows and all
EXITS = (5, 4, 3, 7)         # cursors: left, right, forward, back

# His round: the corners of an octagon about four of the places to stand, 45 degrees a turn. It keeps
# to the open ground between the trees and the house (their places come from the overlays' depths
# seen from several views). Every side is a whole number of his steps, so he never strays from it.
ROUND = [(-628, 580), (2816, 580), (3950, -554), (3950, -3662), (3446, -4166), (-544, -4166), (-1216, -3494),
         (-1216, -8)]


def crop(frame):
    x, y, w, h, px = frame
    ys = [r for r in range(h) if any(px[r * w:(r + 1) * w])]
    xs = [c for c in range(w) if any(px[c::w])]
    x0, y0, x1, y1 = xs[0], ys[0], xs[-1] + 1, ys[-1] + 1
    return x + x0, y + y0, x1 - x0, y1 - y0, b''.join(px[r * w + x0:r * w + x1] for r in range(y0, y1))


EYE = np.array([.55, .77, .34])    # how much red, green and blue count


def distances(a, b):
    return (((a[:, None] - b[None]) * EYE) ** 2).sum(2)


def snap(c):
    return np.clip(np.round(c / 17), 0, 15) * 17        # to VERA's 4 bits


def cluster(points, weights, k, rng, turns=12):
    """k-means: the k centres."""
    points = points.astype(float)
    if len(points) <= k:
        return np.vstack([points, np.zeros((k - len(points), points.shape[1]))])
    centres = points[rng.choice(len(points), k, replace=False, p=weights / weights.sum())]
    for _ in range(turns):
        nearest = distances(points, centres).argmin(1)
        for j in range(k):
            m = nearest == j
            centres[j] = np.average(points[m], axis=0, weights=weights[m]) if weights[m].sum() else \
                points[rng.integers(len(points))]
    return centres


def pick(weights, dist, k):
    """The k of the colours that stand in best for all of them: (indices)."""
    chosen, best = [], np.full(len(weights), 1e9)
    for _ in range(k):
        costs = (weights[:, None] * np.minimum(best[:, None], dist)).sum(0)
        costs[chosen] = np.inf
        chosen.append(int(costs.argmin()))
        best = np.minimum(best, dist[:, chosen[-1]])
    return sorted(chosen)


def share(hist, rgb, count, choose, seed=1, turns=12):
    """Sort blocks into `count` groups that share a palette. hist: blocks x colours, how many pixels;
    choose(weights, rng): a palette (k x 3) for that many of each colour. (group a block, palettes)."""
    rng = np.random.default_rng(seed)
    size = hist.sum(1)
    mean = hist @ rgb / np.maximum(size, 1)[:, None]
    group = distances(mean, cluster(mean, size, count, rng)).argmin(1)
    for _ in range(turns):
        palettes = [choose(hist[group == g].sum(0), rng) for g in range(count)]
        group = np.stack([hist @ distances(rgb, p).min(1) for p in palettes], 1).argmin(1)
    return group, palettes


def blocks(a):
    """An array of whole 8x8 tiles, as (tiles, 64)."""
    h, w = a.shape
    return a.reshape(h // 8, 8, w // 8, 8).swapaxes(1, 2).reshape(-1, 64)


def histograms(t):
    return np.bincount((np.arange(len(t))[:, None] * 256 + t).ravel(), minlength=len(t) * 256).reshape(-1, 256)


def nibbles(t):
    return (t[:, 0::2] << 4 | t[:, 1::2]).astype(np.uint8)


def pack_character(frames, colours):
    """(ANIM.BIN's data, [(bank, page)], the sets: 8 x 16 colour numbers)."""
    cut = []
    for x, y, w, h, px in frames:
        a = np.zeros((MAP_H * 8, MAP_W * 8), np.uint8)
        a[:h, :w] = np.frombuffer(px, np.uint8).reshape(h, w)
        cut.append(blocks(a))
    everything = np.concatenate(cut)
    hist = histograms(everything).astype(float)
    hist[:, 0] = 0
    used = np.flatnonzero(hist.sum(0))
    rgb = np.array(colours, float)[used]
    dist = distances(rgb, rgb)
    filled = hist.sum(1) > 0
    group = np.zeros(len(hist), int)
    group[filled], palettes = share(hist[filled][:, used], rgb, SETS, lambda w, rng: rgb[pick(w, dist, 15)])
    sets = [[0] + [int(used[(rgb == c).all(1).argmax()]) for c in p] for p in palettes]
    to = np.zeros((SETS, 256), np.uint8)
    for g, p in enumerate(palettes):
        to[g, used] = distances(rgb, p).argmin(1) + 1
    data, at = bytearray(), []
    for f, t in enumerate(cut):
        g = group[f * len(t):(f + 1) * len(t)]
        small = nibbles(to[g[:, None], t])
        tmap, order, counts, known = np.zeros(len(t), np.uint8), [], [], {}
        for s in range(SETS):
            before = len(order)
            for k in np.flatnonzero((g == s) & t.any(1)):
                key = small[k].tobytes()
                if (s, key) not in known:
                    order.append(key)
                    known[s, key] = len(order)
                tmap[k] = known[s, key]
            counts.append(len(order) - before)
        assert len(order) < 199, 'the VRAM has room for 199 tiles'
        data += bytes(-len(data) % 256)
        if len(data) % BANK == BANK - 256:      # the header's two pages stay in one bank
            data += bytes(256)
        at.append((1 + len(data) // BANK, len(data) % BANK // 256))
        data += (tmap.tobytes() + bytes(counts)).ljust(HEADER, b'\0') + b''.join(order)
    return bytes(data), at, sets


def bright(c):
    """A colour as bright as it looks: differences between dark ones count for more."""
    return 255 * (np.clip(c, 0, 255) / 255) ** .6


def pack_picture(bg, pal):
    """(1000 tiles, their palettes, the palettes: 12 x 16 colours)."""
    a = np.frombuffer(bg, np.uint8).reshape(H, W)
    t = blocks(a)
    rgb = np.zeros((256, 3))
    for i, c in pal.items():
        rgb[i] = c

    # a wrong colour shows most where all is even: such pixels count three times
    p = np.pad(a, 1, mode='edge')
    even = (p[:-2, 1:-1] == a) & (p[2:, 1:-1] == a) & (p[1:-1, :-2] == a) & (p[1:-1, 2:] == a)
    hist = np.bincount((np.arange(len(t))[:, None] * 256 + t).ravel(), blocks(1. + 2 * even).ravel(),
                       len(t) * 256).reshape(-1, 256)
    seen = bright(rgb)

    def choose(w, rng):
        u = w > 0
        if not u.any():
            return np.zeros((15, 3))
        return bright(snap(255 * (cluster(seen[u], w[u], 15, rng) / 255) ** (1 / .6)))

    group, palettes = share(hist, seen, PALETTES, choose)
    to = np.stack([distances(seen, p).argmin(1) + 1 for p in palettes])
    colours = [snap(255 * (p / 255) ** (1 / .6)) for p in palettes]
    return nibbles(to[group[:, None], t]).tobytes(), group, [[(0, 0, 0)] + [tuple(int(v) for v in c) for c in p]
                                                               for p in colours]


def samples(voc, length=None):
    """A VOC file at RATE: signed samples, as floats. length: stretched to so many."""
    p, out, rate = voc[20] | voc[21] << 8, b'', 0
    while p < len(voc) and voc[p]:
        size = int.from_bytes(voc[p + 1:p + 4], 'little')
        b = voc[p + 4:p + 4 + size]
        if voc[p] == 1:
            rate, b = 1000000 / (256 - b[0]), b[2:]
        if voc[p] in (1, 2):
            out += b
        p += 4 + size
    a = np.frombuffer(out, np.uint8).astype(float) - 128
    n = length or int(len(a) * RATE / rate)
    # keep out what the lower rate can't hold, then read between the samples
    k = np.arange(-24, 25)
    low = .92 * RATE / rate
    f = np.sinc(k * low) * np.hamming(len(k))
    a = np.convolve(a, f / f.sum(), 'same') if len(a) >= len(k) else a
    return np.interp(np.arange(n) * len(a) / n, np.arange(len(a)), a)


def background(game, places):
    """The farm's sounds as the game would throw its dice for them, in a loop without a seam."""
    ambi = game.read('AMBI.BIN')
    if not ambi:
        return np.zeros(256)
    here = [n.split('.')[0].upper() for n in places].index('CAB1')
    farm = ambience.parse(ambi)[here]
    files = {i + 1: game.read('SD\\' + n) for i, n in enumerate(farm['names']) if n}
    files = {i: f for i, f in files.items() if f}
    if not files:
        return np.zeros(256)
    drone = farm['channels'][2]['entries'][0][0]         # the one that plays over and over
    one = len(samples(files[drone])) if drone in files else int(RATE)
    turns = int(np.ceil(LOOP * RATE / one))
    length = round(turns * one / 128) * 128
    out = np.zeros(length)
    if drone in files:
        level = farm['channels'][2]['entries'][0][1]
        whole = samples(files[drone], length // turns)
        out += np.interp(np.arange(length) * turns * len(whole) / length, np.arange(turns * len(whole)),
                         np.tile(whole, turns)) * level / 127
    farm['channels'][2]['off'] = 1
    ticks = int(length / RATE * 200)

    class Host:
        now, last, ends, rng, begun = 0, 0, {}, combat.Rng(), []

        def random(self, n):
            return self.rng.next(n)

        def play(self, sound, volume):
            if sound not in files:
                return 0
            self.last += 1
            self.begun.append([self.now, sound, volume, None])
            self.ends[self.last] = self.now + ambience.voc_ticks(files[sound])
            return self.last

        def playing(self, i):
            return self.now < self.ends.get(i, 0)

        def stop(self, i):
            self.begun[i - 1][3] = self.now
            self.ends.pop(i, None)

    host = Host()
    player = ambience.Player(farm, host)
    for host.now in range(ticks):
        player.update(host.now)
    for at, sound, volume, end in host.begun:
        a = samples(files[sound])
        if end:
            a = a[:int((end - at) * RATE / 200)]
        at = int(at * RATE / 200)
        np.add.at(out, (at + np.arange(len(a))) % length, a * volume / 127)   # past the end: into the start
    return out


def film(hnm):
    """A film as the X16 has it: 160 x 96, one set of palettes for all of it. VERA shows it with
    pixels 4 wide and 400 / 96.875 high."""
    small = []
    for pal, px in hnm4.Hnm4(hnm).frames():
        rgb = np.zeros((256, 3))
        for i, c in pal.items():
            rgb[i] = c
        a = rgb[np.frombuffer(px, np.uint8).reshape(H, W)]
        a = (a[:, 0::2] + a[:, 1::2]) / 2
        total = np.vstack([np.zeros((1, W // 2, 3)), a.cumsum(0)])
        edge = np.arange(97) * H / 96.875
        k = edge.astype(int)
        total = total[k] + (total[np.minimum(k + 1, H)] - total[k]) * (edge % 1)[:, None, None]
        small.append((total[1:] - total[:-1]) * 96.875 / H)
    small = np.array(small)
    tiles = lambda a: a.reshape(len(small), 12, 8, 20, 8, -1).swapaxes(2, 3).reshape(len(small) * 240, 64, -1)
    seen = bright(tiles(small))
    v = np.round(small / 17).astype(int)
    names, number = np.unique(tiles(v[..., 0] << 8 | v[..., 1] << 4 | v[..., 2])[..., 0], return_inverse=True)
    number = number.reshape(-1, 64)
    colours = bright(np.stack([names >> 8, names >> 4 & 15, names & 15], 1) * 17.)
    hist = np.zeros((len(number), len(names)))
    np.add.at(hist, (np.arange(len(number))[:, None], number), 1)

    def choose(w, rng):
        u = w > 0
        if not u.any():
            return np.zeros((15, 3))
        return bright(snap(255 * (cluster(colours[u], w[u], 15, rng) / 255) ** (1 / .6)))

    group, palettes = share(hist, colours, PALETTES, choose)
    own = np.array(palettes)[group]
    px = np.stack([(((seen - own[:, i, None]) * EYE) ** 2).sum(2) for i in range(15)], 2).argmin(2) + 1
    out = bytearray(vera([c for p in palettes for c in [(0, 0, 0)] + [tuple(map(int, v)) for v in np.round(255 * (p / 255) ** (1 / .6))]]))
    out = (out + bytes([len(small)])).ljust(512, b'\0')
    px, group = nibbles(px).reshape(len(small), -1), (group + FIRST_PALETTE).reshape(len(small), -1)
    for f in range(len(small)):
        out += (px[f].tobytes() + (group[f, 0::2] << 4 | group[f, 1::2]).astype(np.uint8).tobytes()).ljust(FRAME, b'\0')
    return bytes(out)


def film_sound(game, name):
    """What its .GLD plays: on each track a sound cuts off the last."""
    gld = game.read(f'A4\\{name}.GLD')
    if not gld:
        return b''
    gld = cryo.read_gld(gld)
    each = RATE / gld['rate']
    out = np.zeros(int(gld['frames'] * each) // 256 * 256)
    for track in gld['tracks']:
        for i, (frame, sound, volume) in enumerate(track):
            voc = game.read('SD\\' + gld['names'][sound - 1])
            if not voc:
                continue
            at = int(frame * each)
            end = int(track[i + 1][0] * each) if i + 1 < len(track) else len(out)
            a = samples(voc)[:end - at] * volume / 127
            out[at:at + len(a)] += a
    out[-256:] *= np.linspace(1, 0, 256)     # it stops with the film
    return signed(out)


def lip_frames(pls, table):
    """The head's frame (from 0) for each picture of a line: the port's lipFrame()."""
    fps, n = struct.unpack_from('<II', pls)
    assert fps == 15
    out, counter, now = [], 0, 0
    for i in range(n):
        mouth, variant = pls[8 + 4 * i], pls[9 + 4 * i]
        if mouth:
            mouth = mouth if mouth <= 3 else 1
            first, count = table[mouth - 1]
            counter = 0 if mouth == 2 or counter + 1 >= count else counter + 1
            now = first + (count * (variant - 1) if variant else 0) + counter - 1
        out.append(now)
    return out


def subtitle(text, spr):
    """The words, yellow with a black edge (colours 1 and 2), as the PC sets them: 5 sprites of 64 x 64."""
    glyph = lambda ch: {0xE1: 0x87, 0xA8: 0x88, 0xAD: 0x89}.get(ch, ch - 0x20 if ch >= 0x20 else 0)
    frames = {}

    def of(ch):
        if ch not in frames:
            frames[ch] = spr.frame(glyph(ch))
        return frames[ch]
    width = lambda t: sum(of(ch)[0] for ch in t.encode('cp437'))
    rows = []
    for word in text.split():
        if rows and width(rows[-1] + ' ' + word) <= W - 8:
            rows[-1] += ' ' + word
        else:
            rows.append(word)
    a = np.zeros((64, W), np.uint8)
    assert 4 + 12 * len(rows) <= 64
    for r, row in enumerate(rows):
        x = (W - width(row)) // 2
        for ch in row.encode('cp437'):
            w, h, px = of(ch)
            g = np.frombuffer(bytes(px), np.uint8).reshape(h, w)
            part = a[4 + 12 * r:4 + 12 * r + h, x:x + w]
            g = g[:part.shape[0], :part.shape[1]]
            part[g == 1] = 2
            part[g > 1] = 1
            x += w
    return b''.join(nibbles(a[:, x:x + 64]).tobytes() for x in range(0, W, 64))


def pack_head(game, gam, colours):
    """(HEAD.BIN's data, the bank its tiles start in, [(bank, page, 128s) of a frame], each row's first
    column and how many, the tiles in a frame, {line: its file}): None if anything is missing.

    A frame has a tile for each place of the head's outline, all frames alike, row after row. For
    each: the low bytes of their numbers, then the high ones (5 bits) + 32 x the palette, 1-3."""
    needs = [game.read(n) for n in ('LP\\FARM0001.LIP', 'DRAGENG.BIN', 'FONT.SPR')]
    if None in needs:
        print('so he does not talk')
        return None
    lip, words, spr = needs
    entry = struct.unpack('<12H', gam['heads'][FARMER - 1][17:41])
    table = list(zip(entry[0::2], entry[1::2]))
    spr = cryo.Spr(spr)
    said = {}
    for n, line in enumerate(dialogue.parse(words)[FARMER - 1][:LINES], 1):
        name = gam['voices'][line['voice'] - 1].split('.')[0]
        if not any(n in t for t in TALKS):
            continue
        voc, pls = game.read(f'LE\\{name}.VOC'), game.read(f'LE\\{name}.PLS')
        if not (voc and pls):
            print('so he does not talk')
            return None
        said[n] = lip_frames(pls, table), line['text'], signed(samples(voc))

    hnm = cryo.Hnm(lip)
    needed = sorted({f for frames, _, _ in said.values() for f in frames})
    full = []
    for f in needed:
        x, y, w, h, px = hnm.frame(f)
        a = np.zeros((H, W), np.uint8)
        a[y:y + h, x:x + w] = np.frombuffer(bytes(px), np.uint8).reshape(h, w)
        a[a < 16] = 0            # the scene shows through these
        full.append(blocks(a))
    full = np.array(full)
    there = full.any((0, 2)).reshape(H // 8, W // 8)
    first, count = [], []
    for row in there:            # without gaps
        c = np.flatnonzero(row)
        first.append(int(c[0]) if len(c) else 0)
        count.append(int(c[-1] - c[0] + 1) if len(c) else 0)
    places = np.concatenate([np.arange(c, c + n) + r * (W // 8) for r, (c, n) in enumerate(zip(first, count))]).astype(int)
    t = full[:, places].reshape(-1, 64)
    rgb = np.zeros((256, 3))
    hp = hnm.palette
    for i, c in (hp.items() if isinstance(hp, dict) else enumerate(hp)):
        rgb[i] = tuple(c)[:3]
    seen = bright(rgb)
    hist = histograms(t).astype(float)
    hist[:, 0] = 0

    def choose(w, rng):
        u = w > 0
        if not u.any():
            return np.zeros((15, 3))
        return bright(snap(255 * (cluster(seen[u], w[u], 15, rng) / 255) ** (1 / .6)))

    filled = hist.any(1)
    group = np.zeros(len(t), int)
    group[filled], palettes = share(hist[filled], seen, 3, choose)
    to = np.stack([distances(seen, p).argmin(1) + 1 for p in palettes])
    to[:, 0] = 0
    small = nibbles(to[group[:, None], t])
    tiles, number = np.unique(small, axis=0, return_inverse=True)
    number = number.reshape(len(needed), -1)
    group = group.reshape(number.shape)
    assert len(tiles) <= 32 * 256
    talking = [(0, 0, 0), (255, 255, 0), (0, 0, 0)] + [(0, 0, 0)] * 13
    for p in palettes:
        talking += [(0, 0, 0)] + [tuple(int(v) for v in c) for c in snap(255 * (p / 255) ** (1 / .6))]
    data = bytearray(vera(talking) + vera(colours[:64]))
    at = []
    for n, g in zip(number, group):
        one = (n & 255).astype(np.uint8).tobytes() + (n >> 8 | (g + 1) << 5).astype(np.uint8).tobytes()
        data += bytes(-len(data) % 128)
        if len(data) % BANK + len(one) > BANK:
            data += bytes(-len(data) % BANK)
        at.append((len(data) // BANK, 0xA0 + len(data) % BANK // 256, len(data) % 256))
        data += one
    data += bytes(-len(data) % BANK)
    tile_bank = len(data) // BANK
    files = {}
    for n, (frames, text, voice) in said.items():
        voice += bytes(-len(voice) % 512)
        assert len(frames) < 250
        files[n] = struct.pack('<BBH', len(frames), 0, len(voice) // 128) + bytes(needed.index(f) for f in frames)
        files[n] = files[n].ljust(512, b'\0') + subtitle(text, spr) + voice
    print(f'his head: {len(needed)} frames of {len(places)} tiles, {len(tiles)} of them different')
    return bytes(data) + tiles.tobytes(), tile_bank, at, first, count, len(places), files


def signed(a):
    return np.clip(np.round(a), -127, 127).astype(np.int8).tobytes()


def pack_sound(game, gam):
    """(SOUND.BIN's data, his steps: [(frame, bank from its first, page, blocks of 128)], the films'
    [(bank, page, blocks)], the loop's bank and length)."""
    data = bytearray(b''.join(signed(np.arange(256).astype(np.uint8).astype(np.int8).astype(float) * v / 127)
                              for v in range(3, 128, 4)))
    steps = []
    bank = game.read('SD\\FARM.SND')
    if bank:
        walk = gam['monster_animations'][TYPE - 1][0]
        for cue in walk:         # a frame, how many sounds to choose from (the game plays the first), them
            k = 2 + 8 * (cue[2] - 1)
            at, size = struct.unpack_from('<II', bank, k)
            a = signed(samples(bank[at:at + size]))
            a += bytes(-len(a) % 256)
            steps.append((cue[0], len(data) // BANK, 0xA0 + len(data) % BANK // 256, len(a) // 128))
            assert len(a) // 128 < 256
            data += a
    films = []
    for _, name in FILMS:
        a = film_sound(game, name)
        films.append((len(data) // BANK, 0xA0 + len(data) % BANK // 256, len(a) // 128))
        data += a
    data += bytes(-len(data) % BANK)
    loop = signed(background(game, gam['locations']))
    first = len(data) // BANK
    return bytes(data) + loop, steps or [(255, 0, 0xA0, 0)], films, first, len(loop)


def character(hnm, gam):
    """(frames of the 8 directions, frames in one, speed, colours)."""
    hnm = cryo.Hnm(hnm)
    rec = gam['monster_types'][TYPE - 1]
    frames = []
    count = 0
    for d in range(8):
        first, count = actors.frame_number(rec, 1, d, 0)
        frames += [crop(hnm.frame(first - 1 + i)) for i in range(count)]
    colours = [(0, 0, 0)] * 256
    hp = hnm.palette
    for i, c in (hp.items() if isinstance(hp, dict) else enumerate(hp)):
        colours[i] = tuple(c)[:3]
    colours[0], colours[1], colours[2] = (0, 0, 0), (255, 255, 255), (0, 0, 0)   # the counter's
    return frames, count, int.from_bytes(rec[15:17], 'little'), colours


def legs():
    """The round's sides: (state 0-7, x and z to reach)."""
    out = []
    for i, (x, z) in enumerate(ROUND):
        nx, nz = ROUND[(i + 1) % len(ROUND)]
        dx, dz = (nx > x) - (nx < x), (nz > z) - (nz < z)
        assert 0 in (dx, dz) or abs(nx - x) == abs(nz - z), 'sides run along the 8 directions'
        out.append(([(0, 1), (1, 1), (1, 0), (1, -1), (0, -1), (-1, -1), (-1, 0), (-1, 1)].index((dx, dz)), nx, nz))
    return out


def picture(kfg, n):
    """(colours 96-255, the picture with its overlays, the overlays with their depths scaled)."""
    pal, bg, overlays = kfg.view(n - 1)
    bg = bytearray(bg)
    _, scale = actors.read_paths(kfg)
    for o in overlays:
        o['depth'] = o['depth'] * 0x4000 // scale
    for o in sorted(overlays, key=lambda o: -o['depth']):
        for r in range(o['h']):
            for c in range(o['w']):
                v = o['pixels'][r * o['w'] + c]
                if v and o['y'] + r < H and o['x'] + c < W:
                    bg[(o['y'] + r) * W + o['x'] + c] = v
    return pal, bytes(bg), overlays


def mask(o):
    """(first column / 4, first row, bytes a row, rows): without its empty edges."""
    first, last = o['x'] // 4, min(W, o['x'] + o['w'] + 3) // 4
    rows = []
    for r in range(min(o['h'], H - o['y'])):
        row = bytearray()
        for g in range(first, last):
            b = 0
            for k in range(4):
                c = g * 4 + k - o['x']
                if not (0 <= c < o['w'] and o['pixels'][r * o['w'] + c]):
                    b |= 3 << 2 * k
            row.append(b)
        rows.append(bytes(row))
    y = o['y']
    blank = lambda row: all(b == 255 for b in row)
    while rows and blank(rows[0]):
        rows.pop(0)
        y += 1
    while rows and blank(rows[-1]):
        rows.pop()
    while rows and all(r[0] == 255 for r in rows):
        rows = [r[1:] for r in rows]
        first += 1
    while rows and all(r[-1] == 255 for r in rows):
        rows = [r[:-1] for r in rows]
    return first, y, len(rows[0]) if rows else 0, rows


def exits(kfg, n):
    """The views to the left, right, ahead and behind (0: none, or not in this place). A door is a way
    ahead where there is no other."""
    out = []
    for cursor in EXITS:
        to = 0
        for h in kfg.navigation()[n - 1]['hotspots']:
            kind, p = cryo.hotspot_kind(h)
            if not to and h['cursor'] == cursor and kind == 'move' and p['location'] == 0:
                to = p['view']
        for h in kfg.navigation()[n - 1]['hotspots']:
            kind, p = cryo.hotspot_kind(h)
            if not to and h['cursor'] == cursor and kind == 'door':
                to = DOORS.get(p['door'], 0)
        out.append(to)
    return out


def vera(colours):
    out = bytearray()
    for r, g, b in colours:
        r, g, b = (min(15, (v + 8) // 17) for v in (r, g, b))
        out += bytes((g << 4 | b, r))
    return bytes(out)


def open_place(data):
    global place
    place = cryo.Kfg(data)


def view_file(n):
    kfg = place
    pal, bg, overlays = picture(kfg, n)
    _, scale = actors.read_paths(kfg)
    x, z, height, facing = actors.cameras(kfg, scale)[n - 1]
    items, masks = [], bytearray(MASKS)
    for o in sorted((o for o in overlays if o['depth'] <= FAR), key=lambda o: o['depth']):
        first, y, stride, rows = mask(o)
        while rows:              # none crosses from bank to bank
            at = len(masks) % BANK
            fit = (BANK - at) // stride
            if fit == 0:
                masks += bytes(BANK - at)
                continue
            part, rows = rows[:fit], rows[fit:]
            items.append(struct.pack('<BBBBHHBB', first, y, stride, len(part), o['depth'], 0xA000 + at,
                                     PICTURE + len(masks) // BANK, 0))
            masks += b''.join(part)
            y += len(part)
    assert len(items) <= MAX_ITEMS
    record = struct.pack('<hhhB4BB', x, z, height, facing, *exits(kfg, n), len(items)) + b''.join(items)
    picture_tiles, group, palettes = pack_picture(bg, pal)
    tmap = bytes((FIRST_PALETTE + g) << 4 | i >> 8 for i, g in enumerate(group))
    masks[:MASKS] = (tmap.ljust(0x400, b'\0') + vera(sum(palettes, []))).ljust(0x600, b'\0') + record.ljust(0x200, b'\0')
    return picture_tiles.ljust(PICTURE * BANK, b'\0') + masks


def reachable(kfg):
    seen, todo = {START}, [START]
    while todo:
        for to in exits(kfg, todo.pop()):
            if to and to not in seen:
                seen.add(to)
                todo.append(to)
    return sorted(seen)


def font():
    """8x8 4-bpp sprites, white with a black edge: 0-9, then F P S, T A L K."""
    rows = ['0e1b1b1b1b1b0e', '0c1c0c0c0c0c1e', '0e1b03060c181f', '0e1b030e031b0e', '060e161b1f0606',
            '1f181e03031b0e', '0e181e1b1b1b0e', '1f03060c0c0c0c', '0e1b1b0e1b1b0e', '0e1b1b0f03030e',
            '1f18181e181818', '1e1b1b1e181818', '0f18180e03031e',
            '1f0e0e0e0e0e0e', '0e1b1b1f1b1b1b', '1818181818181f', '1b1b1e1c1e1b1b']
    out = bytearray()
    for g in rows:
        b = bytes.fromhex(g)
        on = {(c + 1, r) for r in range(7) for c in range(5) if b[r] >> (4 - c) & 1}
        edge = {(x + dx, y + dy) for x, y in on for dx in (-1, 0, 1) for dy in (-1, 0, 1)}
        px = [1 if (x, y) in on else 2 if (x, y) in edge else 0 for y in range(8) for x in range(8)]
        out += bytes(px[i] << 4 | px[i + 1] for i in range(0, 64, 2))
    return bytes(out)


def scene(**n):
    """SCENE.BIN: main.c's `scene`, in its order."""
    out = bytearray(b'DL' + struct.pack('<H', VERSION))
    b = lambda *names: out.extend(bytes(n[k] for k in names))
    h = lambda *names: out.extend(b''.join(struct.pack('<H', n[k] & 0xFFFF) for k in names))

    def array(kind, values, size):
        assert len(values) <= size
        out.extend(b''.join(struct.pack(kind, v) for v in [*values] + [0] * (size - len(values))))
    b('frames', 'speed', 'height', 'start', 'slot_bank', 'slot_banks', 'slots', 'sound_bank', 'loop_bank', 'loop_end_bank')
    h('loop_end')
    b('film_bank', 'head_bank', 'voice_bank', 'head_tile_bank')
    h('head_tiles')
    b('indoors_first', 'indoors_last', 'legs', 'steps', 'talks')
    for name in ('step_frame', 'step_banks', 'step_pages', 'step_size'):
        array('<B', n[name], 4)
    array('<B', n['film_banks'], 2)
    array('<B', n['film_pages'], 2)
    array('<H', n['film_size'], 2)
    array('<B', n['leg_state'], 8)
    array('<h', n['leg_x'], 8)
    array('<h', n['leg_z'], 8)
    h('start_x', 'start_z')
    array('<B', n['talk_lines'], MAX_LINES)
    array('<B', n['talk_count'], MAX_LINES)
    array('<B', n['head_first'], 25)
    array('<B', n['head_count'], 25)
    array('<B', n['head_banks'], MAX_HEADS)
    array('<H', n['head_at'], MAX_HEADS)
    array('<B', sum(n['sets'], []), SETS * 16)
    for i in range(6):           # bank, page, x, y, width, height
        array('<B', [t[i] for t in n['table']], MAX_FRAMES)
    return bytes(out)


def main():
    if len(sys.argv) not in (2, 3) or sys.argv[1] in ('-h', '--help'):
        sys.exit(__doc__.split('\n\nBoth ')[0])
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, 'build')
    try:
        game = Game(sys.argv[1])
    except OSError as e:
        sys.exit(f'{sys.argv[1]}: {e.strerror or e}')
    kfg_data, hnm, gam = [game.read(n) for n in ('CAB1.KFG', 'MO\\FARM0001.HNM', 'TMP.GAM')]
    if not (kfg_data and hnm and gam):
        sys.exit("That doesn't look like Dragon Lore's first CD: it should have the file DRAGON1.")
    gam = world.parse(gam)
    os.makedirs(os.path.join(out, 'VIEWS'), exist_ok=True)

    def save(name, data):
        with open(os.path.join(out, name), 'wb') as f:
            f.write(data)
    print('The farmer...', flush=True)
    frames, count, speed, colours = character(hnm, gam)
    anim, at, sets = pack_character(frames, colours)
    save('ANIM.BIN', anim)
    save('PAL.BIN', vera(colours[:64]))
    save('FONT.BIN', font())
    print('Sounds...', flush=True)
    sound, steps, films, loop, loop_size = pack_sound(game, gam)
    save('SOUND.BIN', sound)
    print("The door's films...", flush=True)
    for file, name in FILMS:
        data = game.read(f'A4\\{name}.HNM')
        if data:
            save(file, film(data))
    print('What he says...', flush=True)
    head = pack_head(game, gam, colours)
    if head:
        save('HEAD.BIN', head[0])
        for n, data in head[6].items():
            save(f'TALK{n:02}.BIN', data)

    views = reachable(cryo.Kfg(kfg_data))
    sizes = []
    with concurrent.futures.ProcessPoolExecutor(initializer=open_place, initargs=(kfg_data,)) as pool:
        for n, data in zip(views, pool.map(view_file, views)):
            save(f'VIEWS/V{n:03}.BIN', data)
            sizes.append(len(data))
            print(f'\rThe farm: view {len(sizes)} of {len(views)}', end='', flush=True)
    print()
    sound_bank = 1 + -(-len(anim) // BANK)
    first = sound_bank + -(-len(sound) // BANK) + 1      # (one for a film's or a line's first sector)
    head_bank = first
    if head:
        first += -(-len(head[0]) // BANK) + VOICE_BANKS
    banks = -(-max(sizes) // BANK)
    slots = min(20, (256 - first) // banks)
    assert slots >= 6, 'a view, its four neighbours and one to replace must fit'
    _, tile_bank, head_at, head_first, head_count, places, _ = head or (0, 0, [], [], [], 0, 0)
    save('SCENE.BIN', scene(
        frames=count, speed=speed, height=HEIGHT, start=START, slot_bank=first, slot_banks=banks, slots=slots,
        sound_bank=sound_bank, loop_bank=sound_bank + loop, loop_end_bank=sound_bank + loop + loop_size // BANK,
        loop_end=0xA000 + loop_size % BANK, film_bank=head_bank - 1, head_bank=head_bank, voice_bank=first - VOICE_BANKS,
        head_tile_bank=head_bank + tile_bank, head_tiles=places, indoors_first=INDOORS[0], indoors_last=INDOORS[1],
        legs=len(ROUND), steps=len(steps), talks=len(TALKS) if head else 0,
        step_frame=[t[0] for t in steps], step_banks=[t[1] for t in steps], step_pages=[t[2] for t in steps],
        step_size=[t[3] for t in steps], film_banks=[t[0] for t in films], film_pages=[t[1] for t in films],
        film_size=[t[2] for t in films], leg_state=[g[0] for g in legs()], leg_x=[g[1] for g in legs()],
        leg_z=[g[2] for g in legs()], start_x=ROUND[0][0], start_z=ROUND[0][1],
        talk_lines=[n for t in TALKS for n in t], talk_count=[len(t) for t in TALKS],
        head_first=head_first, head_count=head_count, head_banks=[head_bank + a[0] for a in head_at],
        head_at=[a[1] << 8 | a[2] for a in head_at], sets=sets, table=[a + f[:4] for a, f in zip(at, frames)]))
    program = os.path.join(HERE, 'FARM.PRG')
    if os.path.exists(program):
        if os.path.abspath(out) != HERE:
            shutil.copy(program, out)
    else:
        print('There is no FARM.PRG here: make it with cc65 ("make"), and put it with the rest.')
    if game.missing:
        print('Not there, so left out:', ', '.join(game.missing))
    print(f'Done: {len(views)} views, {slots} of them in memory at a time. It is all in {os.path.abspath(out)}')


if __name__ == '__main__':
    main()
