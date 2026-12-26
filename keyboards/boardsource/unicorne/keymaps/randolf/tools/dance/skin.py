"""Learns what colour skin is in this video, so clothes come out white and skin black whatever the light.

Faces are skin and chests, hair and shoes aren't; an arm or leg counts as whichever it looks more like. Learned afresh every
5 s from the 15 s around it, because the light changes. The result is work/skin.npy: for each stretch, how skin-like every colour is."""
from multiprocessing import get_context
import numpy as np, cv2 as cv
import track
from project import FPS
BITS, STEP, REACH = 5, 5 * FPS, 8 * FPS  # colours in 32 x 32 x 32 boxes of LAB; frames per stretch; frames either side it learns from
def boxes(bgr):
    a = cv.cvtColor(cv.GaussianBlur(bgr, (3, 3), 0), cv.COLOR_BGR2LAB); a = a.astype(int)  # colour gets finer steps than brightness: it varies less
    return (a[..., 0] >> 3) << 10 | np.clip((a[..., 1] - 104) // 3, 0, 31) << 5 | np.clip((a[..., 2] - 80) // 3, 0, 31)
def lit(P, i, bgr):
    """With "even_light": true in project.json (stage lights that go up and down): the people as bright as they'd be with the lights on."""
    if not P.cfg.get('even_light'): return bgr
    a = bgr[cv.erode((P.masks[i] > 128).astype('uint8'), np.ones((5, 5), 'uint8')) > 0]
    k = np.clip(205 / max(1, np.percentile(a.max(axis=1), 97)), 1, 3) if len(a) > 200 else 1; return cv.convertScaleAbs(bgr, alpha=float(k))
def _samples(i):
    im = lit(P, i, P.color(i)); lab = cv.cvtColor(im, cv.COLOR_BGR2LAB).astype(float); box = boxes(im); m = cv.erode((P.masks[i] > 128).astype('uint8'), np.ones((3, 3), 'uint8')) > 0; yes, no = [], []
    def at(p, r):  # the pixels of the cutout around a point
        x, y, r = int(p[0]), int(p[1]), max(1, int(r)); s = np.s_[max(0, y - r):max(0, y + r + 1), max(0, x - r):max(0, x + r + 1)]; k = m[s]
        return (lab[s][k], box[s][k]) if k.sum() >= 3 else None
    for q in JOINTS[i]:
        p, ok = q[:, :2] - P.crop, q[:, 2] > .3
        if not (ok[[0, 1, 2]].all() and ok[6] and ok[7] and (ok[13] or ok[14])): continue
        s = (p[6] + p[7]) / 2; h = p[[j for j in (13, 14) if ok[j]]].mean(axis=0); t = np.hypot(*(s - h)); eyes = (p[1] + p[2]) / 2
        if t < 18: continue
        face, chest = at(p[0] * .5 + eyes * .5, .07 * t), at(s + (h - s) * .3, .1 * t)
        if face is None or chest is None: continue
        f, c = np.median(face[0], axis=0), np.median(chest[0], axis=0)
        if np.abs(f - c).sum() < 30: continue  # turned away, or something in front of her
        yes.append(face[1]); no += [chest[1]]
        up = (eyes - s) / max(1, np.hypot(*(eyes - s))); hair = at(eyes + up * .3 * t, .05 * t)
        if hair is not None: no.append(hair[1])
        side = np.array([-up[1], up[0]])
        for d in (-.24, .24):  # hair hanging beside her face, down to her shoulders; when it's really cheek or neck it looks like the face, and is left out
            for e in (0, -.2, -.4):
                g = at(eyes + side * d * t + up * e * t, .04 * t)
                if g is not None and np.abs(np.median(g[0], axis=0) - f).sum() > 26: no.append(g[1])
        for a, b in ((6, 8), (8, 10), (7, 9), (9, 11), (13, 15), (15, 17), (14, 16), (16, 18)):
            if not (ok[a] and ok[b]): continue
            for u in (.35, .65):
                g = at(p[a] + (p[b] - p[a]) * u, .04 * t)
                if g is None: continue
                v = np.median(g[0], axis=0); df, dc = (np.hypot((v[0] - w[0]) * .5, np.hypot(*(v[1:] - w[1:]) * 1.5)) for w in (f, c))
                if df < 45 and df < .6 * dc: yes.append(g[1])
                elif dc < .6 * df: no.append(g[1])
            if b in (17, 18):
                g = at(p[b] + (p[b] - p[a]) * .22, .06 * t)
                if g is not None: no.append(g[1])
    j = lambda a: np.bincount(np.concatenate(a), minlength=1 << 15) if a else np.zeros(1 << 15, int)
    y, n = j(yes), j(no); return np.flatnonzero(y), y[y > 0], np.flatnonzero(n), n[n > 0]
def learn(P_):
    global P, JOINTS; P = P_; JOINTS = track.joints(P)
    with get_context('fork').Pool(8) as p: S = p.map(_samples, range(0, P.N, 2), chunksize=30)
    out = []
    def soft(a): # nearby colours count too
        a = a.reshape(32, 32, 32).astype('float32'); g = np.array([.06, .24, .4, .24, .06], 'float32')
        for ax in range(3): a = np.apply_along_axis(lambda v: np.convolve(v, g, 'same'), ax, a)
        return a.ravel()
    for c in range(STEP // 2, P.N + STEP // 2, STEP):
        y, n = np.zeros(1 << 15), np.zeros(1 << 15)
        for k in range(max(0, c - REACH) // 2, min(P.N, c + REACH) // 2):
            a, b, d, e = S[min(k, len(S) - 1)]; y[a] += b; n[d] += e
        y, n = soft(y / max(1, y.sum())), soft(n / max(1, n.sum())); out.append((255 * y / (y + n + 2e-6)).astype('uint8'))
    np.save(P.work / 'skin.npy', np.stack(out)); print('learned the skin colour from', sum(int(s[1].sum()) for s in S), 'pixels')
def ready(P):  # before several workers start, or they'd all learn it at once
    if P.cfg.get('skin', True) not in (False, 'warm') and not (P.work / 'skin.npy').exists(): learn(P)
def mask(P, i, bgr):
    if not hasattr(P, '_skin'):
        if not (P.work / 'skin.npy').exists(): learn(P)
        P._skin = np.load(P.work / 'skin.npy')
    u = np.clip((i - STEP / 2) / STEP, 0, len(P._skin) - 1); k = int(u); b = boxes(bgr); m = P._skin[k][b] * (1 - (u - k)) + P._skin[min(k + 1, len(P._skin) - 1)][b] * (u - k)
    m = (cv.GaussianBlur(m.astype('float32'), (0, 0), .8) > 120).astype('uint8') * 255
    return cv.morphologyEx(m, cv.MORPH_CLOSE, cv.getStructuringElement(cv.MORPH_ELLIPSE, (3, 3)))
