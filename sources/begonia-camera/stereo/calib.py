#!/usr/bin/env python3
# calib.py DIR [OUT.yml]: stereo calibration of the main camera (camera 0,
# S5KGW1 2320x1736) and the depth sensor (camera 1, GC5035 1296x972) from the
# ChArUco pairs of calibgrab.py.  Intrinsics of each camera from every view
# it sees, views with a reprojection error over 3x the median dropped, then
# R, T of camera 1 relative to camera 0 (X1 = R X0 + T, mm) from the common
# corners with the intrinsics fixed.
import glob
import os
import sys

import cv2
import numpy as np

import stereo_common as sc

src = sys.argv[1]
out = sys.argv[2] if len(sys.argv) > 2 else sc.DIR + '/stereo.yml'
fm = sc.formats(src)
b = sc.board()
det = sc.detector(b)
size = [(fm[k][0], fm[k][1]) for k in (0, 1)]
views = sorted(int(os.path.basename(p)[:3]) for p in glob.glob(src + '/*-0.raw'))
# STEREO_MAXSKEW=us: only pairs whose frames started at most that far apart
skew, times = {}, {}
with open(src + '/pairs.txt') as f:
    for line in f:
        a = line.split()
        skew[int(a[0])] = int(a[3])
        if len(a) >= 7:       # dualgrab -b: start of the next main frame
            times[int(a[0])] = (int(a[1]), int(a[2]), int(a[6]))
maxskew = int(os.environ.get('STEREO_MAXSKEW', '1000000'))
det_pts = {}
for n in views:
    for k in (0, 1):
        raw, full = sc.load(src, n, k, fm)
        c, i = sc.detect(det, sc.gray8(raw, full, fm[k][3]))
        if i is not None and len(i) >= 12:
            det_pts[n, k] = (c.reshape(-1, 2), i.ravel())
print('views:', len(views), 'main:', sum(1 for n, k in det_pts if k == 0),
      'depth:', sum(1 for n, k in det_pts if k == 1))
# main corners moved to the time of the depth frame (linear between the main
# frame and the next one), for the stereo step only
interp = {}
for n, (t0, t1, t0b) in times.items():
    if (n, 0) not in det_pts or not os.path.exists(f'{src}/{n:03d}-0b.raw'):
        continue
    raw, full = sc.load(src, n, '0b', {'0b': fm[0]})
    cb, ib = sc.detect(det, sc.gray8(raw, full, fm[0][3]))
    if ib is None:
        continue
    mb = dict(zip(ib.ravel().tolist(), cb.reshape(-1, 2)))
    c0, i0 = det_pts[n, 0]
    a = (t1 - t0) / (t0b - t0)
    ci = np.array([c + (mb[i] - c) * a if i in mb else c for c, i in zip(c0, i0.tolist())],
                  np.float32)
    interp[n] = ci
print('main corners interpolated to the depth frame time:', len(interp))


def obj_img(c, i):
    o, im = b.matchImagePoints(c.reshape(-1, 1, 2), i.reshape(-1, 1))
    return o.reshape(-1, 3).astype(np.float32), im.reshape(-1, 2).astype(np.float32)


def calib_one(k, flags=0):
    ns = [n for n in views if (n, k) in det_pts]
    for it in range(3):
        O, I = zip(*(obj_img(*det_pts[n, k]) for n in ns))
        rms, K, d, rv, tv = cv2.calibrateCamera(list(O), list(I), size[k], None, None,
                                                flags=flags)
        err = []
        for o, im, r, t in zip(O, I, rv, tv):
            p, _ = cv2.projectPoints(o, r, t, K, d)
            err.append(np.sqrt(np.mean(np.sum((p.reshape(-1, 2) - im) ** 2, 1))))
        err = np.array(err)
        keep = err <= 3 * np.median(err)
        if keep.all():
            break
        print(f'  cam{k}: dropping views', [n for n, ok in zip(ns, keep) if not ok],
              'errors', np.round(err[~keep], 2))
        ns = [n for n, ok in zip(ns, keep) if ok]
    return rms, K, d, ns, err


res = []
for k in (0, 1):
    rms, K, d, ns, err = calib_one(k)
    hfov = 2 * np.degrees(np.arctan(size[k][0] / 2 / K[0, 0]))
    vfov = 2 * np.degrees(np.arctan(size[k][1] / 2 / K[1, 1]))
    print(f'cam{k} {size[k]}: rms {rms:.3f} px, {len(ns)} views, f {K[0,0]:.1f} {K[1,1]:.1f}, '
          f'c {K[0,2]:.1f} {K[1,2]:.1f}, fov {hfov:.1f}x{vfov:.1f} deg, dist {np.round(d.ravel(), 4)}')
    res.append((K, d, set(ns)))

O, I0, I1, used = [], [], [], []
for n in views:
    if (n, 0) not in det_pts or (n, 1) not in det_pts:
        continue
    if n not in res[0][2] or n not in res[1][2] or abs(skew.get(n, 0)) > maxskew:
        continue
    (c0, i0), (c1, i1) = det_pts[n, 0], det_pts[n, 1]
    if n in interp and os.environ.get('STEREO_INTERP', '1') == '1':
        c0 = interp[n]
    common = np.intersect1d(i0, i1)
    if len(common) < 12:
        continue
    o0, m0 = obj_img(c0[np.isin(i0, common)], i0[np.isin(i0, common)])
    o1, m1 = obj_img(c1[np.isin(i1, common)], i1[np.isin(i1, common)])
    # same corner order in both (matchImagePoints keeps the id order given)
    o0i = np.argsort(i0[np.isin(i0, common)])
    o1i = np.argsort(i1[np.isin(i1, common)])
    O.append(o0[o0i]); I0.append(m0[o0i]); I1.append(m1[o1i]); used.append(n)
    assert np.allclose(o0[o0i], o1[o1i])
crit = (cv2.TERM_CRITERIA_COUNT + cv2.TERM_CRITERIA_EPS, 200, 1e-7)
(K0, d0, _), (K1, d1, _) = res
for it in range(3):
    r = cv2.stereoCalibrateExtended(
        O, I0, I1, K0, d0, K1, d1, size[0], None, None, flags=cv2.CALIB_FIX_INTRINSIC,
        criteria=crit)
    rms, K0, d0, K1, d1, R, T = r[:7]
    perr = r[-1]
    pe = perr.max(1)
    keep = pe <= 3 * np.median(pe)
    if keep.all():
        break
    print('  stereo: dropping views', [n for n, ok in zip(used, keep) if not ok],
          np.round(pe[~keep], 2))
    O = [x for x, ok in zip(O, keep) if ok]
    I0 = [x for x, ok in zip(I0, keep) if ok]
    I1 = [x for x, ok in zip(I1, keep) if ok]
    used = [x for x, ok in zip(used, keep) if ok]
rv = cv2.Rodrigues(R)[0].ravel()
print(f'stereo: rms {rms:.3f} px, {len(used)} pairs, T {np.round(T.ravel(), 2)} mm '
      f'(baseline {np.linalg.norm(T):.2f} mm), R {np.round(np.degrees(rv), 3)} deg')
fs = cv2.FileStorage(out, cv2.FILE_STORAGE_WRITE)
for name, v in (('K0', K0), ('D0', d0), ('K1', K1), ('D1', d1), ('R', R), ('T', T),
                ('size0', np.array(size[0])), ('size1', np.array(size[1]))):
    fs.write(name, v)
fs.write('rms', rms)
fs.write('square_mm', sc.SQ_MM)
fs.release()
print('saved', out)
