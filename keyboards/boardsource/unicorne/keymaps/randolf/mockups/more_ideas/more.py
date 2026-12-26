"""Mockups: more right-screen ideas (seated view, 32 wide x 128 tall).
    ../../tools/.venv/bin/python more.py        (from this folder)
Writes one GIF per idea and more.html. Reuses the tiny 3D renderer in ../screensavers/ss.py.
"""
import math, random, sys
from pathlib import Path
from PIL import Image, ImageFont

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'screensavers'))
from ss import Canvas, rot, proj, ease, W, H  # noqa: E402

# simulated typing for the reactive ones: bursts, a pause, more typing, then stop
random.seed(5)
TYPING = [(f < 150 and (f < 60 or f > 80) and random.random() < 0.35) for f in range(200)]


# ---------------------------------------------------------------- 1: torii gate tunnel
def torii(f, n):
    cv = Canvas()
    SP = 7                     # distance between gates
    LOOP = SP * 10             # one full bend left and back right = ten gates, then it repeats
    B = 4.5                    # how hard the path bends
    cam = f / n * LOOP
    w = 2 * math.pi / LOOP
    path = lambda s: -B * math.sin(w * s)       # the path's sideways position at distance s
    head = lambda s: -B * w * math.cos(w * s)   # its direction there; the camera faces along it

    def off(d):  # where the path is, d ahead of the camera, relative to where the camera looks
        return path(cam + d) - path(cam) - head(cam) * d

    def P(x, y, d):
        kk = 34 / d
        return 16 + (x + off(d)) * kk, 60 + y * kk

    for d in [x / 4 for x in range(8, 180, 6)]:  # the path's edges, dotted, bending with it
        cv.dot(*P(-3.6, 9, d)), cv.dot(*P(3.6, 9, d))
    first = math.ceil(cam / SP)
    for g in range(first + 6, first - 1, -1):  # far to near
        d = g * SP - cam + 1.5
        if d < 1.2:
            continue
        dash = 2 if d > 30 else 1
        Q = lambda x, y: P(x, y, d)
        for side in (-1, 1):  # posts, two pixels thick up close
            cv.line(Q(side * 3.2, 9), Q(side * 2.9, -7), dash)
            if d < 12:
                cv.line(Q(side * 3.2 + side * 0.15 * d / 4, 9), Q(side * 2.9 + side * 0.15 * d / 4, -7), dash)
        cv.line(Q(-4.6, -7.6), Q(4.6, -7.6), dash)                                  # kasagi (top beam)
        cv.line(Q(-4.6, -7.6), Q(-5.1, -8.4), dash), cv.line(Q(4.6, -7.6), Q(5.1, -8.4), dash)  # kicked-up ends
        cv.line(Q(-4.3, -7.0), Q(4.3, -7.0), dash)
        cv.line(Q(-3.8, -5.2), Q(3.8, -5.2), dash)                                  # nuki (lower beam)
        cv.line(Q(0, -7.0), Q(0, -5.2), dash)
    return cv.image()


# ---------------------------------------------------------------- 2: 開 in 3D
def kanji_bitmap(ch='開', size=30):
    font = ImageFont.truetype('/System/Library/Fonts/ヒラギノ角ゴシック W6.ttc', size)
    im = Image.new('L', (size + 4, size + 4))
    from PIL import ImageDraw
    ImageDraw.Draw(im).text((2, 0), ch, font=font, fill=255)
    box = im.getbbox()
    im = im.crop(box)
    return {(r, c) for r in range(im.height) for c in range(im.width) if im.getpixel((c, r)) > 150}, im.width, im.height


KAI = kanji_bitmap()


def kai3d(f, n):
    cv, t = Canvas(), f / n * 2 * math.pi
    px, w, h = KAI
    yaw, pitch = 0.85 * math.sin(t), 0.25 * math.sin(2 * t + 1)
    sgn = 1 if math.cos(yaw) * math.cos(pitch) >= 0 else -1
    for r, c in px:
        edge_l, edge_r = (r, c - 1) not in px, (r, c + 1) not in px
        edge_u, edge_d = (r - 1, c) not in px, (r + 1, c) not in px
        for sr in (0.25, 0.75):
            for sc in (0.25, 0.75):
                x, y = c + sc - w / 2, r + sr - h / 2
                q = rot((x, y, -1.5), pitch, yaw, 0)                  # the face toward you: solid
                cv.splat(16 + q[0] * 1.05, 64 + q[1] * 1.4, q[2], 1.0)
                if (edge_l and sc < 0.5) or (edge_r and sc > 0.5) or (edge_u and sr < 0.5) or (edge_d and sr > 0.5):
                    for zz in (-0.75, 0, 0.75, 1.5):                   # side walls, only at stroke edges: dotted
                        q = rot((x, y, zz), pitch, yaw, 0)
                        cv.splat(16 + q[0] * 1.05, 64 + q[1] * 1.4, q[2], 0.3)
    return cv.image()


