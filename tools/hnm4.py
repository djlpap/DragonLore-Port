"""Cryo HNM4 video (Dragon Lore A4\\*.HNM, cutscenes and location animations).
Derived from TALES.EXE: chunk dispatch 0x218e7, IZ 0x21df1, IU 0x21a8c / 0x21d32."""
import struct

def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]

def unhlz(b, p, out):
    """IZ intraframe LZ: like HSQ but control bits are MSB-first from 32-bit words."""
    q = 0; n = 0

    def bit():
        nonlocal q, n, p
        if n == 0:
            q = u32(b, p); p += 4; n = 32
        n -= 1
        return (q >> n) & 1

    while True:
        if bit():
            out.append(b[p]); p += 1
            continue
        if bit():
            w = u16(b, p); p += 2
            c = w & 7
            off = (w >> 3) - 0x2000
            if c == 0:
                c = b[p]; p += 1
                if c == 0:
                    return out
        else:
            c = bit() << 1
            c |= bit()
            off = b[p] - 256; p += 1
        c += 2
        s = len(out) + off
        for i in range(c):
            out.append(out[s + i])


def iu_pairs(b, p, cur, prev, w):
    """IU interframe, variant used when chunk flags bit0 == 0.
    Buffer layout: row pairs interleaved (cur[2x] = row y, cur[2x+1] = row y+1)."""
    pos = 0; D = -2 * w
    while True:
        cmd = b[p] | b[p + 1] << 8 | b[p + 2] << 16
        cnt = cmd & 0x1F
        if cnt:
            op = (cmd >> 5) & 0xF
            off = (cmd >> 9) & 0x7FFF
            p += 3
            src = prev if op & 1 else cur
            s = pos + 2 * off - 0x8000
            for _ in range(cnt):
                if op & 2:
                    top, bot = src[s + D + 1], src[s]
                else:
                    top, bot = src[s], src[s + 1]
                if op & 8:
                    top, bot = bot, top
                cur[pos] = top; cur[pos + 1] = bot; pos += 2
                s += -2 if op & 4 else 2
            continue
        a = b[p]
        if a < 0x20:            # 2 literal pixels
            cur[pos] = b[p + 1]; cur[pos + 1] = b[p + 2]; pos += 2; p += 3
        elif a == 0x20:         # skip n pairs (8-bit)
            pos += 2 * b[p + 1]; p += 2
        elif a < 0x60:          # skip n pairs (16-bit)
            pos += 2 * u16(b, p + 1); p += 3
        elif a == 0x60:         # fill n pairs with one colour
            n, v = b[p + 1], b[p + 2]
            for _ in range(n):
                cur[pos] = v; cur[pos + 1] = v; pos += 2
            p += 3
        else:
            return


def iu_lines(b, p, cur, prev, w):
    """IU interframe, variant used when chunk flags bit0 == 1 (linear layout,
    works on 2-row strips: each column writes rows y and y+1).  Unverified."""
    pos = 0
    while True:
        a = b[p]; p += 1
        cnt = a & 0x3F
        if cnt == 0:
            if a == 0x40:
                cur[pos] = b[p]; cur[pos + w] = b[p + 1]; pos += 1; p += 2
            elif a < 0x40:
                pos += b[p]; p += 1
            else:
                pos += w
                if a != 0x80:
                    return
            continue
        off = u16(b, p); p += 2
        if a & 0x80:
            off -= 0x10000
        src = prev if a & 0x40 else cur
        s = pos + off
        for _ in range(cnt):
            cur[pos + w] = src[s + w]; cur[pos] = src[s]
            s += 1; pos += 1


def deinterleave(buf, w, h):
    out = bytearray(w * h)
    for y in range(0, h, 2):
        row = buf[y * w:(y + 2) * w]
        out[y * w:(y + 1) * w] = row[0::2]
        out[(y + 1) * w:(y + 2) * w] = row[1::2]
    return bytes(out)


class Hnm4:
    def __init__(self, data):
        self.d = d = data
        assert d[:4] == b'HNM4'
        self.w, self.h = u16(d, 8), u16(d, 10)
        self.nframes = u32(d, 16)

    def frames(self):
        """Yields (palette dict, 320x200 indexed bytes) per frame."""
        d, w, h = self.d, self.w, self.h
        bufs = [bytearray(w * h + 2 * w) for _ in range(2)]    # (ANIMA05 writes just past the end)
        pal = {}
        p = 64; n = 0
        linear = False
        while p + 4 <= len(d):
            fsize = u32(d, p) & 0xFFFFFF
            if fsize < 4:
                break
            n += 1
            cur, prev = bufs[n & 1], bufs[(n + 1) & 1]
            q, end = p + 4, p + fsize
            while q + 8 <= end:
                cs = u32(d, q) & 0xFFFFFF
                tag = d[q + 4:q + 6]; flags = u16(d, q + 6)
                body = q + 8
                if tag == b'PL':
                    r = body
                    while True:
                        s, c = d[r], d[r + 1]; r += 2
                        if s == 0xFF and c == 0xFF:
                            break
                        for i in range(c or 256):
                            R, G, B = d[r:r + 3]; r += 3
                            pal[(s + i) & 0xFF] = (R << 2 | R >> 4, G << 2 | G >> 4, B << 2 | B >> 4)
                elif tag == b'IZ':
                    out = unhlz(d, body + 4, bytearray())
                    cur[:len(out)] = out[:w * h]
                    prev[:] = cur
                    linear = bool(flags & 1)
                elif tag == b'IU':
                    linear = bool(flags & 1)
                    (iu_lines if linear else iu_pairs)(d, body, cur, prev, w)
                if cs < 8:
                    break
                q += cs
            p = end
            yield dict(pal), (bytes(cur[:w * h]) if linear else deinterleave(cur, w, h))
