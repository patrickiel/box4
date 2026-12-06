#!/usr/bin/env python3
"""Echo taps of an impulse render (0.5 click at T0): peaks of a 5 ms RMS envelope, dB re. the click.
usage: taps.py OUT.wav T0_seconds"""
import sys, math, os
sys.path.insert(0, os.path.dirname(__file__))
from echo_report import read_f32_stereo
rate, L, R = read_f32_stereo(sys.argv[1])
ch = sys.argv[3] if len(sys.argv) > 3 else 'LR'
if ch == 'L': R = [0.0] * len(L)
if ch == 'R': L = [0.0] * len(R)
t0 = int(float(sys.argv[2]) * rate)
w = rate // 200
e = []
for s in range(t0 + 2 * w, len(L) - w, w // 2):
    e.append((s - t0, math.sqrt(sum(L[k] ** 2 + R[k] ** 2 for k in range(s, s + w)) / (w if ch != 'LR' else 2 * w))))
ref = 0.5 / math.sqrt(w)	# a single click spread over the window
peaks = [(n, v) for i, (n, v) in enumerate(e[1:-1], 1) if v >= e[i-1][1] and v > e[i+1][1] and v > ref * 0.003]
# keep the strongest within 30 ms
out = []
for n, v in sorted(peaks, key=lambda p: -p[1]):
    if all(abs(n - m) > rate * 0.03 for m, _ in out): out.append((n, v))
out.sort()
print(' '.join(f'{n/rate*1000:.0f}ms{20*math.log10(v/ref):+.0f}dB' for n, v in out[:8]))
