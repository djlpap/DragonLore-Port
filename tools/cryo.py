"""Decoders for Cryo (Dragon Lore, 1994) data formats."""
import struct

def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]

def read_palette(d, p=2):
    """Palette chunks: (start, count[0=256], count*RGB 6-bit) ... FF FF.
    Returns (dict index->(r,g,b) 8-bit, next offset)."""
    pal = {}
    while True:
        s, c = d[p], d[p + 1]; p += 2
        if s == 0xFF and c == 0xFF:
            if p & 1 and p < len(d) and d[p] == 0xFF:
                p += 1  # pad to even offset
            return pal, p
        n = c or 256
        for i in range(n):
            r, g, b = d[p:p + 3]; p += 3
            pal[(s + i) & 0xFF] = (r << 2 | r >> 4, g << 2 | g >> 4, b << 2 | b >> 4)

def hsq_header_ok(b, o=0):
    return len(b) >= o + 6 and sum(b[o:o + 6]) & 0xFF == 0xAB

def unhsq(b, o=0):
    """Cryo HSQ LZ decompression. b[o:] starts with the 6-byte HSQ header."""
    out_size = b[o] | b[o + 1] << 8 | b[o + 2] << 16
    p = o + 6
    out = bytearray()
    q = 1  # bit queue with sentinel

    def bit():
        nonlocal q, p
        if q == 1:
            q = (b[p] | b[p + 1] << 8) | 0x10000; p += 2
        r = q & 1; q >>= 1
        return r

    while True:
        if bit():
            out.append(b[p]); p += 1
            continue
        if bit():
            w = b[p] | b[p + 1] << 8; p += 2
            n = w & 7
            off = (w >> 3) - 8192
            if n == 0:
                n = b[p]; p += 1
                if n == 0:
                    break
            n += 2
        else:
            n = (bit() << 1 | bit()) + 2
            off = b[p] - 256; p += 1
        s = len(out) + off
        for i in range(n):
            # Some data refers to bytes before the start of the output; the
            # encoder's window was zero-filled (checked against TALES.EXE).
            out.append(out[s + i] if s + i >= 0 else 0)
    # The engine ignores the header size (0x24c1d stops at the end code): a few blobs
    # decode to more than it says (the caller only uses width*height bytes), and at
    # least one view (FEG1 115) to less, leaving the rest of the engine's buffer as it was.
    return bytes(out)


def _bitreader(b, p):
    """MSB-first bits from 16-bit LE words, sentinel refill. Shares the byte
    pointer with inline byte reads (state['p'])."""
    st = {'p': p, 'q': 0}

    def bit():
        q = st['q']
        q = (q << 1) & 0x1FFFF
        if q & 0xFFFF == 0:      # sentinel shifted out -> refill
            w = b[st['p']] | b[st['p'] + 1] << 8; st['p'] += 2
            q = (w << 1) | 1
        st['q'] = q & 0xFFFF
        return q >> 16
    st['q'] = 0x8000  # empty: next bit() refills
    return st, bit

