"""The walk cycles through contact, weight transfer, passing and lift."""

from math import cos, sin, pi
from motion import bob, breeze, inclination, keys, phase, size, sway, walk


def legs(body, f):
    for p in (body, body.other()):
        # Lock the heel to the ground on the support half of each stride.
        # During swing the knee leads and the toe trails, then extends again.
        t = ((f - 1 + (10 if p.sign < 0 else 0)) % 20) / 10
        contact = f - round(10 * t)
        lift = sin(pi * (t - 1)) if t > 1 else 0
        reach = 0.5 - 0.5 * cos(pi * max(0, t - 1))
        # Interpolate between the projected positions of two successive
        # footfalls. The upper body bobs independently above the planted foot.
        ground = 159 * ((1 - reach) * size(contact) + reach * size(contact + 20)) / size(f)
        heel = ground - bob(f) - 17 * lift
        x0 = 6.35 - 0.7 * p.sign * sway(f)
        knee = 5.9 - 0.8 * p.sign * sway(f) + 1.6 * lift
        ky = (heel + 67) * 0.5 + 1.7 - 4 * lift
        x = 6.1 - p.sign * sway(f) + lift * 2.35
        shin = ky + 8
        p.light(
            (x0 - 5, 70), (x0 + 5, 70), (knee + 3.5, ky), (knee + 3.9, shin), (knee - 3.5, shin), (knee - 3, ky)
        )
        p.rim(
            (knee - 3.7, shin),
            (knee + 4, shin),
            (x + 3, heel - 8),
            (x + 5, heel - 5),
            (x + 5, heel - 2),
            (x + 4, heel),
            (x - 3, heel),
            (x - 4, heel - 3),
            (x - 3, heel - 8),
            w=1.55,
        )
        p.ink((x - 3, heel - 7), (x + 3, heel - 7), w=2.5)


def skirt(p, f):
    sw = 0.8 * breeze(f - 3) - 0.95 * sway(f - 2)
    h = 84 + 0.8 * bob(f - 2)
    a = 1.6 * sin(phase(f - 2)) * walk(f)
    p.rim(
        (-11, 52),
        (11, 52),
        (13, 63, 18 + sw, 75, 21 + sw, h - 2 + a),
        (13 + sw, h + 2 + a, 3 + sw, h + 2, sw, h + 2),
        (-6 + sw, h + 2, -14 + sw, h + 1 - a, -21 + sw, h - 2 - a),
        (-17 + sw, 73, -13, 64, -11, 52),
        w=1.65,
    )
    for i in (-2, -1, 0, 1, 2) if p.scale > 0.47 else (-1, 0, 1):
        x = i * 7.4 + sw
        y = h - 0.8 * i * i + i * a / 2
        p.light((i * 4, 57), (x - 1, y), (x + 1.6, y))
    if p.scale > 0.47:
        p.ink((-20 + sw, h - 6 - a), (-7 + sw, h - a, 7 + sw, h + a, 20 + sw, h - 6 + a), w=1.6)


def sleeve(p, f, lifted_elbow):
    if p.sign == 1 and lifted_elbow is not None:
        # Only the upper arm belongs behind the palm when this hand is raised.
        ex, ey = lifted_elbow
        p.rim(
            (11, 20),
            (19, 20, ex + 5, ey - 8, ex + 5, ey),
            (ex + 5, ey + 6, ex - 4, ey + 6, ex - 4, ey),
            (10, 30),
            w=1.2,
        )
        return
    a = phase(f - 1)
    forward = -p.sign * cos(a) * walk(f)
    up = max(0, forward)
    ex = 18 - 3 * up + 1.25 * sin(a * 2) * walk(f)
    ey = 40 - 3 * forward
    hx = 20 - 7 * up + 1.2 * sin(2 * a - 0.45) * walk(f) - 0.55 * p.sign * sway(f - 3)
    if p.sign == 1:
        # The wrist arcs out beside her as she bends and straightens the elbow.
        hx += keys(f, (32, 0), (37, 10), (86, 10), (91, 0), (179, 0), (184, 10))
    hy = 64 - 10 * up - 5 * forward**2
    p.light(
        (hx - 2.5, hy - 3),
        (hx + 2.8, hy - 3),
        (hx + 3, hy + 5),
        (hx, hy + 8),
        (hx - 3.3, hy + 6),
        (hx - 4, hy + 1),
    )
    p.rim(
        (11, 20),
        (20, 21, ex + 4, ey - 5, ex + 5, ey),
        (hx + 5, hy - 9),
        (hx + 4, hy - 7),
        (hx + 4, hy),
        (hx - 4, hy),
        (hx - 4, hy - 7),
        (hx - 6, hy - 10),
        (ex - 4, ey),
        (11, 34),
        w=1.35,
    )
    if p.scale > 0.45:
        p.ink((hx - 4, hy - 6), (hx + 4, hy - 6), w=1.65)


