#!/usr/bin/env python3
"""TMP.GAM, the world table (TALES.EXE loader at 0x1bc3b), parsed in the same
order as the game reads it. usage: world.py TMP.GAM"""
import struct, sys

def u16(b, o): return struct.unpack_from('<H', b, o)[0]

def name13(b, o): return b[o:o + 13].split(b'\0')[0].decode('latin1')

def parse(d):
    w = {}
    a, b, n = u16(d, 0), u16(d, 2), u16(d, 4)
    p = 6
    w['locations'] = [name13(d, p + 13 * i) for i in range(n)]; p += 13 * n   # "OBRG.VUE"
    p += 2                                                                    # u16 (unused)
    n = u16(d, p); p += 2
    w['animations'] = [name13(d, p + 13 * i) for i in range(n)]; p += 13 * n  # A4\*.HNM
    n = u16(d, p); p += 2
    w['monster_types'] = [d[p + 169 * i:p + 169 * (i + 1)] for i in range(n)]  # 169 bytes, MO\ name first
    p += 169 * n
    # 0x22fd4: per monster type, u16 c + c words, then 18 animation lists:
    # u8 k, k x {u8 frame, u8 m (signed), |m| x 3 bytes}
    anims = []
    for _ in range(n):
        c = u16(d, p); p += 2 + 2 * c
        lists = []
        for _ in range(18):
            k = d[p]; p += 1
            items = []
            for _ in range(k):
                m = struct.unpack_from('<b', d, p + 1)[0]
                items.append(d[p:p + 2 + 3 * abs(m)])
                p += 2 + 3 * abs(m)
            lists.append(items)
        anims.append(lists)
    w['monster_animations'] = anims
    n = u16(d, p); p += 2
    w['voices'] = [name13(d, p + 13 * i) for i in range(n)]; p += 13 * n      # LE\*.VOC, 1-based
    n = u16(d, p); p += 2
    w['table113'] = [d[p + 113 * i:p + 113 * (i + 1)] for i in range(n)]; p += 113 * n
    n = u16(d, p); p += 2
    # Talking heads: 41-byte records, one per DRAGENG.BIN character.
    # char name[13] (LP\*.LIP), 4 bytes ?, then at +0x11 mouth table: u16 first frame, u16 frames, ...
    w['heads'] = [d[p + 41 * i:p + 41 * (i + 1)] for i in range(n)]; p += 41 * n
    n = u16(d, p); p += 2
    w['table23'] = [d[p + 23 * i:p + 23 * (i + 1)] for i in range(n)]; p += 23 * n
    w['end'] = p
    w['size'] = len(d)
    return w

if __name__ == '__main__':
    w = parse(open(sys.argv[1], 'rb').read())
    for k, v in w.items():
        print(k, len(v) if isinstance(v, list) else v)
    print('first voices', w['voices'][:10])
    for h in w['heads'][:4]:
        print('head', name13(h, 0), h[13:].hex(' '))
