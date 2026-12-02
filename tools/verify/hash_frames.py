#!/usr/bin/env python3
"""Reference output for port/tests/decode_test (same format), from the Python decoders.
usage: hash_frames.py FILE..."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from cryo import Hnm, Kfg, Spr
from hnm4 import Hnm4
import save as savefile
import cond
import dialogue
import world as worldfile

def fnv(b):
    h = 2166136261
    for c in b:
        h = ((h ^ c) * 16777619) & 0xFFFFFFFF
    return h

def voc(d):
    p = d[20] | d[21] << 8; rate = 0; out = bytearray()
    while p < len(d) and d[p]:
        t = d[p]; n = d[p + 1] | d[p + 2] << 8 | d[p + 3] << 16; b = p + 4
        if t == 1:
            rate = 1000000 // (256 - d[b]); out += d[b + 2:b + n]
        elif t == 2:
            out += d[b:b + n]
        p = b + n
    return rate, bytes(out)

for path in sys.argv[1:]:
    name = os.path.basename(path); ext = name.rsplit('.', 1)[-1].upper()
    d = open(path, 'rb').read()
    if name.upper().startswith('DRAG') and ext == 'BIN':
        for c, lines in enumerate(dialogue.parse(d), 1):
            for i, ln in enumerate(lines, 1):
                print(f"{name} {c} {i} voice {ln['voice']} {fnv(ln['text'].encode('cp437')):08x}")
    elif name.upper() == 'TMP.GAM':
        w = worldfile.parse(d)
        all_ = ''.join(v + ',' for v in w['voices']).encode('latin1')
        print(f"{name} voices {len(w['voices'])} {fnv(all_):08x}")
        for h in w['heads']:
            pairs = ' '.join(f"{struct.unpack_from('<H', h, 0x11 + 4 * j)[0]}/{struct.unpack_from('<H', h, 0x13 + 4 * j)[0]}"
                             for j in range(6))
            print(f"{name} head {worldfile.name13(h, 0)} {pairs}")
    elif name.upper().startswith('COND'):
        warn = []
        scripts = cond.parse_file(d, warn)
        for w in warn:
            print(f'{name} warning {w}')
        for i, rules in enumerate(scripts, 1):
            line = f'{name} script {i}'
            for r in rules:
                op, args = r['cond']
                line += f' | {op}' + ''.join(f' {x}' for x in args)
                for aop, aargs in r['actions']:
                    line += f' ; {aop}' + ''.join(f' {x}' for x in aargs)
            print(line)
    elif ext in ('HNM', 'LIP') and d[:4] == b'HNM4':
        for i, (pal, img) in enumerate(Hnm4(d).frames()):
            print(f'{name} {i} {fnv(img):08x}')
    elif ext in ('HNM', 'LIP'):
        h = Hnm(d)
        for i in range(len(h)):
            x, y, w, hh, px = h.frame(i)
            print(f'{name} {i} {x} {y} {w} {hh} {fnv(px):08x}')
    elif ext == 'KFG':
        k = Kfg(d)
        for n in range(len(k.nodes)):
            pal, bg, ovs = k.view(n); scr = bytearray(bg)
            for o in sorted(ovs, key=lambda o: o['depth']):
                for r in range(o['h']):
                    y = o['y'] + r
                    if not 0 <= y < 200: continue
                    for c in range(o['w']):
                        v = o['pixels'][r * o['w'] + c]; x = o['x'] + c
                        if v and 0 <= x < 320: scr[y * 320 + x] = v
            print(f'{name} {n} {fnv(scr):08x}')
        for i in range(len(k.nodes)):
            for oid, sp in sorted(k.object_sprites(i).items()):
                print(f"{name} {i} obj {oid} {sp['x']} {sp['y']} {sp['w']} {sp['h']} {fnv(sp['pixels']):08x}")
            for bid, frames in sorted(k.block_sprites(i).items()):
                for f, sp in enumerate(frames):
                    if sp is None:
                        print(f"{name} {i} blk {bid} {f} 0 0 0 0 {fnv(b''):08x}")
                    else:
                        print(f"{name} {i} blk {bid} {f} {sp['x']} {sp['y']} {sp['w']} {sp['h']} {fnv(sp['pixels']):08x}")
        for n in k.navigation():
            hs = ''.join(f" [{h['x']} {h['y']} {h['w']} {h['h']} {h['cursor']} {h['target']} {h['extra'].hex()}]"
                         for h in n['hotspots'])
            print(f"{name} nav {n['name']} {n['x']} {n['z']} {n['height']} {n['facing']}{hs}")
    elif ext == 'SPR':
        s = Spr(d)
        for i in range(len(s)):
            print(f'{name} {i} {fnv(s.frame(i)[2]):08x}')
    elif len(ext) == 2 and ext[0] == 'S' and ext[1].isdigit():
        g = savefile.parse(d)
        states = ''.join(f' {o[0]}' for o in g['object_records'])
        print(f"{name} save loc {g['location']} view {g['view']} weapon {g['weapon']} {g['weapon_value']} "
              f"{g['weapon_class']} objects {len(g['object_records'])} globals {len(g['global_values'])}"
              f" inv{''.join(f' {x}' for x in g['inventory_slots'])}{states}")
        print(f"{name} save rewrite {'same' if savefile.serialize(g, d) == d else 'differs'}")
    elif ext in ('VOC', 'MUS'):
        rate, pcm = voc(d)
        print(f'{name} 0 {rate} {len(pcm)} {fnv(pcm):08x}')
