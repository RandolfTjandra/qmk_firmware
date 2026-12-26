# GTA-vibe idle screen mockups (seated 32x128, 1-bit, 50 ms frames).
import math, random, sys
sys.argv = ['x']
exec(open('sheet.py').read().split('styles = [')[0])  # glyph(), column(), fonts, K
from PIL import Image, ImageDraw, ImageFont

BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
DIN = '/System/Library/Fonts/Supplemental/DIN Condensed Bold.ttf'


def blank(): return [[0] * W for _ in range(H)]
def put(img, c, r, v=1):
    if 0 <= c < W and 0 <= r < H: img[r][c] = v
def blit(img, g, top, left, v=1):
    for y, row in enumerate(g):
        for x, on in enumerate(row):
            if on: put(img, left + x, top + y, v)
def latin(text, h, font=DIN, thresh=110, track=0, maxw=30):
    g = _latin(text, h, font, thresh, track)
    while len(g[0]) > maxw and h > 5:
        h -= 1; g = _latin(text, h, font, thresh, track)
    return g
def _latin(text, h, font=DIN, thresh=110, track=0):
    for size in range(6, 60):
        f = ImageFont.truetype(font, size)
        if f.getbbox('H')[3] - f.getbbox('H')[1] >= h: break
    im = Image.new('L', (size * len(text) + 10, size * 2), 0); d = ImageDraw.Draw(im); x = 2
    for ch in text: d.text((x, 2), ch, font=f, fill=255); x += f.getlength(ch) + track
    bw = im.point(lambda v: 255 if v > thresh else 0); im = bw.crop(bw.getbbox())
    return [[1 if im.getpixel((x, y)) else 0 for x in range(im.width)] for y in range(im.height)]
def center(img, g, top, v=1): blit(img, g, top, 16 - len(g[0]) // 2, v)
def save(name, frames):
    ims = [K.to_image(f) for f in frames]
    ims[0].save(f'{name}.gif', save_all=True, append_images=ims[1:], duration=50, loop=0)
    picks = [int(len(frames) * f) for f in (0.08, 0.22, 0.36, 0.5, 0.64, 0.78, 0.92)]
    s = Image.new('RGB', (len(picks) * (ims[0].width + 6), ims[0].height), (255, 255, 255))
    for j, p in enumerate(picks): s.paste(ims[p], (j * (ims[0].width + 6), 0))
    s.save(f'{name}_sheet.png'); print(name, len(frames))
NAME_HEAVY = [glyph(c, 'W9', 11, shear=0.22) for c in KANA]  # slanted heavy kana for the GTA screens


def star(img, cx, cy, r, filled):
    pts = []
    for k in range(10):
        a = -math.pi / 2 + k * math.pi / 5; rr = r if k % 2 == 0 else r * 0.45
        pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
    def inside(x, y):
        n = False; j = len(pts) - 1
        for i in range(len(pts)):
            xi, yi = pts[i]; xj, yj = pts[j]
            if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi: n = not n
            j = i
        return n
    for y in range(int(cy - r - 1), int(cy + r + 2)):
        for x in range(int(cx - r - 1), int(cx + r + 2)):
            a = inside(x + .5, y + .5)
            if filled and a: put(img, x, y)
            elif not filled and a and not all(inside(x + .5 + dx, y + .5 + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))): put(img, x, y)


