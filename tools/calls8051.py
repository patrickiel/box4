#!/usr/bin/env python3
"""Summarize a code range: every LCALL/LJMP with the register and idata immediates set before it.
usage: calls8051.py ROM START END"""
import sys, os, re, subprocess
here = os.path.dirname(os.path.abspath(__file__))
out = subprocess.run([sys.executable, '-I', os.path.join(here, 'lin8051.py')] + sys.argv[1:4], capture_output=True, text=True).stdout
regs = {}
for l in out.splitlines():
    m = re.search(r'MOV   (R\d|[0-9A-F]+h),#([0-9A-F]+)h', l)
    if m: regs[m.group(1)] = m.group(2); continue
    m = re.search(r'(LCALL|LJMP|MOV   DPTR,#)\s*(L?[0-9A-F]+)', l)
    if m:
        print(l[:4], m.group(1)[:5], m.group(2), ' '.join(f'{k}={v}' for k, v in sorted(regs.items()))); regs = {}
    if re.search(r'\bRET\b', l): print(l[:4], 'RET'); regs = {}
