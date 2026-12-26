"""Where each member is in every frame, told apart by what they wear, for a camera that stays on one of them. Learned from the camera paths where they're already named.
    dance.py members NAME [VERSION ...]     writes work/members.npy (frame, who) = x in stage pixels. VERSION: cameras whose names are right (default: balanced)
    --fill: also cut out anyone the cutouts miss, for these cameras only
A project can have its members_extra.py with extra(P, out) to correct the result."""
import functools, importlib, importlib.util, itertools, json, sys
from multiprocessing import get_context
from pathlib import Path
import numpy as np, cv2 as cv
import track
def looks(i):  # colours down each person found: hair, arms, chest, thighs, knees, shins
    im = P.color(i); lab = cv.cvtColor(cv.GaussianBlur(im, (3, 3), 0), cv.COLOR_BGR2LAB).astype(float); mask = P.masks[i] > 100; out = []
    for p in PEOPLE[i]:
        p = p - (*P.crop, 0)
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
@functools.lru_cache(None)
def ways(n, K):  # every way to match K members with the n people found; n itself means "not found"
    a = np.array(list(itertools.product(range(n + 1), repeat=K))); lost = a == n; b = np.where(lost, -1 - np.arange(K), a); b.sort(axis=1)
    return a[(np.diff(b, axis=1) != 0).all(axis=1) & (lost.sum(axis=1) <= max(1, K - n))]
def no_jumps(out, cuts=()):
    """Drops a few frames where somebody seems to be right across the stage and back: that's somebody else."""
    out = out.copy()
    for k in range(out.shape[1]):
        i = np.flatnonzero(~np.isnan(out[:, k])); x = out[i, k]; new = np.flatnonzero((abs(np.diff(x)) > 40 + 4 * np.diff(i)) | np.isin(i[1:], cuts)) + 1; parts = np.split(np.arange(len(i)), new)
        for b, p in enumerate(parts[1:-1], 1):
            l, r = parts[b - 1][-1], parts[b + 1][0]
            if len(p) < 12 and not any(i[l] < c <= i[r] for c in cuts) and abs(x[p] - np.interp(i[p], [i[l], i[r]], [x[l], x[r]])).min() > 60: out[i[p], k] = np.nan
    return out
