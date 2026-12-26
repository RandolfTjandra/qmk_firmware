"""The same song, but the camera goes to whoever is dancing the most, and shares the time out roughly evenly where it's a close call.
Same format as shots_first.py; only the changed stretches are listed. The red top dancer has no cutout from 0:17 to 0:23."""
from shots_first import FOLLOW as _first, LENS, LENSES, who
_new = {(31, 'A'): [172, 212], (33, 'B'): [170], (36, 'C'): [202, 207, 200], (43, 'B'): [88], (54, 'E'): [260, 262, 260], (62, 'C'): [320, 285], (68, 'C'): [165, 135, 150, 130],
        (101, 'E'): [235, 235, 228, 240, 245], (106, 'C'): [132, 115, 118, 115, 132, 153], (116, 'E'): [295, 300, 290, 285, 285, 280], (144, 'D'): [70, 70], (154, 'B'): [275, 265],
        (156, 'C'): [270, 290, 288, 290, 300], (177, 'C'): [287, 285, 285, 285, 270, 275, 280], (184, 'A'): [175, 125]}
_at = {s: (s, x, w) for s, x, w in _first}
_at.update({s + i: (s + i, 30 + 2 * p, w) for (s, w), ps in _new.items() for i, p in enumerate(ps)})
FOLLOW = [_at[s] for s in sorted(_at)]
QUICK = True  # every change of person is one quick pan (0.4 to 0.8 s, longer for further); no jump cuts, they read as a glitch in silhouette
ARMS = .36  # when her arms would be cut off, pull back as far as this (frame width / her height)
