"""Black high heels: "shoes": "heels" in project.json. A heel is thinner than a keyboard pixel, so shrinking the picture loses it.
Shoes come out solid, without the floor's reflection under them, and a heel seen from the side is a line exactly one keyboard pixel wide."""
import json
from multiprocessing import get_context
import numpy as np, cv2 as cv
from project import H
import bones, skin
DARK, THIN = 88, 18  # a shoe is darker than this; a heel is this much darker than the floor on both sides
def ready(P):
    bones.ready(P)
    if not hasattr(P, '_empty'): f = P.work / 'empty_room.npy'; P._empty = np.load(f).astype('float32') if f.exists() else None
def find(P, i, m):
    """The cutout with only shoe and skin around the feet, where the shoes are, and the heels as (top, bottom) points on the stage."""
    ready(P); im = P.color(i); g = im.max(axis=2); shoe = np.zeros((H, P.W), 'uint8'); lines = []; m = m.copy(); near = cv.dilate(m, np.ones((5, 5), 'uint8')) > 100
    hat = cv.morphologyEx(g, cv.MORPH_BLACKHAT, np.ones((1, 7), 'uint8')); sk = (skin.mask(P, i, skin.lit(P, i, im)) > 100) & (g > DARK); boxes = []
    if P._empty is not None: sk &= np.abs(cv.GaussianBlur(im, (3, 3), 0).astype('float32') - P._empty).max(axis=2) > 24  # a wooden floor is the colour of skin
    for p, ok, t in bones.people(P, i):
        for a in (17, 18):
            if not ok[a]: continue
            x, y = p[a]; l, u, e, d = int(max(0, x - .62 * t)), int(max(0, y - .12 * t)), int(min(P.W, x + .62 * t + 1)), int(min(H, y + .62 * t))
            if e - l < 6 or d - u < 6: continue
            s = np.s_[u:d, l:e]; n, lab, st, _ = cv.connectedComponentsWithStats(((g[s] < DARK) & near[s]).astype('uint8')); ok_ = st[:, 4] > max(6, .006 * t * t); ok_[0] = False
            if ok_.any(): dk = ok_[lab]; shoe[s] |= dk.astype('uint8'); boxes.append((s, l, u, y, t, dk, u + np.flatnonzero(dk.any(axis=1))[-1]))
    for s, l, u, y, t, dk, floor in boxes:
        th = ((hat[s] > THIN) & (g[s] < 130)).astype('uint8'); n, lab, st, _ = cv.connectedComponentsWithStats(cv.morphologyEx(th, cv.MORPH_OPEN, np.ones((max(3, int(.07 * t)), 1), 'uint8')))
        for j in range(1, n):
            r, q = np.nonzero(lab == j); rows = np.unique(r); rows = rows[(rows + u > y - .02 * t) & (rows + u <= floor + .07 * t)]
            if len(rows) < .1 * t: continue
            mid = np.array([q[r == v].mean() for v in rows]) + l; low = slice(len(rows) // 2, None)
            v, c = rows[low] + u, np.clip(mid[low], 6, P.W - 7).astype(int); across = np.stack([g[v, c + o] for o in range(-6, 7)], axis=1).astype(int); edge = (g[v, c].astype(int) + 150) // 2; wide = []
            for q, e in zip(across, edge): n1 = np.argmax(np.append(q[6:] > e, True)); n2 = np.argmax(np.append(q[6::-1] > e, True)); wide.append(n1 + n2 - 1)
            if np.median(wide) > 3 or max(np.mean([sk[p, x + o] and m[p, x + o] > 100 for p, x in zip(v, c)]) for o in (-4, 4)) > .3: continue  # the front of a shoe; a strap or the edge of a foot
            if not shoe[max(0, rows[0] + u - 4):rows[0] + u + 3, int(max(0, mid[0] - 3)):int(mid[0] + 4)].any(): continue
            lines.append(((mid[:2].mean(), rows[0] + u), (mid[-2:].mean(), rows[-1] + u)))
    black = cv.morphologyEx(((g < DARK) & (m > 100)).astype('uint8'), cv.MORPH_OPEN, np.ones((3, 3), 'uint8'))
    for s, l, u, y, t, dk, floor in boxes:
        z = shoe[s] > 0; r_ = min(H - 1, floor + 3); other = cv.dilate(black[r_:].max(axis=0)[None], np.ones((1, 15), 'uint8'))[0, s[1]] > 0  # this foot is in the air, and another one stands below it
        below = ~(np.cumsum(z[::-1], axis=0)[::-1] > 0); r = np.arange(z.shape[0])[:, None] + u  # nothing of the shoe further down
        m[s][below & (r > y + .1 * t) & (z.any(axis=0)[None] | (r > floor) | ~sk[s]) & ~other[None]] = 0
    m[shoe > 0] = 255; return m, shoe > 0, lines
def _one(i): import mattes; mattes.matte(P, i); return [[[float(v) for v in p] for p in h] for h in P.heels]
def steady(P_):
    """Every heel in the video, so they don't blink: one missed for up to three frames comes from the frames around it, one that's only there for a single frame goes. Kept in work/heels.json."""
    global P; P = P_; f = P.work / 'heels.json'
    if hasattr(P, '_heels'): return
    if not f.exists() or f.stat().st_mtime < (P.work / 'masks.cache').stat().st_mtime:
        ready(P); P._heels = None
        with get_context('fork').Pool(8) as p: L = p.map(_one, range(P.N), chunksize=40)
        cut = set(P.cfg.get('source_cuts', [])); same = lambda a, i, d: next((b for b in L[i] if max(abs(a[1][0] - b[1][0]), abs(a[1][1] - b[1][1])) < 5 + 2 * d), None) if 0 <= i < P.N else None
        out = [[a for a in L[i] if any(same(a, i + d, abs(d)) for d in (-3, -2, -1, 1, 2, 3))] for i in range(P.N)]
        for i in range(P.N):
            for a in L[i]:
                if same(a, i + 1, 1): continue
                for d in (2, 3, 4):
                    b = same(a, i + d, d)
                    if b and not cut & set(range(i + 1, i + d + 1)):
                        for e in range(1, d): out[i + e].append((np.array(a) + (np.array(b) - a) * e / d).tolist())
                        break
        f.write_text(json.dumps(out))
    P._heels = json.loads(f.read_text())
def draw(o, lines, at):  # at: a point on the stage -> a point in this picture
    for a, b in lines: cv.line(o, at(a), at(b), 1, 1)
