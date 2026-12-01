"""Run TALES.EXE's decompressor (0x24bfb) under Unicorn on every background and
overlay blob of the given KFG files and compare with tools/cryo.py.
usage: emu_kfg.py tales.mem FILE.KFG..."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
files = sys.argv[2:]
sys.argv = sys.argv[:2]
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'emu_decomp.py')).read().split('ok = bad = 0')[0])
from cryo import Kfg, u16, u32, unhsq, unpack_rle_lz, hsq_header_ok
from unicorn.x86_const import UC_X86_REG_ECX, UC_X86_REG_EDI

ok = bad = 0
for fn in files:
    d = open(fn, 'rb').read()
    k = Kfg(d)
    for n, node in enumerate(k.nodes):
        a = node[0]
        buf = d[a + 4:a + 4 + u32(d, a)]
        tab = u16(buf, 0); base = tab + u16(buf, tab)
        blobs = [482] + [base + u16(buf, tab + 4 + 16 * j + 0xC) for j in range(u16(buf, tab + 2))]
        for o in blobs:
            hsq = hsq_header_ok(buf, o)
            mine = unhsq(buf, o) if hsq else unpack_rle_lz(buf, o)
            uc = emu_decode(buf[o:o + 0x10000])
            length = uc.reg_read(UC_X86_REG_ECX) if hsq else uc.reg_read(UC_X86_REG_EDI) - OUT
            ref = bytes(uc.mem_read(OUT, length))
            if ref == mine:
                ok += 1
            else:
                bad += 1
                print(f'MISMATCH {os.path.basename(fn)} view {n + 1} blob at {o}: {len(mine)} vs {len(ref)}')
print(f'{ok} blobs identical, {bad} mismatched')
