#!/usr/bin/env python3
"""Parse the DL4 1.03 parameter tables the 8051 walks in 0x40D1 / 0x4276.

usage: dl4_params.py dl4_1-3.bin
Six arrays of 16 pointers (one per model slot) at 0x5B35 + 0x20*k, k = 0..5.
Each pointer is a table of records:
    type:u8 (0xFF = end)  n:u8  addr[n]:u16be
    type 0 -> n x 4 bytes: constant, DSP word = bytes 1..3
    type k -> n x 28 bytes: knob curve (evaluated by 0x46AD from the knob's ADC value)
"""
import sys, hashlib

DL4_103 = '821eac30cd04b05d3a76b717f95bbb8f06892deb25b7aec285296ce27872ab07'
ARRAYS = 0x5B35

def parse(rom, p):
    recs = []
    while True:
        t = rom[p]
        if t == 0xFF: return recs, p + 1
        n = rom[p + 1]
        addrs = [rom[p + 2 + 2 * i] << 8 | rom[p + 3 + 2 * i] for i in range(n)]
        q = p + 2 + 2 * n
        size = 4 if t == 0 else 28
        items = [rom[q + size * i: q + size * (i + 1)] for i in range(n)]
        recs.append((p, t, addrs, items))
        p = q + size * n
        if len(recs) > 64: raise ValueError(f'runaway table at {p:04X}')

def main():
    rom = open(sys.argv[1], 'rb').read()
    if hashlib.sha256(rom).hexdigest() != DL4_103: sys.exit('expects DL4 1.03')
    seen = {}
    for k in range(6):
        for m in range(16):
            o = ARRAYS + 0x20 * k + 2 * m
            ptr = rom[o] << 8 | rom[o + 1]
            if not ptr: continue
            if ptr in seen:
                print(f'array{k} model{m:2d}: -> {ptr:04X} (same as {seen[ptr]})'); continue
            seen[ptr] = f'array{k} model{m}'
            recs, end = parse(rom, ptr)
            print(f'array{k} model{m:2d}: -> {ptr:04X}..{end:04X}')
            for p, t, addrs, items in recs:
                for a, it in zip(addrs, items):
                    if t == 0:
                        print(f'      const X:{a:04X}+13h = {it[1] << 16 | it[2] << 8 | it[3]:06X}   (byte0 {it[0]:02X})')
                    else:
                        print(f'      knob{t} X:{a:04X}+13h  curve {it.hex(" ")}')

if __name__ == '__main__':
    main()
