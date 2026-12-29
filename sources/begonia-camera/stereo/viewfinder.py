#!/usr/bin/env python3
# viewfinder.py OUT [AIM_S]: live preview of the main camera for the PC
# ("vf <base64 jpeg>" lines, rotated for a phone held upright), exposure of
# both cameras adjusted on the fly; after AIM_S seconds the first pair taken
# while the phone is still (main frame moves < 1.5 px) is kept in OUT and
# "keep N" printed.  Frames go through /dev/shm.
import base64
import os
import shutil
import subprocess
import sys
import time

import cv2
import numpy as np

import stereo_common as sc

out = sys.argv[1]
aim = float(sys.argv[2]) if len(sys.argv) > 2 else 15
e, c = sc.env(), sc.env(sc.DIR + '/cam.env')
sc.setup_graph(e)
sc.ctl(e['L0'], focus_absolute=c['FOCUS'])
cams = sc.cams_default(e)
cams[0].update(exp=int(c['EXP0']), gain=int(c['GAIN0']))
cams[1].update(exp=int(c['EXP1']), gain=int(c['GAIN1']))
for cm in cams:
    sc.ctl(cm['sd'], exposure=cm['exp'], analogue_gain=cm['gain'])
vf = '/dev/shm/begonia-vf'
shutil.rmtree(vf, ignore_errors=True)
os.makedirs(vf)
cmd = sc.grab_cmd(vf, 1000000, delay=600, skew=5000)
cmd[1:1] = ['-t', '-b']
p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
fm, t_start = None, time.time()


def adjust(cm, v):
    # gentle step toward a 98th percentile of 0.78, exposure first, then gain
    if 0.65 <= v <= 0.9:
        return
    k = min(4.0, max(0.25, 0.78 / max(v, 0.02))) if v < 0.98 else 0.5
    tot = cm['exp'] * cm['gain'] * k
    exp = min(cm['emax'], max(8, tot / cm['gain']))
    gain = cm['gain']
    if exp >= cm['emax'] and gain < cm['gmax']:
        gain = min(cm['gmax'], tot / cm['emax'])
    elif exp < cm['emax'] / 4 and gain > cm['gmin']:
        gain = max(cm['gmin'], tot / cm['emax'] * 4)
        exp = min(cm['emax'], tot / gain)
    cm['exp'] = max(cm['step'], int(exp) // cm['step'] * cm['step'])
    cm['gain'] = int(gain)
    sc.ctl(cm['sd'], exposure=cm['exp'], analogue_gain=cm['gain'])


settle = 0
p.stdin.write('g\n')
for line in p.stdout:
    if not line.startswith('pair '):
        continue
    n = int(line.split()[1])
    fm = fm or sc.formats(vf)
    raw0 = sc.load(vf, n, 0, fm)
    raw1 = sc.load(vf, n, 1, fm)
    lv = [sc.level(raw0, fm[0][3], 98), sc.level(raw1, fm[1][3], 98)]
    small = cv2.resize(sc.rgb(raw0[0], fm[0][3]), (580, 434), interpolation=cv2.INTER_AREA)
    small = np.clip((small.astype(np.float32) - sc.BLACK[8]) * (0.8 / max(lv[0], 0.05)), 0, 255)
    small = np.power(small / 255.0, 1 / 2.2) * 255
    jpg = cv2.imencode('.jpg', cv2.rotate(small.astype(np.uint8), cv2.ROTATE_90_CLOCKWISE),
                       [cv2.IMWRITE_JPEG_QUALITY, 80])[1]
    left = aim - (time.time() - t_start)
    print('vf', round(max(left, 0)), base64.b64encode(jpg.tobytes()).decode(), flush=True)
    changed = False
    for cm, v in zip(cams, lv):
        old = (cm['exp'], cm['gain'])
        adjust(cm, v)
        changed |= old != (cm['exp'], cm['gain'])
    settle = 3 if changed else max(settle - 1, 0)
    kept = False
    if left <= 0 and settle == 0:
        a = sc.gray8(*raw0, fm[0][3])
        b = sc.gray8(*sc.load(vf, n, '0b', {'0b': fm[0]}), fm[0][3])
        pa = cv2.goodFeaturesToTrack(a, 300, 0.01, 20)
        mot = 99.0
        if pa is not None:
            pb, st, _ = cv2.calcOpticalFlowPyrLK(a, b, pa, None)
            ok = st.ravel() == 1
            if ok.sum() > 20:
                mot = float(np.median(np.hypot(*(pb[ok] - pa[ok]).reshape(-1, 2).T)))
        if mot < 1.5:
            shutil.rmtree(out, ignore_errors=True)
            os.makedirs(out)
            for s in ('0', '0b', '1'):
                shutil.move(f'{vf}/{n:03d}-{s}.raw', f'{out}/000-{s}.raw')
            shutil.copy(f'{vf}/format.txt', out)
            with open(f'{vf}/pairs.txt') as f:
                last = [ln for ln in f if ln.startswith(f'{n:03d} ')][-1]
            with open(f'{out}/pairs.txt', 'w') as f:
                f.write('000' + last[3:])
            sc.save_env(out + '/exposure.env', EXP0=cams[0]['exp'], GAIN0=cams[0]['gain'],
                        EXP1=cams[1]['exp'], GAIN1=cams[1]['gain'], FOCUS=c['FOCUS'])
            print('keep', n, round(mot, 2), flush=True)
            kept = True
        else:
            print('still', n, round(mot, 2), flush=True)
    if kept:
        break
    for s in ('0', '0b', '1'):
        try:
            os.unlink(f'{vf}/{n:03d}-{s}.raw')
        except FileNotFoundError:
            pass
    p.stdin.write('g\n')
p.stdin.close()
p.wait()
shutil.rmtree(vf, ignore_errors=True)
