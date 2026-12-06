#!/usr/bin/env python3
"""Recursive-descent 8051 disassembler for 64 KB ROM images.

usage: dis8051.py ROM [--entry ADDR ...] > out.asm
Follows control flow from the reset and interrupt vectors (plus any --entry), and
prints a listing with labels, cross-references and SFR names.
"""
import sys, argparse, collections

SFR = {0x80:'P0',0x81:'SP',0x82:'DPL',0x83:'DPH',0x87:'PCON',0x88:'TCON',0x89:'TMOD',
       0x8A:'TL0',0x8B:'TL1',0x8C:'TH0',0x8D:'TH1',0x90:'P1',0x98:'SCON',0x99:'SBUF',
       0xA0:'P2',0xA8:'IE',0xB0:'P3',0xB8:'IP',0xC8:'T2CON',0xCA:'RCAP2L',0xCB:'RCAP2H',
       0xCC:'TL2',0xCD:'TH2',0xD0:'PSW',0xE0:'ACC',0xF0:'B'}
BITSFR = {0x88:'TCON',0x90:'P1',0x98:'SCON',0xA0:'P2',0xA8:'IE',0xB0:'P3',0xB8:'IP',
          0xC8:'T2CON',0xD0:'PSW',0xE0:'ACC',0xF0:'B',0x80:'P0'}
NAMEDBITS = {0x88:'IT0',0x89:'IE0',0x8A:'IT1',0x8B:'IE1',0x8C:'TR0',0x8D:'TF0',0x8E:'TR1',0x8F:'TF1',
             0x98:'RI',0x99:'TI',0xAF:'EA',0xD7:'CY',0xCA:'TR2',0xCF:'TF2'}

def direct(a):
    return SFR.get(a, f'{a:02X}h') if a >= 0x80 else f'{a:02X}h'

def bit(b):
    if b in NAMEDBITS: return NAMEDBITS[b]
    if b < 0x80: return f'{0x20 + (b >> 3):02X}h.{b & 7}'
    base = b & 0xF8
    return f'{BITSFR.get(base, f"{base:02X}h")}.{b & 7}'

