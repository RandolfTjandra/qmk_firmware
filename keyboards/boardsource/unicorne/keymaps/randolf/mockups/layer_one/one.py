"""Mockups: animating the big layer number on the left screen (layer 0's "1").
    ../../tools/.venv/bin/python one.py        (from this folder)
Writes one GIF per idea and one.html. Seated view, 32 wide x 128 tall.
"""
import math, re
from pathlib import Path
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
OLED_H = HERE.parents[4] / 'lib' / 'oled.h'
S, ON, OFF, BEZEL = 5, (220, 235, 255), (20, 24, 30), (10, 11, 14)
R0, R1, C0, C1 = 38, 65, 14, 25          # the "1" in layer 0 (seated rows / cols)
CR, CC = (R0 + R1) / 2, (C0 + C1) / 2    # its centre


def layer(n):
    arr = re.search(rf'layer{n}_img\[\]\s*=\s*\{{([^}}]*)\}}', OLED_H.read_text()).group(1)
    b = [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]{2}', arr)]
    # left screen: seated (r, c) = panel (x = 127 - r, y = c)
    return {(r, c) for r in range(128) for c in range(32) if b[(c >> 3) * 128 + 127 - r] >> (c & 7) & 1}


def digit_of(px):
    return {(r, c) for r, c in px if R0 <= r <= R1 and 8 <= c <= 30}


BASE = layer(0)
ONE = digit_of(BASE)
REST = BASE - ONE
DIGITS = [digit_of(layer(n)) for n in range(5)]  # 1..5 (layer n shows n + 1)


def frame(px):
    im = Image.new('RGB', (32 * S + 16, 128 * S + 16), BEZEL)
    d = ImageDraw.Draw(im)
    for r in range(128):
        for c in range(32):
            x, y = 8 + c * S, 8 + r * S
            d.rectangle([x, y, x + S - 2, y + S - 2], fill=ON if (r, c) in px else OFF)
    return im


def ease(t):
    t = min(max(t, 0), 1)
    return t * t * (3 - 2 * t)


def clip(px, r0=0, r1=127):
    return {(r, c) for r, c in px if r0 <= r <= r1 and 0 <= c < 32}


def transform(glyph, pr, pc, out_r, out_c, sx=1.0, sy=1.0, angle=0.0):
    """glyph pixels, pivot (pr, pc) moved to (out_r, out_c), scaled and rotated (inverse mapped)."""
    cos, sin = math.cos(angle), math.sin(angle)
    out = set()
    for r in range(128):
        for c in range(32):
            dy, dx = r + 0.5 - out_r, c + 0.5 - out_c
            ry, rx = dy * cos + dx * sin, -dy * sin + dx * cos  # undo the rotation
            sr, sc = pr + ry / sy, pc + rx / sx                # undo the scale
            if (math.floor(sr), math.floor(sc)) in glyph:
                out.add((r, c))
    return out


# ---- 3D tumble: floats up and turns freely around all three axes, then settles back
DEPTH = 4
BAYER4 = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def _voxels():
    """Surface points of the "1" extruded DEPTH deep, with each point's outward normal."""
    pts = []
    for r2 in range(R0 * 2, (R1 + 1) * 2):
        for c2 in range(C0 * 2, (C1 + 1) * 2):
            r, c = r2 / 2, c2 / 2
            if (int(r), int(c)) not in ONE:
                continue
            x, y = c + 0.25 - CC - 0.5, r + 0.25 - CR - 0.5
            for z in (-DEPTH / 2, DEPTH / 2):  # front and back faces
                pts.append((x, y, z, (0, 0, -1 if z < 0 else 1)))
            nx = ((int(r), int(c + 0.5)) not in ONE) - ((int(r), int(c - 0.5)) not in ONE)
            ny = ((int(r + 0.5), int(c)) not in ONE) - ((int(r - 0.5), int(c)) not in ONE)
            if nx or ny:  # edge of the glyph: the slab's side wall
                n = math.hypot(nx, ny)
                for k in range(1, DEPTH * 2):
                    pts.append((x, y, -DEPTH / 2 + k / 2, (nx / n, ny / n, 0)))
    return pts


VOX = _voxels()


def _rot(v, yaw, pitch, roll):
    x, y, z = v
    x, z = x * math.cos(yaw) + z * math.sin(yaw), -x * math.sin(yaw) + z * math.cos(yaw)      # around vertical
    y, z = y * math.cos(pitch) - z * math.sin(pitch), y * math.sin(pitch) + z * math.cos(pitch)  # around horizontal
    x, y = x * math.cos(roll) - y * math.sin(roll), x * math.sin(roll) + y * math.cos(roll)    # in the screen plane
    return x, y, z


