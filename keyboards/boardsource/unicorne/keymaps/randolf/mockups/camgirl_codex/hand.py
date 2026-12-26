"""Foreground acting in lens coordinates. The cuff, wrist and fingers share a
pivot. After contact the palm travels up while the world slips down behind it."""

from math import atan2, cos, sin
from PIL import Image
from motion import CONTACT, PUSH, keys


def gesture(f):
    # Each key gives wrist x/y, depth scale, roll, finger spread and extension.
    # During the greeting the palm turns at the wrist. The fingers follow.
    if 37 <= f <= 86:
        poses = (
            (37, 40, 115, 0.72, -0.22, 0.1, 0.45),
            (42, 36, 93, 0.81, -0.35, 0.3, 0.70),
            (46, 30, 80, 0.84, -0.28, 0.65, 0.90),
            (50, 25.5, 78, 0.89, -0.19, 0.93, 1),
            (55, 23.6, 75, 0.90, 0.13, 1, 1),
            (61, 25.5, 79, 0.91, -0.21, 0.9, 1),
            (67, 23.6, 75, 0.90, 0.10, 1, 1),
            (73, 26, 78, 0.90, -0.18, 0.75, 0.96),
            (77, 29, 81, 0.86, -0.15, 0.52, 0.82),
            (82, 37, 96, 0.80, -0.30, 0.16, 0.51),
            (86, 42, 116, 0.70, -0.15, 0.10, 0.42),
        )
    elif 184 <= f <= 234:
        poses = (
            (184, 44, 117, 0.80, -0.22, 0.12, 0.48),
            (192, 33, 93, 0.95, -0.34, 0.20, 0.58),
            (199, 25, 84, 1.12, -0.24, 0.56, 0.93),
            (204, 24, 87, 1.17, -0.10, 0.84, 1),
            (209, 23, 98, 1.43, -0.17, 0.90, 0.97),
            (CONTACT, 20, 106, 1.93, -0.105, 0.59, 1),
            (CONTACT + 2, 20, 108, 2.04, -0.085, 0.84, 0.94),
            (PUSH - 1, 20, 105, 2.01, -0.08, 0.92, 0.96),
            (PUSH + 5, 20, 72, 2.12, -0.14, 0.9, 1),
            (PUSH + 7, 21, 82, 2.12, -0.12, 0.74, 1),
            (PUSH + 13, 29, 163, 1.54, -0.17, 0.32, 0.84),
        )
    else:
        return None
    return tuple(keys(f, *((p[0], p[i]) for p in poses)) for i in range(1, 7))


def finger(p, x, y, length, a, width, bend, outline):
    # Two jointed segments and a rounded fingertip. Delay and curl the
    # outer fingers more than the index as she opens her hand.
    k = length * 0.55
    u, v = x + k * sin(a), y - k * cos(a)
    end = a + bend
    fx, fy = u + (length - k) * sin(end), v - (length - k) * cos(end)
    w = width / 2
    a1, b1 = w * cos(a), w * sin(a)
    a2, b2 = 0.86 * w * cos(end), 0.86 * w * sin(end)
    dx, dy = 1.25 * w * sin(end), -1.25 * w * cos(end)
    contour = (
        (x - a1, y - b1),
        (u - a1, v - b1),
        (fx - a2, fy - b2),
        (fx - a2 + dx, fy - b2 + dy, fx + a2 + dx, fy + b2 + dy, fx + a2, fy + b2),
        (u + a1, v + b1),
        (x + a1, y + b1),
    )
    if outline:
        p.path(contour, 0, 0, 2.35)
    else:
        p.light(*contour)