def decode(rom, pc):
    """return (length, text, targets, flow) flow in {'seq','jump','call','ret','cond'}"""
    op = rom[pc]
    b1 = rom[(pc + 1) & 0xFFFF]; b2 = rom[(pc + 2) & 0xFFFF]
    rel = lambda off, n: (pc + n + (off - 256 if off > 127 else off)) & 0xFFFF
    R = op & 7
    lo = op & 0x0F; hi = op & 0xF0
    # AJMP / ACALL
    if lo == 1:
        t = ((pc + 2) & 0xF800) | ((op & 0xE0) << 3) | b1
        if op & 0x10: return 2, f'ACALL L{t:04X}', [t], 'call'
        return 2, f'AJMP  L{t:04X}', [t], 'jump'
    # register-operand groups (x8..xF) and @Ri (x6,x7)
    ri = f'@R{op & 1}' if lo in (6, 7) else f'R{R}' if lo >= 8 else None
    if ri:
        n1 = 1
        tbl = {0x00:('INC',ri),0x10:('DEC',ri),0x20:('ADD',f'A,{ri}'),0x30:('ADDC',f'A,{ri}'),
               0x40:('ORL',f'A,{ri}'),0x50:('ANL',f'A,{ri}'),0x60:('XRL',f'A,{ri}'),
               0x90:('SUBB',f'A,{ri}'),0xC0:None,0xD0:None,0xE0:('MOV',f'A,{ri}'),0xF0:('MOV',f'{ri},A')}
        if hi in tbl and tbl[hi]: m, o = tbl[hi]; return 1, f'{m:5s} {o}', [], 'seq'
        if hi == 0x70: return 2, f'MOV   {ri},#{b1:02X}h', [], 'seq'
        if hi == 0x80: return 2, f'MOV   {direct(b1)},{ri}', [], 'seq'
        if hi == 0xA0: return 2, f'MOV   {ri},{direct(b1)}', [], 'seq'
        if hi == 0xB0:
            t = rel(b2, 3); return 3, f'CJNE  {ri},#{b1:02X}h,L{t:04X}', [t], 'cond'
        if hi == 0xC0: return 1, f'XCH   A,{ri}', [], 'seq'
        if hi == 0xD0:
            if lo in (6, 7): return 1, f'XCHD  A,{ri}', [], 'seq'
            t = rel(b1, 2); return 2, f'DJNZ  {ri},L{t:04X}', [t], 'cond'
    T = {
     0x00:(1,'NOP'),0x02:(3,'LJMP'),0x03:(1,'RR    A'),0x04:(1,'INC   A'),0x05:(2,'INC   d'),
     0x10:(3,'JBC'),0x12:(3,'LCALL'),0x13:(1,'RRC   A'),0x14:(1,'DEC   A'),0x15:(2,'DEC   d'),
     0x20:(3,'JB'),0x22:(1,'RET'),0x23:(1,'RL    A'),0x24:(2,'ADD   A,#'),0x25:(2,'ADD   A,d'),
     0x30:(3,'JNB'),0x32:(1,'RETI'),0x33:(1,'RLC   A'),0x34:(2,'ADDC  A,#'),0x35:(2,'ADDC  A,d'),
     0x40:(2,'JC'),0x42:(2,'ORL   d,A'),0x43:(3,'ORL   d,#'),0x44:(2,'ORL   A,#'),0x45:(2,'ORL   A,d'),
     0x50:(2,'JNC'),0x52:(2,'ANL   d,A'),0x53:(3,'ANL   d,#'),0x54:(2,'ANL   A,#'),0x55:(2,'ANL   A,d'),
     0x60:(2,'JZ'),0x62:(2,'XRL   d,A'),0x63:(3,'XRL   d,#'),0x64:(2,'XRL   A,#'),0x65:(2,'XRL   A,d'),
     0x70:(2,'JNZ'),0x72:(2,'ORL   C,b'),0x73:(1,'JMP   @A+DPTR'),0x74:(2,'MOV   A,#'),0x75:(3,'MOV   d,#'),
     0x80:(2,'SJMP'),0x82:(2,'ANL   C,b'),0x83:(1,'MOVC  A,@A+PC'),0x84:(1,'DIV   AB'),0x85:(3,'MOV   dd'),
     0x90:(3,'MOV   DPTR,#'),0x92:(2,'MOV   b,C'),0x93:(1,'MOVC  A,@A+DPTR'),0x94:(2,'SUBB  A,#'),0x95:(2,'SUBB  A,d'),
     0xA0:(2,'ORL   C,/b'),0xA2:(2,'MOV   C,b'),0xA3:(1,'INC   DPTR'),0xA4:(1,'MUL   AB'),0xA5:(1,'DB    A5h'),
     0xB0:(2,'ANL   C,/b'),0xB2:(2,'CPL   b'),0xB3:(1,'CPL   C'),0xB4:(3,'CJNE  A,#'),0xB5:(3,'CJNE  A,d'),
     0xC0:(2,'PUSH'),0xC2:(2,'CLR   b'),0xC3:(1,'CLR   C'),0xC4:(1,'SWAP  A'),0xC5:(2,'XCH   A,d'),
     0xD0:(2,'POP'),0xD2:(2,'SETB  b'),0xD3:(1,'SETB  C'),0xD4:(1,'DA    A'),0xD5:(3,'DJNZ  d'),
     0xE0:(1,'MOVX  A,@DPTR'),0xE2:(1,'MOVX  A,@R0'),0xE3:(1,'MOVX  A,@R1'),0xE4:(1,'CLR   A'),0xE5:(2,'MOV   A,d'),
     0xF0:(1,'MOVX  @DPTR,A'),0xF2:(1,'MOVX  @R0,A'),0xF3:(1,'MOVX  @R1,A'),0xF4:(1,'CPL   A'),0xF5:(2,'MOV   d,A'),
    }
    n, m = T[op]
    w16 = b1 << 8 | b2
    if op == 0x02: return 3, f'LJMP  L{w16:04X}', [w16], 'jump'
    if op == 0x12: return 3, f'LCALL L{w16:04X}', [w16], 'call'
    if op in (0x22, 0x32): return 1, m, [], 'ret'
    if op == 0x73: return 1, m, [], 'ret'   # computed jump: stop
    if op == 0x80: t = rel(b1, 2); return 2, f'SJMP  L{t:04X}', [t], 'jump'
    if op in (0x40, 0x50, 0x60, 0x70): t = rel(b1, 2); return 2, f'{m:5s} L{t:04X}', [t], 'cond'
    if op in (0x10, 0x20, 0x30): t = rel(b2, 3); return 3, f'{m:5s} {bit(b1)},L{t:04X}', [t], 'cond'
    if op == 0xB4: t = rel(b2, 3); return 3, f'CJNE  A,#{b1:02X}h,L{t:04X}', [t], 'cond'
    if op == 0xB5: t = rel(b2, 3); return 3, f'CJNE  A,{direct(b1)},L{t:04X}', [t], 'cond'
    if op == 0xD5: t = rel(b2, 3); return 3, f'DJNZ  {direct(b1)},L{t:04X}', [t], 'cond'
    if op == 0x90: return 3, f'MOV   DPTR,#{w16:04X}h', [], 'seq'
    if op == 0x85: return 3, f'MOV   {direct(b2)},{direct(b1)}', [], 'seq'
    if op in (0x43, 0x53, 0x63, 0x75): return 3, m.replace('d,#', f'{direct(b1)},#{b2:02X}h'), [], 'seq'
    if op in (0xC0, 0xD0): return 2, f'{m:5s} {direct(b1)}', [], 'seq'
    if 'b' in m.split()[-1] if len(m.split()) > 1 else False:
        return 2, m.replace('/b', '/' + bit(b1)).replace(',b', ',' + bit(b1)).replace(' b', ' ' + bit(b1)), [], 'seq'
    if m.endswith('#'): return 2, f'{m}{b1:02X}h', [], 'seq'
    if m.endswith('d,A'): return 2, m.replace('d,A', f'{direct(b1)},A'), [], 'seq'
    if m.endswith('d'): return 2, m[:-1] + direct(b1), [], 'seq'
    return n, m, [], 'seq'

