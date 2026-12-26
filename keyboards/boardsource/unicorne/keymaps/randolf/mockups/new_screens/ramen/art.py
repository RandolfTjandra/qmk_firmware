"""Builds the still ramen bowl (bowl + toppings) as row bitmaps and writes art.h (+ art.txt to eyeball).
Grid chars: '#' lit, '.' opaque dark (hides steam behind it), ' ' transparent.
Run from this folder: ../../../tools/.venv/bin/python -I art.py"""
from math import sqrt
from pathlib import Path
W, H, TOP = 32, 128, 58
g = [[' '] * W for _ in range(H)]
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
def ok(r, c): return 0 <= r < H and 0 <= c < W
def put(r, c, ch):
    if ok(r, c): g[r][c] = ch
def dith(r, c, lv): return BAYER[r & 3][c & 3] < lv

def ellipse_pts(cy, cx, ry, rx, cut=999):
    for r in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for c in range(int(cx - rx) - 1, int(cx + rx) + 2):
            d = ((r - cy) / ry) ** 2 + ((c - cx) / rx) ** 2
            if d <= 1 and r <= cut: yield r, c, d
def item(pts_fn, paint):
    """Paint a topping: clear a 1-px dark border around it first so it separates from what's behind."""
    pts = list(pts_fn())
    inside = {(r, c) for r, c, _ in pts}
    for r, c in inside:
        for dr in (-1, 0, 1):
            for dc in (-1, 0, 1):
                if ok(r + dr, c + dc) and (r + dr, c + dc) not in inside and g[r + dr][c + dc] != ' ': g[r + dr][c + dc] = '.'
    for r, c, d in pts:
        edge = any((r + dr, c + dc) not in inside for dr, dc in ((1, 0), (-1, 0), (0, 1), (0, -1)))
        put(r, c, paint(r, c, d, edge))

RIM, RY, RX, CX = 86, 3.2, 15.5, 15.5   # rim ellipse
def lip_row(c): return RIM + RY * sqrt(max(0.0, 1 - ((c - CX) / RX) ** 2))
def back_row(c): return RIM - RY * sqrt(max(0.0, 1 - ((c - CX) / RX) ** 2))

# broth (the inside of the rim ellipse) + back rim edge
for r, c, d in ellipse_pts(RIM, CX, RY, RX):
    put(r, c, '.')
for c in range(W):
    put(int(round(back_row(c))), c, '#')

# nori sheet, back left, leaning a little
def nori_pts():
    for r in range(61, 85):
        lean = (85 - r) // 12
        for c in range(3 + lean, 10 + lean): yield r, c, 0
item(nori_pts, lambda r, c, d, e: '#' if e or dith(r, c, 4) else '.')
# chashu (pork slice), back right: outline, a fat layer arc and marbling
item(lambda: ellipse_pts(75.5, 24.5, 8.5, 5.6, cut=85),
     lambda r, c, d, e: '#' if e or (r < 75 and 0.5 < d < 0.68) or (r >= 75 and dith(r, c, 3)) else '.')
# soft-boiled egg half, cut face towards us: white with a jammy yolk
def egg(r, c, d, e):
    yd = ((r - 79.5) / 3.4) ** 2 + ((c - 14.5) / 3.0) ** 2
    if yd <= 1: return '#' if dith(r, c, 4 if yd < 0.45 else 9) else '.'
    return '#'
item(lambda: ellipse_pts(79, 14.5, 7, 5.6, cut=87), egg)
# naruto slice in front: white disc, wavy edge, a dark spiral
SPIRAL = {(84, 24), (83, 24), (83, 25), (84, 26), (85, 26), (85, 25), (85, 24), (85, 23), (84, 22), (83, 22), (82, 23)}
def naruto(r, c, d, e):
    if (r, c) in SPIRAL: return '.'
    if e and (r + c) % 3 == 0: return '.'
    return '#'
item(lambda: ellipse_pts(84, 24.5, 3.4, 4.8, cut=89), naruto)
# noodles + scallion rings peeking out of the broth
for c in range(W):  # broth is dark: clear anything inside the bowl below the surface line
    for r in range(int(round(back_row(c))) + 1, int(round(lip_row(c))) + 1):
        if r >= 87 or (c < 9 or c > 28) and r > 84: g[r][c] = '.'
for c in range(1, 31):  # a curly noodle line just behind the front lip
    r = int(round(lip_row(c))) - 1 - ((c // 2) % 2)
    if g[r][c] == '.': g[r][c] = '#'

# bowl body
BOT = 110
def hw(r):
    t = (r - RIM) / (BOT - RIM + 4)
    return 15.5 * sqrt(max(0.0, 1 - t * t))
for r in range(RIM + 1, BOT + 1):
    h = hw(r)
    if r < lip_row(CX): continue
    l, rr = int(round(CX - h + 0.01)), int(round(CX + h - 0.01))
    for c in range(l, rr + 1):
        if r <= lip_row(c): continue
        x = (c - CX) / max(h, 1)
        put(r, c, '#' if r > RIM + 11 and dith(r, c, int(max(0, (x - 0.25) * 9))) else '.')   # rounded shading on the right
    put(r, l, '#'); put(r, rr, '#')
    if r == BOT:
        for c in range(l, rr + 1): put(r, c, '#')
# front lip
for c in range(W):
    put(int(round(lip_row(c))), c, '#')
# pattern band: lit stripe with a dark key pattern cut into it
B0 = RIM + 5
TILE = ["        ",
        " ...... ",
        " .##### ",
        " .#.... ",
        " .#.##. ",
        "        "]
for k in range(6):
    r = B0 + k
    h = hw(r); l, rr = int(round(CX - h + 0.01)), int(round(CX + h - 0.01))
    for c in range(l, rr + 1):
        put(r, c, '.' if TILE[k][(c + 4) % 8] == '.' else '#')
# foot ring + table shadow
for r in range(BOT + 1, BOT + 4):
    for c in range(9, 23): put(r, c, '.')
    put(r, 9, '#'); put(r, 22, '#')
for c in range(9, 23): put(BOT + 3, c, '#')
for k, r in enumerate(range(BOT + 4, BOT + 7)):
    half = 14 - k * 3
    for c in range(W):
        if abs(c - 15.5) < half and k < 2 and dith(r, c, 5 - k * 2): put(r, c, '#')

art = [sum(1 << c for c in range(W) if g[r][c] == '#') for r in range(H)]
mask = [sum(1 << c for c in range(W) if g[r][c] != ' ') for r in range(H)]
here = Path(__file__).resolve().parent
with open(here / 'art.h', 'w') as f:
    f.write('// generated by art.py: ramen bowl. ART = lit pixels, MASK = opaque area (hides steam behind).\n')
    f.write(f'#define ART_TOP {TOP}\n#define BROTH_ROW {RIM}\n')
    for name, arr in (('ART', art), ('MASK', mask)):
        f.write(f'static const uint32_t {name}[{H - TOP}] = {{\n')
        for r in range(TOP, H): f.write(f'    0x{arr[r]:08x},\n')
        f.write('};\n')
(here / 'art.txt').write_text('\n'.join(f'{r:3d} ' + ''.join(g[r]) for r in range(TOP, H)) + '\n')
print('art.h written')
