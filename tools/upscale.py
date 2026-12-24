#!/usr/bin/env python3
"""Enlarge pictures of the game 4 times with a small AI model, on your own computer (a trial: the game doesn't use them yet).

    python3 -m pip install numpy pillow ncnn
    python3 tools/upscale.py OUTDIR PICTURE...

PICTURE is a 320x200 picture, such as dlview's --shot makes. The model is Real-ESRGAN's realesr-general-wdn-x4v3
(Xintao Wang, BSD 3-Clause), 5 MB, fetched from its GitHub page the first time and kept in ~/.cache/dragonlore. It runs on the
processor; no graphics card is needed. What it makes comes from your copy of the game: please don't share it.

The model alone invents a little and loses thin things (a tree trunk in the village), so half of what its picture, seen
small, has different from the original is put back: see kept()."""
import collections
import hashlib
import os
import pickle
import struct
import sys
import time
import urllib.request
import zipfile

URL = 'https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/realesr-general-wdn-x4v3.pth'
SHA256 = '1641f8c4464b9f097c9fdda5589273713f67cf59f3d909e0bd688f0cee269dca'
CACHE = os.path.join(os.path.expanduser('~'), '.cache', 'dragonlore')
EDGE = 10       # pixels added around the picture, so that its edges come out as well as the rest

try:
    import ncnn
    import numpy as np
    from PIL import Image
except ImportError as e:
    sys.exit(f'This needs {e.name}: python3 -m pip install numpy pillow ncnn   (on Windows: py -m pip install ...)')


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
        with urllib.request.urlopen(URL) as f:
            data = f.read()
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


def upscale(net, picture):
    small = np.asarray(picture.convert('RGB'), 'f4')
    a = np.pad(small / 255, ((EDGE, EDGE), (EDGE, EDGE), (0, 0)), 'edge')
    run = net.create_extractor()
    a = np.ascontiguousarray(a.transpose(2, 0, 1), 'f4')
    run.input('data', ncnn.Mat(a).clone())      # (a Mat alone only points at the array)
    e = 4 * EDGE
    big = np.array(run.extract('output')[1]).transpose(1, 2, 0)[e:-e, e:-e] * 255
    return Image.fromarray((kept(small, big).clip(0, 255)).round().astype('u1'))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    out, net, began = sys.argv[1], model(), time.time()
    os.makedirs(out, exist_ok=True)
    for path in sys.argv[2:]:
        to = os.path.join(out, os.path.splitext(os.path.basename(path))[0] + '.png')
        upscale(net, Image.open(path)).save(to)
        print(to)
    print(f'{(time.time() - began) / len(sys.argv[2:]):.1f} seconds a picture')


if __name__ == '__main__':
    main()
