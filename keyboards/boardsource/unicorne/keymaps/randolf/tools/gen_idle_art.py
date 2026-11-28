"""Generate idle_art.h: font-based artwork for the right screen's idle screens.

Images are stored "upright" (the view from your seat, 32 wide x 128 tall) as one
uint32_t per row, bit c = column c (0 = left). idle_screens.c draws from these.

Needs Pillow and macOS's Hiragino fonts:
    python3 -m venv /tmp/venv && /tmp/venv/bin/pip install pillow
    /tmp/venv/bin/python tools/gen_idle_art.py
The katakana for the echo / train / rain / reactive screens come from the logo
(randolf_logo_katakana.h) at runtime, so they're not in here.
"""
import random
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).resolve().parents[1] / 'idle_art.h'
W, H = 32, 128
FONTS = '/System/Library/Fonts/'
KANA = 'ランドルフ'


def blank():
    return [[0] * W for _ in range(H)]


def rows_c(name, img, comment):
    vals = [sum(1 << c for c in range(W) if img[r][c]) for r in range(len(img))]
    body = ',\n'.join('    ' + ', '.join('0x%08X' % v for v in vals[i:i + 4]) for i in range(0, len(vals), 4))
    return f'// {comment}\nstatic const uint32_t {name}[{len(vals)}] = {{\n{body}\n}};\n'


# ---------------- neon sign: hollow tubes of bold kana in a rounded frame ----------------
def neon():
    font = FONTS + 'ヒラギノ角ゴシック W8.ttc'

    def glyph(ch, box=20, thresh=128):
        for size in range(10, 60):
            f = ImageFont.truetype(font, size)
            bb = f.getbbox(ch)
            if bb[2] - bb[0] > box or bb[3] - bb[1] > box:
                size -= 1
                break
        f = ImageFont.truetype(font, size)
        im = Image.new('L', (size * 2, size * 2), 0)
        ImageDraw.Draw(im).text((4, 4), ch, font=f, fill=255)
        bw = im.point(lambda v: 255 if v > thresh else 0)
        bb = bw.getbbox()
        pts = {(x - bb[0], y - bb[1]) for y in range(bb[1], bb[3]) for x in range(bb[0], bb[2]) if bw.getpixel((x, y))}
        return pts, bb[2] - bb[0], bb[3] - bb[1]

    def tube(pts):
        return {(x, y) for x, y in pts if not all((x + dx, y + dy) in pts for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))}

    chars, bands, y = blank(), [], 8
    for ch in KANA:
        pts, gw, gh = glyph(ch)
        ox, oy = 16 - gw // 2, y + (20 - gh) // 2
        rows = [yy + oy for _, yy in pts]
        bands.append((min(rows), max(rows)))
        for x, yy in tube(pts):
            chars[yy + oy][x + ox] = 1
        y += 23
    border = blank()
    x0, y0, x1, y1 = 1, 1, W - 2, H - 2
    for x in range(x0 + 2, x1 - 1):
        border[y0][x] = border[y1][x] = 1
    for yy in range(y0 + 2, y1 - 1):
        border[yy][x0] = border[yy][x1] = 1
    for x, yy in ((x0 + 1, y0 + 1), (x1 - 1, y0 + 1), (x0 + 1, y1 - 1), (x1 - 1, y1 - 1)):
        border[yy][x] = 1
    band_c = '// rows (first, last) of each neon kana\nstatic const uint8_t neon_bands[5][2] = {%s};\n' % ', '.join('{%d, %d}' % b for b in bands)
    return rows_c('neon_chars', chars, 'neon: ランドルフ as hollow tubes') + rows_c('neon_border', border, 'neon: sign frame') + band_c


