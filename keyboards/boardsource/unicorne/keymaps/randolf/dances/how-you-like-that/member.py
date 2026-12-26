"""A camera that stays on one member for the whole song. Used by shots_lisa.py, shots_twotone.py, shots_longhair.py and shots_lavender.py; where she is comes from members.py."""
from pathlib import Path
import numpy as np
import shots_balanced as b
who, LENSES = b.who, b.LENSES
LENS = [(s, {'group': 'arms', 'wide': 'arms', 'more': 'arms'}.get(n, n)) for s, n in b.LENS]  # in and out at the same moments of the music as the balanced one
def follow(k):  # a mark every half second
    x = np.load(Path(__file__).parent / 'work/members.npy')[:, 'ABCD'.index(k)]; i = np.arange(len(x)); ok = ~np.isnan(x); cuts = [0, 1910, 2797, len(x)]  # the video cuts at the middle two
    for a, z in zip(cuts, cuts[1:]): m = ok[a:z]; x[a:z] = np.interp(i[a:z], i[a:z][m], x[a:z][m])
    return [(f / 20, float(np.median(x[max(0, f - 2):f + 3])), k) for f in range(0, len(x), 10)]