def blouse(p):
    p.rim(
        (-5, 17),
        (-8, 18, -15, 18, -17, 23),
        (-14, 33),
        (-11, 51),
        (-12, 55),
        (0, 57),
        (12, 55),
        (11, 51),
        (14, 33),
        (17, 23),
        (15, 18, 8, 18, 5, 17),
    )
    if p.scale > 0.45:
        p.ink((-11, 51), (-2, 53), (11, 51), w=1.5)
    # A broad white sailor collar with a dark inset stripe.
    p.light((-5, 16), (-15, 20), (-12, 24), (0, 34), (12, 24), (15, 20), (5, 16))
    p.dark((-7, 16), (0, 29), (7, 16))
    p.light((-3.6, 10), (3.6, 10), (4, 18), (0, 23), (-4, 18))
    p.dark((-4, 11), (4, 11), (3.7, 13), (0, 14), (-3.7, 13))
    if p.scale >= 0.5:
        for r in (p, p.other()):
            r.ink((12, 19), (9, 23), (4, 28), color=0, w=1.2)
    else:
        p.dark((-3, 13), (3, 13), (3, 17), (-3, 17))


def ribbon(p, f):
    drift = 0.95 * breeze(f - 4) - 0.75 * sway(f - 3) + 0.25 * sin(f * 0.22)
    tilt = 1.4 * sin(f * 0.25) + 5 * inclination(f - 2)
    y = 31 + 0.6 * bob(f - 2) + 0.65 * sin(f * 0.21)
    if p.scale < 0.5:
        p.dark((-9, y - 4), (9, y - 4), (9, y + 8), (-9, y + 8))
        p.light((-8, y - 1), (0, y + 2), (8, y - 1), (8, y + 6), (0, y + 3), (-8, y + 6))
        p.ink((0, y + 3), (drift, y + 11), w=3)
        return
    for r in (p, p.other()):
        x = 6 + drift * r.sign
        end = y + 14 + r.sign * tilt + 0.5 * bob(f - 4)
        r.light(
            (1, y),
            (4, y),
            (6, y + 7, x + 1, end - 4, x + 4, end),
            (x, end - 0.7),
            (x - 1, end + 2),
            (x - 4, end - 5, 3, y + 9, 1, y + 4),
        )
        top = y - 4.5 + r.sign * tilt * 0.72
        r.path(
            (
                (0, y),
                (5, top + 1, 11, top - 2, 11, top + 1),
                (10, top + 5),
                (11, top + 10),
                (10, top + 13, 5, y + 2, 0, y + 2),
            ),
            255,
            0,
            1.2,
        )
        if r.scale >= 0.58:
            r.dark((2, y + 1), (8, top + 3.5), (7, top + 5.5))
    p.path(((-2, y - 1), (2, y - 1), (2.5, y + 3), (0, y + 4), (-2.5, y + 3)), 255, 0, 1.25)


def costume(p, f, lifted_elbow):
    if p.xy(0, 64)[1] < 128:
        legs(p, f)
    skirt(p, f)
    back, front = (p, p.other()) if cos(phase(f - 1)) > 0 else (p.other(), p)
    sleeve(back, f, lifted_elbow)
    if abs(cos(phase(f - 1))) * walk(f) < 0.25:
        sleeve(front, f, lifted_elbow)
        blouse(p)
    else:
        blouse(p)
        sleeve(front, f, lifted_elbow)
    ribbon(p, f)
