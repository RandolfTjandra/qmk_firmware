"""Original drawings for the 32 x 128 camera loop. Run with ../../tools/.venv/bin/python -B art.py."""

from math import cos, sin, floor
from pathlib import Path
from body import costume
from distance import small_face
from PIL import Image, ImageDraw

from motion import COUNT, bob, breeze, camera, clamp, eyes, inclination, keys, lean, lips, nod, size, sway

W, H = 32, 128
S = 12  # oversample the curves, never the facial pixel art
HERE = Path(__file__).parent
WHITE, BLACK = 255, 0


def ir(x):
    return floor(x + 0.5)


def curve(start, *segments):
    """Line endpoints are pairs, cubic control points and endpoints are sextets."""
    points = [start]
    for seg in segments:
        if len(seg) == 2:
            points.append(seg)
        else:
            x, y = points[-1]
            a, b, c, d, e, f = seg
            for i in range(1, 17):
                t = i / 16
                u = 1 - t
                points.append(
                    (
                        u**3 * x + 3 * u * u * t * a + 3 * u * t * t * c + t**3 * e,
                        u**3 * y + 3 * u * u * t * b + 3 * u * t * t * d + t**3 * f,
                    )
                )
    return points


class Pen:
    """Local coordinates for a cel, in pixel units at portrait scale."""

    def __init__(self, image, x, y, scale, angle=0, sign=1):
        self.image = image
        self.draw = ImageDraw.Draw(image)
        self.x, self.y, self.scale = x, y, scale
        self.a, self.b, self.sign = cos(angle), sin(angle), sign

    def xy(self, x, y):
        x *= self.sign
        return (
            self.x + (x * self.a - y * self.b) * self.scale,
            self.y + (x * self.b + y * self.a) * self.scale,
        )

    def other(self):
        p = Pen(self.image, self.x, self.y, self.scale)
        p.sign, p.a, p.b = -self.sign, self.a, self.b
        return p

    def path(self, points, fill=None, line=None, width=1.2, minimum=0.94):
        pts = [(ir(S * x - 0.5), ir(S * y - 0.5)) for x, y in (self.xy(*pt) for pt in curve(*points))]
        if fill is not None:
            self.draw.polygon(pts, fill=fill)
            pts.append(pts[0])
        if line is not None:
            w = ir(S * max(minimum, width * self.scale))
            self.draw.line(pts, fill=line, width=w, joint="curve")

    def ink(self, *points, w=1.2, color=WHITE, minimum=0.94):
        self.path(points, line=color, width=w, minimum=minimum)

    def light(self, *points):
        self.path(points, fill=WHITE)

    def dark(self, *points):
        self.path(points, fill=BLACK)

    def rim(self, *points, w=1.2):
        self.path(points, BLACK, WHITE, w)


def tails(head, t):
    # Tied just above the ears. Travel down each lock in delayed phases, with
    # extra lift at the tips. Both respond to the same gust and opposite steps.
    for p in (head, head.other()):
        d = p.sign

        def drift(f):
            return d * (breeze(f) - 0.85 * sway(f) + 26 * (inclination(t) - inclination(f)))

        fan = 1 - clamp((p.scale - 0.48) * 4)
        a = drift(t - 3) * 0.52 + fan * 4
        b = drift(t - 6) * 1.35 + fan * 10
        c = drift(t - 9) * 2 + fan * 10
        lift = bob(t - 3) + 1.45 * sin(0.22 * t + d) - abs(c) * 0.28
        p.rim(
            (13, -10),
            (16, -16, 24 + fan * 3, -13, 23 + a, 3),
            (22 + b, 19, 12 + b, 29, 21 + c, 43 + lift),
            (16 + c, 41 + lift, 13 + b, 34, 14 + b, 27),
            (12 + b, 30, 12 + b, 34, 12 + b, 35 + lift),
            (8 + b, 19, 20 + a, 9, 13, -10),
        )
        if p.scale > 0.64:
            p.ink((18, -9), (23 + a, -2, 19 + b, 10, 17 + b, 16), w=1)
            p.light((19 + a, 1), (21 + a, 0), (19 + a, 5))
            p.ink((19 + b, 19), (15 + b, 30, 21 + c, 36, 23 + c, 36 + lift), w=1)


