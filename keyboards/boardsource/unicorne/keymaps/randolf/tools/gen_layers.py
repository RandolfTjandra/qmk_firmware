"""Generate the left (master) OLED layer screens: big layer number + short title.

Writes layer0_img .. layer4_img into keyboards/boardsource/lib/oled.h
(drawn by render_layer_state() in lib/oled.c).

Usage (from anywhere):
    python3 gen_layers.py --preview   # ASCII preview, changes nothing
    python3 gen_layers.py             # rewrite the arrays in lib/oled.h
Then rebuild: qmk compile -kb boardsource/unicorne -km randolf

Things to tweak:
    LAYERS  number + title per layer (title max 4 chars = 23px wide)
    XOFF    horizontal nudge; +4 looks centered on the physical screen
    TOP     row where the big number starts (upright view, 0 = top)
Adding a layer also needs a layerN_img array in oled.h and a case in oled.c.

Screen geometry: the panel is 128x32 but mounted vertically, so we draw in
an upright 32 wide x 128 tall grid and map upright (row r, col c) to panel
(x = 127 - r, y = c). Glyphs come from QMK's drivers/oled/glcdfont.c.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[6]  # qmk_firmware/
LAYERS = [('1', 'MAIN'), ('2', 'NAV'), ('3', 'NUM'), ('4', 'FUNC'), ('5', 'EX')]
XOFF = 4
TOP = 38
SCALE = 4  # big number = 5x7 font glyph scaled up (4 -> 20x28 px)
GAP = 8    # rows between number and title

W, H = 32, 128  # upright view of the vertical screen

font_src = (ROOT / 'drivers/oled/glcdfont.c').read_text()
font = [int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', font_src[font_src.index('{'):])]


def glyph(ch):  # 5x7 bitmap from the 6-column font, rows top->bottom
    cols = font[ord(ch) * 6: ord(ch) * 6 + 5]
    return [[(cols[c] >> r) & 1 for c in range(5)] for r in range(7)]


def make(num, label):
    g = [[0] * W for _ in range(H)]
    dg = glyph(num)
    dw, dh = 5 * SCALE, 7 * SCALE
    left = (W - dw) // 2 + XOFF
    for r in range(7):
        for c in range(5):
            if dg[r][c]:
                for dy in range(SCALE):
                    for dx in range(SCALE):
                        g[TOP + r * SCALE + dy][left + c * SCALE + dx] = 1
    tw = len(label) * 6 - 1
    tl = (W - tw) // 2 + XOFF
    tt = TOP + dh + GAP
    for i, ch in enumerate(label):
        lg = glyph(ch)
        for r in range(7):
            for c in range(5):
                if lg[r][c]:
                    g[tt + r][tl + i * 6 + c] = 1
    return g


def to_bytes(g):  # upright row r -> panel x = 127 - r, col c -> panel y
    b = [0] * 512
    for r in range(H):
        for c in range(W):
            if g[r][c]:
                x, y = 127 - r, c
                b[(y // 8) * 128 + x] |= 1 << (y % 8)
    return b


grids = [make(n, l) for n, l in LAYERS]

if '--preview' in sys.argv:
    for r in range(TOP - 8, TOP + 52):
        print('  '.join(''.join('#' if g[r][c] else '.' for c in range(W)) for g in grids))
    sys.exit()

p = ROOT / 'keyboards/boardsource/lib/oled.h'
s = p.read_text()
for i, g in enumerate(grids):
    b = to_bytes(g)
    lines = ',\n'.join('    ' + ', '.join(f'0x{v:02x}' for v in b[k:k + 16]) for k in range(0, 512, 16))
    s, n = re.subn(rf'(static const char PROGMEM layer{i}_img\[\] = \{{).*?(\}};)',
                   lambda m: m.group(1) + '\n' + lines + '\n' + m.group(2), s, flags=re.S)
    assert n == 1, f'layer{i}_img not found in {p}'
p.write_text(s)
print(f'wrote {len(grids)} layer screens to {p}')
