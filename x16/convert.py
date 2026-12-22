#!/usr/bin/env python3
"""Turn one Dragon Lore view and one walking character into files for the X16 prototype.

    convert.py CAB1.KFG FARM0001.HNM TMP.GAM OUTDIR

Writes OUTDIR/BG.BIN, PAL.BIN, ANIM.BIN, MASK.BIN, FONT.BIN and scene.h. They hold game data
(your own copy's), so they stay out of the repository.

BG.BIN    320x200 pixels, one byte each, for VRAM $00000: the picture with its overlays drawn in.
PAL.BIN   256 VERA colours (12 bits: the PC's have 18).
ANIM.BIN  for RAM banks 1 up. Each frame starts on a page: a 32x24 map of tile numbers, then its
          8x8 tiles. Tile 0 is empty and equal tiles are stored once. That is the shape VERA FX's
          affine helper reads.
MASK.BIN  for the banks after it, two per zone. Zone z is the character standing behind the
          nearest z overlays. A byte covers 4 pixels, 2 bits each, 11 where the character shows and
          00 where scenery hides him: VERA FX's write mask, so a byte written with an empty cache
          clears just the hidden pixels.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import actors, cryo, world   # noqa: E402

VIEW = 81                    # 1-based
TYPE = 8                     # the farmer
HEIGHT = 150                 # his VARIABLE.MON record's
DIRS = (0, 4)                # towards you, away from you
FAR, NEAR = 1200, 250        # the depths he walks between
W, H = 320, 200
BANK = 8192
ROWS_PER_BANK = 100          # mask rows (80 bytes) in a bank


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
    assert len(order) <= 240, 'the VRAM has room for 240 tiles'
    return bytes(tmap), b''.join(order), len(order)


def load(kfg_file, hnm_file, gam_file):
    kfg = cryo.Kfg(open(kfg_file, 'rb').read())
    hnm = cryo.Hnm(open(hnm_file, 'rb').read())
    rec = world.parse(open(gam_file, 'rb').read())['monster_types'][TYPE - 1]
    _, scale = actors.read_paths(kfg)
    camera = actors.cameras(kfg, scale)[VIEW - 1]
    pal, bg, overlays = kfg.view(VIEW - 1)
    bg = bytearray(bg)
    for o in overlays:
        o['depth'] = o['depth'] * 0x4000 // scale
    for o in sorted(overlays, key=lambda o: -o['depth']):
        for r in range(o['h']):
            for c in range(o['w']):
                v = o['pixels'][r * o['w'] + c]
                if v and o['y'] + r < H and o['x'] + c < W:
                    bg[(o['y'] + r) * W + o['x'] + c] = v
    near = sorted((o for o in overlays if o['depth'] <= FAR), key=lambda o: o['depth'])
    colours = [(0, 0, 0)] * 256
    hp = hnm.palette
    for i, c in (hp.items() if isinstance(hp, dict) else enumerate(hp)):
        colours[i] = tuple(c)[:3]
    for i, c in pal.items():
        colours[i] = c
    colours[0], colours[1], colours[2] = (0, 0, 0), (255, 255, 255), (0, 0, 0)   # the counter's
    frames = []
    count = 0
    for d in DIRS:
        first, count = actors.frame_number(rec, 1, d, 0)
        frames += [crop(hnm.frame(first - 1 + i)) for i in range(count)]
    speed = int.from_bytes(rec[15:17], 'little')
    return dict(bg=bytes(bg), colours=colours, zones=near, frames=frames, count=count,
                camera=camera, speed=speed)


def zone_masks(zones):
    hidden = [bytearray(W * H)]
    for o in zones:
        m = bytearray(hidden[-1])
        for r in range(o['h']):
            for c in range(o['w']):
                if o['pixels'][r * o['w'] + c] and o['y'] + r < H and o['x'] + c < W:
                    m[(o['y'] + r) * W + o['x'] + c] = 1
        hidden.append(m)
    return hidden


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
    out = sys.argv[4]
    s = load(*sys.argv[1:4])
    os.makedirs(out, exist_ok=True)
    pal = bytearray()
    for r, g, b in s['colours']:
        r, g, b = (min(15, (v + 8) // 17) for v in (r, g, b))
        pal += bytes((g << 4 | b, r))
    anim = bytearray()
    table = []
    for x, y, w, h, px in s['frames']:
        tmap, data, n = tiles(w, h, px)
        anim += bytes(-len(anim) % 256)
        table.append((1 + len(anim) // BANK, len(anim) % BANK // 256, n, x, y, w, h))
        anim += tmap + data
    mask = bytearray()
    bounds = []
    hidden = zone_masks(s['zones'])
    for m in hidden[1:]:
        ys = [r for r in range(H) if any(m[r * W:(r + 1) * W])]
        bounds.append((ys[0], ys[-1] + 1))
        for start in range(0, H, ROWS_PER_BANK):
            b = bytearray()
            for i in range(start * W, (start + ROWS_PER_BANK) * W, 4):
                b.append(sum((0 if m[i + k] else 3) << 2 * k for k in range(4)))
            mask += b + bytes(BANK - len(b))
    mask_bank = 1 + -(-len(anim) // BANK)
    last = mask_bank + len(mask) // BANK - 1
    assert last <= 63, f'{last} banks: more than a 512 KB machine has'
    for name, data in (('BG', s['bg']), ('PAL', pal), ('ANIM', anim), ('MASK', mask), ('FONT', bytes(W) + font())):
        open(os.path.join(out, name + '.BIN'), 'wb').write(data)
    col = lambda i: ','.join(str(t[i]) for t in table)
    with open(os.path.join(out, 'scene.h'), 'w') as f:
        f.write('/* made by convert.py */\n')
        f.write(f'#define FRAMES {s["count"]}   /* a direction */\n#define FAR_DEPTH {FAR}\n#define NEAR_DEPTH {NEAR}\n')
        f.write(f'#define FEET {HEIGHT - 200 + s["camera"][2]}\n#define MASK_BANK {mask_bank}\n#define ZONES {len(bounds)}\n')
        # walking on a diagonal (view 81 looks along one): x and z both change by the speed,
        # and camera space is a quarter of the world's scale
        f.write(f'#define SPEED {round(s["speed"] * 2 ** 0.5 / 4 * 256)}   /* depth a tick, 8.8 */\n')
        for i, n in enumerate(('frameBank', 'framePage', 'frameTiles', 'frameX', 'frameY', 'frameW', 'frameH')):
            f.write(f'static const uint8_t {n}[] = {{{col(i)}}};\n')
        f.write('static const uint16_t zoneDepth[] = {' + ','.join(str(o['depth']) for o in s['zones']) + '};\n')
        f.write('static const uint8_t zoneTop[] = {' + ','.join(str(b[0]) for b in bounds) + '};\n')
        f.write('static const uint8_t zoneEnd[] = {' + ','.join(str(b[1]) for b in bounds) + '};\n')
    print(f'{len(table)} frames, {len(anim) // 1024} KB; {len(bounds)} zones at depths '
          f'{[o["depth"] for o in s["zones"]]}, {len(mask) // 1024} KB; RAM banks 1-{last}')


if __name__ == '__main__':
    main()
