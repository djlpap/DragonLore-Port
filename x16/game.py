"""The files of Dragon Lore's CDs, wherever they are: in DRAGON1 or DRAGON2 on it (tools/archive.py), in an image of
the CD, or already taken out into a folder."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
from archive import Archive   # noqa: E402

SECTOR = 2048


class Part:
    """A file of a CD image, to seek and read like any other."""

    def __init__(self, image, sector, size):
        self.image, self.sector, self.size, self.at = image, sector, size, 0

    def seek(self, at):
        self.at = at

    def read(self, n):
        n = max(0, min(n, self.size - self.at))
        first, skip = divmod(self.at, SECTOR)
        self.at += n
        return self.image.sectors(self.sector + first, -(-(skip + n) // SECTOR))[skip:skip + n]


class Image:
    """A CD image: .iso, or .bin with the whole 2352 bytes of each sector."""

    def __init__(self, path):
        self.f = open(path, 'rb')
        for self.each, self.skip in ((2048, 0), (2352, 16), (2352, 24)):
            top = self.sectors(16, 1)
            if top[1:6] == b'CD001':
                break
        else:
            raise OSError('not an image of a CD')
        self.root = self.entry(top[156:190])

    def sectors(self, first, count):
        self.f.seek(first * self.each)
        raw = self.f.read(count * self.each)
        if self.each == SECTOR:
            return raw
        return b''.join(raw[k + self.skip:k + self.skip + SECTOR] for k in range(0, len(raw), self.each))

    @staticmethod
    def entry(e):
        return (e[33:33 + e[32]].decode('latin-1').split(';')[0].rstrip('.').upper(), struct.unpack_from('<I', e, 2)[0],
                struct.unpack_from('<I', e, 10)[0], e[25] & 2)

    def files(self):
        """{name with its folders: Part}"""
        out, todo = {}, [('', self.root)]
        while todo:
            where, (_, sector, size, _) = todo.pop()
            data = self.sectors(sector, -(-size // SECTOR))
            for s in range(0, len(data), SECTOR):        # an entry never crosses into the next
                p = s
                while p < s + SECTOR and data[p]:
                    e = self.entry(data[p:p + data[p]])
                    if e[0] not in ('\0', '\1', ''):
                        if e[3]:
                            todo.append((where + e[0] + '\\', e))
                        else:
                            out[where + e[0]] = Part(self, e[1], e[2])
                    p += data[p]
        return out


# 16 bytes in each of these views are scrambled on the CD, and make a stripe in the picture (as in port/src/kfg.cpp).
SCRAMBLED = {
    '12405a9812405a9808e2d3e7c143cee7': '08e2d3e7c143cee707d8cfcfc9accfbd',     # FAA2, view 113
    'aff9d7f7330555edf62d01e260f7ff00': '330555edaff9d7f760f7ff00f62d01e2',     # FEG1, view 114
    '03ffff381155f9ff9c03db00fd1439f5': '1155f9ff9c03db00fd1439f554091423',     # FEG1, view 8
    '03ffff786ae32a98b3ec79e2fdf6e879': '6ae32a98b3ec79e2fdf6e879dcee545d',     # MAGU, view 53
}


class Game:
    def __init__(self, *paths):
        self.archives, self.loose, self.missing = [], {}, []
        for path in paths:       # (what is on both CDs is taken from the first)
            for name, f in self.within(path).items():
                self.loose.setdefault(name, f)
        for name, f in list(self.loose.items()):
            if name.split('\\')[-1] in ('DRAGON1', 'DRAGON2'):
                self.archives.append(Archive(f))
        self.archives.sort(key=lambda a: 'CAB1.KFG' not in a.entries)
        self.short = {}          # a file taken out without its folder will do too
        for name in self.loose:
            self.short.setdefault(name.split('\\')[-1], name)

    @staticmethod
    def within(path):
        """{name with its folders: where it is}"""
        loose = {}
        if os.path.isdir(path):
            for where, _, names in os.walk(path):
                for n in names:
                    folder = os.path.relpath(where, path).replace(os.sep, '\\').upper()
                    loose[(folder + '\\' if folder != '.' else '') + n.upper()] = os.path.join(where, n)
        elif os.path.basename(path).upper().startswith('DRAGON'):
            loose[os.path.basename(path).upper().split('.')[0]] = path
        else:
            loose = Image(path).files()
        return loose

    def read(self, name):
        """The file, by its name in DRAGON1 ('SD\\\\FARM.SND'). None, and it is noted, if there is none."""
        data = self.find(name)
        if data and name.endswith('.KFG'):
            for bad, good in SCRAMBLED.items():
                if data.count(bytes.fromhex(bad)) == 1:
                    data = data.replace(bytes.fromhex(bad), bytes.fromhex(good))
        return data

    def find(self, name):
        for a in self.archives:
            if name in a.entries:
                return a.read(name)
        found = self.loose.get(name) or self.loose.get(self.short.get(name.split('\\')[-1]))
        if found is None:
            if name not in self.missing:
                self.missing.append(name)
            return None
        if isinstance(found, Part):
            found.seek(0)
            return found.read(found.size)
        with open(found, 'rb') as f:
            return f.read()
