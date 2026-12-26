import glob, sys, unicodedata
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, '..'); import kai_anim as K
W, H = 32, 128
def ff(pattern):
    for d in ('/System/Library/Fonts/', '/System/Library/AssetsV2/'):
        for p in glob.glob(d + '**/*', recursive=True):
            if pattern in unicodedata.normalize('NFC', p): return p
    raise SystemExit('missing ' + pattern)
F = {
 'W1': ff('角ゴシック W1'), 'W3': ff('角ゴシック W3'), 'W6': ff('角ゴシック W6'), 'W9': ff('角ゴシック W9'),
 'mincho': ff('ヒラギノ明朝 ProN'), 'maru': ff('丸ゴ ProN W4'), 'klee': ff('Klee.ttc'), 'kyokasho': ff('Kyokasho.ttc'),
 'tsukushiB': ff('TsukushiBMaruGothic'), 'yumincho': ff('YuMincho.ttc'), 'osaka': ff('Osaka.ttf'),
}
KANA = 'ランドルフ'
def glyph(ch, font, size, idx=0, thresh=120, shear=0.0):
    f = ImageFont.truetype(F[font], size, index=idx)
    im = Image.new('L', (size * 3, size * 3), 0); ImageDraw.Draw(im).text((size // 2, size // 2), ch, font=f, fill=255)
    if shear: im = im.transform(im.size, Image.AFFINE, (1, shear, -shear * size * 1.5, 0, 1, 0), Image.BICUBIC)
    bw = im.point(lambda v: 255 if v > thresh else 0); im = bw.crop(bw.getbbox())
    return [[1 if im.getpixel((x, y)) else 0 for x in range(im.width)] for y in range(im.height)]
def scaled(g, s): return [[v for v in row for _ in range(s)] for row in g for _ in range(s)]
def dots(g): # LED board: each pixel becomes a 1px dot with a 1px gap
    out = [[0] * (len(g[0]) * 2) for _ in range(len(g) * 2)]
    for y, row in enumerate(g):
        for x, v in enumerate(row): out[y * 2][x * 2] = v
    return out
def column(glyphs, top=33, gap=4, cx=16):
    img = K.blank(); y = top
    for g in glyphs:
        left = cx - len(g[0]) // 2
        for gy, row in enumerate(g):
            for gx, v in enumerate(row):
                if v and 0 <= left + gx < W and 0 <= y + gy < H: img[y + gy][left + gx] = 1
        y += len(g) + gap
    return img
def chrome(img):  # synthwave chrome: thin horizontal cuts through the lower half of each letter
    for r in range(H):
        if r % 5 == 3:
            img[r] = [0] * W if r % 15 > 6 else img[r]
    return img
logo = K.LOGO
current = [[logo[r][:] if 33 <= r <= 118 else [0] * W for r in range(H)][r] for r in range(H)]
styles = [
 ('Chiikawa / echo / typing: keep logo kana', current),
 ('Train: LED dot board', column([dots(glyph(c, 'W6', 7, thresh=100)) for c in KANA], gap=3)),
 ('Synthwave: slanted chrome', chrome(column([glyph(c, 'W9', 15, shear=0.22) for c in KANA], gap=3))),
 ('Rain: blocky code', column([scaled(glyph(c, 'osaka', 7, thresh=100), 2) for c in KANA], gap=3)),
 ('Hanko: textbook brush', column([glyph(c, 'kyokasho', 17, idx=1) for c in KANA], gap=2)),
 ('Cassette: handwritten (Klee)', column([glyph(c, 'klee', 11, idx=1) for c in KANA], gap=4, top=40)),
 ("Chiikawa's day: rounded", column([glyph(c, 'tsukushiB', 15, idx=0) for c in KANA], gap=3)),
 ('Sakura: mincho', column([glyph(c, 'yumincho', 16, idx=2) for c in KANA], gap=2)),
 ('Lava: bubbly round', column([glyph(c, 'maru', 17, thresh=90) for c in KANA], gap=1)),
 ('Scope: thin vector', column([glyph(c, 'W1', 16, thresh=70) for c in KANA], gap=2)),
 ('Pachinko title: heavy pop', column([glyph(c, 'W9', 14) for c in KANA], gap=3)),
]
cells = []
for name, img in styles:
    im = K.to_image(img).crop((0, 26 * K.S, 32 * K.S + 16, 124 * K.S))
    lab = Image.new('RGB', (im.width, 40), (255, 255, 255)); d = ImageDraw.Draw(lab)
    words = name.split(': '); d.text((4, 4), words[0], fill=0); d.text((4, 20), words[1] if len(words) > 1 else '', fill=(90, 90, 90))
    col = Image.new('RGB', (im.width, im.height + 40), (255, 255, 255)); col.paste(lab, (0, 0)); col.paste(im, (0, 40)); cells.append(col)
sheet = Image.new('RGB', (len(cells) * (cells[0].width + 8), cells[0].height), (255, 255, 255))
for i, c in enumerate(cells): sheet.paste(c, (i * (c.width + 8), 0))
sheet.save('fonts.png')
import pickle; pickle.dump({n: i for n, i in styles}, open('styles.pkl', 'wb'))
