"""How far her arms go to each side of her middle, per frame, in stage pixels.  reach(work, x, head, low) -> N x 2"""
import sys
from multiprocessing import get_context
import numpy as np
def _one(a):
    from cutouts import matte
    i, x, head, low = a; h = low - head; m = matte(i)[0][max(0, int(head - .3 * h)):int(low - .5 * h)] > 100; n = m.sum(axis=0); x = int(np.clip(x, 12, 747)); body = max(n[x - 8:x + 9].max(), 1); out = []
    for step in (-1, 1):  # walk out from her middle: past her body, along the arm, stopping at a gap or where the next person's body starts
        r = gap = near = 0; thin = False; least = body
        for d in range(1, int(.55 * h)):
            c = x + step * d
            if not 0 <= c < 760: break
            v = n[c]
            if v < 3:
                gap += 1
                if gap > 1: break
                continue
            gap = 0; least = min(least, v); thin |= v < .45 * body
            if thin and v > max(.4 * body, 2 * least): r = d - 1 - near; break
            near = near + 1 if v > 1.4 * least else 0
            r = d
        else: r = 0 if not thin else min(r, int(.42 * h))
        out.append(r)
    return out
def reach(x, head, low):
    with get_context("fork").Pool(8) as p: return np.array(p.map(_one, zip(range(len(x)), x, head, low), chunksize=60), float)
