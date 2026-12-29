#!/usr/bin/env python3
# depth.py DIR N [stereo.yml] [OUT_PREFIX]: depth map of the main camera view
# from pair N (main S5KGW1 + depth GC5035) and a background-blurred photo.
#   OUT_PREFIX-main.jpg     the main camera frame (simple ISP: grey world, gamma)
#   OUT_PREFIX-depth.jpg    distance, colour (near warm, far cool), grey = unknown
#   OUT_PREFIX-portrait.jpg background blurred by distance from the subject
#   OUT_PREFIX-depth.npy    distance in mm per main pixel (0 = unknown)
# Environment: FOCUS_MM (subject distance; default: median of the centre),
# APERTURE_MM (virtual aperture, default 40), ALPHA (rectification, default 1).
import os
import sys
import time

import cv2
import numpy as np

import stereo_common as sc

t_start = time.time()
src, n = sys.argv[1], int(sys.argv[2])
yml = sys.argv[3] if len(sys.argv) > 3 else sc.DIR + '/stereo2.yml'
pref = sys.argv[4] if len(sys.argv) > 4 else f'{src}/{n:03d}'
alpha = float(os.environ.get('ALPHA', '1'))
aperture = float(os.environ.get('APERTURE_MM', '40'))
fs = cv2.FileStorage(yml, cv2.FILE_STORAGE_READ)
K0, D0, K1, D1, R, T = (fs.getNode(k).mat() for k in ('K0', 'D0', 'K1', 'D1', 'R', 'T'))
s0 = tuple(int(x) for x in fs.getNode('size0').mat().ravel())
s1 = tuple(int(x) for x in fs.getNode('size1').mat().ravel())
fm = sc.formats(src)


def linear(k):
    raw, full = sc.load(src, n, k, fm)
    fcc = fm[k][3]
    bl = sc.BLACK[14] if fcc.endswith('14') else sc.BLACK[8]
    img = sc.rgb(raw, fcc).astype(np.float32)
    return np.maximum(img - bl, 0) / (full - bl)


def grey_world(img):
    m = img.reshape(-1, 3).mean(0)
    return img * (m.mean() / np.maximum(m, 1e-6))


def to8(img, gain=None):
    gain = gain or 0.75 / max(np.percentile(img, 99), 1e-6)
    return np.clip(np.power(np.clip(img * gain, 0, 1), 1 / 2.2) * 255, 0, 255).astype(np.uint8)


main = grey_world(linear(0))
dep = grey_world(linear(1))
# rectification in the depth sensor's pixel scale (main scaled down to it)
sx, sy = s1[0] / s0[0], s1[1] / s0[1]
S = np.array([[sx, 0, 0.5 * sx - 0.5], [0, sy, 0.5 * sy - 0.5], [0, 0, 1]])
K0s = S @ K0
rs = (1440, 1080)
R0, R1, P0, P1, Q, roi0, roi1 = cv2.stereoRectify(K0s, D0, K1, D1, s1, R, T, alpha=alpha,
                                                  newImageSize=rs)
f, base = P0[0, 0], P1[0, 3] / P1[0, 0]
assert abs(P1[1, 3]) < 1e-6 and base > 0, 'expected the depth camera left of the main one'
m0 = cv2.initUndistortRectifyMap(K0s, D0, R0, P0, rs, cv2.CV_32FC1)
m1 = cv2.initUndistortRectifyMap(K1, D1, R1, P1, rs, cv2.CV_32FC1)
small = cv2.resize(main, s1, interpolation=cv2.INTER_AREA)
r0 = cv2.remap(small, *m0, cv2.INTER_LINEAR)
r1 = cv2.remap(dep, *m1, cv2.INTER_LINEAR)
v0 = cv2.remap(np.ones(s1[::-1], np.float32), *m0, cv2.INTER_NEAREST) > 0.5
v1 = cv2.remap(np.ones(s1[::-1], np.float32), *m1, cv2.INTER_NEAREST) > 0.5


def match_grey(img, valid, ref, ref_valid):
    g = np.power(np.clip(img.mean(2), 0, None), 1 / 2.2)
    r = np.power(np.clip(ref.mean(2), 0, None), 1 / 2.2)
    g = (g - g[valid].mean()) / max(g[valid].std(), 1e-6) * 40 + 110
    g[~valid] = 0
    return np.clip(g, 0, 255).astype(np.uint8)


g0 = match_grey(r0, v0, r1, v1)
g1 = match_grey(r1, v1, r0, v0)
# the depth camera is the left one: flip both so the main view is "left"
L, Rt = cv2.flip(g0, 1), cv2.flip(g1, 1)
nd, mind, bs = 80, -4, 5
sgbm = cv2.StereoSGBM_create(minDisparity=mind, numDisparities=nd, blockSize=bs,
                             P1=8 * bs * bs, P2=32 * bs * bs, disp12MaxDiff=1,
                             uniquenessRatio=8, speckleWindowSize=120, speckleRange=2,
                             preFilterCap=31, mode=cv2.STEREO_SGBM_MODE_SGBM_3WAY)
