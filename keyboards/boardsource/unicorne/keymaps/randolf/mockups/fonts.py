# Candidate fonts for "KAI" under 開, rendered 1-bit at real screen size (32x128 seated view).
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, str(Path(__file__).parent))
import kai_anim as K  # reuses the 開 strokes + 5x7 name + screen renderer

F = '/System/Library/Fonts/'; SF = F + 'Supplemental/'

def raster(text, font, px_h, thresh=110, track=0):
    """Rasterize text so its cap height is ~px_h pixels; returns rows of 0/1, trimmed."""
    font_path, index = font if isinstance(font, tuple) else (font, 0)
    f = size = None
    for size in range(6, 80):
        f = ImageFont.truetype(font_path, size, index=index)
        if f.getbbox('H')[3] - f.getbbox('H')[1] >= px_h: break
    w = sum(f.getbbox(ch)[2] + track for ch in text) + 10
    im = Image.new('L', (w, size * 2), 0); d = ImageDraw.Draw(im); x = 2
    for ch in text:
        d.text((x, 2), ch, font=f, fill=255); x += f.getlength(ch) + track
    bb = im.point(lambda v: 255 if v > thresh else 0).getbbox()
    im = im.crop(bb)
    return [[1 if im.getpixel((x, y)) > thresh else 0 for x in range(im.width)] for y in range(im.height)]

def blit(img, bm, top, cx=16):
    left = cx - len(bm[0]) // 2
    for y, row in enumerate(bm):
        for x, v in enumerate(row):
            if v and 0 <= left + x < 32 and 0 <= top + y < 128: img[top + y][left + x] = 1
    return top + len(bm)

def vertical(font, h, gap=4, top=60, **kw):
    def draw(img):
        y = top
        for ch in 'KAI': y = blit(img, raster(ch, font, h, **kw), y) + gap
    return draw

def horizontal(font, h, top=64, text='KAI', **kw):
    def draw(img):
        blit(img, raster(text, font, h, **kw), top)
    return draw

def current(img): K.draw_name(img)

def chunky(img):  # hand pixel: 5x7 glyphs at 3x width, 2x height... bold block
    for ch, y in zip('KAI', (60, 80, 100)):
        cols = K.font[ord(ch) * 6: ord(ch) * 6 + 5]
        for cx, col in enumerate(cols):
            for cy in range(7):
                if col >> cy & 1:
                    for a in range(3):
                        for b in range(2): img[y + cy * 2 + b][9 + cx * 3 + a] = 1

OPTIONS = [
    ('current 5x7', current),
    ('Futura bold', vertical((F + 'Futura.ttc', 2), 16)),
    ('Bodoni serif', vertical((SF + 'Bodoni 72.ttc', 0), 18)),
    ('DIN condensed', vertical(SF + 'DIN Condensed Bold.ttf', 22, gap=3, top=56)),
    ('Herculanum', vertical(SF + 'Herculanum.ttf', 17)),
    ('Copperplate wide', horizontal((SF + 'Copperplate.ttc', 1), 9, track=3)),
    ('Brush "Kai"', horizontal(SF + 'Brush Script.ttf', 14, text='Kai', top=62)),
    ('Snell "Kai"', horizontal((SF + 'SnellRoundhand.ttc', 1), 11, text='Kai', top=64)),
]

def main():
    ims = []
    for name, draw in OPTIONS:
        img = K.blank(); K.draw_strokes(img)
        try: draw(img)
        except Exception as e: print(name, 'failed', e); continue
        im = K.to_image(img)
        lab = Image.new('RGB', (im.width, 26), (255, 255, 255)); ImageDraw.Draw(lab).text((4, 6), name, fill=(0, 0, 0))
        col = Image.new('RGB', (im.width, im.height + 26), (255, 255, 255)); col.paste(lab, (0, 0)); col.paste(im, (0, 26))
        ims.append(col)
    sheet = Image.new('RGB', (sum(i.width + 12 for i in ims), ims[0].height), (255, 255, 255))
    x = 0
    for i in ims: sheet.paste(i, (x, 0)); x += i.width + 12
    sheet.save(Path(__file__).parent / 'kai_fonts.png'); print('ok', len(ims))

main()