# ---------------------------------------------------------------- 3: paper lanterns
def lanterns(f, n):
    cv, t = Canvas(), f / n * 2 * math.pi
    for i, (x0, top, z0, size) in enumerate(((-7, 6, 30, 1.0), (8, 0, 10, 1.3), (-2, 60, -4, 1.6))):
        swing = 0.18 * math.sin(t + i * 2)
        spin = t + i
        cord = 18 * size
        hx, hy = x0 + math.sin(swing) * cord, top + math.cos(swing) * cord  # pendulum: hangs from (x0, top)
        c0, r0, _ = proj((x0, top - 64, z0), 64)
        c1, r1, _ = proj((hx, hy - 64, z0), 64)
        cv.line((c0, r0), (c1, r1), 1 if z0 < 20 else 2)
        R, Hh = 5 * size, 7 * size
        for ring in range(-3, 4):  # horizontal ribs of the paper
            yy = ring / 3 * Hh
            rr = R * math.sqrt(max(0, 1 - (yy / (Hh * 1.05)) ** 2))
            prev = None
            for m in range(25):
                a = m / 24 * 2 * math.pi
                p = (hx + rr * math.cos(a), hy + Hh + yy - 64, z0 + rr * math.sin(a))
                q = proj(p, 64)
                if prev:
                    cv.line(prev[:2], q[:2], 1 if math.sin(a) < 0.2 else 3)
                prev = q
        for m in range(6):  # seams running top to bottom, turning as it spins
            a = spin + m / 6 * 2 * math.pi
            if math.sin(a) > 0.15:
                continue  # back side hidden
            pts = []
            for s in range(9):
                yy = (s / 8 * 2 - 1) * Hh
                rr = R * math.sqrt(max(0, 1 - (yy / (Hh * 1.05)) ** 2))
                pts.append(proj((hx + rr * math.cos(a), hy + Hh + yy - 64, z0 + rr * math.sin(a)), 64)[:2])
            for a1, b1 in zip(pts, pts[1:]):
                cv.line(a1, b1, 2)
        for cap in (-1, 1):  # top and bottom caps
            c, r, _ = proj((hx, hy + Hh + cap * Hh - 64, z0), 64)
            cv.line((c - 2 * size, r), (c + 2 * size, r))
    return cv.image()


# ---------------------------------------------------------------- 4: origami crane
def crane(f, n):
    cv, t = Canvas(), f / n * 2 * math.pi
    flap = math.sin(t * 2)
    V = {
        'front': (0, 0, 4), 'back': (0, 0, -4), 'top': (0, 2, 0), 'belly': (0, -2.5, 0),
        'neck': (0, 9, 8), 'head': (0, 8, 10.5), 'tail': (0, 9, -9),
        'lw': (-13, 2 + 8 * flap, -1), 'rw': (13, 2 + 8 * flap, -1),
        'lr': (-1, 1.5, 0), 'rr': (1, 1.5, 0),
    }
    E = [('front', 'top'), ('top', 'back'), ('back', 'belly'), ('belly', 'front'), ('front', 'neck'), ('top', 'neck'),
         ('neck', 'head'), ('back', 'tail'), ('top', 'tail'), ('lr', 'lw'), ('front', 'lw'), ('back', 'lw'),
         ('rr', 'rw'), ('front', 'rw'), ('back', 'rw')]
    ang = (0.35 + 0.15 * math.sin(t), t * 0.5, 0)
    bob = 4 * math.sin(t * 2 + 1)
    P = {k: rot((x * 1.15, -y * 1.15, z * 1.15), *ang) for k, (x, y, z) in V.items()}
    for a, b in E:
        pa, pb = P[a], P[b]
        (c1, r1, _), (c2, r2, _) = proj(pa, 64 + bob), proj(pb, 64 + bob)
        cv.line((c1, r1), (c2, r2), 1 if (pa[2] + pb[2]) / 2 < 2 else 2)
    return cv.image()


