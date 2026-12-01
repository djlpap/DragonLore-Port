"""Run TALES.EXE's own frame decompressor (0x24bfb) under Unicorn and compare
with tools/cryo.py on every frame of the given HNM files."""
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import *
from cryo import Hnm, hsq_header_ok, unhsq, unpack_rle_lz

MEM = open(sys.argv[1], 'rb').read()          # flat image from le_load.py
SZ = 0x400000
IN, OUT, STK = 0x300000, 0x340000, 0x3f0000

def emu_decode(frame_payload):
    uc = Uc(UC_ARCH_X86, UC_MODE_32)
    uc.mem_map(0, SZ)
    uc.mem_write(0, bytes(MEM[:min(len(MEM), 0x300000)]))
    uc.mem_write(IN, bytes(frame_payload) + b'\0' * 64)
    uc.mem_write(OUT, b'\0' * 0x20000)
    flags = frame_payload[4]
    def hook(uc, addr, size, _):
        if addr == 0x24CF0:  # selector alias writes -> patch immediates directly
            al = uc.reg_read(UC_X86_REG_EAX) & 0xFF
            uc.mem_write(0x24F17, bytes([al])); uc.mem_write(0x24F45, bytes([al]))
            uc.reg_write(UC_X86_REG_EIP, 0x24D16)
    uc.hook_add(UC_HOOK_CODE, hook, begin=0x24CF0, end=0x24CF0)
    RET = 0x3ff000
    uc.mem_write(RET, b'\xf4')  # hlt
    uc.reg_write(UC_X86_REG_ESP, STK)
    uc.mem_write(STK, RET.to_bytes(4, 'little'))
    uc.reg_write(UC_X86_REG_ESI, IN + 4)
    uc.reg_write(UC_X86_REG_EDI, OUT)
    uc.emu_start(0x24BFB, RET, count=50_000_000)
    return uc

ok = bad = 0
for fn in sys.argv[2:]:
    h = Hnm(open(fn, 'rb').read())
    for i in range(len(h)):
        f = h.raw_frame(i)
        w = (f[2] | f[3] << 8) & 0x1FF; hh = f[4]
        if not w or not hh:
            continue
        payload = f[6:]
        mine = unhsq(payload) if hsq_header_ok(payload) else unpack_rle_lz(payload)
        uc = emu_decode(payload)
        ref = bytes(uc.mem_read(OUT, len(mine)))
        if ref == mine:
            ok += 1
        else:
            bad += 1
            d = next(k for k in range(len(mine)) if ref[k] != mine[k])
            print(f'MISMATCH {os.path.basename(fn)} frame {i} at byte {d}/{len(mine)}')
print(f'{ok} frames identical, {bad} mismatched')
