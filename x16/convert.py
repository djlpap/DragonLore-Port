#!/usr/bin/env python3
"""Turn Dragon Lore's farm and one walking character into files for the X16 test.

    convert.py CAB1.KFG FARM0001.HNM TMP.GAM OUTDIR

Writes OUTDIR/PAL.BIN, FONT.BIN, ANIM.BIN, VIEWS/*.BIN and scene.h. They hold game data (your own
copy's), so they stay out of the repository. Needs numpy.

Both the pictures and the character are cut into 8x8 tiles of 4 bits a pixel, 0 and 15 colours, each
tile choosing one of a few sets of 15: half the size of 8 bits, and hardly to be told from it.

PAL.BIN    colours 0-63, the counter's and the character's, as VERA has them (12 bits: the PC's have 18).
ANIM.BIN   for RAM banks 1 up: his walk in 8 directions. A frame starts on a page: 23 rows of 18 tile
           numbers (0 is empty), how many of its tiles use each of the 8 sets, then at 448 the tiles in
           that order. The sets are picks of his own 47 colours: the program makes 8 bits a pixel of
           them again as it copies them to VERA (FX's affine helper can't change palettes by the tile).
VIEWS      one file a view, V001.BIN up, for a run of RAM banks. The picture with its overlays drawn in:
           1000 tiles; in the fifth bank the high bytes of its tile map (VERA's 12 palettes from the
           fourth), at $A400 those palettes, at $A600 the view's record (view_file() below), and from
           $A800 the overlays' masks. In a mask a byte covers 4 pixels, 2 bits each, 00 where the overlay
           is and 11 elsewhere: VERA FX's write mask, so a byte written with an empty cache clears just
           the hidden pixels of the character.
"""
import concurrent.futures
import os
import struct
import sys

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")     # a process a view is enough
import numpy as np   # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import actors, cryo, world   # noqa: E402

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


def pack_picture(bg, pal):
    """(1000 tiles, their palettes, the palettes: 12 x 16 colours)."""
    t = blocks(np.frombuffer(bg, np.uint8).reshape(H, W))
    rgb = np.zeros((256, 3))
    for i, c in pal.items():
        rgb[i] = c

    def choose(w, rng):
        u = w > 0
        return snap(cluster(rgb[u], w[u], 15, rng)) if u.any() else np.zeros((15, 3))

    group, palettes = share(histograms(t).astype(float), rgb, PALETTES, choose)
    to = np.stack([distances(rgb, p).argmin(1) + 1 for p in palettes])
    return nibbles(to[group[:, None], t]).tobytes(), group, [[(0, 0, 0)] + [tuple(int(v) for v in c) for c in p]
                                                               for p in palettes]


def character(hnm_file, gam_file):
    """(frames of the 8 directions, frames in one, speed, colours)."""
    hnm = cryo.Hnm(open(hnm_file, 'rb').read())
    rec = world.parse(open(gam_file, 'rb').read())['monster_types'][TYPE - 1]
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
    """The views to the left, right, ahead and behind (0: none, or not on this ground)."""
    out = []
    for cursor in EXITS:
        to = 0
        for h in kfg.navigation()[n - 1]['hotspots']:
            kind, p = cryo.hotspot_kind(h)
            if not to and h['cursor'] == cursor and kind == 'move' and p['location'] == 0:
                to = p['view']
        out.append(to)
    return out


