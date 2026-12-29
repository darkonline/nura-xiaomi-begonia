# Shared bits of the begonia stereo tools (main S5KGW1 + depth GC5035).
import os
import subprocess

import cv2
import numpy as np

DIR = '/var/tmp/stereo'
GRAB = '/var/tmp/dualgrab'
# ChArUco board of board.py on a 27" 16:9 monitor (596.7 mm wide, 2560 px)
COLS, ROWS, SQ_PX, MK_PX = 13, 7, 180, 135
PITCH_MM = 596.74 / 2560
SQ_MM, MK_MM = SQ_PX * PITCH_MM, MK_PX * PITCH_MM
MAIN = ('2320', '1736', 'GRBG')
DEPTH = ('1296', '972', 'RG14')
# black level (libcamera helpers: 64 of 1023 -> 16 at 8 bits, 1024 at 14 bits)
BLACK = {8: 16, 14: 1024}
# V4L2 Bayer order -> OpenCV code (OpenCV names the second row)
BAYER = {'GRBG': 'GB', 'RGGB': 'BG', 'BGGR': 'RG', 'GBRG': 'GR',
         'GR14': 'GB', 'RG14': 'BG', 'BG14': 'RG', 'GB14': 'GR'}


def env(path=DIR + '/devs.env'):
    with open(path) as f:
        return dict(line.strip().split('=', 1) for line in f if '=' in line)


def ctl(dev, **kw):
    subprocess.run(['v4l2-ctl', '-d', dev, '-c',
                    ','.join(f'{k}={v}' for k, v in kw.items())], check=True)


def grab_cmd(out, n, interval=1200, delay=700, skew=8000):
    e = env()
    return [GRAB, '-n', str(n), '-i', str(interval), '-s', str(skew), '-d', str(delay),
            '-o', out, e['V0'], *MAIN, e['V1'], *DEPTH]


def formats(out):
    fm = {}
    with open(out + '/format.txt') as f:
        for line in f:
            k, dev, w, h, bpl, fcc = line.split()
            fm[int(k)] = (int(w), int(h), int(bpl), fcc)
    return fm


