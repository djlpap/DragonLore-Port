#!/usr/bin/env python3
"""Turn Dragon Lore's farm and one walking character into files for the X16 test.

    convert.py CAB1.KFG FARM0001.HNM TMP.GAM OUTDIR

Writes OUTDIR/PAL.BIN, FONT.BIN, ANIM.BIN, VIEWS/*.BIN and scene.h. They hold game data (your own
copy's), so they stay out of the repository.

PAL.BIN    colours 0-95, the counter's and the character's, as VERA has them (12 bits: the PC's have 18).
ANIM.BIN   for RAM banks 1 up: his walk in 8 directions. Each frame starts on a page: a 32x24 map of
           tile numbers, then its 8x8 tiles. Tile 0 is empty and equal tiles are stored once. That is
           the shape VERA FX's affine helper reads.
VIEWS      one file a view, V001.BIN up, for a run of RAM banks. The picture (320x200, a byte a pixel,
           its overlays drawn in), at $BA00 of the eighth bank colours 96-255 and the view's record
           (record() below), then the overlays' masks. In a mask a byte covers 4 pixels, 2 bits each,
           00 where the overlay is and 11 elsewhere: VERA FX's write mask, so a byte written with an
           empty cache clears just the hidden pixels of the character.
"""
import concurrent.futures
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import actors, cryo, world   # noqa: E402

START = 81                   # the view it opens on (1-based)
TYPE = 8                     # the farmer
HEIGHT = 150                 # his VARIABLE.MON record's
FAR = 2420                   # nothing further is drawn
W, H = 320, 200
BANK = 8192
PICTURE = 8                  # banks: 64000 bytes and the record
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


def tiles(w, h, px):
    """(32x24 map, tiles): tile 0 empty."""
    known = {bytes(64): 0}
    order = [bytes(64)]
    tmap = bytearray(32 * 24)
    for ty in range((h + 7) // 8):
        for tx in range((w + 7) // 8):
            t = bytes(px[(ty * 8 + r) * w + tx * 8 + c] if ty * 8 + r < h and tx * 8 + c < w else 0
                      for r in range(8) for c in range(8))
            if t not in known:
                known[t] = len(order)
                order.append(t)
            tmap[ty * 32 + tx] = known[t]
    assert len(order) <= 199, 'the VRAM has room for 199 tiles'
    return bytes(tmap), b''.join(order), len(order)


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
    items, masks = [], bytearray()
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
    data = bg + vera([pal[i] for i in range(96, 256)]) + record
    if masks:
        data = data.ljust(PICTURE * BANK, b'\0') + masks
    return data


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
    """8x8 4-bpp sprites (main() puts an empty line before them), white with a black edge: 0-9, then F P S."""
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
    anim = bytearray()
    table = []
    for x, y, w, h, px in frames:
        tmap, data, n = tiles(w, h, px)
        anim += bytes(-len(anim) % 256)
        table.append((1 + len(anim) // BANK, len(anim) % BANK // 256, n, x, y, w, h))
        anim += tmap + data
    save('ANIM.BIN', anim)
    save('PAL.BIN', vera(colours[:96]))
    save('FONT.BIN', bytes(W) + font())
    views = reachable(kfg_file)
    sizes = []
    with concurrent.futures.ProcessPoolExecutor() as pool:
        for n, data in zip(views, pool.map(view_file, [kfg_file] * len(views), views)):
            save(f'VIEWS/V{n:03}.BIN', data)
            sizes.append(len(data))
    first = 1 + -(-len(anim) // BANK)
    banks = -(-max(sizes) // BANK)
    slots = (256 - first) // banks
    assert slots >= 5, 'a view and its four neighbours must fit'
    col = lambda i: ','.join(str(t[i]) for t in table)
    with open(os.path.join(out, 'scene.h'), 'w') as f:
        f.write('/* made by convert.py */\n')
        f.write(f'#define FRAMES {count}   /* a direction */\n#define SPEED {speed}\n#define ACTOR_HEIGHT {HEIGHT}\n')
        f.write(f'#define START_VIEW {START}\n#define SLOT_BANK {first}\n#define SLOT_BANKS {banks}\n#define SLOTS {slots}\n')
        f.write(f'#define MAX_ITEMS {MAX_ITEMS}\n#define LEGS {len(ROUND)}\n#define START_X {ROUND[0][0]}\n#define START_Z {ROUND[0][1]}\n')
        for i, n in enumerate(('frameBank', 'framePage', 'frameTiles', 'frameX', 'frameY', 'frameW', 'frameH')):
            f.write(f'static const uint8_t {n}[] = {{{col(i)}}};\n')
        f.write('static const uint8_t legState[] = {' + ','.join(str(g[0]) for g in legs()) + '};\n')
        f.write('static const int16_t legX[] = {' + ','.join(str(g[1]) for g in legs()) + '};\n')
        f.write('static const int16_t legZ[] = {' + ','.join(str(g[2]) for g in legs()) + '};\n')
    print(f'{len(table)} frames, {len(anim) // 1024} KB; {len(views)} views, {sum(sizes) // 1024} KB, '
          f'{banks} banks each, {slots} in memory at a time')


if __name__ == '__main__':
    main()