def vera(colours):
    out = bytearray()
    for r, g, b in colours:
        r, g, b = (min(15, (v + 8) // 17) for v in (r, g, b))
        out += bytes((g << 4 | b, r))
    return bytes(out)


def view_file(kfg_file, n):
    kfg = cryo.Kfg(open(kfg_file, 'rb').read())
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


def reachable(kfg_file):
    kfg = cryo.Kfg(open(kfg_file, 'rb').read())
    seen, todo = {START}, [START]
    while todo:
        for to in exits(kfg, todo.pop()):
            if to and to not in seen:
                seen.add(to)
                todo.append(to)
    return sorted(seen)


def font():
    """8x8 4-bpp sprites, white with a black edge: 0-9, then F P S."""
    rows = ['0e1b1b1b1b1b0e', '0c1c0c0c0c0c1e', '0e1b03060c181f', '0e1b030e031b0e', '060e161b1f0606',
            '1f181e03031b0e', '0e181e1b1b1b0e', '1f03060c0c0c0c', '0e1b1b0e1b1b0e', '0e1b1b0f03030e',
            '1f18181e181818', '1e1b1b1e181818', '0f18180e03031e']
    out = bytearray()
    for g in rows:
        b = bytes.fromhex(g)
        on = {(c + 1, r) for r in range(7) for c in range(5) if b[r] >> (4 - c) & 1}
        edge = {(x + dx, y + dy) for x, y in on for dx in (-1, 0, 1) for dy in (-1, 0, 1)}
        px = [1 if (x, y) in on else 2 if (x, y) in edge else 0 for y in range(8) for x in range(8)]
        out += bytes(px[i] << 4 | px[i + 1] for i in range(0, 64, 2))
    return bytes(out)


def main():
    kfg_file, hnm_file, gam_file, out = sys.argv[1:5]
    os.makedirs(os.path.join(out, 'VIEWS'), exist_ok=True)
    save = lambda name, data: open(os.path.join(out, name), 'wb').write(data)
    frames, count, speed, colours = character(hnm_file, gam_file)
    anim, at, sets = pack_character(frames, colours)
    save('ANIM.BIN', anim)
    save('PAL.BIN', vera(colours[:64]))
    save('FONT.BIN', font())
    views = reachable(kfg_file)
    sizes = []
    with concurrent.futures.ProcessPoolExecutor() as pool:
        for n, data in zip(views, pool.map(view_file, [kfg_file] * len(views), views)):
            save(f'VIEWS/V{n:03}.BIN', data)
            sizes.append(len(data))
    first = 1 + -(-len(anim) // BANK)
    banks = -(-max(sizes) // BANK)
    slots = (256 - first) // banks
    assert slots >= 6, 'a view, its four neighbours and one to replace must fit'
    table = [a + f[:4] for a, f in zip(at, frames)]
    col = lambda i: ','.join(str(t[i]) for t in table)
    with open(os.path.join(out, 'scene.h'), 'w') as f:
        f.write('/* made by convert.py */\n')
        f.write(f'#define FRAMES {count}   /* a direction */\n#define SPEED {speed}\n#define ACTOR_HEIGHT {HEIGHT}\n')
        f.write(f'#define START_VIEW {START}\n#define SLOT_BANK {first}\n#define SLOT_BANKS {banks}\n#define SLOTS {slots}\n')
        f.write(f'#define MAX_ITEMS {MAX_ITEMS}\n#define LEGS {len(ROUND)}\n#define START_X {ROUND[0][0]}\n#define START_Z {ROUND[0][1]}\n')
        for i, n in enumerate(('frameBank', 'framePage', 'frameX', 'frameY', 'frameW', 'frameH')):
            f.write(f'static const uint8_t {n}[] = {{{col(i)}}};\n')
        f.write(f'static const uint8_t sets[{SETS}][16] = {{' + ','.join('{' + ','.join(map(str, p)) + '}' for p in sets) + '};\n')
        f.write('static const uint8_t legState[] = {' + ','.join(str(g[0]) for g in legs()) + '};\n')
        f.write('static const int16_t legX[] = {' + ','.join(str(g[1]) for g in legs()) + '};\n')
        f.write('static const int16_t legZ[] = {' + ','.join(str(g[2]) for g in legs()) + '};\n')
    print(f'{len(table)} frames, {len(anim) // 1024} KB; {len(views)} views, {sum(sizes) // 1024} KB, '
          f'{banks} banks each, {slots} in memory at a time')


if __name__ == '__main__':
    main()