def find(P_, cams=('balanced',), last=None):
    global PEOPLE, P
    P = P_; LAST = last or P.cfg.get('members_until', P.N); cams = [json.loads((P.out / f'camera_{v}.json').read_text()) for v in cams]; WHO = members(P, cams[0]); K = len(WHO); CUTS = P.cfg.get('source_cuts', [])
    PEOPLE = track.joints(P)[:LAST]
    with get_context('fork').Pool(8) as p: seen = p.map(looks, range(LAST), chunksize=40)
    for i, s in enumerate(seen):  # the light changes: compare with the others on stage at the same time
        if s: m = np.nanmedian([v[2] for v in s], axis=0) if len(s) > 1 else 128; seen[i] = [(x, t, np.r_[f, f - m]) for x, t, f in s]
    X, y, fr = [], [], []
    for c in cams:
        who = np.array(c['person'][:LAST]); change = np.flatnonzero(who[1:] != who[:-1])
        for i in range(0, LAST):
            if who[i] not in WHO or (len(change) and abs(change - i).min() < 12): continue
            near = [(abs(s[0] - c['x'][i]), k) for k, s in enumerate(seen[i])]
            if near and min(near)[0] < 10 and sorted(near + [(99, 0)])[1][0] > 22: X.append(seen[i][min(near)[1]][2]); y.append(WHO.index(who[i])); fr.append(i)
    X, y, fr = np.array(X), np.array(y), np.array(fr); mean, sd = np.nanmean(X, axis=0), np.nanstd(X, axis=0) + 1e-6; norm = lambda a: np.c_[np.nan_to_num((a - mean) / sd), np.ones(len(a))]
    def fit(Z, y): R = np.eye(Z.shape[1]) * len(Z) * .02; w = 1 / np.bincount(y, minlength=K)[y] * len(y) / K; return np.linalg.solve(Z.T @ (Z * w[:, None]) + R, Z.T @ (np.eye(K)[y] * w[:, None]))
    Z = norm(X); right = 0
    for k in range(5): hold = (fr // 100) % 5 == k; right += (np.argmax(Z[hold] @ fit(Z[~hold], y[~hold]), axis=1) == y[hold]).sum()  # tested on seconds it hasn't seen
    print(f'{len(y)} named examples {np.bincount(y).tolist()}; one frame on its own is right {100 * right / len(y):.0f}% of the time'); W = fit(Z, y)
    named = {}
    for i, k, x in zip(fr, y, X): named.setdefault(i, {})[k] = x
    # the most likely way through: who is who in every frame, everybody moving smoothly
    prev = None; back = []; states = []
    for i in range(LAST):
        s = seen[i]; n = len(s); L = norm(np.array([v[2] for v in s])) @ W if n else np.zeros((0, K)); x = np.array([v[0] for v in s] + [np.nan])
        st = ways(n, K); C = np.c_[-1.6 * L.reshape(n, K).T, np.full(K, .35)]; cost = sum(C[k, st[:, k]] for k in range(K))
        for k, f in named.get(i, {}).items():
            j = [q for q in range(n) if np.array_equal(s[q][2], f, equal_nan=True)]
            if j: cost = cost + 2 * (st[:, k] != j[0])
        if len(st) > 400: best = np.argsort(cost)[:400]; st, cost = st[best], cost[best]
        pos = x[st]
        if prev is not None:
            pc, pp = prev
            if len(pc) > 60: keep = np.argsort(pc)[:60]
            else: keep = np.arange(len(pc))
            pos = np.where(np.isnan(pos), np.nan, pos); d = abs(pos[None] - pp[keep][:, None]); d = np.where(np.isnan(d), 6, d); step = np.minimum(np.where(d > 12, 12 + 2 * (d - 12), d), 90).sum(axis=2) * (.0 if i in CUTS else .045); tot = pc[keep][:, None] + step; b = tot.argmin(axis=0); cost = cost + tot[b, np.arange(len(st))]; b = keep[b]
            pos = np.where(np.isnan(pos), pp[b], pos); back.append(b)
        else: back.append(None)
        states.append(np.where(st < n, x[st], np.nan)); prev = (cost - cost.min(), pos)
    out = np.full((P.N, K), np.nan); k = int(prev[0].argmin())
    for i in range(LAST - 1, -1, -1):
        out[i] = states[i][k]
        if back[i] is not None: k = int(back[i][k])
    if (P.dir / 'members_extra.py').exists(): spec = importlib.util.spec_from_file_location('members_extra', P.dir / 'members_extra.py'); own = importlib.util.module_from_spec(spec); spec.loader.exec_module(own); out = own.extra(P, out)
    out = no_jumps(out, CUTS)
    np.save(P.work / 'members.npy', out); print('found', dict(zip(WHO, (~np.isnan(out)).mean(axis=0).round(2).tolist())), 'longest gaps in frames', dict(zip(WHO, [max((len(list(g)) for v, g in itertools.groupby(np.isnan(out[:, k])) if v), default=0) for k in range(K)])))
    for c in cams:
        who = np.array(c['person'][:LAST]); ch = np.flatnonzero(who[1:] != who[:-1]); bad = [i for i in range(LAST) if who[i] in WHO and (not len(ch) or abs(ch - i).min() > 12) and abs(out[i, WHO.index(who[i])] - c['x'][i]) > 30]; print('disagrees with a named camera in', len(bad), 'frames; seconds', sorted({b // 20 for b in bad}))
def fill(P):
    """Cuts out the people the cutouts miss, in a copy only the member cameras use (work/masks_members.cache): the others stay as they are."""
    M = np.array(P.masks); track.fill(P, M=M); M.tofile(P.work / 'masks_members.cache')
def members(P, cam):  # the letters that are one person (group shots aren't)
    groups = getattr(importlib.import_module('shots_balanced'), 'GROUPS', ''); return [k for k in cam['who'] if k not in groups]
def shots(file, k):
    """What a shots_VERSION.py needs to stay on member k: a mark every half second, closer and further at the same moments of the music as the balanced camera."""
    d = Path(file).resolve().parent; b = importlib.import_module('shots_balanced'); cfg = json.loads((d / 'project.json').read_text()); names = [w for w in b.who if w not in getattr(b, 'GROUPS', '')]
    own = {'MASKS': 'masks_members.cache'} if (d / 'work/masks_members.cache').exists() else {}
    everyone = np.load(d / 'work/members.npy'); x = everyone[:, names.index(k)].copy(); i = np.arange(len(x)); ok = ~np.isnan(x); cuts = [0, *cfg.get('source_cuts', []), len(x)]
    for a, z in zip(cuts, cuts[1:]):
        m = ok[a:z]
        if m.any(): x[a:z] = np.interp(i[a:z], i[a:z][m], x[a:z][m])
    seen = np.memmap(d / 'work' / own.get('MASKS', 'masks.cache'), mode='r', dtype='uint8').reshape(-1, 400, cfg['width'])
    empty = lambda f: (seen[f][:, max(0, int(x[f]) - 12):int(x[f]) + 13] > 100).sum() < 1500
    for f in np.flatnonzero(~ok):  # nowhere to be seen: she's behind somebody, so stay on them and not on the empty floor in between
        rest = everyone[f][~np.isnan(everyone[f])]
        if len(rest) and abs(rest - x[f]).min() > 25 and empty(f): x[f] = rest[abs(rest - x[f]).argmin()]
    return {**own, 'who': b.who, 'LENSES': b.LENSES, 'LENS': [(s, n if n in ('close', 'full') else 'arms') for s, n in b.LENS], 'QUICK': True, 'ARMS': .4, 'TRACK': True,
            'FOLLOW': [(f / 20, float(np.median(x[max(0, f - 2):f + 3])), k) for f in range(0, len(x), 10)]}
