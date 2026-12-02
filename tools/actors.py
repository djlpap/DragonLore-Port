#!/usr/bin/env python3
"""Characters in a location: where they stand, which frame they show, and where
that frame lands on screen. Reference for port/src/actors.cpp.

usage: actors.py LOCATION.KFG VARIABLE.MON TMP.GAM [TRIG [MO/xxx.HNM]]
prints every character of the location with its screen box in each view
(the same report as `dlview actors`)."""
import math, struct, sys
import cryo, world

FOCAL = 220            # 0x1ca7e4: the depth at which a frame is drawn 1:1
NEAR, FAR = 50, 2420   # 0x14111: visible if NEAR < depth <= FAR


def s16(b, o): return struct.unpack_from('<h', b, o)[0]


def scaled(v, scale):
    """Location coordinates are stored at 1/scale of the engine's (0x1c8ea)."""
    return int(v * 0x4000 / scale)   # idiv truncates toward zero


def read_paths(kfg):
    """Block g0 (loader 0x1c5d5): u16 n, 4 x s16 bounds, 8 bytes, n x u16 sizes
    and the data they size, then 5 paths {u16 number, u16 count, count x 16-byte
    point}, then u32 scale (0 = 0x4000) and u8 flag.
    A point is {u16 a, u16 state, u16 map x, u16 map y, s16 x, s16 z, 4 x 0}.
    Returns (paths, scale): paths[k] is the list of points of path k+1."""
    o = kfg.globals[0]
    g = kfg.d[o + 4:o + 4 + cryo.u32(kfg.d, o)]
    n = cryo.u16(g, 0)
    p = 18
    sizes = [cryo.u16(g, p + 2 * i) for i in range(n)]
    p += 2 * n + sum(sizes)
    paths = []
    for k in range(1, 6):
        pts = []
        if cryo.u16(g, p) == k:
            c = cryo.u16(g, p + 2)
            for i in range(c):
                q = p + 4 + 16 * i
                pts.append(dict(a=cryo.u16(g, q), state=cryo.u16(g, q + 2),
                                x=s16(g, q + 8), z=s16(g, q + 10)))
            p += 4 + 16 * c
        paths.append(pts)
    scale = cryo.u32(g, p) & 0xFFFF or 0x4000
    return paths, scale


def cameras(kfg, scale):
    """Per node: (x, z, height, facing) from g1 +0xF, x and z rescaled (0x1c8ea)."""
    o = kfg.globals[1]
    b = kfg.d[o + 4:o + 4 + cryo.u32(kfg.d, o)]
    out = []
    for i in range(cryo.u16(b, 0)):
        p = cryo.u16(b, 2 + 2 * i) + 0xF
        out.append((scaled(s16(b, p), scale), scaled(s16(b, p + 2), scale),
                    s16(b, p + 4), b[p + 6]))
    return out


def trig_table(data=None):
    """TRIG: 1025 x (s16 sin, s16 cos) in 1.14 fixed point. Without the file,
    the same values are computed."""
    if data:
        return [struct.unpack_from('<hh', data, 4 * i) for i in range(1024)]
    return [(round(16384 * math.sin(i * math.pi / 512)), round(16384 * math.cos(i * math.pi / 512)))
            for i in range(1024)]


def hi16(a, b):
    """imul of two s16 values, keeping the high word (the engine's >> 16)."""
    return (a * b) >> 16


def to_camera(trig, cam, x, z):
    """0x14111: (lateral, depth) of a point seen from camera cam."""
    sin, cos = trig[cam[3] * 128]
    dx = ((x - cam[0] + 0x8000) & 0xFFFF) - 0x8000
    dz = ((z - cam[1] + 0x8000) & 0xFFFF) - 0x8000
    lateral = hi16(dx, cos) - hi16(dz, sin)
    depth = hi16(dx, sin) + hi16(dz, cos)
    return lateral, depth


def tdiv(a, b):
    """idiv: truncates toward zero."""
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b > 0) else -q


def project(lateral, depth, height, cam_height, fx, fy, fw, fh):
    """0x23739: screen box (x, y, w, h) of a frame drawn at (fx, fy) on its
    320x200 canvas, for a character `height` above the floor."""
    w = fw * FOCAL // depth
    h = fh * FOCAL // depth
    x = tdiv((lateral - (160 - fx)) * FOCAL, depth) + 160
    y = tdiv((height - (200 - fy - cam_height)) * FOCAL, depth) + 100
    return x, y, w, h


def columns(depth, out_w, src_w):
    """Source column for each output column. For depth >= 220 the engine uses
    tables built by 0x235c8 for depths 220, 228, ...; nearer than that it steps
    by depth/220 in 16.16 fixed point (0x13ff2)."""
    if depth >= FOCAL:
        zq = FOCAL + (depth - FOCAL) // 8 * 8
        step = 320 * FOCAL // (320 * FOCAL // zq)
        d, out = FOCAL - 1, []
        for i in range(320):
            d -= FOCAL
            if d <= 0:
                d += step
                out.append(i)
        return [min(c, src_w - 1) for c in out[:out_w]]
    step = (depth << 16) // FOCAL
    return [min((j * step) >> 16, src_w - 1) for j in range(out_w)]


