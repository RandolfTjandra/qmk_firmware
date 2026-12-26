"""Style C for the practice studio lighting. Input is BGR, output is a skin matte."""

import cv2 as cv
import numpy as np


def skin_mask(bgr):
    # Warm midtones. Saturated red outfits and near-neutral white fabric
    # overlap skin in brightness but fall outside this chroma range.
    hsv = cv.cvtColor(bgr, cv.COLOR_BGR2HSV)
    warm = cv.inRange(hsv, (4, 39, 67), (23, 161, 244))
    ycc = cv.cvtColor(bgr, cv.COLOR_BGR2YCrCb)
    chroma = cv.inRange(ycc, (50, 136, 85), (218, 163, 124))
    mask = warm & chroma
    kernel = cv.getStructuringElement(cv.MORPH_ELLIPSE, (5, 5))
    return cv.morphologyEx(cv.medianBlur(mask, 3), cv.MORPH_CLOSE, kernel)