def unpack_rle_lz(b, o=0):
    """Second Cryo frame codec (used when the HSQ checksum != 0xAB).
    Header at b[o]: u16 out_size, u16 lit_size, u8 flags, u8 pad.
      flags&0x04: no x,y prefix; flags&0x40: literals += 0x80; flags&0x80: run-code variant B.
    Returns bytes (including 4-byte x,y prefix unless flags&4)."""
    out_size = u16(b, o); lit_size = u16(b, o + 2); flags = b[o + 4]
    p = o + 6
    out = bytearray()
    if not flags & 4:
        out += b[p:p + 4]; p += 4
    base = len(out)
    # ---- stage 1: literal stream (LZ with shared nibble byte) ----
    K = 0x80 if flags & 0x40 else 0
    lit = bytearray(); dl = 0; state = 0
    while len(lit) < lit_size:
        c = b[p]
        if c < 0x80:
            lit.append(0 if c == 0 else (c + K) & 0xFF); p += 1
            continue
        if state == 0:
            dl = b[p + 1]
            off = ((c << 1) & 0xFF) + ((dl >> 4) & 1)
            n = (dl >> 5) + 2; p += 2; state = 1
        else:
            off = ((c << 1) & 0xFF) + (dl & 1)
            n = ((dl & 0xF) >> 1) + 2; p += 1; state = 0
        s = len(lit) - off - 1
        for i in range(n):
            lit.append(lit[s + i])
    # ---- stage 2: runs + literals driven by control bits ----
    st, bit = _bitreader(b, p)
    li = 0; pend = 0; end = base + out_size
    variant_b = flags & 0x80

    def long_run(v):
        nonlocal pend
        if pend > 4:
            n = pend; pend = 0
        elif pend == 4:
            n = b[st['p']] + 0x14; st['p'] += 1; pend = 0
        else:
            c = b[st['p']]
            if c >> 4:
                n = (c >> 4) + 4; st['p'] += 1
            else:
                n = b[st['p'] + 1] + 0x14; st['p'] += 2
            pend = (c & 0xF) + 4
        out.extend(bytes([v]) * n)

    while True:
        if not bit():
            out.append(lit[li]); li += 1
            continue
        v = lit[li] if li < len(lit) else 0; li += 1  # end code reads 1 past
        if not variant_b:
            if not bit(): out += bytes([v]) * 2; continue
            if not bit(): out += bytes([v]) * 3; continue
            if not bit(): out += bytes([v]) * 4; continue
            if len(out) >= end: break
            long_run(v)
        else:
            if not bit(): long_run(v); continue
            if not bit(): out += bytes([v]) * 2; continue
            if not bit(): out += bytes([v]) * 3; continue
            if len(out) >= end: break
            out += bytes([v]) * 4
    return bytes(out)

class Hnm:
    """Cryo HNM (Dune-era variant used by Dragon Lore).
    u16 header_size, palette chunks, u32 frame offsets (relative to header_size).
    Frame: u16 size, u16 (width | flags<<9), u8 height, u8 mode, payload."""
    def __init__(self, data):
        self.d = d = data
        self.hs = u16(d, 0)
        self.palette, p = read_palette(d)
        offs = [u32(d, q) for q in range(p, self.hs, 4)]
        self.offsets = [o for o in offs if self.hs + o < len(d)]  # last entry = end marker

    def __len__(self): return len(self.offsets)

    def raw_frame(self, i):
        o = self.hs + self.offsets[i]
        size = u16(self.d, o)
        return self.d[o:o + size]

    def frame(self, i):
        """Returns (x, y, w, h, pixels) or raises NotImplementedError."""
        f = self.raw_frame(i)
        wf = u16(f, 2); w = wf & 0x1FF; flags = wf >> 9; h = f[4]; mode = f[5]
        if w == 0 or h == 0:
            return 0, 0, 0, 0, b''  # empty placeholder frame
        u = unhsq(f, 6) if hsq_header_ok(f, 6) else unpack_rle_lz(f, 6)
        if len(u) >= w * h + 4 and not (wf & 0x400):
            return u16(u, 0), u16(u, 2), w, h, u[4:4 + w * h]
        if len(u) >= w * h:
            return 0, 0, w, h, u[:w * h]
        raise ValueError(f'frame {i}: {len(u)} bytes for {w}x{h}')


class Spr:
    """Sprite bank (SP\\*.SPR, MN\\*.SPR): u16 header_size, palette chunks,
    then u16 offset table (relative to header_size); each sprite is
    u16 width, u8 height, u8 0xFF, width*height raw 8-bit pixels (0 = transparent)."""
    def __init__(self, data):
        self.d = d = data
        self.hs = u16(d, 0)
        self.palette, _ = read_palette(d)
        n = u16(d, self.hs) // 2
        self.offsets = [u16(d, self.hs + 2 * k) for k in range(n)]

    def __len__(self): return len(self.offsets)

    def frame(self, i):
        q = self.hs + self.offsets[i]
        w, h = u16(self.d, q), self.d[q + 2]
        return w, h, self.d[q + 4:q + 4 + w * h]


def _decode_any(b, o):
    return unhsq(b, o) if hsq_header_ok(b, o) else unpack_rle_lz(b, o)


