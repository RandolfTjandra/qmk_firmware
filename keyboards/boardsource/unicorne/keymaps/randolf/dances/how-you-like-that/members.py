"""Where each of the four is in every frame, told apart by what they wear, for a camera that stays on one of them (shots_lisa.py and so on).
    python members.py     writes work/members.npy (frame, who) = x in stage pixels
What each one looks like is learned from the frames where a person was already named: the balanced and first camera paths. From FIRST on, leads.py knows."""
import itertools, json, sys
from multiprocessing import get_context
from pathlib import Path
import numpy as np, cv2 as cv
HERE = Path(__file__).resolve().parent; sys.path[:0] = [str(HERE.parents[1] / 'tools/dance'), str(HERE)]
from project import Project
import track
P = Project(HERE.name); LAST = 2660; WHO = 'ABCD'; CUT = 1910
def looks(i):  # colours down each person found: hair, arms, chest, thighs, knees, shins
    im = P.color(i); lab = cv.cvtColor(cv.GaussianBlur(im, (3, 3), 0), cv.COLOR_BGR2LAB).astype(float); mask = P.masks[i] > 100; out = []
    for p in PEOPLE[i]:
        ok = p[:, 2] > .15; s, h = [j for j in (6, 7) if ok[j]], [j for j in (13, 14) if ok[j]]
        if not s or not h: continue
        sm, hm = p[s, :2].mean(axis=0), p[h, :2].mean(axis=0); t = np.hypot(*(sm - hm))
        if t < 12: continue
        def at(pts, r):
            v = []
            for q in pts:
                x, y = int(q[0]), int(q[1]); n = max(2, int(r * t)); a = np.s_[max(0, y - n):max(0, y + n + 1), max(0, x - n):max(0, x + n + 1)]; m = mask[a]
                if m.sum() > 4: v.append(np.r_[np.median(lab[a][m], axis=0)])
            return np.mean(v, axis=0) if v else np.full(3, np.nan)
        mid = lambda pairs, w=.5: [p[u, :2] * (1 - w) + p[v, :2] * w for u, v in pairs if ok[u] and ok[v]]
        face = p[:5][ok[:5], :2].mean(axis=0) if ok[:5].any() else sm - (0, .4 * t); legs = [(13, 15), (14, 16)]; shin = [(15, 17), (16, 18)]
        f = [at([face - (0, .2 * t)], .1), at([face - (.2 * t, 0), face + (.2 * t, 0)], .06), at([sm - (.25 * t, .05 * t), sm + (.25 * t, -.05 * t)], .07), at(mid([(6, 8), (7, 9)], .75), .06), at(mid([(8, 10), (9, 11)]), .05), at([sm * .6 + hm * .4], .1), at([sm * .25 + hm * .75], .08), at(mid(legs), .07), at(mid(legs, 1), .07), at(mid(shin, .35), .06), at(mid(shin, .7), .06), at(mid(shin, 1.05), .06)]
        out.append(((sm[0] + hm[0]) / 2, t, np.concatenate(f)))
    return out
