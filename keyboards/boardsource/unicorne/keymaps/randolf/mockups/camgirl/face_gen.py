"""Draws the bigger sprites for art.py from simple shapes (build time only; the firmware gets bitmaps).
Kinds: ink (lit), hair (lit outline + checker inside), black. Symmetric ones are drawn, then the left half is mirrored.
"""
from PIL import Image, ImageDraw

INK, HAIR, BLACK = 1, 2, 3


class Pic:
    def __init__(s, w, h):
        s.w, s.h = w, h
        s.k = [[0] * w for _ in range(h)]

    def _mask(s, fn):
        m = Image.new('1', (s.w, s.h), 0)
        fn(ImageDraw.Draw(m))
        return m.load()

    def put(s, kind, fn):
        p = s._mask(fn)
        for r in range(s.h):
            for c in range(s.w):
                if not p[c, r]:
                    continue
                if kind == HAIR:  # outline where the shape ends
                    edge = any(not (0 <= c + dc < s.w and 0 <= r + dr < s.h) or not p[c + dc, r + dr] for dc, dr in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                    s.k[r][c] = INK if edge else HAIR
                else:
                    s.k[r][c] = kind

    def outline(s, fn):  # a filled shape drawn as just its outline (inside dark); it carries on past the picture's edges
        p = s._mask(fn)
        for r in range(s.h):
            for c in range(s.w):
                if p[c, r]:
                    edge = any((0 <= c + dc < s.w and 0 <= r + dr < s.h) and not p[c + dc, r + dr] for dc, dr in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                    s.k[r][c] = INK if edge else BLACK

    def mirror(s):
        for row in s.k:
            for c in range(s.w // 2):
                row[s.w - 1 - c] = row[c]

    def rows(s):
        return [''.join('#' if v == INK or (v == HAIR and (r + c) % 2 == 0) else '.' for c, v in enumerate(row)) for r, row in enumerate(s.k)]


# ---------------------------------------------------------------- the close-up
f = Pic(32, 72)
f.put(INK, lambda d: d.line([(13, 32), (13, 38)], 1))                     # neck
f.put(INK, lambda d: d.line([(13, 38), (6, 41), (2, 44), (0, 47)], 1))   # shoulder
f.put(INK, lambda d: d.line([(13, 38), (15, 44)], 1))                     # V neck
f.put(INK, lambda d: d.polygon([(15, 45), (12, 43), (11, 46), (12, 48)], outline=1))  # ribbon
f.put(INK, lambda d: d.line([(14, 47), (13, 51)], 1))
f.put(HAIR, lambda d: d.polygon([(1, 9), (3, 9), (4, 20), (5, 34), (5, 48), (4, 60), (2, 70), (1, 62), (0, 50), (0, 30), (0, 14)], fill=1))  # tail
f.put(HAIR, lambda d: d.ellipse((4, 0, 27, 30), fill=1))                  # head
f.put(HAIR, lambda d: d.polygon([(4, 12), (7, 12), (7, 27), (6, 33), (4, 26)], fill=1))  # side lock
f.put(BLACK, lambda d: d.polygon([(8, 13), (16, 13), (16, 31), (14, 31), (11, 29), (8, 24)], fill=1))  # face
f.put(INK, lambda d: d.line([(8, 25), (11, 28), (13, 30), (15, 31)], 1))  # jaw
f.put(HAIR, lambda d: d.polygon([(6, 5), (16, 5), (16, 13), (15, 14), (14, 12), (12, 17), (10, 13), (8, 16), (7, 13)], fill=1))  # bangs
f.put(INK, lambda d: d.line([(15, 1), (13, 8)], 1))                       # parting
f.put(BLACK, lambda d: d.rectangle((0, 2, 6, 9), fill=1))                 # bow
f.put(INK, lambda d: d.polygon([(0, 3), (3, 5), (3, 6), (0, 8)], outline=1))
f.put(INK, lambda d: d.polygon([(6, 3), (3, 5), (3, 6), (6, 8)], outline=1))
f.put(INK, lambda d: d.point((0, 71), 1))                                 # (the arm carries on down the screen)
f.mirror()
FACE = f.rows()

# ---------------------------------------------------------------- walking, full body (legs added in cg.c)
b = Pic(18, 23)
b.put(HAIR, lambda d: d.polygon([(1, 3), (3, 3), (3, 10), (2, 17), (0, 14), (0, 6)], fill=1))  # tail
b.put(INK, lambda d: d.polygon([(6, 12), (9, 12), (9, 22), (4, 22)], fill=1))                    # dress
b.put(BLACK, lambda d: d.polygon([(7, 13), (9, 13), (9, 21), (6, 21)], fill=1))
b.put(INK, lambda d: d.line([(5, 18), (9, 18)], 1))
b.put(INK, lambda d: d.line([(6, 13), (4, 17)], 1))                                              # arm
b.put(HAIR, lambda d: d.ellipse((3, 0, 14, 11), fill=1))                                          # head
b.put(BLACK, lambda d: d.polygon([(5, 5), (9, 5), (9, 10), (6, 10), (5, 8)], fill=1))             # face
b.put(INK, lambda d: d.line([(7, 6), (7, 7)], 1))                                                 # eye
b.put(INK, lambda d: d.point((1, 2), 1))                                                          # bow
b.put(INK, lambda d: d.point((2, 3), 1))
b.mirror()
BODY = b.rows()

# ---------------------------------------------------------------- her left hand on the camera's left edge (fingers curl in)
g = Pic(11, 20)
for i, (y, ln) in enumerate([(0, 8), (5, 9), (10, 8), (15, 6)]):  # index .. pinky
    g.outline(lambda d, y=y, ln=ln: d.rounded_rectangle((-4, y, ln, y + 5), radius=2, fill=1))
    g.put(INK, lambda d, y=y, ln=ln: d.line([(ln - 3, y + 2), (ln - 3, y + 3)], 1))  # nail
GRIP = g.rows()

# ---------------------------------------------------------------- a fingertip coming at the lens, pad first
p = Pic(16, 22)
p.outline(lambda d: d.rounded_rectangle((1, 0, 14, 30), radius=6, fill=1))
for y in (4, 7, 10):                                                      # fingerprint ridges
    p.put(INK, lambda d, y=y: d.arc((4, y, 11, y + 6), 200, 340, 1))
FINGER = p.rows()

# ---------------------------------------------------------------- the shove: an open palm
q = Pic(26, 32)
def palm(d):
    for x, top in [(3, 6), (8, 1), (13, 0), (18, 4)]:
        d.rounded_rectangle((x, top, x + 5, 22), radius=2, fill=1)
    d.rounded_rectangle((3, 14, 23, 40), radius=5, fill=1)
    d.polygon([(21, 22), (25, 16), (26, 19), (24, 28)], fill=1)
q.outline(palm)
for x, top in [(8, 5), (13, 2), (18, 4)]:                                 # gaps between the fingers
    q.put(INK, lambda d, x=x, top=top: d.line([(x, top), (x, 18)], 1))
q.put(INK, lambda d: d.arc((5, 20, 20, 34), 200, 300, 1))                 # palm lines
q.put(INK, lambda d: d.arc((8, 17, 22, 30), 160, 250, 1))
PALM = q.rows()

if __name__ == '__main__':
    for name, rows in [('FACE', FACE), ('GRIP', GRIP), ('FINGER', FINGER), ('PALM', PALM)]:
        print(name)
        for i, r in enumerate(rows):
            print(f'    "{r}",  # {i}')
