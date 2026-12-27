"""The full-size cutouts have everybody in them. The screen shows the four leads, so from where the backup dancers come on, only what is
part of a lead stays. Who is a lead was worked out by leads.py, whose cutouts (work/masks.cache) are used here as a guide."""
import numpy as np, cv2 as cv
FIRST, NEAR = 2660, 9  # stage frame, stage pixels
def extra(P, S, M):
    old = np.memmap(P.dir / 'work/masks.cache', mode='r', shape=M.shape, dtype='uint8')
    for i in range(FIRST, P.N):
        near = cv.dilate((old[i] > 100).astype('uint8'), cv.getStructuringElement(cv.MORPH_ELLIPSE, (NEAR, NEAR))); m = M[i] * near
        _, l, st, _ = cv.connectedComponentsWithStats((m > 60).astype('uint8')); hit = np.bincount(l.ravel(), weights=(old[i].ravel() > 100), minlength=len(st)); ok = hit > .45 * st[:, 4]; ok[0] = False; M[i] = m * ok[l]