# ---------------------------------------------------------------- 5: ball in a box
def ballbox(f, n):
    cv = Canvas()
    yaw = f / n * 2 * math.pi * 0.25 + 0.5
    BX, BY, BZ = 10, 44, 10
    corners = [(x, y, z) for x in (-BX, BX) for y in (-BY, BY) for z in (-BZ, BZ)]
    for i, a in enumerate(corners):
        for b in corners[i + 1:]:
            if sum(p != q for p, q in zip(a, b)) == 1:
                pa, pb = rot(a, 0.25, yaw, 0), rot(b, 0.25, yaw, 0)
                (c1, r1, _), (c2, r2, _) = proj(pa), proj(pb)
                cv.line((c1, r1), (c2, r2), 1 if (pa[2] + pb[2]) / 2 < 0 else 3)
    # the ball: bounces off the floor, drifting around the box (simulated from the start each frame)
    x, y, z, vx, vy, vz = -4.0, -30.0, 3.0, 0.55, 0.0, -0.4
    squash = 1.0
    for _ in range(f + 1):
        vy += 0.18
        x, y, z = x + vx, y + vy, z + vz
        squash = 1.0
        if y > BY - 4:
            y, vy, squash = BY - 4, -abs(vy) * 0.98, 0.6
        for attr in ('x', 'z'):
            v = x if attr == 'x' else z
            if abs(v) > BX - 4:
                if attr == 'x':
                    vx, x = -vx, math.copysign(BX - 4, x)
                else:
                    vz, z = -vz, math.copysign(BZ - 4, z)
    shadow = rot((x, BY, z), 0.25, yaw, 0)
    sc, sr, _ = proj(shadow)
    for dc in range(-3, 4):
        if dc % 2 == 0:
            cv.dot(sc + dc, sr)
    c, r, zz = proj(rot((x, y, z), 0.25, yaw, 0))
    for dr in range(-5, 6):
        for dc in range(-5, 6):
            ry = dr / (4 * squash) if squash < 1 else dr / 4
            rx = dc / (4 / squash) if squash < 1 else dc / 4
            d = rx * rx + ry * ry
            if d <= 1:
                light = 1 - (rx + 0.4) ** 2 - (ry + 0.4) ** 2  # lit from the upper left
                cv.splat(c + dc, r + dr, zz - 10, max(0.1, light))
    return cv.image()


# ---------------------------------------------------------------- 6: key heatmap
QWERTY = ['qwertyuiop', 'asdfghjkl;', 'zxcvbnm,./']
FREQ = dict(zip('etaoinshrdlcumwfgypbvkjxqz', [12.7, 9.1, 8.2, 7.5, 7.0, 6.7, 6.3, 6.1, 6.0, 4.3, 4.0, 2.8, 2.8, 2.4, 2.4,
                                                   2.2, 2.0, 2.0, 1.9, 1.5, 1.0, 0.8, 0.2, 0.2, 0.1, 0.1]))
FREQ.update({' ': 18, ',': 1.2, '.': 1.1, ';': 0.1, '/': 0.1})


def key_pos(ch):  # (half, row, col) on a Corne: 6 columns per half, the outer ones mods
    if ch == ' ':
        return 1, 3, 0
    for row, keys in enumerate(QWERTY):
        if ch in keys:
            i = keys.index(ch)
            return (0, row, i + 1) if i < 5 else (1, row, i - 5)
    return None


def heatmap(f, n):
    cv = Canvas()
    random.seed(11)
    letters, weights = list(FREQ), list(FREQ.values())
    counts = {key_pos(ch): int(FREQ[ch] * 40) for ch in FREQ}  # as if ~2,500 keys into a session
    flash = {}
    for g in range(f + 1):
        if TYPING[g % 200]:
            k = key_pos(random.choices(letters, weights)[0])
            counts[k] = counts.get(k, 0) + 1
            flash[k] = g
    top = max(counts.values(), default=1)
    for half in (0, 1):
        r0 = 18 + half * 52
        for row in range(4):
            cols = range(6) if row < 3 else ((3, 4, 5) if half == 0 else (0, 1, 2))
            for col in cols:
                k = (half, row, col)
                x, y = 1 + col * 5, r0 + row * 6 + (2 if row == 3 else 0)
                level = int(16 * (counts.get(k, 0) / top) ** 1.4)  # the most-used keys stand out
                lit = f - flash.get(k, -99) < 3
                for dy in range(5):
                    for dx in range(4):
                        edge = dy in (0, 4) or dx in (0, 3)
                        bay = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]][(y + dy) % 4][(x + dx) % 4]
                        if lit or edge or bay < level:
                            cv.dot(x + dx, y + dy)
    total = sum(counts.values())
    tiny_text(cv, f'{total:5d}', 112, 2)
    return cv.image()


