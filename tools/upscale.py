#!/usr/bin/env python3
"""Enlarges the game's views 4 times with a small AI model, on your own computer, for the port's
Scaling: AI upscaled.

    python3 -m pip install numpy pillow ncnn
    python3 tools/upscale.py [FOLDER...] [--out FOLDER] [--only NAME...] [--people] [--better [--cpu]]

FOLDER is where DRAGON1 and DRAGON2 are, or the *.KFG files taken out of them; without one, the current folder, this
file's folder and (on Windows) the CD drives are searched. The pictures go to one file, UPSCALED.DAT, in the first of them
(or in --out), where the port finds it beside the game's files. --only does some locations, e.g. --only CAB1 PONT.
It can be stopped at any time (Ctrl+C) and carries on from there when started again. Pictures in a folder UPSCALED, as the
first version of this program made them, are moved into the file.

--people does the characters instead of the views: every picture of them walking, standing and fighting (MO\\*.HNM) and of their faces
when they talk (LP\\*.LIP), each with its outline. They go to a file of their own, UPPEOPLE.DAT. So far the 3D trial (3d/) uses them, for the
farmer's skin: --only FARM0001 does just him. (--only takes places and characters.)

The model is Real-ESRGAN's realesr-general-wdn-x4v3 (Xintao Wang, BSD 3-Clause), 5 MB, fetched from its GitHub page the
first time and kept in the folder .cache/dragonlore of your home folder. It runs on the processor; no graphics card is
needed. What it makes comes from your copy of the game: please don't share it.

--better takes a larger model, RealESRGAN_x4plus by the same author (64 MB), for cleaner edges and more texture. It is some 20 times as
much work: it uses a graphics card if that turns out faster (--cpu: never). Its pictures go to a file of their own,
UPSCALED2.DAT (UPPEOPLE2.DAT), which the port takes first; what isn't in it comes from UPSCALED.DAT. So one can do a few places with it (--only)
and compare, and deleting UPSCALED2.DAT goes back.

The model alone invents a little and loses thin things (a tree trunk in the village), so half of what its picture, seen
small, has different from the original is put back: see kept()."""
import argparse
import collections
import concurrent.futures
import hashlib
import io
import os
import pickle
import re
import shutil
import struct
import sys
import time
import urllib.request
import zipfile

import archive
import cryo

RELEASES = 'https://github.com/xinntao/Real-ESRGAN/releases/download/'
# where it is, its size, its hash; the files its pictures go to: views, characters
FAST = ('v0.2.5.0/realesr-general-wdn-x4v3.pth', '5 MB', '1641f8c4464b9f097c9fdda5589273713f67cf59f3d909e0bd688f0cee269dca', 'UPSCALED.DAT', 'UPPEOPLE.DAT')
BETTER = ('v0.1.0/RealESRGAN_x4plus.pth', '64 MB', '4fa0d38905f75ac06eb49a7951b426670021be3018265fd191d2125df9d682f1', 'UPSCALED2.DAT', 'UPPEOPLE2.DAT')
CACHE = os.path.join(os.path.expanduser('~'), '.cache', 'dragonlore')
FOLDER, QUALITY = 'UPSCALED', 88
EDGE = 10       # pixels added around the picture, so that its edges come out as well as the rest

try:
    import ncnn
    import numpy as np
    from PIL import Image
except ImportError as e:
    sys.exit(f'This needs {e.name}: python3 -m pip install numpy pillow ncnn   (on Windows: py -m pip install ...)')


