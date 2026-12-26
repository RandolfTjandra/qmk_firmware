"""Who's moving, and a first camera path from it: goes to whoever moves the most and stays a while before moving on."""
from multiprocessing import get_context
import numpy as np, cv2 as cv
from project import H, FPS
def _moves(a):
    out = []; grey = lambda i: cv.GaussianBlur(cv.cvtColor(P.color(i), cv.COLOR_BGR2GRAY), (0, 0), 1.5).astype('int16'); p = grey(max(0, a - 1))
    for i in range(a, min(P.N, a + 200)): g = grey(i); out.append((abs(g - p) > 14)[int(.22 * H):int(.93 * H)].sum(axis=0)); p = g
    return np.array(out)
def action(P_):
    """Movement at every place across the stage, per frame, over about one person's width and three quarters of a second."""
    global P; P = P_; f = P.work / 'action.npy'
    if f.exists(): return np.load(f)
    with get_context('fork').Pool(8) as p: m = np.concatenate(p.map(_moves, range(0, P.N, 200))).astype('float32')
    k, w = np.bartlett(45), np.hanning(15); w /= w.sum(); m = np.stack([np.convolve(r, k, 'same') for r in m]); m = np.apply_along_axis(lambda c: np.convolve(np.pad(c, 7, mode='edge'), w, 'valid'), 0, m)
    np.save(f, m); return m
def report(P, v, cam):
    """Moments (a second or longer) where somebody else is moving clearly more than the person in view."""
    A = action(P); best = np.maximum(A.max(axis=1), 60); mine = np.array([A[i, max(0, round(x) - 10):round(x) + 11].max(initial=0) for i, x in enumerate(cam['x'])]); runs = []
    for h in range(P.N // 10):
        s = slice(h * 10, h * 10 + 10)
        if best[s].mean() > 60 and mine[s].sum() < .6 * best[s].sum():
            if runs and h - runs[-1][1] <= 1: runs[-1][1] = h
            else: runs.append([h, h])
    print(f'{v}: follows {100 * np.minimum(1, mine / best).mean():.0f}% of the most movement; somebody else moves more at', ', '.join(f'{a / 2}-{(b + 1) / 2} s (x {int(np.median(A[a * 10:b * 10 + 10].argmax(axis=1)))})' for a, b in runs if b > a) or 'no point')
def draft(P):
    A = action(P); xs = np.arange(24, P.W - 23, 8); step = FPS // 2; n = P.N // step; score = np.full(len(xs), 0.); back = []
    d = abs(xs[:, None] - xs[None]); cost = np.where(d <= 40, d * .004, 1.6)  # walking with her is cheap; changing person has to be worth it
    for h in range(n):
        s = slice(h * step, (h + 1) * step); act = A[s].mean(axis=0); body = np.stack([(P.masks[i, 80:360] > 100).mean(axis=0) for i in range(s.start, s.stop, 5)]).mean(axis=0)
        body = np.convolve(body, np.bartlett(41) / 20, 'same'); q = .6 * act[xs] / max(act.max(), 60) + .6 * body[xs] / max(body.max(), .05)
        t = score[:, None] - cost; back.append(t.argmax(axis=0)); score = t.max(axis=0) + q
    path = [int(score.argmax())]
    for b in back[:0:-1]: path.append(int(b[path[-1]]))
    x = xs[path[::-1]]; who, rows = 'A', []
    for h in range(n):
        if h and abs(int(x[h]) - int(x[h - 1])) > 40: who = 'B' if who == 'A' else 'A'
        rows.append((h / 2, int(x[h]), who))
    (P.dir / 'shots_first.py').write_text(f'''"""First camera path, drawn up automatically: it goes to whoever moves the most.
FOLLOW: (second, x, who). x is where she stands, in stage pixels (0 to {P.W}; out/sheet*.jpg has a ruler). A new letter is a quick pan.
LENS: (second, name). The camera eases from one to the next. Name the dancers in `who` once you know who's who."""
who = {{'A': 'somebody', 'B': 'somebody else'}}
FOLLOW = [
''' + '\n'.join('    ' + ' '.join(f'{r},' for r in rows[k:k + 6]) for k in range(0, n, 6)) + f'''
]
LENSES = {{'close': .215, 'full': .285, 'arms': .37, 'wide': .55, 'group': .95}}  # frame width / her height
LENS = [(0, 'full'), ({P.N / FPS}, 'full')]
QUICK = True  # change person with one quick pan
ARMS = .36  # when her arms would be cut off, pull back as far as this (0 = never)
''')
