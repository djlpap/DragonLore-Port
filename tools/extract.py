#!/usr/bin/env python3
"""Dump Dragon Lore HNM/SPR graphics to PNG (+ animated GIF for HNM).
usage: extract.py <game_data_dir> <out_dir>"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image
from cryo import Hnm, Spr, Kfg, u16
from hnm4 import Hnm4

def pal_list(p, fill=(0, 0, 0)):
    l = list(fill) * 256
    for i, rgb in p.items():
        l[i * 3:i * 3 + 3] = rgb
    return l

def dump_hnm4(data, out):
    frames = []
    for pal, img in Hnm4(data).frames():
        im = Image.frombytes('P', (320, 200), img); im.putpalette(pal_list(pal))
        frames.append(im.convert('RGB'))
    if frames:
        frames[0].save(f'{out}_000.png')
        frames[0].save(f'{out}_anim.gif', save_all=True, append_images=frames[1:], duration=83, loop=0)
    return len(frames)

def dump_hnm(path, out):
    data = open(path, 'rb').read()
    if data[:4] == b'HNM4':
        return dump_hnm4(data, out)
    h = Hnm(data)
    pal = pal_list(h.palette)
    canvas = bytearray(320 * 200)
    frames = []
    for i in range(len(h)):
        x, y, w, hh, px = h.frame(i)
        if not w:
            continue
        im = Image.frombytes('P', (w, hh), px); im.putpalette(pal)
        im.save(f'{out}_{i:03d}.png', transparency=0)
        for r in range(hh):  # composite onto a 320x200 screen, 0 = transparent
            row = px[r * w:(r + 1) * w]
            base = (y + r) * 320 + x
            for c, v in enumerate(row):
                if v and 0 <= base + c < len(canvas):
                    canvas[base + c] = v
        scr = Image.frombytes('P', (320, 200), bytes(canvas)); scr.putpalette(pal)
        frames.append(scr.convert('RGB'))
    if frames:
        frames[0].save(f'{out}_anim.gif', save_all=True, append_images=frames[1:], duration=83, loop=0)
    return len(frames)

def dump_spr(path, out):
    s = Spr(open(path, 'rb').read())
    for i in range(len(s)):
        w, h, px = s.frame(i)
        im = Image.frombytes('P', (w, h), px); im.putpalette(pal_list(s.palette))
        im.save(f'{out}_{i:03d}.png', transparency=0)
    return len(s)

def dump_kfg(path, out):
    k = Kfg(open(path, 'rb').read())
    for n in range(len(k.nodes)):
        pal, bg, ovs = k.view(n)
        scr = bytearray(bg)
        for o in sorted(ovs, key=lambda o: o['depth']):
            for r in range(o['h']):
                y = o['y'] + r
                for c in range(o['w']):
                    v = o['pixels'][r * o['w'] + c]
                    x = o['x'] + c
                    if v and x < 320 and y < 200:
                        scr[y * 320 + x] = v
        im = Image.frombytes('P', (320, 200), bytes(scr)); im.putpalette(pal_list(pal))
        im.save(f'{out}_node{n + 1:02d}.png')
    return len(k.nodes)

def main(src, dst):
    for root, _, files in os.walk(src):
        if '._DAV' in root:
            continue
        for fn in sorted(files):
            ext = fn.rsplit('.', 1)[-1].upper()
            if ext not in ('HNM', 'LIP', 'SPR', 'KFG'):
                continue
            rel = os.path.relpath(os.path.join(root, fn), src)
            od = os.path.join(dst, os.path.dirname(rel)); os.makedirs(od, exist_ok=True)
            out = os.path.join(od, fn.rsplit('.', 1)[0])
            try:
                n = {'HNM': dump_hnm, 'LIP': dump_hnm, 'SPR': dump_spr, 'KFG': dump_kfg}[ext](os.path.join(root, fn), out)
                print(f'{rel}: {n} images')
            except Exception as e:
                print(f'{rel}: FAILED {e}')

if __name__ == '__main__':
    main(*sys.argv[1:3])
