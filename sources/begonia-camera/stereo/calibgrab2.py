#!/usr/bin/env python3
# calibgrab2.py OUT GOOD [MAX]: still stereo calibration pairs.  dualgrab -t -b
# takes a pair on request plus the next main frame; a pair is kept only when
# the main camera moved less than MOTION px between the two frames (the phone
# is held still), both cameras see >= 12 common corners and the pose differs
# from the last kept one.  Prints "n main depth common motion state good" per
# try (state: keep, still, same, board).
import os
import subprocess
import sys

import numpy as np

import stereo_common as sc

MOTION, NOVEL = 2.0, 40.0
out, target = sys.argv[1], int(sys.argv[2])
mx = int(sys.argv[3]) if len(sys.argv) > 3 else 400
os.makedirs(out, exist_ok=True)
e, c = sc.env(), sc.env(sc.DIR + '/cam.env')
sc.ctl(e['S0'], exposure=c['EXP0'], analogue_gain=c['GAIN0'])
sc.ctl(e['S1'], exposure=c['EXP1'], analogue_gain=c['GAIN1'])
sc.ctl(e['L0'], focus_absolute=c['FOCUS'])
cmd = sc.grab_cmd(out, mx, delay=1500, skew=5000)
cmd[1:1] = ['-t', '-b']
p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
det, fm, good, last = sc.detector(), None, 0, None


def corners(n, k, suffix=None):
    raw, full = sc.load(out, n, suffix or k, {suffix or k: fm[k]})
    cc, i = sc.detect(det, sc.gray8(raw, full, fm[k][3]))
    return {} if i is None else dict(zip(i.ravel().tolist(), cc.reshape(-1, 2)))


def shift(a, b):
    ids = sorted(set(a) & set(b))
    if len(ids) < 8:
        return None
    return float(np.median([np.hypot(*(a[i] - b[i])) for i in ids]))


p.stdin.write('g\n')
for line in p.stdout:
    if not line.startswith('pair '):
        continue
    n = int(line.split()[1])
    fm = fm or sc.formats(out)
    m0, m0b, m1 = corners(n, 0), corners(n, 0, '0b'), corners(n, 1)
    common = len(set(m0) & set(m1))
    mot = shift(m0, m0b)
    if common < 12 or mot is None:
        state = 'board'
    elif mot > MOTION:
        state = 'still'
    elif last is not None and (shift(m0, last) or 1e9) < NOVEL:
        state = 'same'
    else:
        state = 'keep'
        good += 1
        last = m0
    if state != 'keep':
        for s in ('0', '0b', '1'):
            os.unlink(f'{out}/{n:03d}-{s}.raw')
    print(n, len(m0), len(m1), common, -1 if mot is None else round(mot, 2), state, good,
          flush=True)
    if good >= target:
        break
    p.stdin.write('g\n')
p.stdin.close()
p.wait()
