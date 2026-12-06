#!/usr/bin/env python3
"""Find the DL4's firmware structures in a sibling ROM (MM4/FM4) by matching DL4 code with its
address immediates masked out. usage: find_layout.py DL4.bin OTHER.bin"""
import sys, re

dl4 = open(sys.argv[1], 'rb').read()
oth = open(sys.argv[2], 'rb').read()

# (name, DL4 offset of a code snippet, length, byte offsets inside it that are wildcards)
SNIPPETS = [
    # 0x32A3: model → param array 0 (ADD A,#lo / ADDC A,#hi)
    ('paramArrays', 0x32A3, 0x10, {4, 10}),
    # 0x326A: overlay table, count part (ADD #8Dh / ADDC #81h)
    ('overlayTable', 0x326A, 0x10, {9, 0xd}),
    # 0x322F: model → algorithm byte table (MOV DPTR,#4B14)
    ('algoTable', 0x322F, 0x6, {2, 3}),
    # 0x8BD8: switch table (ADD A,#0Eh / ADDC A,#8Ch) and the read routine
    ('switchTable', 0x8BD8, 0x16, {4, 5, 0xe, 0x13}),
]

def find(name, off, ln, wild):
    pat = b''.join(b'.' if i in wild else re.escape(dl4[off + i:off + i + 1]) for i in range(ln))
    return [m.start() for m in re.finditer(pat, oth, re.S)]

for name, off, ln, wild in SNIPPETS:
    hits = find(name, off, ln, wild)
    print(f'{name:14s} DL4 code @{off:04X} -> {[hex(h) for h in hits]}')
    for h in hits:
        print('   ', oth[h:h + ln].hex(' '))
