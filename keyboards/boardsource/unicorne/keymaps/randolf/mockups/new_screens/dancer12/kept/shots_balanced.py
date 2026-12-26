"""The same song with the camera's time shared out evenly. Same format as shots.py; only the changed stretches are listed.
The red top dancer has no cutout from 0:17 to 0:23, so the camera stays off her there."""
from shots import FOLLOW as _first, LENS, LENSES, who
_new = {(29, 'D'): [133, 132, 122, 105], (33, 'B'): [170], (101, 'E'): [235, 235, 228, 240, 245], (68, 'C'): [165, 135, 150, 130], (106, 'C'): [132, 115, 118, 115, 132, 153],
        (116, 'E'): [295, 300, 290, 285, 285, 280], (153, 'E'): [133, 125, 127, 118], (157, 'C'): [290, 288, 290, 300], (177, 'C'): [287, 285, 285, 285, 270, 275, 280, 285]}
_at = {s: (s, x, w) for s, x, w in _first}
_at.update({s + i: (s + i, 30 + 2 * p, w) for (s, w), ps in _new.items() for i, p in enumerate(ps)})
FOLLOW = [_at[s] for s in sorted(_at)]
QUICK = True  # every change of person is one quick pan (0.4 to 0.8 s, longer for further); no jump cuts, they read as a glitch in silhouette
