"""The camera for a video that is itself cut together from many shots (EDIT = True in shots_VERSION.py, "source_cuts" in project.json).
Every shot gets its own framing, and the screen cuts where the video cuts. Whoever is followed is always centred and about the same height:
the whole body when it's in the picture, otherwise from the head down to the edge of the picture. A new letter inside a shot is a quick pan. WIDTH = {262: 210}: the shot that starts at frame 262 shows this many stage pixels across."""
import json
import numpy as np
from project import FPS, H, ROWS
import track
TALL, HEADS, ARMS = .84, 1.95, 1.22  # how much of the 122 rows they fill; the least width in head sizes; how far it may pull back for arms
def person(P, i, x):  # head top, feet (or None), head size of whoever's joints are nearest to x
    best = None
    for p in P._joints[i]:
        p = p - (*P.crop, 0); ok = p[:, 2] > .15; s = [j for j in (6, 7) if ok[j]]; hd = [j for j in range(5) if ok[j]]
        if not s: continue
        q = p[hd, 0].mean() if hd else p[s, 0].mean(); d = min(abs(q - x), abs(p[s, 0].mean() - x))
        if d < 45 and (best is None or d < best[0]):
            size = max(6., abs(p[5, 1] - p[hd, 1].mean())) if hd and ok[5] else np.nan; a = [j for j in (17, 18) if p[j, 2] > .25]
            best = d, (p[hd, 1].mean() - size) if hd else np.nan, (p[a, 1].max() + .7 * (0 if size != size else size)) if a else None, size
    return best and best[1:]
def build(P, v, shots):
    P._joints = track.joints(P); N = P.N; cuts = [0, *[c for c in P.cfg['source_cuts'] if 0 < c < N], N]; f = np.array([round(s * FPS) for s, _, _ in shots.FOLLOW]); px = np.array([x for _, x, _ in shots.FOLLOW], float); ws = np.array([w for _, _, w in shots.FOLLOW])
    x, top, width, who = np.empty(N), np.empty(N), np.empty(N), np.empty(N, 'U1'); pans = []; short = []
    fill = lambda a, d: np.interp(np.arange(len(a)), np.flatnonzero(~np.isnan(a)), a[~np.isnan(a)]) if (~np.isnan(a)).any() else np.full(len(a), float(d))
    tri = lambda a, r: np.convolve(np.pad(a, r, mode='edge'), np.bartlett(2 * r + 3)[1:-1] / np.bartlett(2 * r + 3).sum(), 'valid'); win = lambda a, r: np.lib.stride_tricks.sliding_window_view(np.pad(a, r, mode='edge'), 2 * r + 1)
    from camera import reach
    for a, b in zip(cuts, cuts[1:]):
        m = np.flatnonzero((f >= a) & (f < b)); i = np.arange(a, b)
        if not len(m): m = [int(abs(f - a).argmin())]
        near = np.array([m[int(abs(f[m] - k).argmin())] for k in i]); who[a:b] = ws[near]; parts = [0, *(np.flatnonzero(who[a + 1:b] != who[a:b - 1]) + 1), b - a]; X = np.empty(b - a)
        for s, e in zip(parts, parts[1:]): k = [q for q in m if ws[q] == who[a + s] and a + s - 10 <= f[q] <= a + e + 10]; X[s:e] = np.interp(i[s:e], f[k], px[k])
        hd, lo, sz = np.full(b - a, np.nan), np.full(b - a, np.nan), np.full(b - a, np.nan)
        for k in range(b - a):
            q = person(P, a + k, X[k]); M = P.masks[a + k]; c = (M[:, max(0, int(X[k]) - 10):int(X[k]) + 11] > 100).mean(axis=1) > .4; r = np.flatnonzero(c)
            if q: hd[k], sz[k] = q[0], q[2]; lo[k] = H if q[1] is None else min(H, q[1])
            elif len(r): hd[k] = r[0]; lo[k] = H if r[-1] > H - 6 else r[-1]
        hd, lo, sz = fill(hd, .15 * H), fill(lo, H), fill(sz, 0)
        if (lo > H - 8).mean() > .5 and lo.min() > .8 * H: lo[:] = H
        for s, e in zip(parts, parts[1:]):
            r = min(10, max(1, (e - s) // 2)); h = tri(np.percentile(win(hd[s:e], r), 12, axis=1), min(8, r)); l = tri(np.percentile(win(lo[s:e], r), 85, axis=1), min(8, r)); z = tri(np.median(win(sz[s:e], r), axis=1), min(8, r)); w = np.maximum((l - h) / TALL * 32 / ROWS, HEADS * z); w = np.clip(w, 40, 1.9 * H * 32 / ROWS)
            xx = tri(np.median(win(X[s:e], min(2, r)), axis=1), min(4, r)); arm = reach(P, xx, np.maximum(h, 0), l, a + s).max(axis=1); need = 0 * w if (l > H - 2).all() else np.minimum(2.12 * np.median(win(arm, min(3, r)), axis=1), ARMS * w); w = np.maximum(w, np.percentile(win(np.maximum(need, w), r), 75, axis=1)); w = tri(w, min(8, r))
            if a in getattr(shots, 'WIDTH', {}): w = np.full(e - s, float(shots.WIDTH[a]))
            x[a + s:a + e], width[a + s:a + e], top[a + s:a + e] = xx, w, l + w / 32 * 1.0 - w / 32 * ROWS
            if (h < top[a + s:a + e] - 2).any(): short.append(round((a + s) / FPS, 1))
        for c in parts[1:-1]:
            n = 5; j = np.arange(max(a, a + c - n), min(b, a + c + n)); e = (j - j[0] + 1) / (len(j) + 1); e = e * e * (3 - 2 * e); pans.append((a + c) / FPS)
            for arr in (x, width, top): arr[j] = arr[np.minimum(j, a + c - 1)] * (1 - e) + arr[np.maximum(j, a + c)] * e
    print('seconds each:', {n: round(float((who == k).mean() * N / FPS), 1) for k, n in shots.who.items()}, '; shots:', len(cuts) - 1, '; quick pans at', pans, '; heads cut off in shots at', short, '; width %.0f to %.0f' % (width.min(), width.max()))
    (P.out / f'camera_{v}.json').write_text(json.dumps({'fps': FPS, 'rows': ROWS, 'who': shots.who, 'x': x.round(1).tolist(), 'top': top.round(1).tolist(), 'width': width.round(1).tolist(), 'person': who.tolist(), 'lens': ['shot'] * N}))