def load(out, n, k, fm, black=False):
    """-> (raw, full scale); with black=True float32 with the black level removed"""
    w, h, bpl, fcc = fm[k]
    if fcc.endswith('14'):
        a = np.fromfile(f'{out}/{n:03d}-{k}.raw', '<u2').reshape(h, bpl // 2)[:, :w]
        full, bl = 16383, BLACK[14]
    else:
        a = np.fromfile(f'{out}/{n:03d}-{k}.raw', np.uint8).reshape(h, bpl)[:, :w]
        full, bl = 255, BLACK[8]
    if black:
        return np.maximum(a.astype(np.float32) - bl, 0), full - bl
    return a, full


def rgb(raw, fcc):
    """Bayer -> BGR (same depth as the input)"""
    code = getattr(cv2, 'COLOR_Bayer%s2BGR' % BAYER[fcc])
    return cv2.cvtColor(raw, code)


def gray8(raw, full, fcc):
    """Bayer -> 8-bit grey with the black level removed"""
    code = getattr(cv2, 'COLOR_Bayer%s2GRAY' % BAYER[fcc])
    bl = BLACK[14] if fcc.endswith('14') else BLACK[8]
    g = cv2.cvtColor(raw, code).astype(np.float32)
    return np.clip((g - bl) * (255.0 / (full - bl)), 0, 255).astype(np.uint8)


def green(raw, fcc):
    """the two green sites of a Bayer frame (half resolution)"""
    order = fcc[:4] if not fcc.endswith('14') else {'GR14': 'GRBG', 'RG14': 'RGGB',
                                                     'BG14': 'BGGR', 'GB14': 'GBRG'}[fcc]
    if order in ('GRBG', 'GBRG'):
        return raw[0::2, 0::2], raw[1::2, 1::2]
    return raw[0::2, 1::2], raw[1::2, 0::2]


def board(unit_mm=True):
    d = cv2.aruco.getPredefinedDictionary(cv2.aruco.DICT_4X4_50)
    if unit_mm:
        return cv2.aruco.CharucoBoard((COLS, ROWS), SQ_MM, MK_MM, d)
    return cv2.aruco.CharucoBoard((COLS, ROWS), SQ_PX, MK_PX, d)


def detector(b=None):
    b = b or board()
    cp = cv2.aruco.CharucoParameters()
    cp.tryRefineMarkers = True
    dp = cv2.aruco.DetectorParameters()
    dp.cornerRefinementMethod = cv2.aruco.CORNER_REFINE_SUBPIX
    return cv2.aruco.CharucoDetector(b, cp, dp)


def detect(det, gray):
    """-> (corners Nx1x2 float32, ids Nx1 int32) or (None, None)"""
    cc, ci, _, _ = det.detectBoard(gray)
    if ci is None or len(ci) < 4:
        return None, None
    return cc, ci


def save_env(path, **kw):
    with open(path, 'w') as f:
        for k, v in kw.items():
            f.write(f'{k}={v}\n')


def auto_exposure(cams, measure, target_lo, target_hi, target, iters=7, log=print):
    """cams: dicts sd/exp/gain/emax/gmin/gmax/step; measure() -> level per camera
    (0..1 of the black-corrected range).  Adjusts exposure first, then gain."""
    for it in range(iters):
        for c in cams:
            ctl(c['sd'], exposure=c['exp'], analogue_gain=c['gain'])
        lv = measure()
        log('ae %d: ' % it + '; '.join(f'exp {c["exp"]} gain {c["gain"]} level {v:.2f}'
                                       for c, v in zip(cams, lv)))
        done = True
        for c, v in zip(cams, lv):
            if target_lo <= v <= target_hi:
                continue
            done = False
            k = target / max(v, 0.02) if v < 0.98 else 0.4
            tot = c['exp'] * c['gain'] * k
            exp = min(c['emax'], max(8, tot / c['gain']))
            gain = c['gain']
            if exp >= c['emax'] and gain < c['gmax']:
                gain = min(c['gmax'], tot / c['emax'])
            elif exp < c['emax'] / 4 and gain > c['gmin']:
                gain = max(c['gmin'], tot / c['emax'] * 4)
                exp = min(c['emax'], tot / gain)
            c['exp'] = max(c['step'], int(exp) // c['step'] * c['step'])
            c['gain'] = int(gain)
        if done:
            break
    return cams


def cams_default(e):
    return [dict(sd=e['S0'], exp=2000, gain=32, emax=7800, gmin=32, gmax=512, step=4),
            dict(sd=e['S1'], exp=600, gain=256, emax=1992, gmin=256, gmax=4096, step=4)]


def level(raw_full, fcc, pct):
    raw, full = raw_full
    bl = BLACK[14] if fcc.endswith('14') else BLACK[8]
    g = np.concatenate([x.ravel() for x in green(raw, fcc)]).astype(np.float32)
    return (np.percentile(g, pct) - bl) / (full - bl)


def setup_graph(e=None):
    """links main -> CAMSV0, depth -> CAMSV1 and the main sensor at 2320x1736
    again (an application using libcamera meanwhile changes them)"""
    e = e or env()
    m = e['M']
    subprocess.run(['media-ctl', '-d', m, '-l', '"s5kgw1 2-002d":0->"mtk-camsv0":0[1]'], check=True)
    subprocess.run(['media-ctl', '-d', m, '-l', '"gc5035 6-0037":0->"mtk-camsv1":0[1]'], check=True)
    subprocess.run(['media-ctl', '-d', m, '-V',
                    '"s5kgw1 2-002d":0[fmt:SGRBG10_1X10/%sx%s]' % MAIN[:2]], check=True)
    subprocess.run(['media-ctl', '-d', m, '-V',
                    '"gc5035 6-0037":0[fmt:SRGGB10_1X10/%sx%s]' % DEPTH[:2]], check=True)
