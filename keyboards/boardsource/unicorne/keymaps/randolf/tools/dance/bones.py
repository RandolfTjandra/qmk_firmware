"""Uses everybody's joints to repair the cutouts. dance.py bones NAME (after fill and room)
A top the colour of the wall leaves a hole in the body, and a fast leg blurs into the floor: the body between shoulders and hips and the legs
between hips, knees and ankles are filled in. "still": [[x, y, w, h]] in project.json are things that stand in front of the dancers and aren't
part of them (needs the empty room, from dance.py room). The cutouts before this are kept in work/masks_bones.cache."""
import shutil
from multiprocessing import get_context
import numpy as np, cv2 as cv
from project import H
import track
SURE = .3
def _at(q): return int(round(q[0])), int(round(q[1]))
def people(P, i):  # joints on the stage, how sure, and the length of the torso
    for p in P._joints[i]:
        p = p - (*P.crop, 0); ok = p[:, 2] > SURE; s, h = [j for j in (6, 7) if ok[j]], [j for j in (13, 14) if ok[j]]
        if s and h: t = np.hypot(*(p[s, :2].mean(axis=0) - p[h, :2].mean(axis=0))); yield p[:, :2], ok, max(12., t)
def ready(P):
    if not hasattr(P, '_joints'): P._joints = track.joints(P)
def legs(P, i):
    """Where bare legs are, from halfway down the thigh to the ankle ("legs": "bare" in project.json)."""
    z = np.zeros((H, P.W), 'uint8')
    for p, ok, t in people(P, i):
        for h, k, a in ((13, 15, 17), (14, 16, 18)):
            if ok[h] and ok[k]: cv.line(z, _at(p[h] * .45 + p[k] * .55), _at(p[k]), 1, max(3, int(.3 * t)))
            if ok[k] and ok[a]: cv.line(z, _at(p[k]), _at(p[k] * .12 + p[a] * .88), 1, max(3, int(.24 * t)))
    return z > 0
def bare(P, i):
    """Where skin can be ("skin_places": true in project.json): faces, necks, arms, hands and legs; not hair, shiny clothes or belts. Away from everybody whose joints are known, anywhere."""
    z = np.zeros((H, P.W), 'uint8'); known = z.copy()
    for p in P._joints[i]:
        ok = p[:, 2] > .15; p = p[:, :2] - P.crop; hd = [j for j in range(5) if ok[j]]; s = [j for j in (6, 7) if ok[j]]
        if not s: continue
        n = p[s].mean(axis=0); h = [j for j in (13, 14) if ok[j]]; t = np.hypot(*(p[h].mean(axis=0) - n)) if h else 0; r = np.hypot(*(p[hd].mean(axis=0) - n)) if hd else .4 * t; r = max(6., r, .3 * t); t = max(t, 2 * r); w = lambda k: max(3, int(k * t))
        if hd: f = p[hd].mean(axis=0); cv.ellipse(z, _at(f + (0, .05 * r)), (max(2, int(.42 * r)), max(3, int(.62 * r))), 0, 0, 360, 1, -1); cv.line(z, _at(f), _at(n + (0, .25 * r)), 1, max(2, int(.36 * r))); cv.circle(known, _at(f), int(1.7 * r), 1, -1)
        cv.line(known, _at(n), _at(p[h].mean(axis=0) if h else n + (0, 3 * r)), 1, w(1.1))
        for a, b, k in ((6, 8, .2), (8, 10, .2), (7, 9, .2), (9, 11, .2), (13, 15, .34), (14, 16, .34), (15, 17, .26), (16, 18, .26)):
            if ok[a] and ok[b]: cv.line(z, _at(p[a]), _at(p[b]), 1, w(k)); cv.line(known, _at(p[a]), _at(p[b]), 1, w(1.5 * k))
        for a, b in ((8, 10), (9, 11)):
            if ok[b]: v = p[b] - p[a] if ok[a] else np.zeros(2); v = v / max(1, np.hypot(*v)); cv.line(z, _at(p[b]), _at(p[b] + v * .3 * t), 1, w(.3))
    return (z > 0) | ~(known > 0)
def mend(P, i, m, room, still, fill=True):
    m = m.copy(); z = np.zeros((H, P.W), 'uint8'); wide = cv.dilate(m, np.ones((15, 15), 'uint8'))
    for p, ok, t in people(P, i) if fill else ():
        if ok[[6, 7, 13, 14]].all():
            q = p[[6, 7, 14, 13]]; c = q.mean(axis=0); w = abs(p[6, 0] - p[7, 0])
            u = np.zeros_like(z); cv.line(u, _at((p[6] + p[7]) / 2), _at((p[13] + p[14]) / 2), 1, max(3, int(.25 * t)))
            if (m[u > 0] > 100).mean() > .6: pass  # it's all there; the far shoulder is only a guess when somebody stands sideways
            elif w > .25 * t: cv.fillConvexPoly(z, np.round(c + (q - c) * .94).astype('int32'), 1)
            else: cv.line(z, _at((p[6] + p[7]) / 2), _at((p[13] + p[14]) / 2), 1, int(.3 * t))
        for a, b, w in ((13, 15, .22), (15, 17, .15), (14, 16, .22), (16, 18, .15)):
            if ok[a] and ok[b] and np.hypot(*(p[a] - p[b])) < 1.5 * t:
                u = np.zeros_like(z); cv.line(u, _at(p[a]), _at(p[b]), 1, max(2, int(w * t)))
                if (wide[u > 0] > 100).mean() < .7: z |= u  # joints are a little off, so a leg that's there stays as it was cut out
    add = (z > 0) & (m < 100); m[add] = 255
    if room is not None and still:
        c = cv.GaussianBlur(P.color(i), (3, 3), 0).astype('float32')
        for x, y, w, h in still:
            s = np.s_[y:y + h, x:x + w]; same = cv.morphologyEx((abs(c[s] - room[s]).max(axis=2) < 34).astype('uint8'), cv.MORPH_OPEN, np.ones((5, 5), 'uint8')); m[s][same > 0] = 0
    return m, int(add.sum())
def _one(i): return mend(P, i, P.masks[i], ROOM, P.cfg.get('still'), FILL)
def run(P_, fill=True):
    global P, ROOM, FILL; P = P_; FILL = fill; ready(P); keep = P.work / 'masks_bones.cache'; f = P.work / 'empty_room.npy'; ROOM = np.load(f) if f.exists() else None
    if not keep.exists(): shutil.copy2(P.work / 'masks.cache', keep)
    M = np.memmap(P.work / 'masks.cache', mode='r+', shape=(P.N, H, P.W), dtype='uint8'); P.use('masks_bones.cache'); n = 0
    with get_context('fork').Pool(6) as p:
        for i, (m, a) in enumerate(p.imap(_one, range(P.N), chunksize=20)): M[i] = m; n += a > 60
    M.flush(); P.use('masks.cache'); fill and print(f'filled in bodies or legs in {n} frames')
