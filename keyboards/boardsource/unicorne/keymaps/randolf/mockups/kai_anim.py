# Concept previews for the 開 (Kai) boot animation, in the seated portrait view (32 wide x 128 tall).
import random, re, sys
from pathlib import Path
from PIL import Image

W, H = 32, 128
ROOT = Path(__file__).resolve().parents[6]
KM = ROOT / 'keyboards/boardsource/unicorne/keymaps/randolf'
OUT = Path(__file__).parent

# ---------- 開 as strokes (stroke order), each a list of (x, y) polyline points ----------
GY = 14  # top of the glyph
def P(*pts): return [(x, y + GY) for x, y in pts]
# 門: left half (strokes 1-4), right half (5-8); 开 (9-12)
STROKES = [
    ('L', P((3, 1), (3, 31))),                    # 1 left post
    ('L', P((3, 1), (13, 1), (13, 12))),          # 2 top + side of left box
    ('L', P((4, 6), (12, 6))),                    # 3 inner bar
    ('L', P((4, 12), (12, 12))),                  # 4 bottom bar
    ('R', P((18, 1), (18, 12))),                  # 5 right box, left side
    ('R', P((18, 1), (28, 1), (28, 31), (25, 29))),  # 6 top + long right post with hook
    ('R', P((19, 6), (27, 6))),                   # 7 inner bar
    ('R', P((19, 12), (27, 12))),                 # 8 bottom bar
    ('K', P((9, 17), (22, 17))),                  # 9 开 top bar
    ('K', P((7, 22), (24, 22))),                  # 10 开 long bar
    ('K', P((13, 17), (13, 24), (12, 27), (9, 30))),  # 11 丿 sweep
    ('K', P((19, 17), (19, 30))),                 # 12 丨
]

def line_pts(a, b):
    (x0, y0), (x1, y1) = a, b
    n = max(abs(x1 - x0), abs(y1 - y0), 1)
    return [(round(x0 + (x1 - x0) * i / n), round(y0 + (y1 - y0) * i / n)) for i in range(n + 1)]

def stroke_path(pts):
    out = []
    for a, b in zip(pts, pts[1:]):
        seg = line_pts(a, b)
        out += seg if not out else seg[1:]
    return out

def blank(): return [[0] * W for _ in range(H)]

def plot(img, x, y, thick=2):
    for dx in range(thick):
        for dy in range(thick):
            if 0 <= x + dx < W and 0 <= y + dy < H: img[y + dy][x + dx] = 1

def draw_strokes(img, which=None, upto=None, partial=None, dx=None):
    """which: set of parts; upto: draw strokes < upto fully; partial: (idx, frac); dx: {part: offset}"""
    for i, (part, pts) in enumerate(STROKES):
        if which and part not in which: continue
        path = stroke_path(pts)
        if upto is not None:
            if i > upto: continue
            if i == upto:
                if not partial: continue
                path = path[:max(1, int(len(path) * partial))]
        off = (dx or {}).get(part, 0)
        for x, y in path: plot(img, x + off, y)

