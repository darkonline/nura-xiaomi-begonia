#!/usr/bin/env python3
# rectcheck.py DIR [stereo.yml]: how well the calibration rectifies the pairs:
# common board corners of both cameras mapped into the rectified frame (main
# camera scaled to the depth sensor size); the row difference should be ~0,
# the column difference is the disparity.
import glob
import os
import sys

import cv2
import numpy as np

import stereo_common as sc

src = sys.argv[1]
fs = cv2.FileStorage(sys.argv[2] if len(sys.argv) > 2 else sc.DIR + '/stereo.yml',
                     cv2.FILE_STORAGE_READ)
K0, D0, K1, D1, R, T = (fs.getNode(n).mat() for n in ('K0', 'D0', 'K1', 'D1', 'R', 'T'))
s0 = tuple(int(x) for x in fs.getNode('size0').mat().ravel())
s1 = tuple(int(x) for x in fs.getNode('size1').mat().ravel())
sx, sy = s1[0] / s0[0], s1[1] / s0[1]
S = np.array([[sx, 0, 0.5 * sx - 0.5], [0, sy, 0.5 * sy - 0.5], [0, 0, 1]])
K0s = S @ K0
R0, R1, P0, P1, Q, roi0, roi1 = cv2.stereoRectify(K0s, D0, K1, D1, s1, R, T, alpha=0)
print('P1 baseline term', np.round(P1[:, 3], 2), 'f', round(P0[0, 0], 1))
skew = {}
with open(src + '/pairs.txt') as f:
    for line in f:
        a = line.split()
        skew[int(a[0])] = int(a[3])
fm = sc.formats(src)
det = sc.detector()
rows = []
for p in sorted(glob.glob(src + '/*-0.raw')):
    n = int(os.path.basename(p)[:3])
    pts = []
    for k in (0, 1):
        raw, full = sc.load(src, n, k, fm)
        c, i = sc.detect(det, sc.gray8(raw, full, fm[k][3]))
        pts.append((c, i))
    if pts[0][1] is None or pts[1][1] is None:
        continue
    (c0, i0), (c1, i1) = pts
    i0, i1 = i0.ravel(), i1.ravel()
    com = np.intersect1d(i0, i1)
    if len(com) < 12:
        continue
    a = c0.reshape(-1, 2)[np.searchsorted(i0, com, sorter=np.argsort(i0))[...]] if False else None
    m0 = {int(k): v for k, v in zip(i0, c0.reshape(-1, 2))}
    m1 = {int(k): v for k, v in zip(i1, c1.reshape(-1, 2))}
    q0 = np.array([m0[int(k)] for k in com], np.float64).reshape(-1, 1, 2)
    q1 = np.array([m1[int(k)] for k in com], np.float64).reshape(-1, 1, 2)
    q0s = (q0.reshape(-1, 2) * [sx, sy] + [0.5 * sx - 0.5, 0.5 * sy - 0.5]).reshape(-1, 1, 2)
    r0 = cv2.undistortPoints(q0s, K0s, D0, R=R0, P=P0).reshape(-1, 2)
    r1 = cv2.undistortPoints(q1, K1, D1, R=R1, P=P1).reshape(-1, 2)
    dy = r0[:, 1] - r1[:, 1]
    dx = r0[:, 0] - r1[:, 0]
    rows.append((n, skew.get(n, 0), np.median(dy), np.abs(dy - np.median(dy)).max(), np.median(dx)))
rows = np.array(rows)
print(' n  skew_us  dy_med  dy_spread  disparity')
for r in rows:
    print(f'{int(r[0]):3d} {int(r[1]):7d} {r[2]:7.2f} {r[3]:9.2f} {r[4]:9.2f}')
print('median |dy|', round(float(np.median(np.abs(rows[:, 2]))), 3),
      ' corr(dy, skew)', round(float(np.corrcoef(rows[:, 1], rows[:, 2])[0, 1]), 2))