def tumble(t):
    yaw = 2 * math.pi * ease(t / 0.9)
    pitch = 2 * math.pi * ease((t - 0.08) / 0.8)
    roll = 0.9 * math.sin(2 * math.pi * ease(t)) * (1 - t)
    lift = 14 * math.sin(math.pi * ease(t)) + 1.5 * math.sin(6 * math.pi * t) * math.sin(math.pi * t)  # float + bob
    depth, light = {}, {}
    for x, y, z, n in VOX:
        X, Y, Z = _rot((x, y, z), yaw, pitch, roll)
        key = (math.floor(CR + 0.5 + Y - lift), math.floor(CC + 0.5 + X))
        if key not in depth or Z < depth[key]:  # nearest surface wins
            depth[key] = Z
            light[key] = abs(_rot(n, yaw, pitch, roll)[2])  # how squarely it faces you
    out = set()
    for (r, c), L in light.items():
        level = 16 if L > 0.75 else 9 if L > 0.45 else 5 if L > 0.2 else 2
        if BAYER4[r % 4][c % 4] < level:
            out.add((r, c))
    return clip(out)


# ---- flat 360-degree rotation
def rotate(t):
    return transform(ONE, CR + 0.5, CC + 0.5, CR + 0.5, CC + 0.5, angle=ease(t) * 2 * math.pi)


# ---- odometer: the number rolls through 2, 3, 4, 5 like a reel and lands back on 1
PITCH = 34


def back_out(t):  # decelerates, overshoots a little, settles
    t = min(max(t, 0), 1)
    s = 1.4
    t -= 1
    return 1 + t * t * ((s + 1) * t + s)


def odometer(t):
    seq = DIGITS + [DIGITS[0]]
    pos = back_out(t) * 5 * PITCH
    speed = abs(back_out(min(t + 0.02, 1)) - back_out(t)) * 5 * PITCH
    out = set()
    for i, g in enumerate(seq):
        off = i * PITCH - pos
        for r, c in g:
            rr = r + off
            out.add((round(rr), c))
            if speed > 3:  # motion streak while it's spinning fast
                for k in range(1, min(int(speed / 2), 5)):
                    if (r + k) % 2 == 0:
                        out.add((round(rr + k), c))
    return clip(out, R0 - 2, R1 + 2)


# ---- jump: crouches, leaps with a front flip, lands with a squash and a wobble
def jump(t):
    pr, pc = R1 + 1, CC + 0.5  # pivot: bottom centre (stays on the floor when squashing)
    sx = sy = 1.0
    h = angle = 0.0
    if t < 0.15:      # crouch
        e = ease(t / 0.15)
        sy, sx = 1 - 0.3 * e, 1 + 0.2 * e
    elif t < 0.6:     # airborne: up 22 rows and a full front flip
        u = (t - 0.15) / 0.45
        h = 22 * math.sin(math.pi * u)
        sy = 1 + 0.15 * (1 - math.sin(math.pi * u))
        sx = 1 / sy
        angle = 2 * math.pi * ease(u)
    elif t < 0.72:    # land: squash
        e = 1 - ease((t - 0.6) / 0.12)
        sy, sx = 1 - 0.35 * e, 1 + 0.3 * e
    else:             # wobble out
        u = (t - 0.72) / 0.28
        w = 0.12 * math.sin(u * 3 * math.pi) * (1 - u)
        sy, sx = 1 + w, 1 - w
    if angle:  # flip about the glyph's centre while in the air
        mid = R1 + 1 - h - (R1 + 1 - R0) * sy / 2
        return transform(ONE, CR + 0.5, pc, mid, pc, sx, sy, angle)
    return transform(ONE, pr, pc, R1 + 1 - h, pc, sx, sy)


# ---- tile wave: the number is a grid of 4x4 tiles that flip over in a diagonal wave
TILE = 4