def head_shape(h, t, jaw):
    # The cap, loose hair on the nape, ears, then the light shape under the
    # fringe. Keep the cheek contour uninterrupted even at walking distance.
    swing = 0.43 * breeze(t - 3) - 0.42 * sway(t - 4) + 5 * (inclination(t) - inclination(t - 4))
    cap = ((-14, 11), (-20, -4, -17, -22, -1, -22.5), (16, -23, 20, -5, 14, 11))
    h.dark(*cap, (6, 13, -9, 13, -14, 11))
    h.ink(*cap)
    h.dark((-13, 6), (13, 6), (10, 11, 6, 14, 0, 14.65 + jaw), (-6, 14, -10, 11, -13, 6))
    for p in (h, h.other()):
        p.light((12, -1), (17, -4, 16, 4, 12, 4))
    h.light(
        (-13, -9),
        (-13, 3, -11, 7, -6, 10),
        (-3, 12, -1, 13 + jaw, 0, 13 + jaw),
        (2, 13 + jaw, 4, 11.6, 7, 9.7),
        (11, 7, 13, 4, 13, -9),
        (9, -13, -8, -14, -13, -9),
    )
    # Pointed side locks, drawn in front of the cheeks.
    for p in (h, h.other()):
        s = swing * p.sign
        p.dark((11, -11), (15, -10), (14, 3, 12 + s, 9, 15 + s, 14), (11 + s, 11, 10 + s, 7, 11.8, 0))
        p.ink((15, -7), (16, 2, 12 + s, 9, 15 + s, 14), w=1.12)
    # Off-centre part, swept bangs and a small flyaway.
    f = swing * 0.55
    h.dark(
        (-13, -9),
        (-6, -15),
        (10, -15),
        (14, -6),
        (13, -4),
        (10, -6, 8, -9, 7, -12),
        (7, -9, 8, -7, 9 + f, -6),
        (5, -7, 4, -9, 4, -12),
        (4, -8, 2 + f, -5, -2.7 + f, -3.7),
        (-1 + f, -6, 0, -8, -0.3, -10),
        (-2, -8, -5 + f, -6, -8 + f, -5.8),
        (-6, -8, -6, -9, -6, -10),
        (-8, -7, -10, -5, -13, -4.5),
    )
    tip = 2 * sin(t * 0.24) + swing * 1.35
    h.ink((-2, -22), (0, -26, 4 + tip, -29, 6 + tip, -24.4), w=1.15)
    # Two small hairpins, patches of reflected light and fine parting line.
    if h.scale >= 0.60:
        h.ink((-15, -6), (-11, -9), w=1.35)
        h.ink((-14.5, -3.3), (-10.5, -6.3), w=1.25)
    h.light(
        (-13, -10), (-11, -15, -6, -17, -3, -16.5), (-5, -15), (-4, -15), (-8, -12.8), (-7.8, -14), (-10, -11)
    )
    h.light((5, -16), (9, -16, 12, -13, 13, -10), (9, -12), (9, -11), (7, -13), (8, -13.5))
    if h.scale >= 0.75:
        h.ink((2, -19), (0, -17, 2, -13, -1 + f, -10), w=0.95)
        h.ink((-6, -11), (-4, -12), w=1.3)
    # Contrasting ties where the hair gathers.
    for p in (h, h.other()):
        p.light((13, -12), (16, -19, 20, -17, 17, -12), (21, -12, 19, -8, 16, -9))
        if p.scale >= 0.7:
            p.ink((15, -11), (17, -13), color=BLACK)


# One eye, from the outside lash towards the nose. # is ink, . leaves
# the light face showing. The highlight is offset from the iris centre.
# fmt: off
EYE = {
    4: ('####','.#.#','.###','..#.'),
    5: ('#####','.#.##','.####','..##.'),
    6: ('..###.','######','.##..#','.#####','..###.','...#..'),
    7: ('..####.','#######','.##..##','..#..##','..#####','..#.##.','...##..'),
    8: ('..#####.','########','.###..##','..##..##','..######','..#####.','..#..##.','...###..'),
}

MOUTH = {
    'S': ('#....#','.####.'),
    'M': ('###',),
    'U': ('##', '##', '##'),
    'O': ('.##.','####','####','.##.'),
    'I': ('######','.####.'),
    'E': ('######','######','.####.','..##..'),
    'A': ('########','.######.','.######.','.##..##.','..####..'),
}
# fmt: on


