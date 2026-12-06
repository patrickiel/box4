#!/usr/bin/env python3
"""Linear 8051 disassembly of a range. usage: lin8051.py ROM START END"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dis8051 import decode
rom = open(sys.argv[1], 'rb').read()
pc, end = int(sys.argv[2], 16), int(sys.argv[3], 16)
while pc < end:
    r = decode(rom, pc)
    ln = r[0] if isinstance(r, tuple) else r['len']
    text = r[1] if isinstance(r, tuple) else r['text']
    print(f'{pc:04X}  {rom[pc:pc+ln].hex():8s}  {text}')
    pc += ln