def rows(depth, out_h, src_h):
    if depth >= FOCAL:
        zq = FOCAL + (depth - FOCAL) // 8 * 8
        step = 200 * FOCAL // (200 * FOCAL // zq)
        d, out = FOCAL - 1, []
        for i in range(201):
            d -= FOCAL
            if d <= 0:
                d += step
                out.append(i)
        return [min(c, src_h - 1) for c in out[:out_h]]
    step = (depth << 16) // FOCAL
    return [min((j * step) >> 16, src_h - 1) for j in range(out_h)]


# Monster state (0x1ca63d, the dispatch table at 0x1c415d) -> animation.
# 0..7 walk in one of 8 directions towards the next path point (animation 1).
STATE_ANIM = {8: 2, 9: 3, 10: 4, 11: 5, 12: 6, 13: 7, 14: 8, 15: 9, 16: 10, 17: 11,
              18: 12, 19: 13, 21: 15, 22: 16, 23: 17, 24: 18, 25: 19}
DIRECTIONAL = (1, 7, 14)   # 0x13506: these animations have count frames per direction


def animation(state):
    return 1 if state < 8 else STATE_ANIM.get(state, 0)


def frame_number(mtype, anim, direction, counter):
    """0x134c7: 1-based frame in MO\\<type>.HNM (index = number - 1).
    mtype is the 169-byte TMP.GAM record: at +0x11, u16 first and u16 count per animation."""
    first, count = struct.unpack_from('<HH', mtype, 0x11 + 4 * (anim - 1))
    extra = count * direction if anim in DIRECTIONAL else 0
    return first + extra + counter, count


def location_monsters(mon, location):
    """VARIABLE.MON: u16 n, n x 45 bytes; record N belongs to location N.
    +0 type, +2 path, +3 point, +4 facing, +9 x, +0xb height, +0xd z."""
    r = mon[2 + 45 * (location - 1):2 + 45 * location]
    if not r or r[0] == 0:
        return []
    return [dict(type=r[0], state=r[1], path=r[2], point=r[3], facing=r[4],
                 x=s16(r, 9), height=s16(r, 0xb), z=s16(r, 0xd))]


def place(m, paths, scale):
    """Start position (0x13168, 0x13290, 0x132de): a character never placed (x = 0) goes to
    the first point of its path (the record's point byte is not used: the point starts again
    at 1); otherwise it stays where the record says, in the state it was in."""
    pts = paths[m['path'] - 1] if m['path'] else []
    if m['x'] == 0 and pts and m['state'] < 8:
        pt = pts[0]
        return s16v(scaled(pt['x'], scale)), s16v(scaled(pt['z'], scale)), pt['state'], (pt['state'] + 4) & 7
    return m['x'], m['z'], m['state'], m['facing']


def s16v(v):
    """The game's coordinates are 16-bit."""
    return (v + 0x8000) % 0x10000 - 0x8000


def fnv(b):
    h = 0x811c9dc5
    for c in b:
        h = ((h ^ c) * 0x01000193) & 0xFFFFFFFF
    return h


def draw(frame, lateral, depth, height, cam_height):
    """Scaled frame: (box, pixels), like port/src/actors.cpp drawActor."""
    fx, fy, fw, fh, px = frame
    x, y, w, h = project(lateral, depth, height, cam_height, fx, fy, fw, fh)
    cols, rws = columns(depth, w, fw), rows(depth, h, fh)
    out = bytes(px[r * fw + c] for r in rws for c in cols)
    return (x, y, len(cols), len(rws)), out


def main():
    kfg = cryo.Kfg(open(sys.argv[1], 'rb').read())
    mon = open(sys.argv[2], 'rb').read()
    w = world.parse(open(sys.argv[3], 'rb').read())
    trig = trig_table(open(sys.argv[4], 'rb').read() if len(sys.argv) > 4 else None)
    hnm = cryo.Hnm(open(sys.argv[5], 'rb').read()) if len(sys.argv) > 5 else None
    name = sys.argv[1].replace('\\', '/').split('/')[-1].upper().split('.')[0]
    loc = [n.split('.')[0] for n in w['locations']].index(name) + 1
    paths, scale = read_paths(kfg)
    print(f'{name}: location {loc}, scale {scale}, paths {[len(p) for p in paths]}')
    for m in location_monsters(mon, loc):
        mt = w['monster_types'][m['type'] - 1]
        x, z, state, facing = place(m, paths, scale)
        anim = animation(state)
        print(f" type {m['type']} {world.name13(mt, 0)} at {x},{z} height {m['height']}"
              f" state {state} anim {anim} facing {facing}")
        for n, cam in enumerate(cameras(kfg, scale), 1):
            lat, depth = to_camera(trig, cam, x, z)
            if not NEAR < depth <= FAR:
                continue
            fr, _ = frame_number(mt, anim, (facing - cam[3]) & 7, 0)
            line = f'  view {n}: camera {cam} lateral {lat} depth {depth} frame {fr}'
            if hnm and 1 <= fr <= len(hnm):
                box, px = draw(hnm.frame(fr - 1), lat, depth, m['height'], cam[2])
                line += f' box {box} {fnv(px):08x}'
            print(line)


if __name__ == '__main__':
    main()
