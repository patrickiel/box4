#!/usr/bin/env python3
"""Find the DSP bootstrap loader (DL4 0x4930) and every immediate-argument call to it.
usage: find_boot.py ROM.bin"""
import sys, re
d = open(sys.argv[1], 'rb').read()
for m in re.finditer(rb'\x8e.\x8f.\x8c.\x8d.\xe5.\x45.\x60.\xc2.\xc2.', d, re.S):
    L = m.start()
    print(f'loader @{L:04X}')
    tgt = bytes([0x12, L >> 8, L & 255])
    for c in re.finditer(re.escape(tgt), d):
        s = c.start()
        # walk back over MOV R4..R7,#imm (7c..7f) and MOV R6,A-style shortcuts
        regs = {}; p = s
        while p >= 2 and d[p - 2] in (0x7c, 0x7d, 0x7e, 0x7f):
            regs.setdefault(d[p - 2] - 0x78, d[p - 1]); p -= 2
        if d[p - 1] == 0xfe and 6 not in regs: regs[6] = 0   # MOV R6,A with A = 0   # MOV R6,A after MOV R7,#x (CLR A trick ignored)
        cnt = (regs.get(6, 0) << 8) | regs.get(7, 0); ptr = (regs.get(4, 0) << 8) | regs.get(5, 0)
        print(f'  call @{s:04X}: count {cnt:#x} ptr {ptr:#06x}   raw {d[s-10:s+3].hex(" ")}')