def stamp(im, rows, x, y, mirror=False, slant=0, color=BLACK):
    for j, row in enumerate(rows):
        for i, ch in enumerate(row):
            u = len(row) - 1 - i if mirror else i
            v = j + ir(slant * (u + 0.5 - len(row) * 0.5))
            if ch == "#" and 0 <= x + u < W and 0 <= y + v < H:
                im.putpixel((x + u, y + v), color)


def face(im, h, angle, t):
    q = h.scale
    n = ir(q * 7.15)
    mood, sound = eyes(t), lips(t)
    gaze = keys(t, (217, 0), (221, -1.6), (226, -1.6))
    for p in (h, h.other()):
        x, y = p.xy(6.7, gaze + 0.35)
        ex, ey = ir(x - n * 0.5), ir(y - n * 0.5)
        # Leave one clear row of skin above the lashes at every size.
        upper_lid = ey
        for k in range(n):
            stamp(im, ("#",) * (n + 1), ex + k, ey - 1 + ir((k + 0.5 - n * 0.5) * angle * 0.72), color=WHITE)
        eye = EYE[n]
        if mood in ("shut", "happy"):
            if mood == "happy":
                eye = (".." + "#" * (n - 4) + "..", ".#" + "." * (n - 4) + "#.", "#" + "." * (n - 2) + "#")
                ey += n // 2 - 1
            else:
                eye = ("." + "#" * (n - 1), "#" * min(n, 2) + "." * (n - 2))
                ey += n // 2
        elif mood != "open":
            skip = n // 2 if mood == "half" else max(1, n // 4)
            ey += skip
            eye = ("#" * n,) + eye[1 : n - skip]
        if n >= 7 and mood == "open" and p.sign == 1:
            # Shift the second catchlight so both eyes reflect the same moon.
            eye = list(eye)
            eye[2:4] = [".###..#", "..##..#"] if n == 7 else [".##..###", "..#..###"]
        stamp(im, eye, ex, ey, p.sign == 1, angle * 0.72)
        if n >= 6:
            # The eyebrow follows expression, independent of the eyelid.
            x, y = p.xy(7.1, -5.2 + gaze * 0.45)
            eyebrow = (".###.", "#....")
            if 142 <= t <= 163 and p.sign == 1:
                eyebrow = ("..###", "##...")
            stamp(im, eyebrow, ir(x - 2.5), min(upper_lid - 3, ir(y - 1)), p.sign == 1, angle)
            x, y = p.xy(7.25, 5.9 + gaze * 0.50)
            blush = (".#.#.", "#.#..") if n >= 7 else (".#.", "#..")
            stamp(im, blush, ir(x - len(blush[0]) * 0.5), ir(y - 1), False, angle * 0.65)
    x, y = h.xy(0, 7.35 + gaze * 0.7)
    if q < 0.83:
        mouth = ("#..#", ".##.") if sound == "S" else ("##",)
    elif mood == "happy" and sound == "S":
        mouth = ("#......#", ".##..##.", "...##...")
    else:
        mouth = MOUTH[sound]
    stamp(im, mouth, ir(x - len(mouth[0]) * 0.5), ir(y - (len(mouth) - 1) * 0.32), False, angle)


def character(frame):
    # While the camera is pointed straight up, cut to the walk pre-roll.
    t = frame if frame < 243 else frame - COUNT
    camx, camy = camera(frame)
    q = size(t)
    angle = inclination(t)
    x = 16 + camx + q * (sway(t) + lean(t))
    y = 43 + camy + 11 * (q - 0.316) + q * bob(t)
    img = Image.new("L", (W * S, H * S))
    body = Pen(img, ir(x - lean(t) * q * 0.7), ir(y), q)
    head = Pen(img, ir(x), ir(y + q * nod(t)), q, angle)
    tails(head, t)
    costume(body, t)
    jaw = 0.85 if lips(t) == "A" else 0.45 if lips(t) in "EO" else 0
    head_shape(head, t, jaw)
    small = img.resize((W, H), Image.Resampling.BOX).point(lambda v: WHITE if v >= 112 else BLACK)
    if q < 0.60:
        small_face(small, head.x, head.y, max(6, ir(q * 17.5)), eyes(t))
    else:
        face(small, head, angle, t)
    return small


def frames():
    from scene import compose, viewfinder

    for t in range(COUNT):
        im = viewfinder(compose(t, character(t)), t)
        pixels = im.load()
        yield [sum(1 << x for x in range(W) if pixels[x, y]) for y in range(H)]


if __name__ == "__main__":
    from pack import write_header

    write_header(list(frames()), HERE / "art.h")
