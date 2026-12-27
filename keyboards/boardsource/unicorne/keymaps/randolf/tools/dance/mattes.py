"""The cut-out dancers on the whole stage: matte(P, i) = (body, skin); P.heels = the heels in that frame, if the project has any."""
import importlib.util
import numpy as np, cv2 as cv
from project import H
import skin
def skin_mask(bgr):  # for "skin": "warm", ordinary light: warm midtones; saturated red clothes and white fabric fall outside
    hsv = cv.cvtColor(bgr, cv.COLOR_BGR2HSV)
    ycc = cv.cvtColor(bgr, cv.COLOR_BGR2YCrCb)
    m = cv.inRange(hsv, (4, 39, 67), (23, 161, 244)) & cv.inRange(ycc, (50, 136, 85), (218, 163, 124))
    return cv.morphologyEx(cv.medianBlur(m, 3), cv.MORPH_CLOSE, cv.getStructuringElement(cv.MORPH_ELLIPSE, (5, 5)))
def missed(color, mask, before, after):
    """Dark, red, bright or skin-coloured parts against a plain grey wall that the cutout left out."""
    y, cr, cb = cv.split(cv.cvtColor(color, cv.COLOR_BGR2YCrCb)); warm = (cr >= 136) & (cb <= 124) & (y >= 45)
    fg = cv.morphologyEx(cv.medianBlur(((y < 71) | (y > 165) | (cr > 149) | warm).astype('uint8'), 3), cv.MORPH_CLOSE, np.ones((5, 5), np.uint8))
    near = cv.dilate((mask > 100).astype('uint8'), np.ones((7, 7), np.uint8)); _, lab, st, _ = cv.connectedComponentsWithStats(fg & (mask < 90))
    overlap = np.bincount(lab.ravel(), weights=near.ravel(), minlength=len(st)); x, y, w, h, area = st.T
    support = np.bincount(lab.ravel(), weights=((before > 90) & (after > 90)).ravel(), minlength=len(st))  # big additions must be there in the frames either side
    ok = (area >= 22) & (((overlap >= 5) & (area < 7000)) | ((support > area * .23) & (area < 26000))) & (y > 5) & (x > 1) & (x + w < mask.shape[1] - 1); ok[0] = False
    return ok[lab]
