#!/usr/bin/env python3
# ChArUco board for stereo calibration of the begonia cameras, drawn for a
# 2560x1440 monitor: 13x7 squares of 180 px (markers 135 px, DICT_4X4_50),
# 20 px from the top, the bottom strip stays free for status text.
#   board.py OUT.png
import sys
import cv2
import numpy as np

COLS, ROWS, SQ, MK, W, H, Y0 = 13, 7, 180, 135, 2560, 1440, 20


def board():
    d = cv2.aruco.getPredefinedDictionary(cv2.aruco.DICT_4X4_50)
    return cv2.aruco.CharucoBoard((COLS, ROWS), SQ, MK, d)


if __name__ == '__main__':
    img = board().generateImage((COLS * SQ, ROWS * SQ), marginSize=0, borderBits=1)
    canvas = np.full((H, W), 255, np.uint8)
    x0 = (W - COLS * SQ) // 2
    canvas[Y0:Y0 + ROWS * SQ, x0:x0 + COLS * SQ] = img
    cv2.imwrite(sys.argv[1], canvas)