def tiles(t):
    out = set()
    rows, cols = (R1 - R0 + 1) // TILE, (C1 - C0 + 1) // TILE
    for tr in range(rows):
        for tc in range(cols):
            delay = (tr + tc) / (rows + cols - 2) * 0.55
            p = ease((t - delay) / 0.4)
            a = p * 2 * math.pi
            cos = math.cos(a)
            r0, c0 = R0 + tr * TILE, C0 + tc * TILE
            mid = c0 + TILE / 2 - 0.5
            lift = round(2 * math.sin(math.pi * p))  # tiles pop up a little as they turn
            for r in range(r0, r0 + TILE):
                for c in range(c0, c0 + TILE):
                    if (r, c) not in ONE:
                        continue
                    if cos < 0 and (r + c) % 2:  # back of the tile: dotted
                        continue
                    out.add((r - lift, round(mid + (c - mid) * cos)))
    return out


# ---- 3D printer: a scan wipes the number away, then a print head rebuilds it row by row
def printer(t):
    out = set()
    rail = R0 - 6
    if t < 0.12:  # scan line sweeps down, erasing
        scan = R0 + (R1 - R0 + 1) * ease(t / 0.12)
        out |= {(r, c) for r, c in ONE if r > scan}
        out |= {(round(scan), c) for c in range(C0 - 2, C1 + 3)}
        return out
    if t > 0.94:  # done: head parks
        return set(ONE) | {(rail, c) for c in range(C0 - 3, C1 + 4, 2)}
    rows = list(range(R1, R0 - 1, -1))  # bottom up
    prog = (t - 0.12) / 0.82 * len(rows)
    k = min(int(prog), len(rows) - 1)
    u = prog - k
    for i, r in enumerate(rows[:k]):
        out |= {(r, c) for c in range(C0, C1 + 1) if (r, c) in ONE}
    r = rows[k]
    span = list(range(C0, C1 + 1)) if k % 2 == 0 else list(range(C1, C0 - 1, -1))  # back and forth
    done = span[:int(u * len(span)) + 1]
    out |= {(r, c) for c in done if (r, c) in ONE}
    hc = done[-1]
    out |= {(r - 1, hc), (r - 2, hc - 1), (r - 2, hc), (r - 2, hc + 1), (r - 3, hc - 1), (r - 3, hc), (r - 3, hc + 1)}  # nozzle
    out |= {(rr, hc) for rr in range(rail + 1, r - 3)}                       # arm up to the rail
    out |= {(rail, c) for c in range(C0 - 3, C1 + 4)}                        # gantry rail
    return clip(out)


# ---- the title under the number ("MAIN"): letters are 5x7 at rows 74-80
T0, T1 = 74, 80


def letters(px):
    """Title pixels split into letters: [(pixels, first col, last col)], left to right."""
    t = {(r, c) for r, c in px if T0 <= r <= T1}
    cols = sorted({c for _, c in t})
    runs, start = [], cols[0]
    for i, c in enumerate(cols):
        if i + 1 == len(cols) or cols[i + 1] > c + 1:
            runs.append(({p for p in t if start <= p[1] <= c}, start, c))
            if i + 1 < len(cols):
                start = cols[i + 1]
    return runs


TITLE = {(r, c) for r, c in BASE if T0 <= r <= T1}
LETTERS = letters(BASE)
SPARE = [lt for n in range(1, 5) for lt in letters(layer(n))]  # E X  N A V  N U M  F U N C


def wave(t):  # letters hop up one after another, like a stadium wave
    out = set()
    for i, (px, _, _) in enumerate(LETTERS):
        p = min(max((t - i * 0.14) / 0.45, 0), 1)
        dy = round(-7 * math.sin(math.pi * p))
        out |= {(r + dy, c) for r, c in px}
    return out


def typewriter(t):  # deleted right to left with a block cursor, then typed back in
    n, out = len(LETTERS), set()
    if t < 0.4:
        shown = n - int(t / 0.4 * (n + 1))
    elif t < 0.55:
        shown = 0
    else:
        shown = min(n, int((t - 0.55) / 0.4 * (n + 1)))
    for px, _, _ in LETTERS[:max(shown, 0)]:
        out |= px
    if t < 0.97 and int(t * 40) % 4 < 3:  # blinking block cursor at the end of the text
        c = LETTERS[shown - 1][2] + 2 if shown > 0 else LETTERS[0][1]
        out |= {(r, cc) for r in range(T0, T1 + 1) for cc in range(c, c + 4) if cc < 32}
    return out