def _room(P):  # the stage with nobody on it
    if not hasattr(P, '_room'):
        f = P.work / 'room.npy'
        if not f.exists(): np.save(f, np.median(np.stack([P.color(i) for i in range(0, P.N, max(1, P.N // 94))]), axis=0).astype('int16'))
        P._room = np.load(f)
        t = P.dir / 'touchup.py'; P._touch = None
        if t.exists(): s = importlib.util.spec_from_file_location('touchup', t); m = importlib.util.module_from_spec(s); s.loader.exec_module(m); P._touch = m.touch_up
    return P._room
def ready(P):  # what every frame needs, read once before several workers start
    _room(P); skin.ready(P)
    if P.cfg.get('legs') or P.cfg.get('skin_places'): import bones; bones.ready(P)
    if P.cfg.get('bare') and not hasattr(P, '_joints'): import members, track; P._joints = track.joints(P); P._who = np.load(P.work / 'members.npy'); P._names = members.members(P, {'who': importlib.import_module('shots_balanced').who})
    if P.cfg.get('shoes') == 'heels': import heels; heels.ready(P); heels.steady(P)
def legs(P, i, color):  # bare legs are skin whatever the light does to their colour, unless something dark is in front
    import bones; bones.ready(P); return bones.legs(P, i) & (color.max(axis=2) > 62)
def bare(P, i):
    """Where bare skin can be, for clothes or hair of nearly the same colour. "bare" in project.json: {"A": "face hands", "B": "face hands forearms waist"}, by the letters in shots_balanced.py (needs work/members.npy, from dance.py members)."""
    ready(P)
    z = np.zeros((H, P.W), 'uint8'); done = []
    for j in (i, i - 1, i + 1, i - 2, i + 2):  # somebody whose joints were missed: from the frames around
        if not 0 <= j < P.N: continue
        for p in P._joints[j]:
            p = p - (*P.crop, 0); ok = p[:, 2] > .15; s, h = [k for k in (6, 7) if ok[k]], [k for k in (13, 14) if ok[k]]
            if not s: continue
            s = p[s, :2].mean(axis=0); h = p[h, :2].mean(axis=0) if h else s + (0, 60); x = (s[0] + h[0]) / 2; t = max(28., np.hypot(*(s - h)))
            if any(abs(x - q) < 20 for q in done) and j != i: continue
            done.append(x); d = abs(P._who[j] - x); parts = P.cfg['bare'].get(P._names[int(np.nanargmin(d))], '') if np.nanmin(d, initial=99) < 15 else 'face hands'; at = lambda q: (int(round(q[0])), int(round(q[1])))
            f = [k for k in (0, 1, 2) if ok[k]]
            if 'face' in parts and f: f = p[f, :2].mean(axis=0); cv.ellipse(z, at(f + (0, .03 * t)), (int(.19 * t), int(.27 * t)), 0, 0, 360, 1, -1); cv.line(z, at(f), at(f * .25 + s * .75), 1, int(.17 * t))
            for e, w in ((8, 10), (9, 11)):
                if not ok[w]: continue
                out = (p[w, :2] - p[e, :2]) / max(1, np.hypot(*(p[w, :2] - p[e, :2]))) if ok[e] else np.zeros(2)
                if 'hands' in parts: cv.line(z, at(p[w, :2] + out * .04 * t), at(p[w, :2] + out * .34 * t), 1, max(3, int(.26 * t)))
                if 'forearms' in parts and ok[e]: cv.line(z, at(p[e, :2]), at(p[w, :2]), 1, max(3, int(.26 * t)))
            if 'waist' in parts: cv.line(z, at(s * .3 + h * .7), at(h), 1, int(.5 * t))
    return z > 0
def matte(P, i):
    color, C, room = P.color(i), P.masks, _room(P); m = C[i].copy()
    if P.cfg.get('fill_gaps'): m[missed(color, C[i], C[max(i - 1, 0)], C[min(i + 1, P.N - 1)])] = 255
    if P._touch: P._touch(i, m)
    add = (m > 100) & (C[i] < 90) & ~(np.abs(color.astype('int16') - room).max(axis=2) < 22)  # never add bits of the empty room
    add = cv.morphologyEx(add.astype('uint8'), cv.MORPH_OPEN, np.ones((2, 2), 'uint8')) > 0; m = np.where(add, m, np.minimum(m, C[i])).astype('uint8')
    _, l, st, _ = cv.connectedComponentsWithStats((m > 100).astype('uint8')); ok = st[:, 4] > 250; ok[0] = False
    how = P.cfg.get('skin', True); sk = skin_mask(color) if how == 'warm' else skin.mask(P, i, skin.lit(P, i, color)) if how else np.zeros((H, P.W), 'uint8')
    if P.cfg.get('bare'): sk = np.where(bare(P, i), sk, 0).astype(sk.dtype)
    if P.cfg.get('skin_places'): import bones; bones.ready(P); sk = np.where(bones.bare(P, i) & (skin.lit(P, i, color).max(axis=2) > P.cfg.get('skin_light', 0)), sk, 0).astype('uint8')
    if P.cfg.get('legs') == 'bare': sk = np.where(legs(P, i, color), 255, sk).astype('uint8')
    m = m * ok[l]; P.heels = []
    if P.cfg.get('shoes') == 'heels': import heels; m, shoe, P.heels = heels.find(P, i, m); sk = np.where(shoe, 0, sk).astype('uint8'); P.heels = P._heels[i] if getattr(P, '_heels', None) else P.heels
    return m, sk
def stage_picture(P, i):
    """The whole stage at double size, clothes white and skin black with an outline."""
    m, sk = matte(P, i); up = lambda a: cv.resize(a, None, fx=2, fy=2, interpolation=cv.INTER_CUBIC); body = up(m) > 107
    inside = cv.erode(body.astype('uint8'), np.ones((3, 3), 'uint8'), iterations=3) > 0
    dark = cv.morphologyEx(((cv.GaussianBlur(up(sk), (0, 0), 1.6) > 110) & inside).astype('uint8'), cv.MORPH_OPEN, cv.getStructuringElement(cv.MORPH_ELLIPSE, (9, 9)))
    _, l, st, _ = cv.connectedComponentsWithStats(dark); ok = st[:, 4] > 90; ok[0] = False
    out = (body & ~ok[l]).astype('uint8')
    for a, b in P.heels: cv.line(out, *[(round(2 * p[0]), round(2 * p[1])) for p in (a, b)], 1, 3)
    return out * 255
