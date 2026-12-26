"""Mockups: 3D screensaver ideas for the right screen (seated view, 32 wide x 128 tall).
    ../../tools/.venv/bin/python ss.py        (from this folder)
Writes one GIF per idea and screensavers.html. A tiny 3D renderer: perspective projection,
a depth buffer for solid surfaces, and dithering for shading (the OLED is only on/off).
"""
import math, random, re
from pathlib import Path
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
KM = HERE.parents[1]
W, H = 32, 128
S, ON, OFF, BEZEL = 5, (220, 235, 255), (20, 24, 30), (10, 11, 14)
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


class Canvas:
    def __init__(self):
        self.px, self.z = set(), {}

    def dot(self, c, r):
        if 0 <= c < W and 0 <= r < H:
            self.px.add((int(c), int(r)))

    def line(self, a, b, dash=1):  # a, b: (col, row)
        (c0, r0), (c1, r1) = a, b
        n = max(abs(c1 - c0), abs(r1 - r0), 1)
        for k in range(int(n) + 1):
            if k % dash == 0:
                self.dot(round(c0 + (c1 - c0) * k / n), round(r0 + (r1 - r0) * k / n))

    def splat(self, c, r, z, light):  # solid surface point: nearest wins, shaded by dithering
        c, r = int(c), int(r)
        if 0 <= c < W and 0 <= r < H and z < self.z.get((c, r), (1e9, 0))[0]:
            self.z[(c, r)] = (z, light)

    def image(self):
        px = set(self.px)
        for (c, r), (_, L) in self.z.items():
            level = 16 if L > 0.75 else 10 if L > 0.5 else 6 if L > 0.28 else 3 if L > 0.1 else 1
            if BAYER[r % 4][c % 4] < level:
                px.add((c, r))
        im = Image.new('RGB', (W * S + 16, H * S + 16), BEZEL)
        d = ImageDraw.Draw(im)
        for r in range(H):
            for c in range(W):
                x, y = 8 + c * S, 8 + r * S
                d.rectangle([x, y, x + S - 2, y + S - 2], fill=ON if (c, r) in px else OFF)
        return im


def rot(p, ax=0.0, ay=0.0, az=0.0):
    x, y, z = p
    y, z = y * math.cos(ax) - z * math.sin(ax), y * math.sin(ax) + z * math.cos(ax)
    x, z = x * math.cos(ay) + z * math.sin(ay), -x * math.sin(ay) + z * math.cos(ay)
    x, y = x * math.cos(az) - y * math.sin(az), x * math.sin(az) + y * math.cos(az)
    return x, y, z


def proj(p, cy=64, f=70, dist=70):
    x, y, z = p
    k = f / (z + dist)
    return 16 + x * k, cy + y * k, z


def ease(t):
    t = min(max(t, 0), 1)
    return t * t * (3 - 2 * t)


# ---------------------------------------------------------------- 1: double helix
def helix(f, n):
    cv, spin = Canvas(), f / n * 2 * math.pi * 2
    for i in range(70):
        y = -58 + i * 1.7
        for strand in (0, math.pi):
            a = y * 0.11 + spin + strand
            p = (11 * math.cos(a), y, 11 * math.sin(a))
            c, r, z = proj(p)
            cv.splat(c, r, z, 0.9 if z < 0 else 0.3)
            cv.splat(c + 1, r, z, 0.9 if z < 0 else 0.3)
        if i % 5 == 0:  # rungs between the strands, dashed when they're behind
            a = y * 0.11 + spin
            p1, p2 = (11 * math.cos(a), y, 11 * math.sin(a)), (-11 * math.cos(a), y, -11 * math.sin(a))
            (c1, r1, _), (c2, r2, _) = proj(p1), proj(p2)
            cv.line((c1, r1), (c2, r2), dash=1 if abs(math.sin(a)) < 0.6 else 2)
    return cv.image()


# ---------------------------------------------------------------- 2: ランドルフ as 3D blocks
def logo_kana():
    nums = [int(x) for x in re.findall(r'\b\d+\b', (KM / 'randolf_logo_katakana.h').read_text().split('{', 1)[1])]
    # right screen: upright (r, c) = panel (x = r, y = 31 - c); only the kana rows (33..118)
    rows = [(33, 47), (51, 64), (69, 83), (87, 100), (105, 118)]
    out = []
    for r0, r1 in rows:
        px = {(r, c) for r in range(r0, r1 + 1) for c in range(32) if nums[((31 - c) >> 3) * 128 + r] >> ((31 - c) & 7) & 1}
        out.append((px, (r0 + r1) / 2))
    return out


