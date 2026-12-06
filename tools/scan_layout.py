#!/usr/bin/env python3
"""Locate DSP program blocks, the overlay table, the model-change code and the parameter arrays
in a DL4-family EPROM. usage: scan_layout.py ROM.bin"""
import sys, re
d = open(sys.argv[1], 'rb').read()
u16 = lambda o: d[o] << 8 | d[o + 1]

# 1. runs of DSP words: 4-byte records 00 hh mm ll
runs = []
o = 0
while o < len(d) - 4:
    n = 0
    while o + 4 * n < len(d) - 3 and d[o + 4 * n] == 0: n += 1
    if n >= 48: runs.append((o, n)); o += 4 * n
    else: o += 1
print('DSP word runs (start, words):', [(hex(a), n) for a, n in runs])

# 2. overlay table: 16 x {u16 count, u16 ptr}, each nonzero entry pointing into a run
inrun = lambda p: any(a <= p < a + 4 * n for a, n in runs)
for t in range(0, len(d) - 64):
    ents = [(u16(t + 4 * i), u16(t + 4 * i + 2)) for i in range(16)]
    good = sum(1 for c, p in ents if c and 0 < c < 0x400 and inrun(p))
    zero = sum(1 for c, p in ents if c == 0)
    if good >= 4 and good + zero == 16 and not inrun(t) and not inrun(t + 63) and len({p for c, p in ents if c}) >= 3:
        print(f'overlay table candidate @{t:04X}:', ' '.join(f'{c:x}@{p:04X}' if c else '-' for c, p in ents))

# 3. the $0F header send of the model change (MOV R7,#0Fh; R6/R5/R4 = 0; LCALL send)
for m in re.finditer(rb'\x7f\x0f\x7e\x00\x7d\x00\x7c\x00\x12', d):
    s = m.start()
    print(f'cmd $0F send @{s:04X}; preceding 0x30 bytes: {d[s-0x16:s].hex(" ")}')