# ---------------------------------------------------------------- 7: session stats
F35 = {  # 3x5 pixel font
    '0': '111101101101111', '1': '010110010010111', '2': '111001111100111', '3': '111001111001111', '4': '101101111001001',
    '5': '111100111001111', '6': '111100111101111', '7': '111001001010010', '8': '111101111101111', '9': '111101111001111',
    'K': '101101110101101', 'E': '111100110100111', 'Y': '101101010010010', 'S': '111100111001111', 'P': '111101111100100',
    'A': '010101111101101', 'W': '101101101111101', 'M': '101111111101101', 'T': '111010010010010', 'I': '111010010010111',
    'N': '110101101101101', 'G': '111100101101111', 'D': '110101101101110', ':': '000010000010000', ' ': '000000000000000',
    'H': '101101111101101', 'R': '110101110101101', 'U': '101101101101111', 'O': '111101101101111', 'B': '110101110101110',
}


def tiny_text(cv, s, top, left):
    for i, ch in enumerate(s):
        g = F35.get(ch, F35[' '])
        for k, bit in enumerate(g):
            if bit == '1':
                cv.dot(left + i * 4 + k % 3, top + k // 3)


def stats(f, n):
    cv = Canvas()
    keys = 12840 + sum(TYPING[:f + 1]) * 3
    peak = 96 if f < 100 else 104
    rows = [('KEYS', f'{keys:6d}'), ('PEAK', f'{peak:3d}'), ('WPM', ''), ('TYPED', '1:42'), ('HRS', '')]
    y = 8
    for label, val in [('KEYS', f'{keys}'), ('PEAK WPM', f'{peak}'), ('TYPED', '1:42')]:
        tiny_text(cv, label, y, 1)
        cv.line((0, y + 7), (31, y + 7), 2)
        # departure-board cells: each digit in a box; changed digits flip
        prev = f'{12840 + sum(TYPING[:f]) * 3}' if label == 'KEYS' else val
        for i, ch in enumerate(val):
            x, yy = 1 + i * 5, y + 11
            for dy in range(9):
                cv.dot(x - 1, yy + dy - 1), cv.dot(x + 4, yy + dy - 1)
            flipping = label == 'KEYS' and i < len(prev) and prev[i] != ch
            if flipping:
                cv.line((x, yy + 3), (x + 2, yy + 3))
            else:
                tiny_text(cv, ch, yy + 1, x)
        y += 36
    return cv.image()


# ---------------------------------------------------------------- 8: flock
random.seed(2)
BIRDS = [[random.uniform(4, 28), random.uniform(20, 108), random.uniform(-1, 1), random.uniform(-1, 1)] for _ in range(14)]


def flock(f, n):
    if f == 0:
        global FLOCK_STATE
        FLOCK_STATE = [b[:] for b in BIRDS]
    birds = FLOCK_STATE
    startle = TYPING[f % 200] and random.random() < 0.5
    sx, sy = random.uniform(4, 28), random.uniform(20, 108)
    for b in birds:
        cx = sum(o[0] for o in birds) / len(birds) - b[0]
        cy = sum(o[1] for o in birds) / len(birds) - b[1]
        ax = sum(o[2] for o in birds) / len(birds) - b[2]
        ay = sum(o[3] for o in birds) / len(birds) - b[3]
        sepx = sum((b[0] - o[0]) for o in birds if o is not b and abs(o[0] - b[0]) + abs(o[1] - b[1]) < 4)
        sepy = sum((b[1] - o[1]) for o in birds if o is not b and abs(o[0] - b[0]) + abs(o[1] - b[1]) < 4)
        b[2] += cx * 0.004 + ax * 0.05 + sepx * 0.06
        b[3] += cy * 0.002 + ay * 0.05 + sepy * 0.06
        if startle and abs(b[0] - sx) + abs(b[1] - sy) < 30:  # scatter away from the "noise"
            b[2] += (b[0] - sx) * 0.15
            b[3] += (b[1] - sy) * 0.1
        if b[0] < 3: b[2] += 0.3
        if b[0] > 28: b[2] -= 0.3
        if b[1] < 10: b[3] += 0.3
        if b[1] > 118: b[3] -= 0.3
        sp = math.hypot(b[2], b[3])
        lim = 2.2 if startle else 1.2
        if sp > lim:
            b[2], b[3] = b[2] / sp * lim, b[3] / sp * lim
        b[0] += b[2]
        b[1] += b[3]
    cv = Canvas()
    for x, y, vx, vy in birds:
        sp = math.hypot(vx, vy) or 1
        ux, uy = vx / sp, vy / sp
        wing = (f // 3 + int(x)) % 2  # wings flap
        cv.dot(round(x), round(y))
        cv.dot(round(x - ux * 1.5 - uy * (1 + wing)), round(y - uy * 1.5 + ux * (1 + wing)))
        cv.dot(round(x - ux * 1.5 + uy * (1 + wing)), round(y - uy * 1.5 - ux * (1 + wing)))
    return cv.image()


# ---------------------------------------------------------------- 9: life
def life(f, n):
    global GRID
    if f == 0:
        random.seed(9)
        GRID = {(random.randrange(W), random.randrange(H)) for _ in range(500)}
    if TYPING[f % 200]:  # every key seeds a glider somewhere
        c, r = random.randrange(2, W - 3), random.randrange(2, H - 3)
        GRID |= {(c + 1, r), (c + 2, r + 1), (c, r + 2), (c + 1, r + 2), (c + 2, r + 2)}
    if f % 2 == 0:
        counts = {}
        for c, r in GRID:
            for dc in (-1, 0, 1):
                for dr in (-1, 0, 1):
                    if dc or dr:
                        k = ((c + dc) % W, (r + dr) % H)
                        counts[k] = counts.get(k, 0) + 1
        GRID = {k for k, v in counts.items() if v == 3 or (v == 2 and k in GRID)}
    cv = Canvas()
    cv.px = set(GRID)
    return cv.image()


IDEAS = [
    ('torii.gif', torii, 240, 'Torii tunnel', 'Flying forward through an endless line of torii gates; the path bends slowly left, straightens, then bends right.'),
    ('kai3d.gif', kai3d, 100, '開 in 3D', 'A solid 開 slowly turning back and forth; the faces stay solid and the sides show dotted as it turns.'),
    ('lanterns.gif', lanterns, 100, 'Paper lanterns', 'Three lanterns at different depths, swaying on their cords and slowly turning.'),
    ('crane.gif', crane, 100, 'Origami crane', 'A wireframe paper crane flapping as it turns and bobs.'),
    ('ballbox.gif', ballbox, 120, 'Ball in a box', 'A shaded ball bouncing around a tall wireframe box, squashing on each bounce, with its shadow on the floor.'),
    ('heatmap.gif', heatmap, 200, 'Key heatmap', 'Your keyboard (QWERTY, both halves), each key shaded by how often you press it; keys flash as you type. Total at the bottom.'),
    ('stats.gif', stats, 200, 'Session stats', 'Keys pressed, peak WPM and time spent typing since you plugged in, on flip-board cells.'),
    ('flock.gif', flock, 200, 'Flock', 'Fourteen little birds swirling together; typing startles them and they regroup when you stop.'),
    ('life.gif', life, 200, 'Life', 'Game of Life: every key drops a glider in, so typing keeps the colony alive.'),
]

if __name__ == '__main__':
    for fn, anim, n, _, _ in IDEAS:
        ims = [anim(i, n) for i in range(n)]
        ims[0].save(HERE / fn, save_all=True, append_images=ims[1:], duration=50, loop=0)
        print('rendered', fn)
    (HERE / 'more.html').write_text(
        '<!doctype html><meta charset="utf-8"><title>More screen ideas</title><style>'
        'body{background:#111316;color:#e4e6ea;font:14px/1.4 -apple-system,sans-serif;margin:24px}'
        'main{display:flex;flex-wrap:wrap;gap:28px}figure{margin:0;width:176px}img{width:176px;border-radius:8px}'
        'figcaption{margin-top:8px;color:#9aa0aa}b{color:#e4e6ea}</style><h2>Right screen: more ideas</h2>'
        '<p>Python mockups (not firmware). The heatmap, stats, flock and life ones use simulated typing: '
        'bursts, a pause, more typing, then stop.</p><main>' +
        ''.join(f'<figure><img src="{f}"><figcaption><b>{t}</b><br>{d}</figcaption></figure>' for f, _, _, t, d in IDEAS) + '</main>')