KANA = None


def kana_blocks(f, n):
    global KANA
    KANA = KANA or logo_kana()
    cv, t = Canvas(), f / n
    for i, (px, cr) in enumerate(KANA):
        # each kana tumbles on its own, then they all line up to spell the name and hold
        ph = ease(min(max((t - 0.08 * i) / 0.55, 0), 1))
        ax, ay, az = ph * 2 * math.pi, ph * 2 * math.pi * (1 if i % 2 else -1), 0.6 * math.sin(ph * math.pi) * (1 if i % 2 == 0 else -1)
        for r, c in px:
            for zz in (-2, 2):
                q = rot((c + 0.5 - 16, r + 0.5 - cr, zz), ax, ay, az)
                nrm = rot((0, 0, -1 if zz < 0 else 1), ax, ay, az)
                cc, rr, z = proj((q[0], q[1] + cr - 64, q[2]))
                cv.splat(cc, rr, z, abs(nrm[2]))
            for zz in (-1, 0, 1):  # thin side walls so it reads as a solid block edge-on
                q = rot((c + 0.5 - 16, r + 0.5 - cr, zz), ax, ay, az)
                cc, rr, z = proj((q[0], q[1] + cr - 64, q[2]))
                cv.splat(cc, rr, z, 0.3)
    return cv.image()


# ---------------------------------------------------------------- 3: nested polyhedra
PHI = (1 + 5 ** 0.5) / 2
ICO = [(-1, PHI, 0), (1, PHI, 0), (-1, -PHI, 0), (1, -PHI, 0), (0, -1, PHI), (0, 1, PHI), (0, -1, -PHI), (0, 1, -PHI),
       (PHI, 0, -1), (PHI, 0, 1), (-PHI, 0, -1), (-PHI, 0, 1)]
