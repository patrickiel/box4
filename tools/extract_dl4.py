#!/usr/bin/env python3
"""Split a DL4 1.03 ROM into its DSP56300 programs (24-bit big-endian .p24 files).

usage: extract_dl4.py dl4_1-3.bin OUTDIR
Layout found by disassembling the 8051 code (see dumps/NOTES.md). Each DSP word is
stored as 4 bytes `00 hi mid lo`, and the 8051 sends the low 3 bytes over SPI to the
DSP56364's SHI port.
"""
import sys, os, hashlib

DL4_103 = '821eac30cd04b05d3a76b717f95bbb8f06892deb25b7aec285296ce27872ab07'
OVERLAY_TABLE = 0x818D   # 16 x {count:u16be, ptr:u16be}, indexed by model
FIXED = {'boot_stub': (0x5BF5, 3), 'main': (0x5C01, 0x421), 'alt': (0x81CD, 0x200)}

def words(rom, ptr, n):
    return [rom[p + 1] << 16 | rom[p + 2] << 8 | rom[p + 3] for p in range(ptr, ptr + 4 * n, 4)]

def main():
    rom = open(sys.argv[1], 'rb').read(); out = sys.argv[2]
    if hashlib.sha256(rom).hexdigest() != DL4_103:
        sys.exit('not the DL4 1.03 image this layout was derived from')
    os.makedirs(out, exist_ok=True)
    parts = dict(FIXED)
    seen = {}
    for k in range(16):
        o = OVERLAY_TABLE + 4 * k
        cnt, ptr = rom[o] << 8 | rom[o + 1], rom[o + 2] << 8 | rom[o + 3]
        if cnt == 0: continue
        if (ptr, cnt) in seen:
            print(f'model {k:2d}: same overlay as model {seen[(ptr, cnt)]}'); continue
        seen[(ptr, cnt)] = k
        parts[f'overlay_m{k:02d}'] = (ptr, cnt)
    for name, (ptr, cnt) in parts.items():
        ws = words(rom, ptr, cnt)
        with open(os.path.join(out, name + '.p24'), 'wb') as f:
            f.write(b''.join(w.to_bytes(3, 'big') for w in ws))
        print(f'{name:14s} rom 0x{ptr:04X}  {cnt:5d} words')

if __name__ == '__main__':
    main()
