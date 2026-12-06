#!/usr/bin/env python3
"""List table accesses of the Keil idiom  [ADD A,ACC]* ADD A,#lo  MOV DPL,A  CLR A  ADDC A,#hi  MOV DPH,A
with the element size (2^number of doublings) and an index register hint. usage: table_refs.py ROM.bin"""
import sys, re, collections
d = open(sys.argv[1], 'rb').read()
refs = collections.defaultdict(list)
for m in re.finditer(rb'\x24(.)\xf5\x82\xe4\x34(.)\xf5\x83', d, re.S):
    s = m.start(); lo, hi = m.group(1)[0], m.group(2)[0]
    k = 0
    while d[s - 2 - 2 * k:s - 2 * k] == b'\x25\xe0': k += 1
    refs[hi << 8 | lo].append((s, 1 << k, d[s - 2 * k - 2:s - 2 * k].hex()))
for t in sorted(refs):
    print(f'{t:04X}', ' '.join(f'@{s:04X}x{sz}' for s, sz, _ in refs[t]))
