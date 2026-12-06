#!/usr/bin/env python3
"""Summarise a dl4sim render: level over time and echo timing.

usage: echo_report.py OUT.wav [window_ms]
Prints RMS per window (L and R). With an impulse or burst input, the
first strong onset after the dry signal gives the delay time.
"""
import sys, struct, math

def read_f32_stereo(path):
    d = open(path, 'rb').read()
    assert d[:4] == b'RIFF' and d[8:12] == b'WAVE'
    p = 12; rate = None; data = None
    while p < len(d):
        cid, ln = d[p:p+4], struct.unpack('<I', d[p+4:p+8])[0]
        if cid == b'fmt ': rate = struct.unpack('<I', d[p+12:p+16])[0]
        if cid == b'data': data = d[p+8:p+8+ln]
        p += 8 + ln + (ln & 1)
    n = len(data) // 8
    v = struct.unpack(f'<{2*n}f', data)
    return rate, v[0::2], v[1::2]

def main():
    rate, L, R = read_f32_stereo(sys.argv[1])
    win = int(rate * (float(sys.argv[2]) if len(sys.argv) > 2 else 50) / 1000)
    rows = []
    for s in range(0, len(L) - win + 1, win):
        rl = math.sqrt(sum(x * x for x in L[s:s+win]) / win)
        rr = math.sqrt(sum(x * x for x in R[s:s+win]) / win)
        rows.append((s / rate, rl, rr))
    peak = max(max(r[1], r[2]) for r in rows) or 1
    for t, rl, rr in rows:
        bar = '#' * int(40 * max(rl, rr) / peak)
        print(f'{t:7.3f}s  L {rl:.4f}  R {rr:.4f}  {bar}')
    # onsets: windows that rise well above the previous one
    on = [rows[i][0] for i in range(1, len(rows)) if max(rows[i][1:]) > 0.002 and max(rows[i][1:]) > 2.5 * max(rows[i-1][1:]) + 1e-6]
    print('onsets (s):', ' '.join(f'{t:.3f}' for t in on))

if __name__ == '__main__':
    main()