def splitflap(t):  # each letter clatters through other letters like a departure board
    out = set()
    for i, (px, c0, c1) in enumerate(LETTERS):
        p = (t - i * 0.08) / 0.6
        if p <= 0 or p >= 1:
            out |= px
            continue
        k = int(p * 9)
        sub = (p * 9) % 1
        spx, s0, s1 = SPARE[(k * 7 + i * 3) % len(SPARE)]
        mid = (c0 + c1) / 2 - (s0 + s1) / 2
        glyph = {(r, round(c + mid)) for r, c in spx}
        if sub < 0.35:  # the flap falling: only the bottom half, with the hinge line
            glyph = {(r, c) for r, c in glyph if r >= T0 + 3} | {(T0 + 3, c) for c in range(c0, c1 + 1)}
        out |= glyph
    return out


def flips(t):  # each letter turns over in sequence (dotted on its back)
    out = set()
    for i, (px, c0, c1) in enumerate(LETTERS):
        p = ease((t - i * 0.15) / 0.45)
        cos = math.cos(p * 2 * math.pi)
        mid = (c0 + c1) / 2
        for r, c in px:
            if cos < 0 and (r + c) % 2:
                continue
            out.add((r, round(mid + (c - mid) * cos)))
    return out


def combo(t):  # the number tumbles while the title waves
    return tumble(t) | wave(min(t * 1.4, 1))


IDEAS = [  # (file, anim, frames, title, description)
    ('odometer.gif', odometer, 40, 'Odometer', 'Rolls through 2, 3, 4, 5 like a reel, streaking at speed, and lands back on 1 with a little overshoot.'),
    ('jump.gif', jump, 44, 'Jump + flip', 'Crouches, leaps up with a front flip, lands with a squash and wobbles to a stop.'),
    ('tiles.gif', tiles, 40, 'Tile wave', 'Made of 4x4 tiles that flip over in a diagonal wave, popping up as they turn.'),
    ('printer.gif', printer, 72, '3D printer', 'A scan line wipes it away, then a print head on a rail rebuilds it bottom-up, row by row.'),
    ('tumble.gif', tumble, 64, '3D tumble', 'Floats up as a solid block and tumbles around all three axes, faces turned toward you solid, sides shaded, then settles back down.'),
    ('rotate.gif', rotate, 36, 'Rotate 360°', 'Spins flat, once around.'),
    ('t_wave.gif', wave, 34, 'Title: wave', 'The letters hop up one after another, like a stadium wave.'),
    ('t_type.gif', typewriter, 50, 'Title: retype', 'Deleted right to left with a blinking block cursor, then typed back in.'),
    ('t_flap.gif', splitflap, 40, 'Title: departure board', 'Each letter clatters through other letters (from your layer names) and lands back.'),
    ('t_flip.gif', flips, 36, 'Title: letter flip', 'Each letter turns over in sequence, dotted on its back.'),
    ('combo.gif', combo, 64, 'Together', 'Example of both at once: the number tumbles while the title waves.'),
]


TITLE_ANIMS = {wave, typewriter, splitflap, flips}


def still_part(anim):
    if anim is combo:
        return BASE - ONE - TITLE
    return BASE - TITLE if anim in TITLE_ANIMS else REST


def render(fn, anim, frames):
    hold = [frame(BASE)] * 14
    ims = hold + [frame(still_part(anim) | anim(i / (frames - 1))) for i in range(frames)] + hold
    ims[0].save(HERE / fn, save_all=True, append_images=ims[1:], duration=50, loop=0)


if __name__ == '__main__':
    for fn, anim, n, _, _ in IDEAS:
        render(fn, anim, n)
    (HERE / 'one.html').write_text(
        '<!doctype html><meta charset="utf-8"><title>Layer number animations</title><style>'
        'body{background:#111316;color:#e4e6ea;font:14px/1.4 -apple-system,sans-serif;margin:24px}'
        'main{display:flex;flex-wrap:wrap;gap:28px}figure{margin:0;width:176px}img{width:176px;border-radius:8px}'
        'figcaption{margin-top:8px;color:#9aa0aa}b{color:#e4e6ea}.new{color:#5fd38d;font-size:12px}</style>'
        '<h2>Left screen: animating the layer number</h2>'
        '<p>Each plays once, then holds. The WPM graph and mod icons are left out.</p><main>' +
        ''.join(f'<figure><img src="{f}"><figcaption><b>{t}</b>{" <span class=new>new</span>" if i >= 6 else ""}<br>{d}</figcaption></figure>'
                for i, (f, _, _, t, d) in enumerate(IDEAS)) + '</main>')
    for old in ('shatter.gif', 'spin3d.gif'):
        (HERE / old).unlink(missing_ok=True)
    print('wrote', HERE / 'one.html')
