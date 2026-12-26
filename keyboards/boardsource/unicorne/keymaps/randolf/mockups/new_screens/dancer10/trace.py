"""Clean up instance masks and fit a 32-column moving window around the dancer."""

from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageChops
import sys

root = Path(__file__).resolve().parent
sys.path.insert(0, str(root))
from outline import skin_mask
import cv2 as cv

src = Path(sys.argv[1])
takes = [range(188), range(314, 456), range(456, 553)]


def matte(i):
    im = Image.open(src / f"{i:04}.png").convert("L")
    m = (
        Image.open(src / f"{i:04}.mask.png")
        .convert("L")
        .point(lambda p: 255 * (p > 126))
    )

    def window(*slices):
        poly = [(l, y) for y, l, r in slices] + [(r, y) for y, l, r in reversed(slices)]
        stencil = Image.new("L", m.size)
        ImageDraw.Draw(stencil).polygon(poly, 255)
        m.paste(0, mask=ImageChops.invert(stencil))

    if i < 39:
        window(
            (60, 12, 195),
            (300, 38, 178),
            (425, 50, 190),
            (450, 50, 192),
            (485, 40, 200),
        )
    elif i <= 50:
        if i in (42, 49, 50):
            if i == 42:
                window((160, 53, 125), (264, 49, 123), (311, 8, 145), (475, 41, 129))
            elif i == 49:
                window(
                    (160, 75, 136),
                    (226, 70, 134),
                    (272, 22, 182),
                    (362, 37, 155),
                    (480, 34, 174),
                )
            else:
                window(
                    (121, 83, 151),
                    (211, 75, 150),
                    (251, 16, 179),
                    (372, 39, 162),
                    (479, 19, 177),
                )
            return m, im
        if 43 <= i <= 48:
            # Other dancers' hands enter from above as she bows.
            dark = im.point(lambda p: 255 * (p < 79))
            if i in (43, 48):
                m.paste(
                    Image.open(src / "0045.mask.png")
                    .convert("L")
                    .crop((0, 374, 168, 500)),
                    (0, 374),
                )
            m.paste(dark.crop((0, 205, 168, 370)), (0, 205))
        window(
            (90, 17, 148),
            (270, 15, 145),
            (318, 10, 147),
            (365, 40, 120),
            (485, 44, 128),
        )
    elif i < 188:
        edge = 39 if 94 <= i <= 125 else 32
        if 96 <= i <= 125:
            left = [
                53,
                54,
                46,
                40,
                46,
                60,
                68,
                70,
                71,
                73,
                64,
                48,
                39,
                45,
                57,
                68,
                70,
                72,
                72,
                72,
                66,
                50,
                41,
                52,
                68,
                73,
                73,
                71,
                70,
                65,
            ][i - 96]
            window(
                (60, 20, 190),
                (210, 28, 163),
                (243, left, 148),
                (269, left, 147),
                (307, 38, 160),
                (480, 22, 190),
            )
        if 134 <= i <= 137 or 153 <= i <= 157:
            window(
                (80, 32, 192),
                (220, 47, 169),
                (254, 38, 163),
                (312, 60, 153),
                (480, 26, 194),
            )
        window(
            (60, 1, 204),
            (205, 21, 180),
            (260, edge, 151 if edge == 36 else 170),
            (310, 43, 159),
            (412, 34, 177),
            (452, 34, 179),
            (473, 40, 181),
        )
    elif i < 334:
        side = 240 if i < 319 else 217
        window(
            (100, 15, 198),
            (232, 20, 202),
            (281, 15, side),
            (315, 22, side - 30),
            (351, 20, 201),
            (433, 17, 231),
            (477, 14, 232),
            (506, 10, 254),
        )
    elif 354 <= i <= 389:
        window((55, 0, 215), (330, 0, 211), (457, 0, 206), (493, 0, 230), (529, 0, 260))
    elif 390 <= i <= 405:
        window((55, 20, 229), (380, 15, 211), (527, 12, 183))
    elif 406 <= i < 456:
        window((55, 0, 261), (365, 0, 258), (532, 0, 251))
    # White shoes are easily lost against reflected light on the floor.
    if 346 <= i <= 353:
        draw = ImageDraw.Draw(m)
        draw.polygon(
            [
                (147, 449),
                (165, 450),
                (165, 471),
                (173, 495),
                (171, 505),
                (147, 506),
                (143, 489),
            ],
            255,
        )
        if i >= 348:
            x, y = [(132, 489), (109, 490), (68, 500), (60, 511), (59, 511), (59, 511)][
                i - 348
            ]
            draw.polygon(
                [
                    (x + 16, 442),
                    (x + 31, 443),
                    (x + 21, y - 4),
                    (x, y),
                    (x + 3, y - 16),
                ],
                255,
            )
    if i >= 456 and m.width == 270:
        m = m.crop((-55, 0, 325, 640))
        im = im.crop((-55, 0, 325, 640))
    return m, im


