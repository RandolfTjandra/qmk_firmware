"""Night pier, sky pan and a screen-space viewfinder without lettering."""

from random import Random
from math import sin, pi
from PIL import Image, ImageDraw, ImageFilter
from motion import camera, keys, PUSH

W, H = 32, 128


def background(t):
    x, y = (round(v) for v in camera(t))
    sky = Image.new("L", (W, H))
    d = ImageDraw.Draw(sky)
    # Stars stay in world space during the quick tilt up and back.
    rng = Random(47)
    streak = round(keys(t, (PUSH, 0), (PUSH + 5, 8), (PUSH + 11, 0)))
    for row in range(-126, 36, 6):
        for col in (rng.randrange(0, 15), rng.randrange(16, 32)):
            yy = row + rng.randrange(0, 5)
            if (col - 7) ** 2 + (yy - 20) ** 2 < 75:
                continue
            sx, sy = col + x, yy + y
            if streak:
                d.line((sx, sy - streak, sx, sy), 255)
            else:
                d.point((sx, sy), 255)
            if sin((t + rng.randrange(130)) * pi / 65) > 0.925 and col % 2:
                d.line((sx - 1, sy, sx + 1, sy), 255)
                d.line((sx, sy - 1, sx, sy + 1), 255)
    moon = (
        ".##......",
        ".#.......",
        "##.......",
        "##.......",
        "###......",
        ".###....#",
        ".####..##",
        "..######.",
        "....###..",
    )
    for j, row in enumerate(moon):
        for i, c in enumerate(row):
            if c == "#":
                d.point((x + i + 2, y + j + 14), 255)

    # A shooting star crosses the sky. A larger flare hangs for a few
    # exposures over the cut, with a thin tapered trail and two tiny sparks.
    if 227 <= t <= 253:
        x0 = round(34 - 1.48 * (t - 227)) + x
        y0 = round(-63 + 1.8 * (t - 227)) + y
        for i in range(14):
            if i not in (10, 12):
                d.point((x0 + i, y0 - round(i * 1.25)), 255)
        for dx, dy in ((-1, -5), (7, -3), (3, -10), (7, -14)):
            if (t + dy) % 7 < 5:
                d.point((x0 + dx, y0 + dy), 255)
        r = round(keys(t, (227, 1), (236, 2), (242, 4), (246, 2), (251, 0)))
        d.line((x0 - r, y0, x0 + r, y0), 255)
        d.line((x0, y0 - r - 1, x0, y0 + r + 1), 255)
        if r >= 3:
            d.rectangle((x0 - 1, y0 - 1, x0 + 1, y0 + 1), 255)
            d.point((x0, y0), 0)
    # Distant shore lights and short reflections either side of the pier.
    d.line((0, 46 + y, 31, 46 + y), 255)
    for col, height in ((0, 42), (2, 40), (3, 43), (6, 44), (26, 42), (28, 44), (30, 41), (32, 42)):
        d.point((col + x, height + y), 255)
    for l, r, h in ((1, 4, 49), (24, 25, 49), (29, 34, 51), (-2, 2, 54), (28, 31, 55)):
        d.line((l + x, h + y, r + x, h + y), 255)
    # Foreshortened rails and uprights lead into the distance.
    for s in (-1, 1):
        c = 16 + x
        d.line((c + s * 5, y + 48, c + s * 24, y + 68), 255)
        d.line((c + s * 5, y + 50, c + s * 24, y + 87), 255)
        for i in (8, 13, 20):
            d.line((c + s * i, y + 43 + i, c + s * i, y + 40 + 2 * i), 255)
        d.line((c + s * 4, y + 50, c + s * 22, y + 142), 255)
    return sky


def compose(t, actor):
    frame = background(t)
    # No distant lights inside the outlined character or against the contour.
    m = actor.copy()
    d = ImageDraw.Draw(m)
    for r in range(H):
        rect = actor.crop((0, r, W, r + 1)).getbbox()
        if rect:
            d.line((rect[0] - 1, r, rect[2], r), 255)
    frame.paste(actor, mask=m.filter(ImageFilter.MaxFilter(3)))
    return frame


def viewfinder(frame, t):
    d = ImageDraw.Draw(frame)
    # Fixed guides and a blinking pilot light. Give them a black backplate so
    # the operator's display reads even against a bright moving background.
    d.rectangle((0, 0, 31, 10), 0)
    d.rectangle((0, 117, 31, 127), 0)
    for x, dx in ((1, 1), (30, -1)):
        for y, dy in ((1, 1), (126, -1)):
            d.line((x + dx * 5, y, x, y, x, y + dy * 5), 255)
    d.ellipse((4, 4, 8, 8), outline=255, fill=255 if t % 20 < 12 else 0)
    d.rectangle((17, 4, 26, 8), outline=255)
    d.line((27, 5, 27, 7), 255)
    for x in (19, 21, 23):
        d.point((x, 6), 255)
    # Exposure scale. The meter rises a stop as her face fills the frame.
    for x in range(6, 27, 2):
        d.line((x, 123, x, 122 if x in (6, 16, 26) else 123), 255)
    needle = round(
        keys(
            t,
            (0, 13),
            (42, 18),
            (58, 20),
            (87, 18),
            (123, 20),
            (153, 18),
            (179, 21),
            (197, 19),
            (221, 25),
            (235, 11),
            (250, 10),
            (260, 13),
        )
    )
    d.line((needle - 1, 119, needle + 1, 119), 255)
    d.point((needle, 120), 255)
    return frame