def palm(p, f, spread, extension, roll):
    # Palm facing the lens, thumb to screen left.
    earlier = gesture(f - 2)
    lag = earlier[3] - roll if earlier else 0
    digits = [
        (-4.12, -10.1, 9.1, -0.21, 2.5),
        (-1.28, -10.6, 10.1, -0.042, 2.56),
        (1.56, -10.3, 9.25, 0.12, 2.34),
        (4.11, -9.35, 7.0, 0.32, 2.08),
    ]
    outline = (
        (-3.55, 2),
        (-3.85, -1),
        (-5.45, -3, -5.8, -6, -5.6, -10),
        (-5.6, -11.4, -3, -11.8, -0.7, -11.8),
        (2.7, -11.8, 5.45, -10.4, 5.45, -9.4),
        (5.65, -5, 4, -2.6, 3.6, -1),
        (3.6, 2),
    )
    for shadow in (True, False):
        if shadow:
            p.path(outline, 0, 0, 2.35)
        else:
            p.light(*outline)
        for i, (x, y, length, angle, w) in enumerate(digits):
            stretch = extension ** (0.85 + 0.16 * i)
            finger(
                p,
                x,
                y + 1,
                length * stretch + 1,
                angle * spread + lag * 0.26,
                w,
                lag * 0.26 - (1 - stretch) * 0.26,
                shadow,
            )
        finger(p, -3.68, -3.75, 6.6 * extension, -0.64 - 0.19 * spread, 3.35, 0.19, shadow)
    # Dark slits separate the roots. Leave the tips softly rounded.
    for x, y, angle in ((-2.72, -10, -0.12), (0.12, -10, 0.04), (2.92, -9, 0.21)):
        p.ink((x, y + 0.06), (x + angle * spread * 3, y - 3 * extension), color=0, w=0.5, minimum=0.92)
    p.ink((-5.48, -7.4), (-3.1, -6.6, -2.1, -4.85, -2.26, -3.15), color=0, w=0.61)
    if p.scale >= 1.36:
        p.ink((-0.9, -7.8), (0.7, -7, 1.7, -7.4, 3.75, -8.1), color=0, w=0.49)
        p.ink((2.65, -4.5), (3.13, -6), color=0, w=0.42)


def elbow(f):
    """Body-space elbow, relative to the shoulder at about (14, 22).
    Her elbow tucks in for the wave, then moves forward on the reach.
    """
    x = keys(
        f,
        (37, 20),
        (42, 20),
        (51, 13),
        (61, 13.8),
        (69, 13),
        (76, 15),
        (81, 20),
        (86, 20),
        (184, 20),
        (192, 19),
        (200, 14),
        (210, 15),
        (CONTACT, 12),
        (PUSH + 5, 9),
    )
    y = keys(
        f,
        (37, 40),
        (50, 42),
        (73, 42),
        (86, 40),
        (184, 40),
        (199, 42),
        (209, 40),
        (CONTACT, 34),
        (PUSH + 5, 29),
    )
    return x, y


def bent_sleeve(p, elbow_xy):
    # Wrist coordinates, with the elbow projected into the same plane.
    # Width tapers toward the elbow as the hand gets closer to the lens.
    ex, ey = elbow_xy
    x = ((ex - p.x) * p.a + (ey - p.y) * p.b) / p.scale
    y = ((ey - p.y) * p.a - (ex - p.x) * p.b) / p.scale
    # As the palm comes straight at the camera, the cuff hides the elbow.
    if y <= 2:
        return
    r = 4.7 / p.scale
    contour = (
        (-4.3, 3),
        (4.2, 3),
        (5.2, 5),
        (6.5, 8, x + r, y - 3, x + r, y),
        (x + r, y + 1.25 * r, x - r, y + 1.25 * r, x - r, y),
        (x - r, y - 3, -6.5, 8, -5.2, 5),
    )
    p.path(contour, 0, 0, 2.6)
    p.rim(*contour, w=0.95)
    if y > 9:
        p.ink((x - r, y - 3.6), (x - 1, y - 1.3), w=0.85)


def cuff(p):
    band = ((-4.45, 1.25), (4.45, 1.25), (4.75, 5.7), (0, 6.1), (-4.75, 5.7))
    p.path(band, 0, 0, 2.1)
    p.rim(*band, w=0.86)
    p.ink((-4.55, 3.85), (0, 4.2), (4.55, 3.85), w=0.78)


def foreground(frame, t, pose, elbow_xy, pen, scale):
    x, y, q, roll, spread, extension = pose
    big = frame.resize((frame.width * scale, frame.height * scale), Image.Resampling.NEAREST)
    dx, dy = elbow_xy[0] - x, elbow_xy[1] - y
    tilt = -atan2(dx, max(dy, 12 * q))
    forearm = pen(big, x, y, q, tilt)
    bent_sleeve(forearm, elbow_xy)
    palm(pen(big, x, y, q, roll), t, spread, extension, roll)
    cuff(forearm)
    return big.resize(frame.size, Image.Resampling.BOX).point(lambda v: 255 if v >= 120 else 0)
