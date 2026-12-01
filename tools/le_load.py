"""Load a DOS/4GW LE executable into a flat memory image with fixups applied."""
import struct, sys

def load_le(path):
    d = open(path, 'rb').read()
    h = d.find(b'LE\x00\x00', struct.unpack_from('<I', d, 0x3c)[0] - 2)
    g = lambda o, f='<I': struct.unpack_from(f, d, h + o)[0]
    psize, npages, lastp = g(0x28), g(0x14), g(0x2c)
    datapages = g(0x80)
    objs = []
    for k in range(g(0x44)):
        vs, base, fl, pi, pc, _ = struct.unpack_from('<6I', d, h + g(0x40) + 24 * k)
        objs.append(dict(vsize=vs, base=base, flags=fl, pidx=pi, pcount=pc))
    lo = min(o['base'] for o in objs); hi = max(o['base'] + o['vsize'] for o in objs)
    mem = bytearray(hi)
    page_base = {}
    for o in objs:
        for k in range(o['pcount']):
            pn = o['pidx'] + k  # 1-based
            off = datapages + (pn - 1) * psize
            n = lastp if pn == npages else psize
            va = o['base'] + k * psize
            mem[va:va + n] = d[off:off + n]
            page_base[pn] = va
    # fixups
    fpt = h + g(0x68); frt = h + g(0x6c)
    nfix = 0
    for pn in range(1, npages + 1):
        a = struct.unpack_from('<I', d, fpt + 4 * (pn - 1))[0]
        b = struct.unpack_from('<I', d, fpt + 4 * pn)[0]
        p = frt + a; end = frt + b
        while p < end:
            src, flg = d[p], d[p + 1]; p += 2
            stype = src & 0x0F
            if src & 0x20:
                cnt = d[p]; p += 1
            else:
                cnt = 0
                soff = struct.unpack_from('<h', d, p)[0]; p += 2
            if flg & 3 != 0:
                raise NotImplementedError('non-internal fixup')
            if flg & 0x40:
                tobj = struct.unpack_from('<H', d, p)[0]; p += 2
            else:
                tobj = d[p]; p += 1
            if stype == 2:  # 16-bit selector
                toff = 0
            elif flg & 0x10:
                toff = struct.unpack_from('<I', d, p)[0]; p += 4
            else:
                toff = struct.unpack_from('<H', d, p)[0]; p += 2
            target = objs[tobj - 1]['base'] + toff
            offs = [soff] if not (src & 0x20) else []
            if src & 0x20:
                for _ in range(cnt):
                    offs.append(struct.unpack_from('<h', d, p)[0]); p += 2
            for so in offs:
                va = page_base[pn] + so
                if stype == 7:      # 32-bit offset
                    if 0 <= va and va + 4 <= len(mem):
                        struct.pack_into('<I', mem, va, target)
                elif stype == 8:    # 32-bit self-relative
                    if 0 <= va and va + 4 <= len(mem):
                        struct.pack_into('<i', mem, va, target - (va + 4))
                nfix += 1
    eip = objs[g(0x18) - 1]['base'] + g(0x1c)
    return mem, objs, eip, nfix

if __name__ == '__main__':
    mem, objs, eip, n = load_le(sys.argv[1])
    print(objs, hex(eip), n)
    open(sys.argv[2], 'wb').write(mem)
