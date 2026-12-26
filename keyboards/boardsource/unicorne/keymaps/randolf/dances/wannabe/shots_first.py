"""Who the camera follows, second by second, and how close it is. Edit this, then: dance.py build wannabe

FOLLOW: (second, x, who). x is where she stands, in stage pixels (0 = left edge of the 760-wide stage picture).
LENS: (second, name). The camera eases from one to the next.
"""
who = {'A': 'black tee, red trousers', 'B': 'white top, red trousers', 'C': 'red top, black trousers', 'D': 'black long sleeves, short hair', 'E': 'black tank, black trousers'}
_t = {  # who: {second: position on the contact sheet (half stage pixels, from 30)}
 (0, 'A'): [178, 178, 178, 178], (4, 'C'): [185, 162], (6, 'A'): [177, 181], (8, 'B'): [185, 176, 175, 178, 179, 212, 236, 257, 220, 215, 212, 215, 213],
 (21, 'A'): [138, 138, 138, 158, 182, 180, 177, 168, 172, 174, 182, 212, 242], (34, 'B'): [170, 170, 165, 170, 170, 167, 138, 137, 134],
 (43, 'C'): [178, 177, 175, 177, 177, 212, 218, 220, 208], (52, 'A'): [180, 175, 177, 182, 180], (57, 'E'): [202, 178, 175, 175, 170, 172, 176],
 (64, 'C'): [217, 220, 205, 210], (68, 'A'): [165, 210, 235, 217, 207, 215, 220], (75, 'E'): [183, 172, 145, 140, 130, 185, 255, 270, 270],
 (84, 'D'): [118, 115, 87, 102, 115, 168, 183, 182, 180, 175, 187, 172, 175], (97, 'A'): [137, 170, 168, 170, 168, 162, 160, 165, 180, 218, 230, 235, 232, 252],
 (111, 'B'): [220, 232, 228, 233, 238, 222], (117, 'A'): [180, 180, 180, 188, 183], (122, 'E'): [212, 182, 176, 178, 170, 128],
 (128, 'D'): [172, 177, 172, 172, 167, 170, 167, 168, 175, 175, 150, 165, 203, 182, 167, 120], (144, 'A'): [188, 177, 165, 175, 175, 172, 173, 168, 170, 175, 172, 172, 172, 170, 173, 175, 178],
 (161, 'B'): [252, 192, 128, 128, 118, 100, 103, 100, 122, 130, 128, 115, 117, 125], (175, 'A'): [238, 243, 187, 185, 185, 187, 180, 183, 183, 175], (185, 'D'): [180, 182, 177],
}
FOLLOW = [(s + i, 30 + 2 * p, w) for (s, w), ps in _t.items() for i, p in enumerate(ps)]
# 0:17.1 to 0:19.7: everyone else holds a pose while the short-haired dancer moves, then straight on to the next
FOLLOW = sorted([m for m in FOLLOW if m[0] not in (17, 18, 19, 20)] + [(17.1, 454, 'B'), (17.5, 376, 'D'), (18, 376, 'D'), (19, 376, 'D'), (19.7, 376, 'D'), (20.2, 306, 'A')])
LENSES = {'close': .215, 'full': .285, 'arms': .37, 'wide': .55, 'group': .95}  # frame width / her height
LENS = [(0, 'group'), (1.2, 'arms'), (3, 'full'), (8, 'full'), (8.8, 'wide'), (10.4, 'wide'), (11.2, 'full'), (13.5, 'arms'), (15, 'full'), (16.6, 'arms'), (19.5, 'arms'),
 (21.4, 'close'), (23.6, 'close'), (24.4, 'full'), (27, 'arms'), (28.5, 'arms'), (30, 'full'), (31.5, 'arms'), (33.2, 'arms'), (34.2, 'close'), (34.9, 'full'), (37, 'arms'), (38.5, 'full'),
 (42.4, 'full'), (43.6, 'close'), (45, 'close'), (46.2, 'arms'), (48, 'full'), (51.5, 'full'), (52.4, 'close'), (53.2, 'close'), (54, 'arms'), (56, 'arms'), (57.5, 'full'), (59.6, 'arms'), (60.6, 'arms'),
 (62, 'arms'), (63.4, 'full'), (67.5, 'full'), (68.3, 'arms'), (70, 'full'), (71.8, 'arms'), (73, 'full'), (76, 'arms'), (78, 'close'), (79.2, 'close'), (80.2, 'wide'), (81.4, 'full'), (83.6, 'arms'), (86, 'arms'),
 (87, 'close'), (88, 'full'), (89, 'arms'), (91, 'full'), (92.5, 'wide'), (93.6, 'wide'), (95, 'arms'), (96, 'close'), (97, 'arms'), (98.4, 'full'), (99.2, 'group'), (99.8, 'group'), (100.5, 'full'), (103, 'arms'),
 (105, 'full'), (107.8, 'arms'), (110.5, 'arms'), (112, 'arms'), (113, 'close'), (114, 'full'), (116, 'full'), (118.6, 'arms'), (121, 'arms'), (122.5, 'full'), (124.6, 'arms'), (125.6, 'arms'), (127, 'full'), (128, 'close'),
 (129, 'arms'), (132, 'wide'), (134, 'full'), (137, 'wide'), (141.6, 'wide'), (143, 'full'), (144, 'close'), (145, 'arms'), (147, 'arms'), (149, 'full'), (150, 'arms'), (151, 'full'), (152, 'close'), (153, 'arms'), (155, 'full'),
 (157, 'arms'), (159, 'arms'), (160.5, 'full'), (161.6, 'wide'), (162.8, 'wide'), (164, 'full'), (166, 'close'), (167.2, 'close'), (168, 'full'), (170.6, 'wide'), (171.6, 'arms'), (174, 'arms'), (175.5, 'full'), (177.5, 'full'),
 (178.4, 'wide'), (179.6, 'arms'), (183, 'arms'), (184.6, 'full'), (185.6, 'close'), (186.4, 'full'), (187.2, 'group'), (188, 'group')]