# ------------------------------------------------------------ 1. wanted: six stars
def wanted():
    frames = []
    for f in range(260):
        img = blank()
        # police light bar at the top: halves alternate in quick double-flashes
        ph = f % 12
        left_on, right_on = ph in (0, 2), ph in (6, 8)
        heat = 0
        if f < 120: heat = min(6, f // 18 + 1)          # stars climb
        elif f < 170: heat = 6                            # maxed out: stars flash
        else: heat = max(0, 6 - (f - 170) // 14)          # losing them: stars drain
        if heat:
            for c in range(2, 15):
                for r in range(3, 9): put(img, c, r, 1 if left_on else (1 if (r in (3, 8) or c in (2, 14)) else 0))
            for c in range(17, 30):
                for r in range(3, 9): put(img, c, r, 1 if right_on else (1 if (r in (3, 8) or c in (17, 29)) else 0))
            for c in range(15, 17): put(img, c, 5); put(img, c, 6)
        # six stars down the middle
        for i in range(6):
            cy = 20 + i * 13
            lit = i < heat
            if 120 <= f < 170 and lit and (f // 4) % 2: lit = False   # flashing at six stars
            star(img, 16, cy, 6, lit)
        # name, heavy and slanted
        y = 98
        for g in NAME_HEAVY[:2]:
            pass
        row = [glyph(c, 'W6', 7) for c in KANA]
        x = 16 - (sum(len(g[0]) for g in row) - 4) // 2
        for g in row: blit(img, g, 114, x); x += len(g[0]) - 1
        # sweeping headlight glare when hot
        if heat >= 4:
            pos = (f * 6) % 220 - 40
            for r in range(H):
                for c in range(W):
                    d = pos - (r - c)
                    if 0 <= d < 3 and not img[r][c] and BAYER[r & 3][c & 3] < 4: img[r][c] = 1
        frames.append(img)
    save('wanted', frames)


# ------------------------------------------------------------ 2. mission passed / wasted
def mission():
    MIS, PAS = latin('MISSION', 11), latin('PASSED', 11)
    WAS = latin('WASTED', 13)
    name = [glyph(c, 'W9', 11, shear=0.22) for c in KANA]
    frames = []
    for loop, outcome in enumerate(('pass', 'wasted')):
        for f in range(150):
            img = blank()
            for i, g in enumerate(name):  # name stacked down the lower part
                center(img, g, 66 + i * 12)
            if outcome == 'pass':
                if f >= 10:
                    s = max(1.0, 2.2 - (f - 10) * 0.3)  # slams in from big
                    stamp = blank(); center(stamp, MIS, 14); center(stamp, PAS, 29)
                    for c in range(1, 31): put(stamp, c, 11); put(stamp, c, 43)
                    for r in range(H):
                        for c in range(W):
                            sr = round(28 + (r - 28) / s); sc = round(16 + (c - 16) / s)
                            if 0 <= sr < H and 0 <= sc < W and stamp[sr][sc]: put(img, c + (1 if f in (14, 16) else 0), r)
                if f >= 22:  # cash counter rolls up
                    amt = min(25000, int((f - 22) ** 2 * 6))
                    center(img, latin('$' + format(amt, ','), 9, thresh=100), 50)
            else:
                # everything slowly drains to grey, then WASTED slams down
                lvl = max(2, 16 - f // 5)
                img = [[v if BAYER[r & 3][c & 3] < lvl else 0 for c, v in enumerate(row)] for r, row in enumerate(img)]
                if f >= 40:
                    box_t = 26
                    for r in range(box_t, box_t + 21):
                        for c in range(W): img[r][c] = 1 if f % 50 < 48 else 0
                    center(img, WAS, box_t + 4, 0)
            frames.append(img)
    save('mission', frames)


# ------------------------------------------------------------ 3. sunset drive
def drive():
    name = [glyph(c, 'W6', 7) for c in KANA]
    HOR = 44
    frames = []
    def palm(img, x, base, s, side):
        h = int(26 * s)
        for k in range(h):  # trunk, leaning outward
            put(img, int(x + side * k * k * 0.012 * s), base - k)
            if s > 0.6: put(img, int(x + side * k * k * 0.012 * s) + 1, base - k)
        tx, ty = int(x + side * h * h * 0.012 * s), base - h
        for a in (-160, -125, -55, -20):  # four drooping fronds
            ang = math.radians(a)
            for t in range(int(10 * s) + 2):
                put(img, int(tx + t * math.cos(ang)), int(ty + t * math.sin(ang) + t * t * 0.09))
    for f in range(240):
        img = blank()
        x = 16 - (sum(len(g[0]) for g in name)) // 2
        for g in name: blit(img, g, 4, x); x += len(g[0])
        # sun with gaps, sitting on the horizon
        for y in range(HOR - 14, HOR):
            gap = y > HOR - 9 and (y + f // 6) % 3 == 0
            if gap: continue
            for c in range(W):
                if (c - 15.5) ** 2 + (y - HOR + .5) ** 2 <= 13 ** 2: put(img, c, y)
        for c in range(W): put(img, c, HOR)
        # road: edges converging to the vanishing point, centre dashes rushing at you
        for r in range(HOR + 1, H):
            t = (r - HOR) / (H - HOR)
            put(img, int(15.5 - 2 - t * 17), r); put(img, int(16.5 + 2 + t * 17), r)
        for k in range(12):
            z = ((k - f * 0.12) % 12) + 0.6
            r0 = HOR + int(80 / z); r1 = HOR + int(80 / (z - 0.35))
            for r in range(max(HOR + 1, r0), min(H, r1)): put(img, 16, r)
        # palms coming toward you on both sides
        for k in range(4):
            z = ((k * 3 - f * 0.08) % 12) + 0.8
            s = 1.6 / z
            if s > 1.9 or s < 0.35: continue  # only once it's close enough to read
            base = HOR + int(80 / z)
            t = (base - HOR) / (H - HOR)
            for side, x0 in ((-1, 15.5 - 3 - t * 17 - 2 * s), (1, 16.5 + 3 + t * 17 + 2 * s)):
                if base < H + 40: palm(img, x0, base, s * 1.3, side)
        frames.append(img)
    save('drive', frames)


# ------------------------------------------------------------ 4. neon skyline
def skyline():
    rng = random.Random(4)
    buildings = []
    x = 0
    while x < W:
        w = rng.randint(4, 8); h = rng.randint(25, 60)
        buildings.append((x, w, h)); x += w + 1
    windows = {}
    for bx, bw, bh in buildings:
        for r in range(H - 12 - bh + 3, H - 14, 3):
            for c in range(bx + 1, bx + bw - 1, 2): windows[(c, r)] = rng.random() < 0.5
    tick = [glyph(c, 'W9', 7) for c in KANA]
    tw = sum(len(g[0]) + 2 for g in tick) + 14
    frames = []
    for f in range(240):
        img = blank()
        # stars
        for i in range(14):
            c, r = (i * 37) % 31, (i * 23) % 50 + 2
            if (f + i * 11) % 40 > 3: put(img, c, r)
        # buildings
        for bx, bw, bh in buildings:
            top = H - 12 - bh
            for r in range(top, H - 12):
                put(img, bx, r); put(img, bx + bw - 1, r)
            for c in range(bx, bx + bw): put(img, c, top)
            if bh > 50:  # antenna with a blinking light
                for r in range(top - 6, top): put(img, bx + bw // 2, r)
                if (f // 10) % 2: put(img, bx + bw // 2 - 1, top - 6); put(img, bx + bw // 2 + 1, top - 6)
        for (c, r), on in list(windows.items()):
            if rng.random() < 0.01: windows[(c, r)] = not on
            if windows[(c, r)]: put(img, c, r)
        # helicopter crossing with a searchlight sweeping the towers
        hx = (f * 0.25) % 50 - 9; hy = 14
        for c in range(int(hx) - 3, int(hx) + 4): put(img, c, hy)          # body
        for c in range(int(hx) - 5, int(hx) + 6): put(img, c, hy - 3 + 0)  # rotor
        put(img, int(hx) + 4, hy - 1); put(img, int(hx) - 4, hy + 1)
        ang = math.sin(f * 0.07) * 0.45
        for r in range(hy + 2, H - 12):
            spread = (r - hy) * 0.18
            cx = hx + (r - hy) * ang
            for c in range(int(cx - spread), int(cx + spread) + 1):
                if 0 <= c < W and BAYER[r & 3][c & 3] < (6 if abs(c - cx) < spread * 0.5 else 3): img[r][c] = 1 - img[r][c] if img[r][c] else 1
        # news ticker: inverted bar, name scrolling
        for r in range(H - 11, H):
            for c in range(W): img[r][c] = 1
        x = 32 - (f * 1) % tw
        for rep in range(3):
            xx = x + rep * tw
            for g in tick: blit(img, g, H - 9, xx, 0); xx += len(g[0]) + 2
        frames.append(img)
    save('skyline', frames)


for fn in (wanted, mission, drive, skyline): fn()