# Four views are damaged on the CDs: 16 bytes shuffled (see port/src/kfg.cpp, kViewFixes).
# (view, its block's size, where in it, the damaged bytes, the right ones)
VIEW_FIXES = [
    (113, 50652, 1879, '12405a9812405a9808e2d3e7c143cee7',   # FAA2
     '08e2d3e7c143cee707d8cfcfc9accfbd'),
    (114, 48777, 4608, 'aff9d7f7330555edf62d01e260f7ff00',   # FEG1
     '330555edaff9d7f760f7ff00f62d01e2'),
    (8, 43156, 14172, '03ffff381155f9ff9c03db00fd1439f5',   # FEG1
     '1155f9ff9c03db00fd1439f554091423'),
    (53, 29332, 11127, '03ffff786ae32a98b3ec79e2fdf6e879',   # MAGU
     '6ae32a98b3ec79e2fdf6e879dcee545d'),
]


def repair_views(data):
    hs = u16(data, 0)
    for view, size, at, bad, good in VIEW_FIXES:
        entry = 2 + 4 * (4 * view)
        if entry + 4 > hs:
            continue
        p = u32(data, entry)
        if p + 4 > len(data) or u32(data, p) != size or data[p + 4 + at:p + 20 + at] != bytes.fromhex(bad):
            continue
        data = data[:p + 4 + at] + bytes.fromhex(good) + data[p + 20 + at:]
    return data


