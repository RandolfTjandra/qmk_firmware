"""One-bit frame study. Hand-traced skin boundaries in two source crops."""

from PIL import Image, ImageDraw, ImageFilter, ImageChops, ImageFont
import sys
from pathlib import Path

work = Path(sys.argv[1])
sheet = Image.new("RGB", (750, 730), "#141820")
d = ImageDraw.Draw(sheet)


def label(x, y, s, size, color="#d7ebff"):
    d.text(
        (x, y),
        s,
        font=ImageFont.truetype(
            "/System/Library/Fonts/Supplemental/Arial Bold.ttf", size
        ),
        anchor="mm",
        fill=color,
    )


for j, title in enumerate(
    ["A   Silhouette", "B   Clothing + hair", "C   Skin outlined"]
):
    label(125 + j * 250, 32, title, 18)
for row, (n, polys) in enumerate(
    [
        (
            538,
            [
                [
                    (0, 0),
                    (270, 0),
                    (270, 180),
                    (168, 191),
                    (140, 184),
                    (91, 214),
                    (0, 199),
                ],
                [
                    (104, 224),
                    (115, 209),
                    (131, 213),
                    (142, 234),
                    (132, 264),
                    (125, 277),
                    (110, 267),
                ],
                [(80, 336), (117, 328), (167, 333), (169, 353), (85, 368)],
            ],
        ),
        (
            365,
            [
                [
                    (118, 151),
                    (140, 155),
                    (158, 181),
                    (158, 199),
                    (178, 226),
                    (147, 212),
                    (130, 191),
                ],
                [(0, 230), (96, 298), (30, 380), (0, 380)],
                [(111, 273), (134, 280), (175, 281), (168, 294), (107, 286)],
            ],
        ),
    ]
):
    mask = Image.open(work / "clean" / f"{n:04}.png").convert("L")
    skin = Image.new("L", mask.size)
    for p in polys:
        ImageDraw.Draw(skin).polygon(
            [(a + (55 if n == 538 else 0), b) for a, b in p], 255
        )
    l, t, r, b = mask.getbbox()
    scale = max((r - l) / 29, (b - t) / 85)

    def raster(im):
        return (
            im.transform(
                (256, 768),
                Image.Transform.AFFINE,
                (scale / 8, 0, (l + r) / 2 - 16 * scale, 0, scale / 8, b - 90 * scale),
                Image.Resampling.BILINEAR,
            )
            .resize((32, 96), Image.Resampling.BOX)
            .point(lambda x: 255 * (x > 110))
        )

    g = raster(mask)
    garment = raster(ImageChops.subtract(mask, skin))
    edge = ImageChops.subtract(g, g.filter(ImageFilter.MinFilter(3)))
    outfit = ImageChops.lighter(garment, edge)
    for k, im in enumerate([g, garment, outfit]):
        x = 10 + k * 250 + row * 116
        screen = Image.new("L", (32, 128))
        screen.paste(im, (0, 28))
        for c, y in [(3, 5), (24, 12), (7, 19), (29, 31), (18, 24), (5, 42), (14, 8)]:
            screen.putpixel((c, y), 255)
        display = Image.new("RGB", (96, 384), "#0e1016")
        for y in range(128):
            for c in range(32):
                if screen.getpixel((c, y)):
                    display.paste("#d7ebff", (c * 3, y * 3, c * 3 + 3, y * 3 + 3))
        sheet.paste(display, (x + 9, 55))
        small = display.resize((32, 128), Image.Resampling.NEAREST)
        sheet.paste(small, (x + 41, 479))
label(375, 642, "32 × 128   /   1-bit OLED", 16, "#8be3c5")
label(375, 684, "Same two poses at 3× and native resolution", 15, "#91a2b7")
sheet.save("comparison.png")