def analyse(rom, entries):
    code = {}; xref = collections.defaultdict(set); work = list(entries); calls = set(entries)
    while work:
        pc = work.pop()
        while pc not in code and pc < len(rom):
            n, txt, tg, fl = decode(rom, pc)
            code[pc] = (n, txt)
            for t in tg:
                xref[t].add(pc)
                if fl == 'call': calls.add(t)
                work.append(t)
            if fl in ('jump', 'ret'): break
            pc += n
    return code, xref, calls

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('rom'); ap.add_argument('--entry', action='append', default=[])
    a = ap.parse_args()
    rom = open(a.rom, 'rb').read()
    entries = [0x0000, 0x0003, 0x000B, 0x0013, 0x001B, 0x0023, 0x002B] + [int(e, 16) for e in a.entry]
    entries = [e for e in entries if e == 0 or rom[e] in (0x02, 0x01, 0x21, 0x41, 0x61, 0x81, 0xA1, 0xC1, 0xE1) or e > 0x2B]
    code, xref, calls = analyse(rom, entries)
    prev_end = None
    for pc in sorted(code):
        n, txt = code[pc]
        if prev_end is not None and pc != prev_end: print()
        if pc in xref or pc in entries:
            kind = 'SUB ' if pc in calls else ''
            refs = ' '.join(f'{r:04X}' for r in sorted(xref[pc])[:8])
            print(f'\nL{pc:04X}:    ; {kind}xref {refs}')
        print(f'  {pc:04X}  {rom[pc:pc+n].hex():8s}  {txt}')
        prev_end = pc + n
    sys.stderr.write(f'{len(code)} instructions, {sum(n for n,_ in code.values())} code bytes, {len(calls)} subs\n')

if __name__ == '__main__':
    main()