def smooth(a, r):
    return [
        sum(
            a[max(0, min(len(a) - 1, i + j))] * (r + 1 - abs(j))
            for j in range(-r, r + 1)
        )
        / (r + 1) ** 2
        for i in range(len(a))
    ]


out = []
cuts = []
for take, floor, height in zip(takes, [477, 512, 580], [330, 370, 407]):
    cuts.append(len(out))
    images = [matte(i) for i in take]
    boxes = [m.getbbox() for m, _ in images]
    need = [max(height / 84, (r - l) / 30, (floor - t) / 110) for l, t, r, b in boxes]
    scales = smooth([max(need[max(0, i - 8) : i + 9]) for i in range(len(take))], 10)
    mids = smooth([(l + r) / 2 for l, t, r, b in boxes], 3)
    for i, (m, im), (l, t, r, b), s, x, minsize in zip(
        take, images, boxes, scales, mids, need
    ):
        if len(sys.argv) > 2:
            dest = Path(sys.argv[2])
            dest.mkdir(exist_ok=True)
            m.save(dest / f"{i:04}.png")
            im.save(dest / f"{i:04}.jpg", quality=95)
        s = max(s, minsize)
        x = max(r - 15.4 * s, min(l + 15.4 * s, x))

        def sample(a):
            return a.transform(
                (192, 672),
                Image.Transform.AFFINE,
                (s / 6, 0, x - 16 * s, 0, s / 6, floor - 106 * s),
                Image.Resampling.BILINEAR,
            ).resize((32, 112), Image.Resampling.BOX)

        mask = sample(m)
        color = cv.imread(str(src / f"{i:04}.png"))
        if color.shape[1] != m.width:
            color = cv.copyMakeBorder(color, 0, 0, 55, 55, cv.BORDER_CONSTANT)
        skin = sample(Image.fromarray(skin_mask(color)))
        g = mask.point(lambda p: 255 * (p > 108))
        # Subtract only the interior. A one-pixel rim keeps bare arms visible.
        inside = g.filter(ImageFilter.MinFilter(3))
        g.paste(
            0, mask=ImageChops.multiply(inside, skin.point(lambda p: 255 * (p > 91)))
        )
        out.append(
            [sum(1 << c for c in range(32) if g.getpixel((c, y))) for y in range(112)]
        )
rows = []
top = []
at = []
for frame in out:
    a = next(j for j, v in enumerate(frame) if v)
    at.append(len(rows))
    top.append(a)
    rows.extend(frame[a:])
assert len(rows) < 65536
with (root / "roto.h").open("w") as f:
    print(
        "// Generated by trace.py from the local practice recording.\n#pragma once\n#include <stdint.h>",
        file=f,
    )
    print(
        f"#define ROTO_FRAMES {len(out)}\n#define ROTO_ROWS 112\n#define ROTO_CUTS {len(cuts)}",
        file=f,
    )
    for bits, name, data in [
        (16, "roto_cut", cuts),
        (8, "roto_top", top),
        (16, "roto_at", at),
        (32, "roto", rows),
    ]:
        print(f"static const uint{bits}_t {name}[] = {{", file=f)
        for i in range(0, len(data), 16):
            print(",".join(map(hex, data[i : i + 16])) + ",", file=f)
        print("};", file=f)
print(len(out), cuts, len(rows) * 4 + len(at) * 3 + len(cuts) * 2)
