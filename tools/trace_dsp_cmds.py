#!/usr/bin/env python3
"""Show what the 8051 sends to the DSP at each call of the 24-bit send routine.

usage: trace_dsp_cmds.py LISTING.asm [send_addr ...]
Reads the dis8051.py listing and tracks R0-R7 symbolically within straight-line code
(the state resets at labels). Prints one line per send: R5:R6:R7, the 24-bit word,
as constants or expressions. Lines are grouped by the nearest SUB label.
"""
import re, sys

lst = sys.argv[1]
sends = {int(a, 16) for a in sys.argv[2:]} or {0x4A19, 0x4A3D}
CMDS = {0x00: 'PARAM_WR', 0x01: 'STATUS', 0x02: 'MODE1', 0x03: 'MODE2', 0x04: 'MODE3', 0x05: 'MODE4',
        0x06: 'F0_SET', 0x07: 'F0_CLR', 0x08: 'F1_SET', 0x09: 'F1_CLR', 0x0A: 'F2_SET', 0x0B: 'F2_CLR',
        0x0C: 'F3_SET', 0x0D: 'F3_CLR', 0x0E: 'X20_WR', 0x0F: 'LIST1', 0x10: 'CMD10', 0x11: 'CMD11',
        0x12: 'CMD12', 0x13: 'OVERLAY', 0x14: 'QUERY', 0x15: 'PARAM_RD', 0x16: 'LIST5'}

ins = []
for line in open(lst):
    m = re.match(r'^L([0-9A-F]{4}):\s+;\s*(SUB )?', line)
    if m: ins.append(('label', int(m.group(1), 16), bool(m.group(2)))); continue
    m = re.match(r'^  ([0-9A-F]{4})  \S+\s+(\S+)\s*(.*)$', line.rstrip())
    if m: ins.append(('ins', int(m.group(1), 16), m.group(2), m.group(3)))

def val(src, st):
    if src.startswith('#'): return int(src[1:-1], 16)
    if src == 'A': return st.get('A', '?')
    if re.fullmatch(r'R[0-7]', src): return st.get(src, '?')
    return f'[{src}]'

def fmt(v):
    return f'{v:02X}' if isinstance(v, int) else str(v)

st = {}; sub = None; seq = []
def flush():
    if seq: print(f'\n{sub}:'); [print('   ', s) for s in seq]
for it in ins:
    if it[0] == 'label':
        if it[2]: flush(); seq = []; sub = f'L{it[1]:04X}'
        st = {}; continue
    _, pc, op, args = it
    a = [x.strip() for x in args.split(',')] if args else []
    if op == 'MOV' and len(a) == 2:
        if re.fullmatch(r'R[0-7]|A', a[0]): st[a[0]] = val(a[1], st)
        else: st[a[0]] = val(a[1], st)
    elif op == 'CLR' and a == ['A']: st['A'] = 0
    elif op in ('LCALL', 'ACALL'):
        t = int(a[0][1:], 16)
        if t in sends:
            r5, r6, r7 = (st.get(r, '?') for r in ('R5', 'R6', 'R7'))
            if all(isinstance(x, int) for x in (r5, r6, r7)):
                w = r5 << 16 | r6 << 8 | r7
                note = f'  <- {CMDS[w]}' if w in CMDS else ''
                seq.append(f'{pc:04X} send {w:06X}{note}' + ('  (xfer)' if t == 0x4A3D else ''))
            else:
                seq.append(f'{pc:04X} send {fmt(r5)}:{fmt(r6)}:{fmt(r7)}' + ('  (xfer)' if t == 0x4A3D else ''))
        else:
            seq.append(f'{pc:04X}   call L{t:04X}') if 0x3000 <= t < 0x4C00 else None
        for r in ('A', 'R0', 'R1', 'R2', 'R3', 'R4', 'R5', 'R6', 'R7'): st.pop(r, None)
        if t not in sends: st['R7'] = f'ret(L{t:04X})'; st['R6'] = f'ret_hi(L{t:04X})'; st['R5'] = f'ret_b2(L{t:04X})'
    elif op in ('INC', 'DEC', 'ADD', 'ADDC', 'SUBB', 'ORL', 'ANL', 'XRL', 'RL', 'RR', 'RLC', 'RRC', 'SWAP', 'MUL', 'DIV', 'XCH', 'MOVC', 'MOVX', 'POP'):
        if a and a[0] in st: st[a[0]] = f'f({fmt(st[a[0]])})'
        if op in ('MUL', 'DIV'): st['A'] = st['B'] = 'f(AB)'
flush()
