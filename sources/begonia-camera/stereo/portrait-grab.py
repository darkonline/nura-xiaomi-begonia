#!/usr/bin/env python3
# portrait-grab.py OUT: exposure for the scene, then the first pair taken
# while the phone is still (main frame moves < 1.5 px), main camera focus as
# in the calibration (cam.env).  Prints "keep N" when it has the pair.
import os
import shutil
import subprocess
import sys

import stereo_common as sc

out = sys.argv[1]
os.makedirs(out, exist_ok=True)
e, c = sc.env(), sc.env(sc.DIR + '/cam.env')
sc.ctl(e['L0'], focus_absolute=c['FOCUS'])
tmp = sc.DIR + '/ae'


def measure():
    shutil.rmtree(tmp, ignore_errors=True)
    os.makedirs(tmp)
    subprocess.run(sc.grab_cmd(tmp, 1, delay=700, skew=20000), check=True,
                   stdout=subprocess.DEVNULL)
    fm = sc.formats(tmp)
    return [sc.level(sc.load(tmp, 0, k, fm), fm[k][3], 98) for k in (0, 1)]


cams = sc.auto_exposure(sc.cams_default(e), measure, 0.62, 0.9, 0.78,
                        log=lambda s: print(s, flush=True))
cmd = sc.grab_cmd(out, 80, delay=1200, skew=5000)
cmd[1:1] = ['-t', '-b']
p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
det = None
import cv2  # noqa: E402
import numpy as np  # noqa: E402
fm = None
p.stdin.write('g\n')
for line in p.stdout:
    if not line.startswith('pair '):
        continue
    n = int(line.split()[1])
    fm = fm or sc.formats(out)
    a = sc.gray8(*sc.load(out, n, 0, fm), fm[0][3])
    b = sc.gray8(*sc.load(out, n, '0b', {'0b': fm[0]}), fm[0][3])
    pa = cv2.goodFeaturesToTrack(a, 300, 0.01, 20)
    mot = 99.0
    if pa is not None:
        pb, st, _ = cv2.calcOpticalFlowPyrLK(a, b, pa, None)
        ok = st.ravel() == 1
        if ok.sum() > 20:
            mot = float(np.median(np.hypot(*(pb[ok] - pa[ok]).reshape(-1, 2).T)))
    if mot < 1.5:
        print('keep', n, round(mot, 2), flush=True)
        break
    print('still', n, round(mot, 2), flush=True)
    for s in ('0', '0b', '1'):
        os.unlink(f'{out}/{n:03d}-{s}.raw')
    p.stdin.write('g\n')
p.stdin.close()
p.wait()
