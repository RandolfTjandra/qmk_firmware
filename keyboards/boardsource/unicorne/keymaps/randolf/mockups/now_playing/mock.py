"""Now-playing layout mockups for the left OLED (seated view 32 wide x 128 tall).
Uses strips rendered by now-playing-helper (render ... --out xx.png). Run from this folder:
    ../../tools/.venv/bin/python mock.py
"""
import re
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[6]
S, ON, OFF, BEZEL = 5, (220, 235, 255), (20, 24, 30), (10, 11, 14)


def strip(png):  # back from the helper's preview PNG (6 px per dot, 4 px border)
    im = Image.open(HERE / png).convert('L')
    w, h = (im.width - 8) // 6, (im.height - 8) // 6
    return [[im.getpixel((4 + x * 6 + 2, 4 + y * 6 + 2)) > 128 for x in range(w)] for y in range(h)]


def layer_art():
    s = (ROOT / 'keyboards/boardsource/lib/oled.h').read_text()
    v = [int(x, 0) for x in re.findall(r'0x[0-9A-Fa-f]+|\d+', re.search(r'layer0_img\[\] = \{(.*?)\};', s, re.S).group(1))]
    up = [[0] * 32 for _ in range(128)]
    for x in range(128):
        for y in range(32):
            if v[(y // 8) * 128 + x] >> (y % 8) & 1:
                up[127 - x][y] = 1
    return up


ART = layer_art()


def frame(cv):
    im = Image.new('RGB', (32 * S + 16, 128 * S + 16), BEZEL)
    px = im.load()
    for r in range(128):
        for c in range(32):
            col = ON if cv[r][c] else OFF
            for a in range(S - 1):
                for b in range(S - 1):
                    px[8 + c * S + a, 8 + r * S + b] = col
    return im


def base():
    return [row[:] for row in ART]


NOTE = ["..##", "..#.", "..#.", "###.", "##.."]  # tiny ♪


def note(cv, r, c):
    for i, row in enumerate(NOTE):
        for j, ch in enumerate(row):
            if ch == '#':
                cv[r + i][c + j] = 1


def a_ticker(t, st):  # A: horizontal ticker in the graph box, readable without tilting your head
    cv = base()
    note(cv, 2, 8)
    for c in range(13, 31):  # a thin line beside the note
        if c % 2 == 0:
            cv[4][c] = 1
    gap, L = 16, len(st[0]) + 16
    off = t % L
    for y in range(16):
        for c in range(23):
            x = (off + c) % L
            if x < len(st[0]) and st[y][x]:
                cv[12 + y][8 + c] = 1
    return cv


def b_sideways(t, st):  # B: sideways text (tilt your head right) running down the top band
    cv = base()
    h, L = len(st), len(st[0]) + 20
    off = t % L
    for r in range(34):  # window rows 0..33; text reads top to bottom, scrolls up
        x = (off + r) % L
        if x >= len(st[0]):
            continue
        for y in range(h):  # strip row 0 (top of the letters) at the right edge
            if st[y][x]:
                cv[r][30 - y] = 1
    for c in range(4, 31):
        if c % 2 == 0:
            cv[35][c] = 1
    return cv


def c_card(t, st_big, st_small):  # C: on a track change the title sweeps the whole screen once, then A
    L = len(st_big[0]) + 128
    if t < L:
        cv = [[0] * 32 for _ in range(128)]
        for r in range(128):
            x = t - 1 - r  # turned 180 degrees: enters at the top, leaves at the bottom
            if 0 <= x < len(st_big[0]):
                for y in range(len(st_big)):
                    if st_big[y][x]:
                        cv[r][3 + y] = 1  # letter tops face left
        for r in range(0, 128, 2):
            cv[r][30] = 1
        return cv
    return a_ticker(t - L, st_small)


def save(name, frames):
    ims = [frame(f) for f in frames]
    ims[0].save(HERE / name, save_all=True, append_images=ims[1:], duration=50, loop=0)
    print('wrote', name, len(ims), 'frames')


if __name__ == '__main__':
    en16, en23, jp16, jp23 = strip('en16.png'), strip('en23.png'), strip('jp16.png'), strip('jp23.png')
    save('a_ticker.gif', [a_ticker(t, en16) for t in range(0, 260, 1)] + [a_ticker(t, jp16) for t in range(0, 165, 1)])
    save('b_sideways.gif', [b_sideways(t, en23) for t in range(0, 300, 2)] + [b_sideways(t, jp23) for t in range(0, 240, 2)])
    save('c_card.gif', [c_card(t, jp23, jp16) for t in range(0, 600, 2)])
    save('c_card_en.gif', [c_card(t, en23, en16) for t in range(0, 1400, 3)])