def main():
    global PEOPLE
    PEOPLE = track.joints(P)[:LAST]
    with get_context('fork').Pool(8) as p: seen = p.map(looks, range(LAST), chunksize=40)
    for i, s in enumerate(seen):  # the light changes: compare with the others on stage at the same time
        if s: m = np.nanmedian([v[2] for v in s], axis=0) if len(s) > 1 else 128; seen[i] = [(x, t, np.r_[f, f - m]) for x, t, f in s]
    X, y, fr = [], [], []
    for v in ('balanced',):
        c = json.loads((P.out / f'camera_{v}.json').read_text()); who = np.array(c['person'][:LAST]); change = np.flatnonzero(who[1:] != who[:-1])
        for i in range(0, LAST):
            if who[i] not in WHO or (len(change) and abs(change - i).min() < 12): continue
            near = [(abs(s[0] - c['x'][i]), k) for k, s in enumerate(seen[i])]
            if near and min(near)[0] < 10 and sorted(near + [(99, 0)])[1][0] > 22: X.append(seen[i][min(near)[1]][2]); y.append(WHO.index(who[i])); fr.append(i)
    X, y, fr = np.array(X), np.array(y), np.array(fr); mean, sd = np.nanmean(X, axis=0), np.nanstd(X, axis=0) + 1e-6; norm = lambda a: np.c_[np.nan_to_num((a - mean) / sd), np.ones(len(a))]
    def fit(Z, y): R = np.eye(Z.shape[1]) * len(Z) * .02; w = 1 / np.bincount(y, minlength=4)[y] * len(y) / 4; return np.linalg.solve(Z.T @ (Z * w[:, None]) + R, Z.T @ (np.eye(4)[y] * w[:, None]))
    Z = norm(X); right = 0
    for k in range(5): hold = (fr // 100) % 5 == k; right += (np.argmax(Z[hold] @ fit(Z[~hold], y[~hold]), axis=1) == y[hold]).sum()  # tested on seconds it hasn't seen
    print(f'{len(y)} named examples {np.bincount(y).tolist()}; one frame on its own is right {100 * right / len(y):.0f}% of the time'); W = fit(Z, y)
    named = {}
    for i, k, x in zip(fr, y, X): named.setdefault(i, {})[k] = x
    # the most likely way through: who is who in every frame, everybody moving smoothly
    prev = None; back = []; states = []
    for i in range(LAST):
        s = seen[i]; n = len(s); L = norm(np.array([v[2] for v in s])) @ W if n else np.zeros((0, 4)); x = np.array([v[0] for v in s] + [np.nan])
        st = np.array([a for a in itertools.product(range(n + 1), repeat=4) if len({k for k in a if k < n}) == sum(k < n for k in a) and sum(k == n for k in a) <= max(1, 4 - n)]); C = np.c_[-1.6 * L.reshape(n, 4).T, np.full(4, .35)]; cost = sum(C[k, st[:, k]] for k in range(4))
        for k, f in named.get(i, {}).items():
            j = [q for q in range(n) if np.array_equal(s[q][2], f, equal_nan=True)]
            if j: cost = cost + 2 * (st[:, k] != j[0])
        pos = x[st]
        if prev is not None:
            pc, pp = prev
            if len(pc) > 60: keep = np.argsort(pc)[:60]
            else: keep = np.arange(len(pc))
            pos = np.where(np.isnan(pos), np.nan, pos); d = abs(pos[None] - pp[keep][:, None]); d = np.where(np.isnan(d), 6, d); step = np.minimum(np.where(d > 12, 12 + 2 * (d - 12), d), 90).sum(axis=2) * (.0 if i == CUT else .045); tot = pc[keep][:, None] + step; b = tot.argmin(axis=0); cost = cost + tot[b, np.arange(len(st))]; b = keep[b]
            pos = np.where(np.isnan(pos), pp[b], pos); back.append(b)
        else: back.append(None)
        states.append(np.where(st < n, x[st], np.nan)); prev = (cost - cost.min(), pos)
    out = np.full((P.N, 4), np.nan); k = int(prev[0].argmin())
    for i in range(LAST - 1, -1, -1):
        out[i] = states[i][k]
        if back[i] is not None: k = int(back[i][k])
    import leads; leads.load()
    with get_context('fork').Pool(8) as p: tops = p.map(leads.dark_tops, range(leads.FIRST, leads.N), chunksize=20)
    J, T, used = leads.track(tops); out[LAST:] = np.nanmean(J[:, :, [6, 7, 13, 14], 0], axis=2) / 2
    print('found', dict(zip(WHO, (~np.isnan(out)).mean(axis=0).round(3))), 'longest gaps', [max((len(list(g)) for v, g in itertools.groupby(np.isnan(out[:, k])) if v), default=0) for k in range(4)])
    wrong = 0
    for i, k in zip(fr, y): wrong += not any(q == k and abs(out[i, q] - s[0]) < 1 for q in range(4) for s in seen[i]) if not np.isnan(out[i, k]) else 0
    np.save(P.work / 'members.npy', out)
    for v in ('balanced',):
        c = json.loads((P.out / f'camera_{v}.json').read_text()); who = np.array(c['person']); ch = np.flatnonzero(who[1:] != who[:-1]); bad = [i for i in range(LAST) if who[i] in WHO and abs(ch - i).min() > 12 and abs(out[i, WHO.index(who[i])] - c['x'][i]) > 30]; print(v, 'disagrees in', len(bad), 'frames; seconds', sorted({b // 20 for b in bad}))
if __name__ == '__main__': main()