class Kfg:
    """Location file (*.KFG): pre-rendered viewpoints ("nodes").
    u16 header_size, then u32 table: [g0, g1, g2, g3] + 4 x u32 per node:
      +0 view block, +4 actor block (12-byte header), +8 / +12 lists (u16 n, n x 8).
    g0, g1: u32-size-prefixed blocks (node graph / per-node params), g2: 8000-byte map(?)"""
    def __init__(self, data):
        self.d = d = repair_views(data)
        hs = u16(d, 0)
        t = [u32(d, 2 + 4 * k) for k in range((hs - 2) // 4)]
        self.globals = t[:4]
        self.nodes = []
        for k in range(4, len(t) - 3, 4):
            if t[k] == 0 or t[k] >= t[0]:
                break
            self.nodes.append(t[k:k + 4])

    def navigation(self):
        """Navigation table (block g1): one entry per node, in node order.
        Each: dict(name, x, z, height, facing, hotspots); a hotspot is
        dict(x, y, w, h, cursor, target, extra): cursor = byte 8 (indexes
        CURSORS), target = byte 9, extra = bytes 10..17 (only 10..13 are used;
        14..17 are leftover junk). See hotspot_kind() for what they mean."""
        o = self.globals[1]
        b = self.d[o + 4:o + 4 + u32(self.d, o)]
        n = u16(b, 0)
        offs = [u16(b, 2 + 2 * i) for i in range(n)]
        s16 = lambda p: struct.unpack_from('<h', b, p)[0]
        nodes = []
        for p in offs:
            hs = []
            for k in range(u16(b, p + 13)):
                q = p + 22 + 18 * k
                hs.append(dict(x=u16(b, q), y=u16(b, q + 2), w=u16(b, q + 4), h=u16(b, q + 6),
                               cursor=b[q + 8], target=b[q + 9], extra=b[q + 10:q + 18]))
            nodes.append(dict(name=b[p:p + 13].split(b'\0')[0].decode('latin1'),
                              x=s16(p + 15), z=s16(p + 17), height=s16(p + 19), facing=b[p + 21],
                              hotspots=hs))
        return nodes

    def object_sprites(self, n):
        """Objects lying in view n (node field +8, drawn by 0x1b9f1 when the
        object's state is 3): {object number: dict(x, y, w, h, pixels)}.
        List: u16 count, count x {u16 id, u32 file offset, u16 size}, data.
        Data: u16 size, u16 x, u8 y, u8 -, u16 w, u8 h, u8 -, w*h raw pixels."""
        d = self.d; o = self.nodes[n][2]; out = {}
        for i in range(u16(d, o)):
            e = o + 2 + 8 * i
            p = u32(d, e + 2)
            w, h = u16(d, p + 6), d[p + 8]
            out[u16(d, e)] = dict(x=u16(d, p + 2), y=d[p + 4], w=w, h=h, pixels=d[p + 10:p + 10 + w * h])
        return out

    def block_sprites(self, n):
        """Characters/scenery for BLK hotspots in view n (node field +12, drawn
        by 0x1ba34 while the VARIABLE.BLK entry is active):
        {entry: [frame, ...]} with frame = dict(x, y, w, h, pixels) or None.
        Data: u16 count, count x {u16 offset, u16 ?}; frame at offset:
        u16 size, u16 x, u8 y, u8 -, u16 w, u8 h, u8 -, packed image (HSQ or RLE/LZ).
        The frame drawn is BLK record byte 4 (1-based; 0 or too large = frame 1)."""
        d = self.d; o = self.nodes[n][3]; out = {}
        for i in range(u16(d, o)):
            e = o + 2 + 8 * i
            b = u32(d, e + 2)
            frames = []
            for f in range(u16(d, b)):
                p = b + u16(d, b + 2 + 4 * f)
                w, h = u16(d, p + 6), d[p + 8]
                if not w or not h:
                    frames.append(None); continue
                px = unhsq(d, p + 10) if hsq_header_ok(d, p + 10) else unpack_rle_lz(d, p + 10)
                frames.append(dict(x=u16(d, p + 2), y=d[p + 4], w=w, h=h, pixels=px[:w * h]))
            out[u16(d, e)] = frames
        return out

    def view(self, n):
        """Returns (palette{96..255}, background 320x200 bytes, overlays).
        overlays: list of dict(x, y, w, h, depth, pixels). Colour 0 = transparent."""
        a = self.nodes[n][0]
        buf = self.d[a + 4:a + 4 + u32(self.d, a)]
        pal = {}
        for i in range(160):
            r, g, b = buf[2 + 3 * i:5 + 3 * i]
            pal[96 + i] = (r << 2 | r >> 4, g << 2 | g >> 4, b << 2 | b >> 4)
        bg = _decode_any(buf, 482)[:64000]
        bg = bg + bytes(64000 - len(bg))   # a short picture (see unhsq): zeros here
        tab = u16(buf, 0)
        base = tab + u16(buf, tab)
        ovs = []
        for k in range(u16(buf, tab + 2)):
            e = buf[tab + 4 + 16 * k:tab + 20 + 16 * k]
            w, h = u16(e, 4), e[6]
            px = _decode_any(buf, base + u16(e, 0xC))[:w * h]
            if len(px) < w * h and buf[base + u16(e, 0xC):][:3] == bytes(3):
                # HELE view 64 on the CD: an HSQ picture whose header is blank.
                px = unhsq(buf, base + u16(e, 0xC))[:w * h]
            ovs.append(dict(x=u16(e, 0), y=e[2], w=w, h=h, depth=u16(e, 8), pixels=px))
        return pal, bg, ovs


def read_gld(data):
    """Sound cue track for an A4\\*.HNM animation (TALES.EXE 0x11d99).
    ['FABn'] u32 frames, u16 rate (engine ticks/frame = 200 // rate),
    FABn: 4 bytes; FAB2+: 4 bytes; FAB3: u32; then 48 NUL-terminated names
    (max 13 chars, empty = single 0 byte); then 4 tracks:
    u32 n, n x (u16 frame, u8 sound_number 1..48, u8 volume)."""
    p = 0
    ver = 0
    if data[:3] == b'FAB':
        ver = data[3] - 0x30; p = 4
    frames = u32(data, p); rate = u16(data, p + 4); p += 6
    if ver:
        p += 4
        if ver != 1:
            p += 4
        if ver == 3:
            p += 4
    names = []
    for _ in range(48):
        e = data.index(b'\0', p)
        names.append(data[p:e].decode('ascii')); p = e + 1
    tracks = []
    for _ in range(4):
        n = u32(data, p); p += 4
        tracks.append([(u16(data, p + 4 * k), data[p + 4 * k + 2], data[p + 4 * k + 3]) for k in range(n)])
        p += 4 * n
    return dict(version=ver, frames=frames, rate=rate, names=names, tracks=tracks)


def read_bank(data):
    """SD\\*.SND character sound banks: u16 n, n x (u32 offset, u32 size), each a VOC file."""
    n = u16(data, 0)
    return [data[u32(data, 2 + 8 * k):u32(data, 2 + 8 * k) + u32(data, 6 + 8 * k)] for k in range(n)]


def read_pls(data):
    """LE\\*.PLS lip-sync for the matching voice VOC: u32 fps (15), u32 n,
    n x (u8 mouth 1..6, u8 second value 0/2/3, u16 0)."""
    fps, n = u32(data, 0), u32(data, 4)
    return fps, [(data[8 + 4 * k], data[9 + 4 * k]) for k in range(n)]


def hotspot_kind(h):
    """Classify a hotspot as TALES.EXE does (0x18ae1: loops tried in this order).
    Returns (kind, params):
      'video'  byte10 == FF: VARIABLE.VID entry byte11 (handler 0x146d5)
      'object' bytes9-10 == 0: VARIABLE.OBJ object byte11
      'block'  byte9 == FF: VARIABLE.BLK entry byte11, active only if its state != 0
      'door'   byte12 == FF and bytes10-11 == 0: VARIABLE.POR door byte9; usable if
               state == 0, then go to the door record's view/location/animation
      'move'   bytes11-12 == 0: go to view byte9 in location byte10 (0 = this one),
               playing animation byte13 (1-based, TMP.GAM animation list) if non-zero"""
    t, e = h['target'], h['extra']
    if e[0] == 0xFF:
        return 'video', dict(entry=e[1])
    if t == 0 and e[0] == 0:
        return 'object', dict(object=e[1])
    if t == 0xFF:
        return 'block', dict(entry=e[1])
    if e[2] == 0xFF and e[0] == 0 and e[1] == 0:
        return 'door', dict(door=t)
    if e[1] == 0 and e[2] == 0:
        return 'move', dict(view=t, location=e[0], animation=e[3])
    return 'unknown', {}


def read_state_table(data, rec_size):
    """VARIABLE.POR (6-byte records), VARIABLE.BLK (5) and similar per-location tables:
    u16 n_locations, then per location: u16 k, k x u16 (skipped by the loader),
    k x rec_size-byte records. Returns a list (per location) of lists of records.
    POR record (doors): state (0 = open), ?, ?, view, location, animation."""
    n = u16(data, 0); p = 2; out = []
    for _ in range(n):
        k = u16(data, p); p += 2 + 2 * k
        out.append([data[p + rec_size * j:p + rec_size * (j + 1)] for j in range(k)])
        p += rec_size * k
    return out


def read_world_animations(data):
    """TMP.GAM animation names (A4\\*.HNM), 1-based as used by hotspots and doors."""
    n = u16(data, 4); p = 6 + 13 * n + 2
    m = u16(data, p); p += 2
    return [data[p + 13 * i:p + 13 * i + 13].split(b'\0')[0].decode('latin1') for i in range(m)]


# Hotspot cursor numbers -> cursor animation (TALES.EXE pointer table 0x1c4583).
CURSORS = ['look', 'talk', 'take', 'forward', 'turn right', 'turn left', 'use', 'back',
           'default', 'pull', 'sword', 'satchel']


def read_world_names(data):
    """TMP.GAM (loader at 0x1bc3b): u16 a, u16 b, u16 n_locations (a + b + 1:
    a and b look like the CD 1 / CD 2 split), then n_locations x 13-byte names
    ("OBRG.VUE"; the .KFG file has the same stem). Location numbers are 1-based.
    Then u16 ?, u16 n, n x 13-byte animation names (A4\\), then further tables
    of 169-, 13-, 113-, 41- and 23-byte records (not decoded yet)."""
    n = u16(data, 4)
    return [data[6 + 13 * i:19 + 13 * i].split(b'\0')[0].decode('latin1') for i in range(n)]
