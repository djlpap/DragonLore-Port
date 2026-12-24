#!/usr/bin/env python3
"""Dragon Lore save games (DRAGON.S1..S4). Layout from TALES.EXE: writer 0x1aed2,
reader 0x1af6b. The save is a snapshot of the game variables and of the live
copies of the VARIABLE.* tables; every section is listed in FORMATS.md.
usage: save.py DRAGON.S1 [TMP.GAM] [SMALLENG.BIN]"""
import os, struct, sys

def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]

# Offsets inside the 144-byte variable block (TALES.EXE address 0x1cafa2 + offset).
VAR_LOCATION = 0x35     # u16 current location (1-based, TMP.GAM order)
VAR_VIEW = 0x3B         # u16 current view (1-based)
VAR_WEAPON_CLASS = 0x41  # u32, copied from the object's details +0x1f when equipping
VAR_WEAPON = 0x51       # u8 equipped object number (0 = none, FF = ?)
VAR_WEAPON_VALUE = 0x52  # u16, copied from the object's details +0x1d when equipping

def parse(d):
    """Returns dict name -> (offset, length) plus parsed records; raises if the
    sections don't add up to the file size."""
    s = {}
    if u32(d, 0) != len(d):
        raise ValueError(f'size field {u32(d, 0)} != file size {len(d)}')
    p = 4
    s['inventory'] = (p, 20)  # 20 slots (0x1c3333): object numbers, 0 = empty
    s['inventory_slots'] = list(d[p:p + 20]); p += 20
    s['vars'] = (p, 144); p += 144
    n = u16(d, p)
    s['objects'] = (p, 2 + 11 * n)
    s['object_records'] = [d[p + 2 + 11 * i:p + 13 + 11 * i] for i in range(n)]
    p += 2 + 11 * n
    s['object_details'] = (p, 41 * n)
    s['object_detail_records'] = [d[p + 41 * i:p + 41 * (i + 1)] for i in range(n)]
    p += 41 * n

    def per_location(name, rec):
        nonlocal p
        st = p; locs = []
        L = u16(d, p); p += 2
        for _ in range(L):
            k = u16(d, p); p += 2 + 2 * k
            locs.append([d[p + rec * j:p + rec * (j + 1)] for j in range(k)])
            p += rec * k
        s[name] = (st, p - st); s[name + '_records'] = locs

    per_location('blocks', 5)   # VARIABLE.BLK
    per_location('videos', 3)   # VARIABLE.VID
    per_location('doors', 6)    # VARIABLE.POR
    L = u16(d, p); s['mon'] = (p, 2 + 131 * L); p += 2 + 131 * L      # VARIABLE.MON (expanded)
    n = u16(d, p); s['arm'] = (p, 2 + 8 * n); p += 2 + 8 * n          # VARIABLE.ARM
    s['man'] = (p, 80); p += 80                                       # VARIABLE.MAN (10 x 8, no count)
    L = u16(d, p); s['inv'] = (p, 2 + 2 * L); p += 2 + 2 * L          # VARIABLE.INV
    n = u16(d, p); s['globals'] = (p, 2 + 2 * n)                      # 42 global variables
    s['global_values'] = [u16(d, p + 2 + 2 * i) for i in range(n)]
    p += 2 + 2 * n
    st = p; L = u16(d, p); p += 2; counts = []
    for _ in range(L):
        m = u16(d, p); counts.append(m); p += 2 + 16 * m
    s['location_lists'] = (st, p - st); s['location_list_counts'] = counts
    if p != len(d):
        raise ValueError(f'sections end at {p}, file is {len(d)} bytes')
    v = d[s['vars'][0]:s['vars'][0] + 144]
    s['location'] = u16(v, VAR_LOCATION)
    s['view'] = u16(v, VAR_VIEW)
    s['weapon'] = v[VAR_WEAPON]
    s['weapon_value'] = u16(v, VAR_WEAPON_VALUE)
    s['weapon_class'] = u32(v, VAR_WEAPON_CLASS)
    return s

def serialize(s, d):
    """Rebuilds a save from parse(d)'s records (the inverse of parse, 0x1aed2). The
    per-location words the game skips on load are written as it writes them:
    2 + 2k + record size * j."""
    out = bytearray(4)
    sec = lambda name: d[s[name][0]:s[name][0] + s[name][1]]
    out += bytes(s['inventory_slots'])
    out += sec('vars')
    out += struct.pack('<H', len(s['object_records']))
    for r in s['object_records']: out += r
    for r in s['object_detail_records']: out += r
    for name, rec in (('blocks', 5), ('videos', 3), ('doors', 6)):
        locs = s[name + '_records']
        out += struct.pack('<H', len(locs))
        for recs in locs:
            k = len(recs)
            out += struct.pack('<H', k)
            for j in range(k): out += struct.pack('<H', 2 + 2 * k + rec * j)
            for r in recs: out += r
    for name in ('mon', 'arm', 'man', 'inv'): out += sec(name)
    out += struct.pack('<H', len(s['global_values']))
    for g in s['global_values']: out += struct.pack('<H', g)
    out += sec('location_lists')
    out[0:4] = struct.pack('<I', len(out))
    return bytes(out)

def strings(smalleng):
    """SMALLENG.BIN: 8 bytes a string, the first two of them where it is."""
    names = []
    for e in range(0, u16(smalleng, 0) - 7, 8):
        p = u16(smalleng, e); n = u16(smalleng, p)
        names.append(smalleng[p + 2:p + 2 + n].decode('latin1'))
    return names

def item_names(smalleng):
    """Item n (1-based) is the 4 + nth."""
    return strings(smalleng)[4:]

if __name__ == '__main__':
    d = open(sys.argv[1], 'rb').read()
    s = parse(d)
    locs = items = None
    if len(sys.argv) > 2:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        from cryo import read_world_names
        locs = read_world_names(open(sys.argv[2], 'rb').read())
    if len(sys.argv) > 3:
        items = item_names(open(sys.argv[3], 'rb').read())
    for k, v in s.items():
        if isinstance(v, tuple):
            print(f'{k:16} offset {v[0]:6} length {v[1]}')
    loc = s['location']
    print('location', loc, locs[loc - 1] if locs and 0 < loc <= len(locs) else '', 'view', s['view'])
    w = s['weapon']
    if items:
        print('satchel', ', '.join(f'[{i + 1}] {items[n - 1]}' for i, n in enumerate(s['inventory_slots'])
                                   if n and n <= len(items)))
    print('equipped', w, items[w - 1] if items and 0 < w <= len(items) else '', 'value', s['weapon_value'],
          'class', s['weapon_class'])
