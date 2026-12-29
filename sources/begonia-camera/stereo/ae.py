#!/usr/bin/env python3
# ae.py: exposure of both stereo cameras on the calibration board and the
# focus of the main camera (contrast sweep), into /var/tmp/stereo/cam.env.
# The phone has to look at the board, still, for about 25 s.
import os
import shutil
import subprocess
import sys

import cv2
import numpy as np

import stereo_common as sc

e = sc.env()
tmp = sc.DIR + '/ae'


def grab(delay=700):
    shutil.rmtree(tmp, ignore_errors=True)
    os.makedirs(tmp)
    subprocess.run(sc.grab_cmd(tmp, 1, delay=delay, skew=20000), check=True,
                   stdout=subprocess.DEVNULL)
    fm = sc.formats(tmp)
    return sc.load(tmp, 0, 0, fm), sc.load(tmp, 0, 1, fm), fm


def level(raw_full, fcc):
    raw, full = raw_full
    bl = sc.BLACK[14] if fcc.endswith('14') else sc.BLACK[8]
    g = np.concatenate([x.ravel() for x in sc.green(raw, fcc)]).astype(np.float32)
    return (np.percentile(g, 99.5) - bl) / (full - bl)


cams = [  # subdev, exposure, gain, exposure range, gain range, step
    dict(sd=e['S0'], exp=2000, gain=32, emax=7800, gmin=32, gmax=256, step=4),
    dict(sd=e['S1'], exp=600, gain=256, emax=1992, gmin=256, gmax=2048, step=4),
]
TARGET = 0.72
sc.ctl(e['L0'], focus_absolute=512)
for it in range(7):
    for c in cams:
        sc.ctl(c['sd'], exposure=c['exp'], analogue_gain=c['gain'])
    a, b, fm = grab()
    lv = [level(a, fm[0][3]), level(b, fm[1][3])]
    print(f'ae {it}: main exp {cams[0]["exp"]} gain {cams[0]["gain"]} level {lv[0]:.2f}; '
          f'depth exp {cams[1]["exp"]} gain {cams[1]["gain"]} level {lv[1]:.2f}', flush=True)
    done = True
    for c, v in zip(cams, lv):
        if 0.6 <= v <= 0.85:
            continue
        done = False
        k = TARGET / max(v, 0.02) if v < 0.98 else 0.4
        tot = c['exp'] * c['gain'] * k
        exp = min(c['emax'], max(8, tot / c['gain']))
        gain = c['gain']
        if exp >= c['emax'] and gain < c['gmax']:
            gain = min(c['gmax'], tot / c['emax'])
        elif exp < c['emax'] / 4 and gain > c['gmin']:
            gain = max(c['gmin'], tot / c['emax'] * 4)
            exp = min(c['emax'], tot / gain)
        c['exp'] = int(exp) // c['step'] * c['step']
        c['gain'] = int(gain)
    if done:
        break


def sharp(code):
    sc.ctl(e['L0'], focus_absolute=code)
    a, _, fm = grab(delay=900)
    g = sc.gray8(a[0], a[1], fm[0][3])
    h, w = g.shape
    g = g[h // 4:3 * h // 4, w // 4:3 * w // 4]
    return cv2.Laplacian(g, cv2.CV_64F).var()


res = {c: sharp(c) for c in range(150, 900, 75)}
best = max(res, key=res.get)
for c in (best - 40, best - 20, best + 20, best + 40):
    if 0 <= c <= 1023:
        res[c] = sharp(c)
best = max(res, key=res.get)
print('focus', ' '.join(f'{c}:{res[c]:.0f}' for c in sorted(res)), '-> best', best, flush=True)
sc.save_env(sc.DIR + '/cam.env', EXP0=cams[0]['exp'], GAIN0=cams[0]['gain'],
            EXP1=cams[1]['exp'], GAIN1=cams[1]['gain'], FOCUS=best)
sc.ctl(e['L0'], focus_absolute=best)
print(open(sc.DIR + '/cam.env').read())
