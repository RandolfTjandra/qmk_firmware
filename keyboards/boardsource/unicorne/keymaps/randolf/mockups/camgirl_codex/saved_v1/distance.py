"""Pixel-hinted walking faces. Keep eyes apart and reserve a cheek pixel
under the smile even when the whole face is only eight pixels wide."""

# Left halves from the crown down. Spaces leave the animated tails visible.
# The row at the pivot index falls on the eye line.
# fmt: off
HEADS = {
    6: (7, (
        '   ###',
        '  #...',
        ' #..#.',
        '#..#..',
        '#.....',
        '#.###.',
        '#.####',
        '#.#.##',
        '#.#.##',
        '#.####',
        '#..##.',
        ' #..##',
        '  ....',
    )),
    7: (8, (
        '    ###',
        '  ##...',
        ' #...#.',
        ' #..#..',
        '#..#...',
        '#...#..',
        '#.###.#',
        '#.#####',
        '#.#..##',
        '#.#..##',
        '#.#####',
        '#..##.#',
        ' #..##.',
        '  #..##',
        '   ....',
    )),
    8: (9, (
        '     ###',
        '   ##...',
        '  #.....',
        ' #...##.',
        ' #..#...',
        '#.......',
        '#...#..#',
        '#..##.##',
        '#.######',
        '#.#...##',
        '#.##..##',
        '#.##..##',
        '#..#####',
        ' #..##.#',
        ' #...##.',
        ' #...###',
        '  #...##',
        '   .....',
    )),
    9: (11, (
        '      ###',
        '    ##...',
        '  ##.....',
        '  #...##.',
        ' #..##...',
        ' #.......',
        '#....#..#',
        '#...##.##',
        '#..######',
        '#..######',
        '#.#....##',
        '#.##.#.##',
        '#.##...##',
        '#..##.###',
        '#..######',
        ' #..###.#',
        ' #...###.',
        ' #...####',
        '  #....##',
        '   ......',
    )),
    10: (12, (
        '      ####',
        '    ##....',
        '   #......',
        '  #....##.',
        ' #...##...',
        ' #..#.....',
        ' #........',
        '#.....#..#',
        '#..#.##.##',
        '#..#######',
        '#..#######',
        '#.#....###',
        '#.##.#.###',
        '#.##...###',
        '#.###.####',
        '#..#######',
        ' #..###.##',
        ' #...####.',
        '  #...####',
        '  #.....##',
        '    ......',
    )),
}
# fmt: on


def small_face(im, x, y, width, mood):
    pivot, rows = HEADS[width]
    for i, row in enumerate(rows):
        assert len(row) == width
        if not 0 <= y + i - pivot < im.height:
            continue
        if mood != "open" and width == 8 and 0 <= i - pivot <= 2:
            half = ("#.######", "#.#...##", "#.###.##")
            closed = ("#.######", "#.#...##", "#.######")
            row = (closed if mood == "shut" else half)[i - pivot]
        for k, pixel in enumerate(row):
            for col in (x - width + k, x + width - k - 1):
                if pixel != " " and 0 <= col < im.width:
                    im.putpixel((col, y + i - pivot), 255 if pixel == "#" else 0)
