"""Frames 1078-1097: a neighbour's hand crosses the raised forearm. The arm is redrawn from traced elbow, wrist and fingertip positions."""
import cv2 as cv
import numpy as np

# In the 150 x 155 crop starting at (315, 40).
arm_keys = {
    1078: (106, 96, 100, 72, 87, 69),
    1079: (107, 96, 99, 72, 86, 69),
    1080: (105, 96, 98, 71, 85, 68),
    1081: (105, 95, 98, 71, 85, 68),
    1082: (106, 91, 99, 68, 86, 66),
    1083: (106, 88, 99, 63, 86, 60),
    1084: (107, 85, 101, 60, 88, 56),
    1085: (109, 84, 98, 56, 86, 52),
    1086: (110, 83, 94, 54, 84, 49),
    1087: (107, 82, 92, 54, 84, 48),
    1088: (107, 82, 94, 53, 91, 47),
    1089: (105, 82, 94, 53, 101, 46),
    1090: (105, 83, 94, 57, 99, 46),
    1091: (106, 87, 97, 58, 97, 48),
    1092: (109, 92, 101, 64, 88, 60),
    1093: (108, 93, 99, 66, 86, 62),
    1094: (106, 94, 100, 65, 86, 61),
    1095: (106, 91, 98, 60, 84, 57),
    1096: (105, 89, 98, 57, 84, 55),
    1097: (104, 87, 96, 56, 83, 54),
}


def touch_up(i, result):
    if i in arm_keys:
        crop = result[40:195, 315:465]
        ex, ey, wx, wy, tx, ty = arm_keys[i]
        # Clear only the crossing region, then constrain a fill to the
        # recorded contour. Small gaps in motion blur get a solid core.
        guide = np.zeros_like(crop)
        points = [(93, 118), (ex, ey), (wx, wy), (tx, ty)]
        for j, size in enumerate([13, 10, 6]):
            cv.line(guide, points[j], points[j + 1], 255, size)
            cv.line(crop, points[j], points[j + 1], 255, size - 4)
        zone = crop[34:126, 86:132]
        zone[:] = np.minimum(zone, guide[34:126, 86:132])
