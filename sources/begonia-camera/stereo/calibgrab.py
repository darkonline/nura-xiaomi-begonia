#!/usr/bin/env python3
# calibgrab.py OUT GOOD [MAX]: stereo calibration pairs with live board
# corner counts.  Prints "n main depth common good" per saved pair and stops
# after GOOD pairs in which both cameras see at least 12 common corners.
import os
import subprocess
import sys

import stereo_common as sc

out, target = sys.argv[1], int(sys.argv[2])
mx = int(sys.argv[3]) if len(sys.argv) > 3 else 150
os.makedirs(out, exist_ok=True)
e, c = sc.env(), sc.env(sc.DIR + '/cam.env')
sc.ctl(e['S0'], exposure=c['EXP0'], analogue_gain=c['GAIN0'])
sc.ctl(e['S1'], exposure=c['EXP1'], analogue_gain=c['GAIN1'])
sc.ctl(e['L0'], focus_absolute=c['FOCUS'])
p = subprocess.Popen(sc.grab_cmd(out, mx, interval=1100, delay=1500), stdout=subprocess.PIPE,
                     text=True)
det, fm, good = sc.detector(), None, 0
for line in p.stdout:
    if not line.startswith('pair '):
        continue
    n = int(line.split()[1])
    fm = fm or sc.formats(out)
    ids = []
    for k in (0, 1):
        raw, full = sc.load(out, n, k, fm)
        _, i = sc.detect(det, sc.gray8(raw, full, fm[k][3]))
        ids.append(set() if i is None else set(i.ravel().tolist()))
    common = len(ids[0] & ids[1])
    good += common >= 12
    print(n, len(ids[0]), len(ids[1]), common, good, flush=True)
    if good >= target:
        p.terminate()
        break
p.wait()
