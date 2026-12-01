#!/usr/bin/env python3
"""Dragon Lore dialogue (DRAGENG.BIN / DRAGFRA / DRAGGER / DRAGSPA), from TALES.EXE
(loader 0x1f848, parsers 0x166b9 / 0x166e3, text layout 0x1638c, voice 0x125a3).

  u16 n_characters, then per character (1-based, same order as the TMP.GAM heads):
    lines: u16 n, n x {u16 length, text (cp437)}
    nodes: u16 n, n x {u16 k, u16 voice, 8 bytes ?, k x 4 bytes ?}   (one node per line)
  voice: 1-based index into the TMP.GAM voice list; the clip is L<lang>\\<name>.VOC
  with lip-sync in L<lang>\\<stem>.PLS (LE\\ = English).
Scripts start a conversation with opcode 20 (character) and say a line with opcode 21.
usage: dialogue.py DRAGENG.BIN [TMP.GAM]"""
import os, struct, sys

def u16(b, o): return struct.unpack_from('<H', b, o)[0]

def parse(d):
    """Returns [ [ dict(text, voice, extra=bytes, data=[(a, b), ...]) per line ] per character ]."""
    n = u16(d, 0); p = 2; out = []
    for _ in range(n):
        k = u16(d, p); p += 2; texts = []
        for _ in range(k):
            L = u16(d, p); texts.append(d[p + 2:p + 2 + L].decode('cp437')); p += 2 + L
        m = u16(d, p); p += 2; nodes = []
        for _ in range(m):
            kk = u16(d, p)
            nodes.append(dict(voice=u16(d, p + 2), extra=d[p + 4:p + 12],
                              data=[struct.unpack_from('<HH', d, p + 12 + 4 * j) for j in range(kk)]))
            p += 12 + 4 * kk
        if len(nodes) != len(texts):
            raise ValueError('lines and nodes differ in number')
        out.append([dict(text=t, **nd) for t, nd in zip(texts, nodes)])
    if p != len(d):
        raise ValueError(f'parsed {p} of {len(d)} bytes')
    return out

if __name__ == '__main__':
    chars = parse(open(sys.argv[1], 'rb').read())
    voices = heads = None
    if len(sys.argv) > 2:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import world
        w = world.parse(open(sys.argv[2], 'rb').read())
        voices = w['voices']; heads = [world.name13(h, 0) for h in w['heads']]
    for c, lines in enumerate(chars, 1):
        print(f'character {c}' + (f' ({heads[c - 1]})' if heads and c <= len(heads) else ''))
        for i, ln in enumerate(lines, 1):
            v = ln['voice']
            vn = voices[v - 1] if voices and 0 < v <= len(voices) else v
            print(f'  {i:2} [{vn}] {ln["text"].strip()}')