ICO_E = [(i, j) for i in range(12) for j in range(i + 1, 12) if abs(sum((a - b) ** 2 for a, b in zip(ICO[i], ICO[j])) - 4) < 0.01]
CUBE = [(x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
CUBE_E = [(i, j) for i in range(8) for j in range(i + 1, 8) if sum(a != b for a, b in zip(CUBE[i], CUBE[j])) == 1]


def wire(cv, verts, edges, scale, angles, cy):
    pts = [rot(tuple(v * scale for v in p), *angles) for p in verts]
    for i, j in edges:
        a, b = pts[i], pts[j]
        (c1, r1, _), (c2, r2, _) = proj(a, cy), proj(b, cy)
        cv.line((c1, r1), (c2, r2), dash=1 if (a[2] + b[2]) / 2 < 0 else 3)  # far edges dashed


def polyhedra(f, n):
    cv, t = Canvas(), f / n * 2 * math.pi
    wire(cv, ICO, ICO_E, 7.5, (t, t * 0.5, 0.3), 46)
    wire(cv, CUBE, CUBE_E, 5.5, (-t * 1.5, t, 0), 46)
    bob = 4 * math.sin(t * 2)
    wire(cv, CUBE, CUBE_E, 4, (t * 2, -t, t), 102 + bob)  # a small cube orbiting below
    return cv.image()


# ---------------------------------------------------------------- 4: shaded torus
def torus(f, n):
    cv, t = Canvas(), f / n * 2 * math.pi
    R, r_ = 10, 4.5
    a = (t, t * 0.5, 0.4 * math.sin(t))

    def pt(u, v):
        p = ((R + r_ * math.cos(v)) * math.cos(u), r_ * math.sin(v), (R + r_ * math.cos(v)) * math.sin(u))
        q = rot(p, *a)
        c, r, z = proj((q[0] * 1.1, q[1] * 2.6, q[2]), 64)  # stretched to fill the tall screen
        return (c, r), z

    rings = [(k / 14 * 2 * math.pi, True) for k in range(14)] + [(k / 4 * 2 * math.pi, False) for k in range(4)]
    for val, around_tube in rings:  # 14 rings around the tube, 4 around the hole
        prev = None
        for m in range(41):
            w = m / 40 * 2 * math.pi
            cur = pt(val, w) if around_tube else pt(w, val)
            if prev:
                cv.line(prev[0], cur[0], dash=1 if (prev[1] + cur[1]) / 2 < 0 else 3)  # back half dashed
            prev = cur
    return cv.image()


# ---------------------------------------------------------------- 5: terrain flyover
def height(x, z):
    return (4 * math.sin(x * 0.35 + z * 0.12) + 3 * math.sin(z * 0.27 - x * 0.2) + 2 * math.sin(x * 0.9 + z * 0.5)
            + 6 * max(0, math.sin(z * 0.08)) ** 3 * math.cos(x * 0.25))


def terrain(f, n):
    cv = Canvas()
    travel = f / n * 40
    top = [H] * W  # floating horizon: per column, the highest row drawn so far (near to far)
    rows = []
    for i in range(26):
        z = 2 + i * 1.6 - (travel % 1.6)
        pts = []
        for j in range(33):
            x = -16 + j
            y = height(x, z + travel) * 0.8 - 8
            k = 60 / (z + 6)
            pts.append((16 + x * k * 0.9, 34 + 90 * 6 / (z + 6) - y * k))
        rows.append((z, pts))
    for z, pts in rows:
        seg = {}
        for (c0, r0), (c1, r1) in zip(pts, pts[1:]):
            m = max(abs(c1 - c0), abs(r1 - r0), 1)
            for k in range(int(m) + 1):
                c, r = round(c0 + (c1 - c0) * k / m), round(r0 + (r1 - r0) * k / m)
                if 0 <= c < W and r < top[c] and (z < 20 or (c + r) % 2 == 0):  # hidden behind nearer hills? far ones dotted
                    cv.dot(c, r)
                    seg[c] = min(seg.get(c, H), r)
        for c, r in seg.items():
            top[c] = min(top[c], r)
    cv.dot(24, 8), cv.dot(25, 8), cv.dot(23, 9), cv.dot(26, 9), cv.dot(23, 10), cv.dot(26, 10), cv.dot(24, 11), cv.dot(25, 11)  # moon
    return cv.image()


# ---------------------------------------------------------------- 6: spiral galaxy
random.seed(3)
STARS = []
for k in range(420):
    arm = k % 2
    d = random.random() ** 0.7 * 15
    a = d * 0.45 + arm * math.pi + random.gauss(0, 0.28)
    STARS.append((d * math.cos(a), random.gauss(0, 0.7), d * math.sin(a)))


def galaxy(f, n):
    cv, t = Canvas(), f / n * 2 * math.pi
    tilt = 1.05 + 0.35 * math.sin(t)  # slowly rocks between edge-on and face-on
    for x, y, z in STARS:
        q = rot((x, y, z), tilt, t * 0.5, 0.25)
        c, r, zz = proj((q[0] * 0.95, q[1] * 3.6, q[2]), 62)
        cv.dot(round(c), round(r))
    for dy in range(-2, 3):  # bright core
        for dx in range(-1, 2):
            cv.dot(16 + dx, 62 + dy * 2)
    return cv.image()


IDEAS = [
    ('helix.gif', helix, 80, 'Double helix', 'Two strands spiral the full height of the screen and turn slowly; rungs dash when they pass behind.'),
    ('kana.gif', kana_blocks, 90, 'ランドルフ in 3D', 'Your name as five solid blocks that tumble one after another, then line up to spell it and hold.'),
    ('poly.gif', polyhedra, 80, 'Nested polyhedra', 'A wireframe icosahedron with a cube spinning the other way inside it, and a small cube below; back edges dashed.'),
    ('torus.gif', torus, 80, 'Wireframe torus', 'A wireframe ring (donut) tumbling; the back half dashed, so the hole opens and closes as it turns.'),
    ('terrain.gif', terrain, 80, 'Terrain flyover', 'Flying low over endless wireframe hills under a thin moon.'),
    ('galaxy.gif', galaxy, 80, 'Spiral galaxy', 'A two-armed galaxy of 420 stars turning, rocking between face-on and edge-on.'),
]

if __name__ == '__main__':
    for fn, anim, n, _, _ in IDEAS:
        ims = [anim(i, n) for i in range(n)]
        ims[0].save(HERE / fn, save_all=True, append_images=ims[1:], duration=50, loop=0)
        print('rendered', fn)
    (HERE / 'screensavers.html').write_text(
        '<!doctype html><meta charset="utf-8"><title>3D screensaver ideas</title><style>'
        'body{background:#111316;color:#e4e6ea;font:14px/1.4 -apple-system,sans-serif;margin:24px}'
        'main{display:flex;flex-wrap:wrap;gap:28px}figure{margin:0;width:176px}img{width:176px;border-radius:8px}'
        'figcaption{margin-top:8px;color:#9aa0aa}b{color:#e4e6ea}</style><h2>Right screen: 3D screensaver ideas</h2>'
        '<p>Python mockups (not firmware yet). Each loops.</p><main>' +
        ''.join(f'<figure><img src="{f}"><figcaption><b>{t}</b><br>{d}</figcaption></figure>' for f, _, _, t, d in IDEAS) + '</main>')
