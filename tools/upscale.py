#!/usr/bin/env python3
"""Enlarges the game's views 4 times with a small AI model, on your own computer, for the port's
Scaling: AI upscaled.

    python3 -m pip install numpy pillow ncnn
    python3 tools/upscale.py [FOLDER...] [--out FOLDER] [--only NAME...]

FOLDER is where DRAGON1 and DRAGON2 are, or the *.KFG files taken out of them; without one, the current folder, this
file's folder and (on Windows) the CD drives are searched. The pictures go to a folder UPSCALED in the first of them (or in
--out), where the port finds them beside the game's files. --only does some locations, e.g. --only CAB1 PONT.
It can be stopped at any time (Ctrl+C) and carries on from there when started again.

The model is Real-ESRGAN's realesr-general-wdn-x4v3 (Xintao Wang, BSD 3-Clause), 5 MB, fetched from its GitHub page the
first time and kept in the folder .cache/dragonlore of your home folder. It runs on the processor; no graphics card is
needed. What it makes comes from your copy of the game: please don't share it.

The model alone invents a little and loses thin things (a tree trunk in the village), so half of what its picture, seen
small, has different from the original is put back: see kept()."""
import argparse
import collections
import concurrent.futures
import hashlib
import os
import pickle
import shutil
import struct
import sys
import time
import urllib.request
import zipfile

import archive
import cryo

URL = 'https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/realesr-general-wdn-x4v3.pth'
SHA256 = '1641f8c4464b9f097c9fdda5589273713f67cf59f3d909e0bd688f0cee269dca'
CACHE = os.path.join(os.path.expanduser('~'), '.cache', 'dragonlore')
FOLDER, QUALITY = 'UPSCALED', 88
EDGE = 10       # pixels added around the picture, so that its edges come out as well as the rest

try:
    import ncnn
    import numpy as np
    from PIL import Image
except ImportError as e:
    sys.exit(f'This needs {e.name}: python3 -m pip install numpy pillow ncnn   (on Windows: py -m pip install ...)')


def target(out, name, n):
    return os.path.join(out, name, f'{n + 1:03d}.jpg')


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
    return data.get('params', data)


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
    with open(target + '.bin', 'wb') as f:
        f.write(numbers)
    with open(target + '.param', 'w') as f:
        f.write('\n'.join(['7767517', f'{len(layers)} {len(layers) + 1}', *layers]) + '\n')


def model():
    os.makedirs(CACHE, exist_ok=True)
    source, target = os.path.join(CACHE, URL.split('/')[-1]), os.path.join(CACHE, 'general-wdn')
    if not os.path.exists(source):
        print('Fetching the model (5 MB)...', flush=True)
        try:
            with urllib.request.urlopen(URL) as f:
                data = f.read()
        except OSError as e:
            sys.exit(f"The model couldn't be fetched ({e}).\nTry again later, or save {URL}\nin {CACHE} yourself.")
        if hashlib.sha256(data).hexdigest() != SHA256:
            sys.exit('What came is not the model expected, so it was not kept.')
        with open(source, 'wb') as f:
            f.write(data)
    convert(source, target)
    net = ncnn.Net()
    net.load_param(target + '.param')
    net.load_model(target + '.bin')
    return net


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


def finish(small, big, path):
    """The picture as it is kept: written whole under another name first, so that a stop leaves no half ones."""
    a = kept(small, big).clip(0, 255).round().astype('u1')
    Image.fromarray(a).save(path + '.part', 'JPEG', quality=QUALITY)
    os.replace(path + '.part', path)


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


def locations(folders):
    """{name: how to read its file}, the archives first as in the port."""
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
                    for name in box.entries:
                        if name.endswith('.KFG'):
                            found.setdefault(name[:-4], lambda b=box, n=name: b.read(n))
    return found


def clock(seconds):
    m = int(seconds / 60 + .5)
    return f'{m // 60} h {m % 60:02d} min' if m >= 60 else f'{max(m, 1)} min'


def writable(folder):
    try:
        os.makedirs(os.path.join(folder, FOLDER), exist_ok=True)
        return True
    except OSError:
        return False


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('folders', nargs='*', metavar='FOLDER')
    p.add_argument('--out', metavar='FOLDER')
    p.add_argument('--only', nargs='+', metavar='NAME', default=[])
    o = p.parse_args()
    folders = o.folders or [os.getcwd(), os.path.dirname(os.path.abspath(__file__))]
    if not o.folders and os.name == 'nt':
        folders += [d + ':\\' for d in 'DEFGHIJKLMNOPQRSTUVWXYZ']
    found = locations(list(dict.fromkeys(folders)))
    only = {n.upper().removesuffix('.KFG') for n in o.only}
    if only - set(found):
        sys.exit('Not found: ' + ', '.join(sorted(only - set(found))))
    if not found:
        sys.exit("The game wasn't found. Put this program beside DRAGON1 and DRAGON2, or name their folder:\n"
                 '    python3 upscale.py FOLDER')
    out = o.out or next((f for f in folders + [os.getcwd()] if writable(f)), None)
    if not out or not writable(out):
        sys.exit("Can't write there: choose a folder with --out FOLDER")
    out = os.path.join(out, FOLDER)

    todo, views = [], 0
    for name in sorted(only or found):
        try:
            kfg = cryo.Kfg(found[name]())
        except (OSError, ValueError, IndexError, struct.error) as e:
            print(f'{name}: not readable, left out ({e})')
            continue
        views += len(kfg.nodes)
        missing = [n for n in range(len(kfg.nodes)) if not os.path.exists(target(out, name, n))]
        if missing:
            todo.append((name, missing))
    count = sum(len(m) for _, m in todo)
    print(f'{len(only or found)} locations, {views} views; {views - count} done before, {count} to do.')
    print('The pictures go to', os.path.abspath(out))
    if not count:
        return
    need, free = count * 200_000, shutil.disk_usage(out).free
    if free < need:
        sys.exit(f'They need up to {need / 1e9:.1f} GB, and only {free / 1e9:.1f} GB is free there.')
    net = model()
    print('You can stop with Ctrl+C at any time, and start it again later to carry on.\n', flush=True)

    began, done, skipped = time.time(), 0, 0
    workers = concurrent.futures.ThreadPoolExecutor(2)
    waiting = collections.deque()
    try:
        for name, missing in todo:
            kfg = cryo.Kfg(found[name]())
            os.makedirs(os.path.join(out, name), exist_ok=True)
            for n in missing:
                small = picture(kfg, n)
                if small is None:
                    skipped += 1
                else:
                    waiting.append(workers.submit(finish, small, enlarged(net, small), target(out, name, n)))
                    if len(waiting) > 3:
                        waiting.popleft().result()
                done += 1
                left = (time.time() - began) / done * (count - done)
                print(f'\r{name:<5} {done} of {count} ({done * 100 // count}%), about {clock(left)} left     ', end='', flush=True)
        while waiting:
            waiting.popleft().result()
    except KeyboardInterrupt:
        print('\nStopping...')
        for w in waiting:
            w.result()
        print('Start it again to carry on from here.')
        return
    finally:
        workers.shutdown()
    print(f'\nDone, in {clock(time.time() - began)}.' + (f' {skipped} views have only part of a picture and stay as they are.' if skipped else ''))
    print("In the game press F1, then Picture, and choose Scaling: AI upscaled.")


if __name__ == '__main__':
    main()