class Pack:
    """UPSCALED.DAT or UPSCALED2.DAT (see port/src/bigview.h): 16 bytes "DLUPSCALED 1", room for 16384 entries of 24 bytes {location[8], u16
    view from 1, u16 0, u32 size, u64 offset}, then the pictures. An entry is written after its picture, so
    that a stop at any moment leaves a whole file."""
    MAGIC, ENTRY, ROOM = b'DLUPSCALED 1'.ljust(16, b'\0'), struct.Struct('<8sHHIQ'), 16384
    KINDS = ['']        # a name's folder is the third number

    def __init__(self, path):
        self.path = path
        self.f = os.fdopen(os.open(path, os.O_RDWR | os.O_CREAT | getattr(os, 'O_BINARY', 0), 0o666), 'r+b', buffering=0)
        self.lock()
        head, table = len(self.MAGIC), self.ENTRY.size * self.ROOM
        self.end, self.entries = head + table, {}
        old = self.f.read(head)
        if not old:
            self.write(0, self.MAGIC + bytes(table))
        elif old != self.MAGIC:
            sys.exit(f'{path} is another kind of file. Move it away first.')
        else:
            d = self.f.read(table)
            if len(d) < table:      # stopped while it was being begun
                self.write(0, self.MAGIC + bytes(table))
                d = bytes(table)
            for name, view, kind, size, at in self.ENTRY.iter_unpack(d):
                if not name[0]:
                    break
                self.entries[self.KINDS[kind] + name.rstrip(b'\0').decode('ascii'), view - 1] = at, size
                self.end = max(self.end, at + size)

    def lock(self):
        """Two of these programs at once would spoil the file. (A byte far past its end stands for it.)"""
        try:
            if os.name == 'nt':
                import msvcrt
                self.f.seek(1 << 40)
                msvcrt.locking(self.f.fileno(), msvcrt.LK_NBLCK, 1)
                self.f.seek(0)
            else:
                import fcntl
                fcntl.flock(self.f, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            sys.exit('This program is already running for that folder.')

    def write(self, at, data):
        self.f.seek(at)
        data = memoryview(data)
        while data:
            data = data[self.f.write(data):]

    def add(self, name, n, data):
        if (name, n) in self.entries:
            return
        if len(self.entries) >= self.ROOM:
            sys.exit(f'{self.path} is full.')
        folder = name[:name.rfind('\\') + 1]
        self.write(self.end, data)
        self.write(len(self.MAGIC) + self.ENTRY.size * len(self.entries), self.ENTRY.pack(name[len(folder):].encode('ascii'), n + 1, self.KINDS.index(folder), len(data), self.end))
        self.entries[name, n] = self.end, len(data)
        self.end += len(data)

    def read(self, name, n):
        at, size = self.entries[name, n]
        self.f.seek(at)
        return self.f.read(size)


class PeoplePack(Pack):
    """UPPEOPLE.DAT or UPPEOPLE2.DAT: the same with room for 65536 entries, whose third number is 0 for a file of MO\\, 1 for one of LP\\. A picture
    is the frame's own part of the screen, 4 times as large, the colours carried on beyond the outline; and below it, as large again,
    the outline: white where the character is, black where not."""
    MAGIC, ROOM, KINDS = b'DLUPSCALED P'.ljust(16, b'\0'), 65536, ['MO\\', 'LP\\']


def take_in(pack, folder):
    """Moves the pictures of a folder UPSCALED into the file: each location's are deleted once they are in it and read back."""
    found = []
    for name in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
        if re.fullmatch(r'[A-Z0-9_]{1,8}', name) and os.path.isdir(os.path.join(folder, name)):
            files = [f for f in sorted(os.listdir(os.path.join(folder, name))) if re.fullmatch(r'\d{3}\.jpg', f)]
            found.append((name, files))
    count, done = sum(len(files) for _, files in found), 0
    if count:
        print(f'Moving the {count} pictures of the folder {FOLDER} into {os.path.basename(pack.path)}...', flush=True)
    for name, files in found:
        there = os.path.join(folder, name)
        moved = []
        for f in files:
            with open(os.path.join(there, f), 'rb') as p:
                data = p.read()
            n = int(f[:3]) - 1
            if data[:2] == b'\xff\xd8' and data[-2:] == b'\xff\xd9':     # (else half a picture: it is made again)
                before = (name, n) in pack.entries
                pack.add(name, n, data)
                if pack.read(name, n) != data:
                    if before:              # another one is in the file already: this one stays where it is
                        continue
                    sys.exit(f'{name} view {n + 1} could not be read back from {pack.path}. Nothing of {name} was deleted.')
            moved.append(f)
            done += 1
            print(f'\r{done} of {count}', end='', flush=True)
        os.fsync(pack.f.fileno())
        for f in moved:
            os.remove(os.path.join(there, f))
        for f in os.listdir(there):
            if re.fullmatch(r'\d{3}\.jpg\.part', f):
                os.remove(os.path.join(there, f))
        if not os.listdir(there):
            os.rmdir(there)
    if count:
        print()
    if found and not os.listdir(folder):
        os.rmdir(folder)


def weights(path):
    """{name: array} of a PyTorch file, without PyTorch: only what such a file needs is let through."""
    z = zipfile.ZipFile(path)
    root = z.namelist()[0].split('/')[0]

    class Reader(pickle.Unpickler):
        def find_class(self, module, name):
            if (module, name) == ('torch._utils', '_rebuild_tensor_v2'):
                return lambda data, at, size, *_: data[at:at + int(np.prod(size))].reshape(size)
            if (module, name) == ('collections', 'OrderedDict'):
                return collections.OrderedDict
            if module == 'torch' and name in ('FloatStorage', 'HalfStorage'):
                return {'FloatStorage': '<f4', 'HalfStorage': '<f2'}[name]
            raise pickle.UnpicklingError(f'{module}.{name} in {path}')

        def persistent_load(self, what):
            return np.frombuffer(z.read(f'{root}/data/{what[2]}'), what[1])

    data = Reader(z.open(root + '/data.pkl')).load()
    return data.get('params_ema', data.get('params', data))


def write_model(target, layers, blobs, numbers):
    with open(target + '.bin', 'wb') as f:
        f.write(numbers)
    with open(target + '.param', 'w') as f:
        f.write('\n'.join(['7767517', f'{len(layers)} {blobs}', *layers]) + '\n')


def convert_better(source, target):
    """The same for the larger model (an RRDBNet): 23 blocks of 3 parts of 5 convolutions, each of which sees what all those before it
    in its part made; then twice twice as large."""
    w = weights(source)
    layers, numbers, count = ['Input in 0 1 data'], [], 1

    def layer(kind, inputs, outputs=1, more=''):
        nonlocal count
        made = [f'b{count + i}' for i in range(outputs)]
        count += outputs
        layers.append(f"{kind} l{len(layers)} {len(inputs)} {outputs} {' '.join(inputs + made)} {more}")
        return made if outputs > 1 else made[0]

    def conv(x, name, leaky=True):
        a = np.asarray(w[name + '.weight'], '<f4')
        numbers.extend((struct.pack('<I', 0), a.tobytes(), np.asarray(w[name + '.bias'], '<f4').tobytes()))
        return layer('Convolution', [x], 1, f'0={a.shape[0]} 1=3 4=1 5=1 6={a.size}' + ' 9=2 -23310=1,0.2' * leaky)

    def plus(a, b, times):
        return layer('Eltwise', [a, b], 1, f'0=1 -23301=2,1.0,{times}')

    x, start = layer('Split', [conv('data', 'conv_first', False)], 2)
    for block in range(1 + max(int(k.split('.')[1]) for k in w if k.startswith('body.'))):
        x, before = layer('Split', [x], 2)
        for part in range(1, 4):
            name = f'body.{block}.rdb{part}.conv'
            x, own, *seen = layer('Split', [x], 6)      # for the first, for the sum, and for the other four
            made = [layer('Split', [conv(x, name + '1')], 4)]
            for k in range(2, 6):
                y = conv(layer('Concat', [seen[k - 2]] + [m[k - 2 - i] for i, m in enumerate(made)], 1, '0=0'), f'{name}{k}', k < 5)
                if k < 5:
                    made.append(layer('Split', [y], 5 - k) if k < 4 else [y])
            x = plus(own, y, 0.2)
        x = plus(before, x, 0.2)
    x = plus(start, conv(x, 'conv_body', False), 1.0)
    for name in ('conv_up1', 'conv_up2'):
        x = conv(layer('Interp', [x], 1, '0=1 1=2.0 2=2.0'), name)
    x = conv(conv(x, 'conv_hr'), 'conv_last', False)
    layers[-1] = layers[-1].replace(f' {x} ', ' output ')
    write_model(target, layers, count, b''.join(numbers))


def convert(source, target):
    """The model as ncnn has it: target.param, what is done, and target.bin, with what numbers."""
    w = weights(source)
    layers, numbers, last = ['Input in 0 1 data', 'Split split 1 2 data d0 d1'], b'', 'd0'
    for i in sorted({int(k.split('.')[1]) for k in w}):
        a = np.asarray(w[f'body.{i}.weight'], '<f4')
        if a.ndim == 4:
            layers.append(f'Convolution c{i} 1 1 {last} b{i} 0={a.shape[0]} 1=3 4=1 5=1 6={a.size}')
            numbers += struct.pack('<I', 0) + a.tobytes() + np.asarray(w[f'body.{i}.bias'], '<f4').tobytes()
        else:
            layers.append(f'PReLU p{i} 1 1 {last} b{i} 0={a.size}')
            numbers += a.tobytes()
        last = f'b{i}'
    layers += [f'PixelShuffle shuffle 1 1 {last} up 0=4', 'Interp near 1 1 d1 n 0=1 1=4.0 2=4.0', 'BinaryOp add 2 1 up n output 0=0']
    write_model(target, layers, len(layers) + 1, numbers)


def loaded(target, card=None):
    net = ncnn.Net()
    if card is not None:
        net.opt.use_vulkan_compute = True
        net.set_vulkan_device(card)
    if net.load_param(target + '.param') or net.load_model(target + '.bin'):
        raise RuntimeError('the model could not be loaded')
    return net


def model(which, cpu=True, trial=None):
    """The model, ready to run: on the processor, or (else None) on a graphics card, if not cpu and it does `trial` (a view) right,
    and faster."""
    os.makedirs(CACHE, exist_ok=True)
    where, size, sha256 = which[:3]
    source = os.path.join(CACHE, where.split('/')[-1])
    target = source[:-4]
    data = b''
    if os.path.exists(source):
        with open(source, 'rb') as f:
            data = f.read()
    if hashlib.sha256(data).hexdigest() != sha256:
        print(f'Fetching the model ({size})...', flush=True)
        try:
            with urllib.request.urlopen(RELEASES + where) as f:
                data = f.read()
        except OSError as e:
            sys.exit(f"The model couldn't be fetched ({e}).\nTry again later, or save {RELEASES + where}\nin {CACHE} yourself.")
        if hashlib.sha256(data).hexdigest() != sha256:
            sys.exit('What came is not the model expected, so it was not kept.')
        with open(source, 'wb') as f:
            f.write(data)
    (convert_better if which is BETTER else convert)(source, target)
    net = loaded(target)
    if cpu:
        return net, None
    try:
        cards = [ncnn.get_gpu_info(i) for i in range(ncnn.get_gpu_count())]
    except Exception:       # a ncnn made without
        cards = []
    # The kind: 0 a card of its own, 1 in the processor, 3 none, the processor pretending
    best = min((i for i, c in enumerate(cards) if c.type() != 3), key=lambda i: cards[i].type(), default=None)
    if best is None:
        print('No graphics card that can be used was found: the processor does it.', flush=True)
        return net, None
    print(f'Trying the graphics card ({cards[best].device_name()})...', flush=True)
    try:
        other = loaded(target, best)
        enlarged(other, trial)      # (the first one also gets things ready)
        began = time.time()
        b = enlarged(other, trial)
        fast = time.time() - began
        began = time.time()
        a = enlarged(net, trial)
        slow = time.time() - began
        right = float(np.abs(a.clip(0, 255) - b.clip(0, 255)).mean()) < 2       # (not so either if there is a NaN)
    except Exception as e:
        print(f'It failed ({e}): the processor does it.', flush=True)
        return net, None
    if right and fast < slow:
        print(f'It takes {fast:.1f} seconds a view, the processor {slow:.1f}: the card does it.', flush=True)
        return net, other
    print('It is slower: the processor does it.' if right else 'Its pictures are wrong: the processor does it.', flush=True)
    return net, None


def resized(a, size, how):
    return np.stack([np.asarray(Image.fromarray(a[..., c]).resize(size, how)) for c in range(3)], -1)


def kept(small, big, part=.5):
    """big, with `part` of what it lost of small put back."""
    size = small.shape[1::-1]
    for _ in range(3):
        big = big + resized((small - resized(big.clip(0, 255), size, Image.BOX)) * part, (size[0] * 4, size[1] * 4), Image.BICUBIC)
    return big


def enlarged(net, small):
    a = np.pad(small / 255, ((EDGE, EDGE), (EDGE, EDGE), (0, 0)), 'edge')
    a = np.ascontiguousarray(a.transpose(2, 0, 1), 'f4')
    run = net.create_extractor()
    run.input('data', ncnn.Mat(a).clone())      # (a Mat alone only points at the array)
    e = 4 * EDGE
    return np.array(run.extract('output')[1]).transpose(1, 2, 0)[e:-e, e:-e] * 255


def alike(small, big):
    """Whether big can be a picture of small: not what a graphics card leaves when it fails."""
    return np.isfinite(big).all() and np.abs(resized(big.clip(0, 255).astype('f4'), small.shape[1::-1], Image.BOX) - small).mean() < 25


def finish(small, big):
    """The picture as it is kept."""
    f = io.BytesIO()
    Image.fromarray(kept(small, big).clip(0, 255).round().astype('u1')).save(f, 'JPEG', quality=QUALITY)
    return f.getvalue()


def filled(small, inside):
    """small with the colours at the outline carried on outwards, so that the model sees no edge there."""
    small, done = np.where(inside[..., None], small, 0).astype('f4'), inside.astype('f4')
    for _ in range(small.shape[0] + small.shape[1]):
        if done.all():
            break
        a, b = np.pad(small, ((1, 1), (1, 1), (0, 0))), np.pad(done, 1)
        around = [(slice(1 + y, a.shape[0] - 1 + y), slice(1 + x, a.shape[1] - 1 + x)) for y in (-1, 0, 1) for x in (-1, 0, 1) if x or y]
        count = sum(b[k] for k in around)
        new = (done == 0) & (count > 0)
        small[new] = (sum(a[k] for k in around)[new] / count[new][:, None])
        done[new] = 1
    return small


def finish_person(small, big, outline):
    big = kept(small, big).clip(0, 255)
    under = np.repeat(outline.mean(2, keepdims=True), 3, 2).clip(0, 255)
    f = io.BytesIO()
    Image.fromarray(np.concatenate([big, under]).round().astype('u1')).save(f, 'JPEG', quality=QUALITY)
    return f.getvalue()


class Views:
    """A location's views, to be enlarged."""
    def __init__(self, data):
        self.kfg = cryo.Kfg(data)
        self.wanted = range(len(self.kfg.nodes))

    def small(self, n):
        return picture(self.kfg, n), None


class Person:
    """A character's pictures."""
    def __init__(self, data):
        self.film = cryo.Hnm(data)
        self.table = np.zeros((256, 3), 'f4')
        for i, rgb in self.film.palette.items():
            self.table[i] = rgb
        self.wanted = [n for n in range(len(self.film)) if cryo.u16(self.film.raw_frame(n), 2) & 0x1FF and self.film.raw_frame(n)[4]]

    def small(self, n):
        """The picture, and where in it the character is; None if there is nobody."""
        _, _, w, h, pixels = self.film.frame(n)
        a = np.frombuffer(pixels, 'u1').reshape(h, w)
        return (filled(self.table[a], a != 0), a != 0) if a.any() else (None, None)


def picture(kfg, n):
    """View n (from 0) as the game shows it, 200 x 320 x 3; None if the file has only part of it."""
    palette, background, overlays = kfg.view(n)
    a = kfg.nodes[n][0]
    if len(cryo._decode_any(kfg.d[a + 4:a + 4 + cryo.u32(kfg.d, a)], 482)) < 64000:
        return None
    px = np.frombuffer(background, 'u1').reshape(200, 320).copy()
    for o in overlays:
        w, h = o['w'], o['h']
        if not w or not h:
            continue
        s = np.frombuffer(o['pixels'][:w * h].ljust(w * h, b'\0'), 'u1').reshape(h, w)[:200 - o['y'], :320 - o['x']]
        at = px[o['y']:o['y'] + s.shape[0], o['x']:o['x'] + s.shape[1]]
        at[s != 0] = s[s != 0]
    table = np.zeros((256, 3), 'f4')
    for i, rgb in palette.items():
        table[i] = rgb
    return table[px]


def characters(folders, boxes):
    """{MO\\name or LP\\name: how to read its file}, the same."""
    found = {}
    for box in boxes:
        for name in box.entries:
            if re.fullmatch(r'MO\\[A-Z0-9_]{1,8}\.HNM|LP\\[A-Z0-9_]{1,8}\.LIP', name):
                found.setdefault(name[:-4], lambda b=box, n=name: b.read(n))
    for folder in folders:
        try:
            within = {f.upper(): os.path.join(folder, f) for f in sorted(os.listdir(folder))}
        except OSError:
            continue
        for kind, end in (('MO', 'HNM'), ('LP', 'LIP')):
            for f in sorted(os.listdir(within[kind])) if os.path.isdir(within.get(kind, '')) else []:
                if re.fullmatch('[A-Z0-9_]{1,8}[.]' + end, f.upper()):
                    found.setdefault(kind + '\\' + f[:-4].upper(), lambda p=os.path.join(within[kind], f): open(p, 'rb').read())
    return found


def locations(folders, boxes):
    """{name: how to read its file}, the archives first as in the port. They are added to boxes."""
    found = {}
    for want in ('DRAGON2', 'DRAGON1', '.KFG'):
        for folder in folders:
            try:
                names = sorted(os.listdir(folder))
            except OSError:
                continue
            for f in names:
                path = os.path.join(folder, f)
                if not os.path.isfile(path):
                    continue
                if want == '.KFG' and f.upper().endswith(want):
                    found.setdefault(f[:-4].upper(), lambda p=path: open(p, 'rb').read())
                elif f.upper() == want:
                    box = archive.Archive(path)
                    print('Found', path)
                    boxes.append(box)
                    for name in box.entries:
                        if name.endswith('.KFG'):
                            found.setdefault(name[:-4], lambda b=box, n=name: b.read(n))
    return found


def clock(seconds):
    m = int(seconds / 60 + .5)
    return f'{m // 60} h {m % 60:02d} min' if m >= 60 else f'{max(m, 1)} min'


def opened(folder, name, kind):
    """The file in that folder, begun if it isn't there; None if one can't write there (a CD)."""
    try:
        os.makedirs(folder, exist_ok=True)
        return kind(os.path.join(folder, name))
    except OSError:
        return None


def store(waiting):
    pack, name, n, made = waiting[0]
    pack.add(name, n, made.result())
    waiting.popleft()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('folders', nargs='*', metavar='FOLDER')
    p.add_argument('--out', metavar='FOLDER')
    p.add_argument('--only', nargs='+', metavar='NAME', default=[])
    p.add_argument('--people', action='store_true')
    p.add_argument('--better', action='store_true')
    p.add_argument('--cpu', action='store_true')
    o = p.parse_args()
    folders = o.folders or [os.getcwd(), os.path.dirname(os.path.abspath(__file__))]
    if not o.folders and os.name == 'nt':
        folders += [d + ':\\' for d in 'DEFGHIJKLMNOPQRSTUVWXYZ']
    folders, boxes = list(dict.fromkeys(folders)), []
    places = locations(folders, boxes)
    people = characters(folders, boxes)
    if o.only:
        only = {re.sub(r'\.(KFG|HNM|LIP)$', '', n.upper().replace('/', '\\')) for n in o.only}
        wanted = {n for n in [*places, *people] if n in only or n.split('\\')[-1] in only}
        if missing := only - wanted - {n.split('\\')[-1] for n in wanted}:
            sys.exit('Not found: ' + ', '.join(sorted(missing)))
    else:
        wanted = set(people if o.people else places)
    if not wanted:
        sys.exit("The game wasn't found. Put this program beside DRAGON1 and DRAGON2, or name their folder:\n"
                 '    python3 upscale.py FOLDER')
    which = BETTER if o.better else FAST
    out, packs = None, {}
    for kind, name in ((Pack, which[3]), (PeoplePack, which[4])):
        if wanted.isdisjoint(places if kind is Pack else people):
            continue
        for f in [out] if out else [o.out] if o.out else folders + [os.getcwd()]:
            packs[kind] = packs.get(kind) or opened(f, name, kind)
        if not packs[kind]:
            sys.exit("Can't write there: choose a folder with --out FOLDER")
        out = os.path.dirname(os.path.abspath(packs[kind].path))
    if which is FAST and Pack in packs:
        take_in(packs[Pack], os.path.join(out, FOLDER))

    todo, pictures = [], 0
    for name in sorted(wanted):
        pack, what, read = (packs[Pack], Views, places[name]) if name in places else (packs[PeoplePack], Person, people[name])
        try:
            all_ = what(read()).wanted
        except (OSError, ValueError, IndexError, struct.error) as e:
            print(f'{name}: not readable, left out ({e})')
            continue
        pictures += len(all_)
        missing = [n for n in all_ if (name, n) not in pack.entries]
        if missing:
            todo.append((name, missing, pack, lambda w=what, r=read: w(r())))
    count = sum(len(m) for _, m, _, _ in todo)
    many = sum(n in places for n in wanted)
    print(', '.join(t for t in (f'{many} locations' * (many > 0), f"{len(wanted) - many} files of characters" * (many < len(wanted)), f'{pictures} pictures') if t)
          + f'; {pictures - count} done before, {count} to do.')
    print('The pictures go to', ' and '.join(os.path.abspath(p.path) for p in packs.values()))
    if not count:
        return
    need, free = count * 200_000, shutil.disk_usage(out).free
    if free < need:
        sys.exit(f'They need up to {need / 1e9:.1f} GB, and only {free / 1e9:.1f} GB is free there.')
    trial = None
    if o.better and not o.cpu:
        what = todo[0][3]()
        trial = next((v for v in (what.small(n)[0] for n in todo[0][1]) if v is not None), None)
    net, card = model(which, trial is None, trial)
    print('You can stop with Ctrl+C at any time, and start it again later to carry on.\n', flush=True)

    began, done, skipped = time.time(), 0, 0
    workers = concurrent.futures.ThreadPoolExecutor(2)
    waiting = collections.deque()
    try:
        for name, missing, pack, begin in todo:
            what = begin()
            for n in missing:
                small, inside = what.small(n)
                if small is None:
                    skipped += 1
                else:
                    big = None
                    if card:
                        try:
                            big = enlarged(card, small)
                        except Exception:       # (nothing came)
                            pass
                        if big is None or not alike(small, big):
                            print(f'\nThe graphics card failed at {name} {n + 1}: the processor goes on. (Started again, the card is tried again.)')
                            big = card = None
                    big = enlarged(net, small) if big is None else big
                    if inside is None:
                        made = workers.submit(finish, small, big)
                    else:
                        outline = np.repeat(inside[..., None] * np.float32(255), 3, 2)
                        made = workers.submit(finish_person, small, big, enlarged(net, outline))
                    waiting.append((pack, name, n, made))
                    if len(waiting) > 3:
                        store(waiting)
                done += 1
                left = (time.time() - began) / done * (count - done)
                print(f'\r{name:<11} {done} of {count} ({done * 100 // count}%), about {clock(left)} left     ', end='', flush=True)
        while waiting:
            store(waiting)
    except KeyboardInterrupt:
        print('\nStopping...')
        while waiting:
            store(waiting)
        print('Start it again to carry on from here.')
        return
    finally:
        workers.shutdown()
    print(f'\nDone, in {clock(time.time() - began)}.' + (f' {skipped} views have only part of a picture and stay as they are.' if skipped else ''))
    if Pack in packs:
        print("In the game press F1, then Picture, and choose Scaling: AI upscaled.")


if __name__ == '__main__':
    main()
