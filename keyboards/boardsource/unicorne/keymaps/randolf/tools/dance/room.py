"""For a camera that never moves: the empty room is known, so the cutouts can be checked against it. dance.py room NAME
Puts back limbs, hair and shoes that clearly aren't the room, and takes out pieces of the room that stuck to somebody. The first cutouts are kept in work/masks_first.cache."""
import shutil
from multiprocessing import get_context
import numpy as np, cv2 as cv
from project import H
import track
STEP = 50
def _rows(y): 
    C = np.stack([P.color(i)[y:y + STEP] for i in IDX]).astype('float32'); C[NEAR[:, y:y + STEP]] = np.nan; return np.nanmedian(C, axis=0)
def empty(P_):
    """The room with nobody in it: at every point, the median of the pictures where nobody stands there."""
    global P, IDX, NEAR; P = P_; f = P.work / 'empty_room.npy'
    if f.exists(): return np.load(f)
    IDX = range(0, P.N, max(1, P.N // 250)); NEAR = np.stack([cv.dilate((P.masks[i] > 40).astype('uint8'), np.ones((13, 13), 'uint8')) for i in IDX]) > 0
    with get_context('fork').Pool(4) as p: r = np.concatenate(p.map(_rows, range(0, H, STEP)))
    if np.isnan(r).any(): print('somebody is always standing in front of', int(np.isnan(r).any(axis=2).sum()), 'points of the room')
    r = np.nan_to_num(r, nan=-999).astype('float32'); np.save(f, r); return r
def lines(room):  # the lines in the room: corners, frames
    g = cv.GaussianBlur(np.maximum(room, 0), (0, 0), 1.2); e = np.hypot(cv.Sobel(g, cv.CV_32F, 1, 0), cv.Sobel(g, cv.CV_32F, 0, 1)).max(axis=2) > 110; return cv.dilate(e.astype('uint8'), np.ones((3, 3), 'uint8'))
def clean(P, i, room, lines, floor):
    c = cv.GaussianBlur(P.color(i), (3, 3), 0).astype('float32'); m = P.masks[i]; known = room[..., 0] > -900; body = m > 100
    d = np.where(known, abs(c - room).max(axis=2), 0); darker = (room - c).max(axis=2)
    # what's missing: far from the room's colour, and joined to somebody. Shadows and reflections on the floor are only a little darker
    out = (d > 48); out[floor:] = darker[floor:] > 95
    out = cv.morphologyEx((out & ~body).astype('uint8'), cv.MORPH_OPEN, np.ones((2, 2), 'uint8')); out[:int(.05 * H)] = 0
    near = cv.dilate(body.astype('uint8'), np.ones((5, 5), 'uint8')); _, l, st, _ = cv.connectedComponentsWithStats(out, connectivity=4)
    touch = np.bincount(l.ravel(), weights=near.ravel(), minlength=len(st)); ok = (st[:, 4] >= 14) & (touch >= 4) & (st[:, 4] < 6000); ok[0] = False; add = ok[l]
    slack = 8 + .25 * np.maximum(0, room.max(axis=2) - room.min(axis=2) - 60)  # a window or a bright poster can flicker more than a plain wall
    # what's too much: a patch the same as the room that ends along one of the room's own lines. (A pale sleeve on a pale wall doesn't.)
    ell = lambda n: cv.getStructuringElement(cv.MORPH_ELLIPSE, (n, n)); u8 = lambda a: a.astype('uint8')
    same = cv.morphologyEx(u8((cv.blur(d, (5, 5)) < slack) & known & body), cv.MORPH_OPEN, ell(5)); edge = body & ~(cv.erode(u8(body), np.ones((3, 3), 'uint8')) > 0); _, l, st, _ = cv.connectedComponentsWithStats(same, connectivity=4)
    near = cv.dilate(u8(edge), np.ones((7, 7), 'uint8')) & lines; along = np.bincount(l.ravel(), weights=near.ravel(), minlength=len(st)); ok = (st[:, 4] >= 60) & (along >= 60); ok[0] = False; cut = ok[l]
    if cut.any():  # and the ragged rim between that patch and the line
        left = body & ~cut; rim = left & ~(cv.morphologyEx(u8(left), cv.MORPH_OPEN, ell(9)) > 0) & (cv.dilate(u8(cut), ell(13)) > 0) & (d < 60); cut |= rim
    m = m.copy(); m[add] = 255; m[cut] = 0; return m, add, cut
def _alone(i):  # somebody the cutouts and the joints both missed: a big patch that isn't the room and reaches the floor
    room, _, floor = G; c = cv.GaussianBlur(P.color(i), (3, 3), 0).astype('float32'); d = abs(c - room).max(axis=2) > 48; d[floor:] = (room - c).max(axis=2)[floor:] > 95
    d &= ~(cv.dilate((P.masks[i] > 60).astype('uint8'), np.ones((5, 5), 'uint8')) > 0) & (room[..., 0] > -900); _, l, st, _ = cv.connectedComponentsWithStats(cv.morphologyEx(d.astype('uint8'), cv.MORPH_CLOSE, np.ones((5, 5), 'uint8')))
    return [(i, max(0, x - 50), min(P.W, x + w + 50)) for x, y, w, h, a in st[1:] if a > 900 and h > 70 and w > 16 and y + h > floor - 40]
def _clean(i): m, add, cut = clean(P, i, *G); return m, int(add.sum()), int(cut.sum())
def run(P_):
    """Checks every cutout. floor: the row where the floor starts, found from the lowest long level line in the room (or "floor" in project.json)."""
    global P, G; P = P_; room = empty(P); keep = P.work / 'masks_first.cache'
    if not keep.exists(): shutil.copy2(P.work / 'masks.cache', keep)
    M = np.memmap(P.work / 'masks.cache', mode='r+', shape=(P.N, H, P.W), dtype='uint8'); P.use('masks_first.cache'); M[:] = P.masks
    level = abs(cv.Sobel(cv.GaussianBlur(np.maximum(room, 0), (0, 0), 1), cv.CV_32F, 0, 1)).max(axis=2); level = np.median(level, axis=1); level[:H // 2] = 0
    floor = P.cfg.get('floor', int(np.flatnonzero(level > .5 * level.max())[-1]) + 3); G = (room, lines(room), floor); print('floor starts at row', floor)
    with get_context('fork').Pool(6) as p: jobs = [j for r in p.imap(_alone, range(P.N), chunksize=20) for j in r]
    if jobs: track.cut_out(P, M, jobs)
    P.use('masks.cache'); n = np.zeros((P.N, 2), int)
    with get_context('fork').Pool(6) as p:
        for i, (m, a, c) in enumerate(p.imap(_clean, range(P.N), chunksize=20)): M[i] = m; n[i] = a, c
    M.flush(); P.use('masks.cache'); print(f'put back something in {(n[:, 0] > 60).sum()} frames, took out pieces of the room in {(n[:, 1] > 0).sum()}'); return n