# ---------------- hanko seal: kana cut out of a worn seal block ----------------
def hanko():
    font = FONTS + 'ヒラギノ角ゴシック W6.ttc'
    SX0, SX1, SY0, SY1 = 3, 28, 9, 118
    rng = random.Random(7)

    def kana(ch, size, thresh=120):
        f = ImageFont.truetype(font, size)
        im = Image.new('L', (size * 2, size * 2), 0)
        ImageDraw.Draw(im).text((size // 2, size // 2), ch, font=f, fill=255)
        im = im.crop(im.point(lambda v: 255 if v > thresh else 0).getbbox())
        return [[1 if im.getpixel((x, y)) > thresh else 0 for x in range(im.width)] for y in range(im.height)]

    img = blank()
    for y in range(SY0, SY1 + 1):
        for x in range(SX0, SX1 + 1):
            img[y][x] = 1
    for y in range(SY0 + 2, SY1 - 1):
        for x in (SX0 + 2, SX1 - 2):
            img[y][x] = 0
    for x in range(SX0 + 2, SX1 - 1):
        for y in (SY0 + 2, SY1 - 2):
            img[y][x] = 0
    top0, bot0 = SY0 + 5, SY1 - 5
    cell = (bot0 - top0 + 1) / len(KANA)
    for i, ch in enumerate(KANA):
        g = kana(ch, 23)
        if len(g) > cell - 2:
            g = kana(ch, 21)
        gh, gw = len(g), len(g[0])
        top, left = round(top0 + i * cell + (cell - gh) / 2), 16 - (gw + 1) // 2
        for y in range(gh):
            for x in range(gw):
                if g[y][x]:
                    img[top + y][left + x] = 0
    for y in range(SY0, SY1 + 1):          # worn edges
        for x in (SX0, SX1):
            if rng.random() < 0.18:
                img[y][x] = 0
    for x in range(SX0, SX1 + 1):
        for y in (SY0, SY1):
            if rng.random() < 0.18:
                img[y][x] = 0
    for _ in range(4):                     # chips
        y = rng.randint(SY0, SY1)
        x = SX0 if rng.random() < .5 else SX1
        for dy in range(rng.randint(2, 4)):
            if SY0 <= y + dy <= SY1:
                img[y + dy][x] = 0
                nx = x + (1 if x == SX0 else -1)
                img[y + dy][nx] = 0 if rng.random() < .5 else img[y + dy][nx]
    solid = [(x, y) for y in range(SY0 + 1, SY1) for x in range(SX0 + 1, SX1) if img[y][x]]
    for x, y in rng.sample(solid, len(solid) // 70):   # dry-ink speckles
        img[y][x] = 0
    # first press: blotchy patches without ink, which fill in as the ink settles
    blobs = [(rng.randint(SX0, SX1), rng.randint(SY0, SY1), rng.randint(3, 6)) for _ in range(7)]
    holes = blank()
    for y in range(H):
        for x in range(W):
            if img[y][x]:
                d = min(((x - bx) ** 2 + (y - by) ** 2) ** .5 / br for bx, by, br in blobs)
                if d < 1 and rng.random() < 0.85:
                    holes[y][x] = 1
    return rows_c('hanko_seal', img, 'hanko: the seal impression') + rows_c('hanko_holes', holes, 'hanko: pixels missing on the first press')


# ---------------- synthwave: the name in Hiragino W6, top of the screen ----------------
def synth():
    font = ImageFont.truetype(FONTS + 'ヒラギノ角ゴシック W6.ttc', 13)
    img, y = blank(), 6
    for ch in KANA:
        im = Image.new('L', (26, 26), 0)
        ImageDraw.Draw(im).text((2, 0), ch, font=font, fill=255)
        bw = im.point(lambda v: 255 if v > 120 else 0)
        g = bw.crop(bw.getbbox())
        left = 16 - g.width // 2
        for gy in range(g.height):
            for gx in range(g.width):
                if g.getpixel((gx, gy)):
                    img[y + gy][left + gx] = 1
        y += g.height + 3
    return rows_c('synth_name', img, 'synthwave: ランドルフ above the horizon')


# ---------------- train sign: 急行 badge (hand-cleaned) ----------------
KYUKO = [
    "..##..........#........",
    "..######.....##.######.",
    ".##..##.....##.........",
    "#########...#.#........",
    "#.......#....##########",
    ".########...###....##..",
    "........#...###....##..",
    ".########....##....##..",
    ".#.###..#....##....##..",
    "####.##.##...##....##..",
    "#.##..##.#...##....##..",
    "#..#####.#...##..###...",
]


def train():
    img = [[1 if ch == '#' else 0 for ch in r] + [0] * (W - len(r)) for r in KYUKO]
    return rows_c('train_kyuko', img, 'train: 急行 badge, 23x12 (cut out of an inverted plate)')


# ---------------- katakana rain: 13 tiny 5x5 glyphs ----------------
RAIN = '''
#####|...#.|..##.|..#..|.#...
.#...|#####|.#..#|.#..#|#..##
.#...|#####|..#..|#####|..#..
.####|.#..#|#..#.|...#.|.##..
#####|....#|....#|....#|#####
#.#.#|#.#.#|....#|...#.|.##..
####.|...#.|###..|...#.|####.
####.|.....|#####|...#.|.##..
.###.|.....|.....|.....|#####
.#...|.#...|.###.|.#...|.#...
...#.|#.#..|.#...|#.#..|...#.
#####|..#..|.###.|#.#.#|..#..
#...#|.#.#.|.....|..#..|.##..
'''


def rain():
    glyphs = [line.split('|') for line in RAIN.split() if line]
    vals = [[sum(1 << i for i, ch in enumerate(row) if ch == '#') for row in g] for g in glyphs]
    body = ',\n'.join('    {%s}' % ', '.join('0x%02X' % v for v in g) for g in vals)
    return f'// rain: tiny 5x5 katakana (bit c = column c)\nstatic const uint8_t rain_glyphs[{len(vals)}][5] = {{\n{body}\n}};\n'


# ---------------- neon timing: (frames of 50 ms, border, kana 0..4); 0 off, 1 lit, 2 half ----------------
def neon_steps():
    ON, OFF = [1] * 5, [0] * 5
    intro = [(12, 0, OFF)]                                  # dark
    for b in (1, 0, 1, 0, 0, 1):                            # frame sputters on
        intro.append((1, b, OFF))
    for i in range(5):                                      # each tube catches in turn
        st = [1] * i + [0] * (5 - i)
        for m in ((2, 0, 1, 0, 1) if i != 3 else (2, 0, 2, 0, 0, 1, 0, 1)):
            s = st[:]
            s[i] = m
            intro.append((1, 1, s))
    loop = [(36, 1, ON)]
    for m in (1, 0, 1, 1, 0, 2, 2, 1, 0, 0, 0, 0, 0, 0, 2, 0, 1, 0, 1):   # ド is a bad tube
        s = ON[:]
        s[2] = m
        loop.append((1, 1, s))
    loop.append((32, 1, ON))
    loop += [(1, 2, ON), (1, 2, [2] * 5), (2, 0, OFF)]       # brown-out...
    s = ON[:]
    s[4] = 0
    loop.append((3, 1, s))                                   # ...and フ is slow to come back
    for m in (1, 0, 2, 1):
        s = ON[:]
        s[4] = m
        loop.append((1, 1, s))
    loop.append((28, 1, ON))

    def table(name, steps):
        body = ', '.join('{%d, %d, %s}' % (n, b, ', '.join(map(str, k))) for n, b, k in steps)
        return f'static const uint8_t {name}[{len(steps)}][7] = {{{body}}};\n'
    return ('// neon timing: {frames of 50 ms, border, kana 0..4}; 0 off, 1 lit, 2 half (dithered)\n'
            + table('neon_intro', intro) + table('neon_loop', loop))


# ---------------- QMK 5x7 font, just the characters the train sign uses ----------------
LATIN = '0123456789:.ADEFLNOPRX'


def latin():
    src = (Path(__file__).resolve().parents[6] / 'drivers/oled/glcdfont.c').read_text()
    import re
    font = [int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', src[src.index('{'):])]
    body = ',\n'.join('    {%s} /* %s */' % (', '.join('0x%02X' % b for b in font[ord(ch) * 6: ord(ch) * 6 + 5]), ch) for ch in LATIN)
    return (f'// 5x7 font columns (bit y = row y) for the characters in latin_chars\n'
            f'static const char latin_chars[] = "{LATIN}";\nstatic const uint8_t latin5x7[{len(LATIN)}][5] = {{\n{body}\n}};\n')


# ---------------- small glyphs: cassette label, pachinko title and jackpot, cassette sides ----------------
def glyph_set(name, chars, size, font, thresh=120):
    f = ImageFont.truetype(font, size)
    gl = []
    for ch in chars:
        im = Image.new('L', (size * 3, size * 3), 0)
        ImageDraw.Draw(im).text((2, 2), ch, font=f, fill=255)
        bw = im.point(lambda v: 255 if v > thresh else 0)
        im = bw.crop(bw.getbbox())
        gl.append([sum(1 << x for x in range(im.width) if im.getpixel((x, y))) for y in range(im.height)] + [im.width])
    hmax = max(len(g) - 1 for g in gl)
    rows = ',\n'.join('    {%s}' % ', '.join('0x%04X' % v for v in g[:-1] + [0] * (hmax - len(g) + 1)) for g in gl)
    wh = ', '.join('{%d, %d}' % (g[-1], len(g) - 1) for g in gl)
    return (f'// {chars} at {size}px: rows (bit x = column x), then (width, height) per glyph\n'
            f'static const uint16_t {name}[{len(gl)}][{hmax}] = {{\n{rows}\n}};\n'
            f'static const uint8_t {name}_wh[{len(gl)}][2] = {{{wh}}};\n')


def main():
    parts = [neon(), neon_steps(), hanko(), synth(), train(), rain(), latin(),
             glyph_set('kana7', KANA, 7, FONTS + 'ヒラギノ角ゴシック W6.ttc'),
             glyph_set('oatari', '大当り', 12, FONTS + 'ヒラギノ角ゴシック W6.ttc'),
             glyph_set('zannen', '残念', 12, FONTS + 'ヒラギノ角ゴシック W6.ttc'),
             glyph_set('side_ab', 'AB', 9, FONTS + 'Supplemental/Futura.ttc')]
    OUT.write_text('#pragma once\n// Generated by tools/gen_idle_art.py -- edit that, not this.\n'
                   '// Upright images: one uint32_t per row (seated view), bit c = column c.\n'
                   '#include <stdint.h>\n\n' + '\n'.join(parts))
    print('wrote', OUT)


if __name__ == '__main__':
    main()