right = cv2.ximgproc.createRightMatcher(sgbm)
t0 = time.time()
dl = sgbm.compute(L, Rt)
dr = right.compute(Rt, L)
wls = cv2.ximgproc.createDisparityWLSFilter(sgbm)
wls.setLambda(6000)
wls.setSigmaColor(1.2)
df = wls.filter(dl, L, disparity_map_right=dr)
conf = wls.getConfidenceMap()
t_match = time.time() - t0
disp = cv2.flip(df.astype(np.float32) / 16.0, 1)
conf = cv2.flip(conf, 1)
raw_disp = cv2.flip(dl.astype(np.float32) / 16.0, 1)
good = (disp > 0.3) & v0 & v1
print(f'rectified f {f:.1f} px, baseline {base:.2f} mm, matching {t_match:.2f} s, '
      f'valid {good.mean() * 100:.0f} %')
# back to the (unrectified) main view, full resolution
yy, xx = np.mgrid[0:s0[1], 0:s0[0]].astype(np.float32)
pts = np.stack([xx.ravel() * sx + 0.5 * sx - 0.5, yy.ravel() * sy + 0.5 * sy - 0.5], 1)
uv = cv2.undistortPoints(pts.reshape(-1, 1, 2), K0s, D0, R=R0, P=P0).reshape(s0[1], s0[0], 2)
dmain = cv2.remap(np.where(good, disp, 0).astype(np.float32), uv[..., 0], uv[..., 1],
                  cv2.INTER_LINEAR)
cmain = cv2.remap(np.where(good, 1.0, 0.0).astype(np.float32), uv[..., 0], uv[..., 1],
                  cv2.INTER_LINEAR)
# edge-aware fill: normalised guided filter with the photo as the guide
guide = to8(main)
gg = cv2.cvtColor(guide, cv2.COLOR_BGR2GRAY)
num = cv2.ximgproc.guidedFilter(gg, dmain * cmain, 12, 40.0)
den = cv2.ximgproc.guidedFilter(gg, cmain, 12, 40.0)
dfull = np.where(den > 0.2, num / np.maximum(den, 1e-3), 0)
zmm = np.where(dfull > 0.3, f * base / np.maximum(dfull, 1e-3), 0).astype(np.float32)
np.save(pref + '-depth.npy', zmm)
h, w = zmm.shape
centre = zmm[h * 2 // 5:h * 3 // 5, w * 2 // 5:w * 3 // 5]
zf = float(os.environ.get('FOCUS_MM', '0')) or float(np.median(centre[centre > 0]))
print(f'subject {zf:.0f} mm; distance percentiles 5/50/95: '
      + ' '.join(f'{np.percentile(zmm[zmm > 0], q):.0f}' for q in (5, 50, 95)) + ' mm')
# colour depth: inverse distance 1/0.25 m (red) .. 1/5 m (blue), unknown grey
inv = np.where(zmm > 0, 1000.0 / np.maximum(zmm, 1), 0)
nv = np.clip((inv - 0.2) / (4.0 - 0.2), 0, 1)
col = cv2.applyColorMap((nv * 255).astype(np.uint8), cv2.COLORMAP_TURBO)
col[zmm <= 0] = (128, 128, 128)
# blur: circle of confusion of a lens APERTURE_MM wide focused at zf
fpx = K0[0, 0]
coc = aperture * fpx * np.abs(1.0 / np.maximum(zmm, 1) - 1.0 / zf)
coc[zmm <= 0] = 0
radii = [0, 2, 4, 7, 11, 16, 23, 32]
coc = np.clip(coc / 2, 0, radii[-1])  # radius
lin = to8(main).astype(np.float32)
layers = [lin]
for r in radii[1:]:
    k = np.zeros((2 * r + 1, 2 * r + 1), np.float32)
    cv2.circle(k, (r, r), r, 1.0, -1, cv2.LINE_AA)
    layers.append(cv2.filter2D(lin, -1, k / k.sum(), borderType=cv2.BORDER_REFLECT))
out = np.zeros_like(lin)
idx = np.interp(coc, radii, np.arange(len(radii)))
lo = np.floor(idx).astype(int)
fr = (idx - lo)[..., None]
for i in range(len(radii)):
    m = (lo == i)[..., None]
    nxt = layers[min(i + 1, len(radii) - 1)]
    out += np.where(m, layers[i] * (1 - fr) + nxt * fr, 0)
cv2.imwrite(pref + '-main.jpg', guide, [cv2.IMWRITE_JPEG_QUALITY, 92])
cv2.imwrite(pref + '-depth.jpg', col, [cv2.IMWRITE_JPEG_QUALITY, 92])
cv2.imwrite(pref + '-portrait.jpg', np.clip(out, 0, 255).astype(np.uint8),
            [cv2.IMWRITE_JPEG_QUALITY, 92])
cv2.imwrite(pref + '-rect.jpg', np.hstack([cv2.cvtColor(g1, cv2.COLOR_GRAY2BGR),
                                           cv2.cvtColor(g0, cv2.COLOR_GRAY2BGR)]))
print(f'done in {time.time() - t_start:.1f} s')
