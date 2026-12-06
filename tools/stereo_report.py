#!/usr/bin/env python3
"""L/R difference energy of a dl4sim render, as a share of the total (0 = mono)."""
import sys, math
sys.path.insert(0, __import__('os').path.dirname(__file__))
from echo_report import read_f32_stereo
rate, L, R = read_f32_stereo(sys.argv[1])
d = sum((a - b) ** 2 for a, b in zip(L, R)); s = sum((a + b) ** 2 for a, b in zip(L, R)) or 1
print(f'side/mid energy {d / s:.4f}')
