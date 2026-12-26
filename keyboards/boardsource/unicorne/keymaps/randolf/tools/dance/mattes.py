"""The cut-out dancers on the whole stage: matte(P, i) = (body, skin)."""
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
def matte(P, i):
    color, C, room = P.color(i), P.masks, _room(P); m = C[i].copy()
    if P.cfg.get('fill_gaps'): m[missed(color, C[i], C[max(i - 1, 0)], C[min(i + 1, P.N - 1)])] = 255
    if P._touch: P._touch(i, m)
    add = (m > 100) & (C[i] < 90) & ~(np.abs(color.astype('int16') - room).max(axis=2) < 22)  # never add bits of the empty room
    add = cv.morphologyEx(add.astype('uint8'), cv.MORPH_OPEN, np.ones((2, 2), 'uint8')) > 0; m = np.where(add, m, np.minimum(m, C[i])).astype('uint8')
    _, l, st, _ = cv.connectedComponentsWithStats((m > 100).astype('uint8')); ok = st[:, 4] > 250; ok[0] = False
    how = P.cfg.get('skin', True); return m * ok[l], skin_mask(color) if how == 'warm' else skin.mask(P, i, color) if how else np.zeros((H, P.W), 'uint8')
def stage_picture(P, i):
    """The whole stage at double size, clothes white and skin black with an outline."""
    m, sk = matte(P, i); up = lambda a: cv.resize(a, None, fx=2, fy=2, interpolation=cv.INTER_CUBIC); body = up(m) > 107
    inside = cv.erode(body.astype('uint8'), np.ones((3, 3), 'uint8'), iterations=3) > 0
    dark = cv.morphologyEx(((cv.GaussianBlur(up(sk), (0, 0), 1.6) > 110) & inside).astype('uint8'), cv.MORPH_OPEN, cv.getStructuringElement(cv.MORPH_ELLIPSE, (9, 9)))
    _, l, st, _ = cv.connectedComponentsWithStats(dark); ok = st[:, 4] > 90; ok[0] = False
    return (body & ~ok[l]).astype('uint8') * 255
