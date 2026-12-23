#!/usr/bin/env python3
"""Reader for Dragon Lore's CD archives DRAGON1 / DRAGON2, following TALES.EXE
(index read at 0x1f126, lookup at 0x1f07b):

  offset 0: u16 count (2621 = a fixed table filling the first 64 KB; unused slots are
  all zero and come after the used ones), then count x 25-byte entries.
  File data starts at 0x10000 and each file is aligned to 16 bytes.
    char name[16]   NUL-padded, upper case, may include a folder ("SD\\INTROE.VOC")
    u32  size
    u32  offset     absolute file offset
    u8   unknown
  A name missing from the archive falls back to a loose file on disk, which is why
  the installed SD\\ folder overrides the CD.

usage: archive.py DRAGON1 [list | extract OUTDIR [PATTERN]]   (PATTERN: * and ?, / or \\ for folders)"""
import fnmatch, os, struct, sys

class Archive:
    def __init__(self, path):
        self.f = path if hasattr(path, 'read') else open(path, 'rb')   # a path or an open file
        head = self.f.read(0x10000)
        n = struct.unpack_from('<H', head, 0)[0]
        self.entries = {}   # name -> (offset, size, flag); last one wins, as in the game
        self.all = []       # every used slot in order, including duplicate placeholder names
        for k in range(n):
            e = head[2 + 25 * k:27 + 25 * k]
            if len(e) < 25 or e[0] == 0:
                break
            name = e[:16].split(b'\0')[0].decode('ascii', 'replace').upper()
            size, off = struct.unpack_from('<II', e, 16)
            self.entries[name] = (off, size, e[24])
            self.all.append((name, off, size))

    def read(self, name):
        off, size, _ = self.entries[name.upper()]
        self.f.seek(off)
        return self.f.read(size)

if __name__ == '__main__':
    a = Archive(sys.argv[1])
    cmd = sys.argv[2] if len(sys.argv) > 2 else 'list'
    if cmd == 'list':
        for name, off, size in sorted(a.all, key=lambda t: t[1]):
            print(f'{off:10d} {size:10d}  {name}')
        print(len(a.all), 'files,', len(a.entries), 'unique names')
    elif cmd == 'extract':
        out = sys.argv[3]; pat = sys.argv[4].upper().replace('/', '\\') if len(sys.argv) > 4 else '*'
        for name in a.entries:
            if fnmatch.fnmatch(name, pat):
                p = os.path.join(out, *name.split('\\'))
                os.makedirs(os.path.dirname(p) or '.', exist_ok=True)
                open(p, 'wb').write(a.read(name))
                print(name)
