"""The camera goes to whoever is dancing the most, and shares the time out roughly evenly where it's a close call.

FOLLOW: (second, x, who). x is where she stands, in stage pixels (0 to 712; out/sheet*.jpg has a ruler). Seconds count from the
start of the traced part, 6 s into the video. LENS: (second, name). The camera eases from one to the next.
The video cuts at 95.5 and 139.9 s: the camera stays on one person across both, so the cut doesn't show."""
who = {'G': 'all four', 'A': 'Lisa', 'B': 'two-tone hair, white kneepads', 'C': 'long dark hair, long socks', 'D': 'lavender hair, trousers'}
_t = {  # who: {second: position on the contact sheet (half stage pixels)}
 (0, 'G'): [177, 172, 172, 175, 176, 175], (6, 'A'): [177, 181], (8, 'B'): [188, 180, 179, 173, 177, 179], (14, 'A'): [173, 132, 116, 195], (18, 'C'): [178, 174, 178],
 (21, 'A'): [167, 188], (23, 'D'): [148, 175, 179, 181, 175, 176, 195], (30, 'A'): [208, 204], (32, 'D'): [253, 122], (34, 'B'): [146, 140, 132, 144, 148],
 (39, 'A'): [309, 296, 288, 285, 279], (44, 'C'): [273, 269, 256, 272, 233, 169, 166, 225, 248, 263], (54, 'A'): [185, 167, 266, 257], (58, 'D'): [142, 148, 147, 154, 150, 142, 148, 133],
 (66, 'A'): [187, 184, 178, 190, 181, 172, 178, 176, 200, 254], (76, 'B'): [281, 280, 250], (79, 'C'): [151, 155], (81, 'B'): [280, 271, 260, 262, 271, 255], (87, 'A'): [187, 198],
 (89, 'C'): [168, 182, 176, 200], (93, 'B'): [157, 128, 120, 125, 129], (98, 'D'): [291, 274, 274, 260], (102, 'B'): [102, 114, 128], (105, 'D'): [259, 261, 252, 248, 239, 238],
 (111, 'A'): [112, 168, 175], (114, 'C'): [75, 89, 93, 67, 43], (119, 'B'): [215, 232, 232, 233, 235, 208, 212], (126, 'D'): [240, 179, 73], (129, 'C'): [177, 171, 175, 175],
 (133, 'D'): [194, 228, 232, 221, 223, 227, 222, 198, 200, 204], (143, 'C'): [152, 122, 82, 75, 110, 153, 187, 205, 194, 141], (153, 'B'): [217, 221, 275, 285, 276], (158, 'D'): [203, 196, 208, 220],
 (162, 'A'): [140, 134, 130, 125, 126, 118, 147, 146, 148],
}
FOLLOW = [(s + i, 2 * p, w) for (s, w), ps in _t.items() for i, p in enumerate(ps)]
LENSES = {'close': .215, 'full': .285, 'arms': .37, 'more': .46, 'wide': .55, 'group': .75}  # frame width / her height
LENS = [(0, 'group'), (5, 'group'), (6, 'wide'), (7.5, 'more'), (11.5, 'more'), (12.5, 'wide'), (14, 'more'), (16.8, 'more'), (17.5, 'arms'), (18.5, 'arms'), (19.5, 'wide'), (21, 'arms'), (23, 'full'),
 (25, 'arms'), (27, 'arms'), (29, 'full'), (31, 'arms'), (33, 'full'), (34.5, 'full'), (35.5, 'arms'), (38, 'arms'), (40, 'full'), (42, 'arms'), (43, 'arms'), (46, 'arms'), (47.5, 'full'), (49, 'arms'), (51, 'full'), (53, 'arms'),
 (54, 'full'), (56, 'full'), (57, 'arms'), (58, 'full'), (61, 'arms'), (63, 'full'), (65, 'full'), (66, 'arms'), (67.5, 'full'), (69, 'full'), (71, 'arms'), (73, 'full'), (76, 'full'), (77.5, 'arms'), (79, 'full'), (82, 'close'), (84, 'full'),
 (85, 'arms'), (87, 'arms'), (89, 'full'), (91, 'arms'), (92.5, 'full'), (94, 'arms'), (97, 'arms'), (99, 'full'), (101, 'full'), (103, 'arms'), (104, 'arms'), (106, 'full'), (108, 'arms'), (109.5, 'arms'), (111, 'full'), (113, 'full'), (115, 'arms'),
 (117, 'arms'), (119, 'full'), (120.5, 'full'), (123, 'full'), (125, 'arms'), (127, 'arms'), (128.5, 'full'), (131, 'arms'), (134, 'arms'), (136, 'full'), (138, 'full'), (139, 'arms'), (141, 'arms'), (144, 'arms'), (148, 'full'), (150, 'arms'), (152, 'arms'),
 (154, 'arms'), (156, 'full'), (158, 'full'), (160, 'arms'), (161.5, 'arms'), (162.5, 'more'), (167.5, 'more'), (169, 'arms'), (171, 'arms')]
QUICK = True  # every change of person is one quick pan; no jump cuts
GROUPS = 'G'  # not one person: don't track
ARMS = .4  # when her arms would be cut off, pull back as far as this (frame width / her height)