# ---------- "KAI" from QMK's 5x7 font, stacked vertically, scale 2 ----------
font_src = (ROOT / 'drivers/oled/glcdfont.c').read_text()
font = [int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', font_src[font_src.index('{'):])]
def draw_char(img, ch, x0, y0, s=2):
    cols = font[ord(ch) * 6: ord(ch) * 6 + 5]
    for cx, col in enumerate(cols):
        for cy in range(7):
            if col >> cy & 1:
                for a in range(s):
                    for b in range(s):
                        img[y0 + cy * s + b][x0 + cx * s + a] = 1
NAME_Y = [62, 80, 98]
def draw_name(img, n=3):
    for ch, y in list(zip('KAI', NAME_Y))[:n]: draw_char(img, ch, 11, y)

# ---------- real right-screen logo, decoded to seated view ----------
def load_logo(name):
    src = (KM / f'{name}.h').read_text()
    body = src[src.index('{') + 1: src.rindex('}')]
    b = [int(v) for v in re.findall(r'\d+', body)]
    img = blank()
    for r in range(H):          # seat row r, col c = panel (x=r, y=31-c)
        for c in range(W):
            y = 31 - c
            if b[(y // 8) * 128 + r] >> (y % 8) & 1: img[r][c] = 1
    return img
LOGO = load_logo('randolf_logo_katakana')

def full_kai():
    img = blank(); draw_strokes(img); draw_name(img); return img

def dissolve(a, b, steps, rng):
    cells = [(x, y) for y in range(H) for x in range(W)]; rng.shuffle(cells)
    cur = [row[:] for row in a]; per = len(cells) // steps + 1; frames = []
    for i in range(steps):
        for x, y in cells[i * per:(i + 1) * per]: cur[y][x] = b[y][x]
        frames.append([row[:] for row in cur])
    return frames

# ---------- rendering ----------
S = 5  # screen pixel -> image pixels
ON, OFF, BEZEL = (215, 235, 255), (14, 16, 22), (40, 42, 48)
def to_image(img, bright=1.0):
    on = tuple(int(OFF[i] + (ON[i] - OFF[i]) * bright) for i in range(3))
    im = Image.new('RGB', (W * S + 16, H * S + 16), BEZEL)
    px = im.load()
    for y in range(H):
        for x in range(W):
            col = on if img[y][x] else OFF
            for a in range(S - 1):
                for b in range(S - 1):
                    px[8 + x * S + a, 8 + y * S + b] = col
    return im

def save(name, frames):  # frames: list of (img, ms[, bright])
    ims = [to_image(f[0], f[2] if len(f) > 2 else 1.0) for f in frames]
    ims[0].save(OUT / name, save_all=True, append_images=ims[1:], duration=[f[1] for f in frames], loop=0)
    print(name, len(frames), 'frames', sum(f[1] for f in frames), 'ms')

def outro(frames, rng):
    frames.append((full_kai(), 1800))
    frames += [(f, 40) for f in dissolve(full_kai(), LOGO, 14, rng)]
    frames.append((LOGO, 1500))

# ---------- 1: the gate opens ----------
def gate():
    rng = random.Random(1); fr = []
    def door_panels(img, off):  # closed doors: solid panels with a seam and two handles, hiding 开
        for part, x0, x1, hx in (('L', 6, 15, 13), ('R', 17, 26, 18)):
            for y in range(GY + 15, GY + 31):
                for x in range(x0, x1 + 1):
                    xx = x + off[part]
                    if 0 <= xx < W:
                        handle = x in (hx, hx + 1) and GY + 21 <= y <= GY + 24
                        img[y][xx] = 0 if handle else 1
    closed = blank(); draw_strokes(closed, {'L', 'R'}); door_panels(closed, {'L': 0, 'R': 0})
    fr.append((blank(), 300))
    for i in range(1, 9): fr.append((closed, 50, i / 8))          # gate fades in, closed
    fr.append((closed, 700))
    for i in range(1, 15):                                       # doors slide apart, 开 behind
        t = i / 14; e = t * t * (3 - 2 * t); d = round(e * 18)
        img = blank(); draw_strokes(img, {'K'})
        draw_strokes(img, {'L', 'R'}, dx={'L': -d, 'R': d}); door_panels(img, {'L': -d, 'R': d})
        fr.append((img, 45))
    k = blank(); draw_strokes(k, {'K'}); fr.append((k, 500))
    for i in range(1, 11):                                       # frame returns without doors -> 開
        d = round((1 - i / 10) ** 2 * 18)
        img = blank(); draw_strokes(img, {'K'}); draw_strokes(img, {'L', 'R'}, dx={'L': -d, 'R': d})
        fr.append((img, 40))
    base = blank(); draw_strokes(base)
    for n in range(1, 4):                                        # KAI appears
        img = [r[:] for r in base]; draw_name(img, n); fr.append((img, 220))
    outro(fr, rng); save('kai_1_gate.gif', fr)

# ---------- 3: brush stroke order ----------
def brush():
    rng = random.Random(3); fr = [(blank(), 400)]
    for i, (_, pts) in enumerate(STROKES):
        n = max(3, len(stroke_path(pts)) // 4)
        for s in range(1, n + 1):
            img = blank(); draw_strokes(img, upto=i, partial=s / n); fr.append((img, 30))
        img = blank(); draw_strokes(img, upto=i + 1 if i + 1 < len(STROKES) else None); fr.append((img, 90))
    base = blank(); draw_strokes(base); fr.append((base, 500))
    for n in range(1, 4):
        img = [r[:] for r in base]; draw_name(img, n); fr.append((img, 220))
    outro(fr, rng); save('kai_3_brush.gif', fr)

# ---------- 4: the screen opens its eyes (CRT power-on) ----------
def crt():
    rng = random.Random(4); fr = [(blank(), 400)]
    full = full_kai(); mid = H // 2
    for w in (4, 12, 24, 32, 32, 32):                            # a dot stretches into a line
        img = blank()
        for x in range((W - w) // 2, (W + w) // 2): img[mid][x] = 1
        fr.append((img, 45))
    for i in range(1, 17):                                       # the line opens up and down
        t = i / 16; h = round((1 - (1 - t) ** 3) * (H // 2))
        img = blank()
        for y in range(mid - h, mid + h + 1):
            if 0 <= y < H:
                for x in range(W): img[y][x] = full[y][x]
        for y in (mid - h, mid + h):                             # bright edges of the opening
            if 0 <= y < H and i < 16:
                for x in range(W): img[y][x] = 1
        fr.append((img, 40))
    inv = [[1 - v for v in r] for r in full]
    fr += [(inv, 60), (full, 120), (full, 50, 0.6), (full, 50)]  # brief flash as it settles
    outro(fr, rng); save('kai_4_crt.gif', fr)

if __name__ == '__main__':
    if 'still' in sys.argv:
        to_image(full_kai()).save(OUT / 'kai_still.png'); to_image(LOGO).save(OUT / 'logo_still.png')
    else:
        gate(); brush(); crt()
