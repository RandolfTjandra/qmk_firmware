"""Find parts of the moving silhouettes missed by the stage masks."""

import cv2 as cv
import numpy as np


def recover(color, mask, neighbors=None):
    # Dark fabric, saturated red, bright fabric and warm skin against grey walls.
    y, cr, cb = cv.split(cv.cvtColor(color, cv.COLOR_BGR2YCrCb))
    warm = (cr >= 136) & (cb <= 124) & (y >= 45)
    foreground = ((y < 71) | (y > 165) | (cr > 149) | warm).astype("uint8")
    foreground = cv.morphologyEx(
        cv.medianBlur(foreground, 3), cv.MORPH_CLOSE, np.ones((5, 5), np.uint8)
    )
    # Keep only components attached to a person, ignoring studio fixtures.
    near = cv.dilate((mask > 100).astype("uint8"), np.ones((7, 7), np.uint8))
    missing = foreground & (mask < 90)
    _, lab, stats, _ = cv.connectedComponentsWithStats(missing)
    overlap = np.bincount(lab.ravel(), weights=near.ravel(), minlength=len(stats))
    x, y, w, h, area = stats.T
    # Some misses take out a whole dancer. Larger or detached additions
    # must also occupy the same area in both adjacent foreground mattes.
    supported = np.zeros_like(area, dtype=bool)
    if neighbors is not None:
        before, after = neighbors
        common = (before > 90) & (after > 90)
        support = np.bincount(lab.ravel(), weights=common.ravel(), minlength=len(stats))
        supported = (support > area * 0.23) & (area < 26000)
    valid = (
        (area >= 22)
        & (((overlap >= 5) & (area < 7000)) | supported)
        & (y > 5)
        & (x > 1)
        & (x + w < mask.shape[1] - 1)
    )
    valid[0] = False
    return valid[lab], stats[valid]


if __name__ == "__main__":
    from pathlib import Path
    import sys

    cv.setNumThreads(1)
    work = Path(sys.argv[1])
    cache = np.memmap(
        work / "masks.cache", mode="r", shape=(3760, 400, 760), dtype="uint8"
    )
    cx, floor, width = np.load(work / "camera.npy")
    result = []
    for i, m in enumerate(cache):
        color = cv.imread(str(work / "stage" / f"{i:04}.jpg"))[100:500, 100:860]
        added, stats = recover(color, m)
        c = int(cx[i])
        r = int(width[i] * 0.55)
        result.append(
            [
                i,
                added[:, c - r : c + r].sum(),
                (added[:, c - r : c + r] & (color[:, c - r : c + r, 2] > 90)).sum(),
            ]
        )
    np.savetxt(work / "scan.txt", result, fmt="%d")

# The neighbouring dancer's hand crosses the raised forearm. Keep the
# foreground outline using traced elbow, wrist and fingertip positions.
# Coordinates in the 150 x 155 reference crop starting at (315,40).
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


def restore(i, color, mask, neighbors=None):
    added, _ = recover(color, mask, neighbors)
    result = mask.copy()
    result[added] = 255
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
    return result
