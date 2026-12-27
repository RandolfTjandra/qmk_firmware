"""The new screens against the ones before: where they differ most, as pictures. dance.py against NAME [VERSION ...]
Writes keyboard/against_VERSION.jpg: for each moment the video in the camera's window, the screen before, the screen now."""
import numpy as np, cv2 as cv
from project import ROWS, Project
import path, source
def bits(f, n): return np.unpackbits(np.fromfile(f, 'u1').reshape(n, ROWS, 4), axis=2, bitorder='little')
def view(P, c, i, k=4): w = c['width'][i] / 32 / k; return cv.warpAffine(P.color(i), np.array([[w, 0, c['x'][i] - 16 * k * w], [0, w, c['top'][i]]]), (32 * k, ROWS * k), flags=cv.INTER_AREA | cv.WARP_INVERSE_MAP)
def tile(P, c, i, a, b, k=4):
    up = lambda m: cv.cvtColor(cv.resize(m * 255, None, fx=k, fy=k, interpolation=cv.INTER_NEAREST), cv.COLOR_GRAY2BGR); t = np.hstack([view(P, c, i, k), up(a), np.full((ROWS * k, 3, 3), 90, 'u1'), up(b)]); cv.putText(t, str(i), (3, 16), 0, .5, (0, 255, 255), 1); return cv.copyMakeBorder(t, 3, 3, 3, 8, cv.BORDER_CONSTANT, value=(60, 30, 30))
def run(name, versions=None, n=14):
    P = Project(name); S = source.Source(name); new = P.dir / 'keyboard/out'
    for v in versions or P.versions:
        a, b = bits(P.out / f'frames_{v}.bin', P.N), bits(new / f'frames_{v}.bin', P.N); d = (a != b).sum(axis=(1, 2)); fl = lambda m: (m[1:] != m[:-1]).sum(axis=(1, 2)).mean(); ons = lambda m: m.sum(axis=(1, 2)); lost = ons(b) < .6 * ons(a); more = ons(b) > 1.6 * np.maximum(ons(a), 60)
        print(f'{name} {v}: {d.mean():.0f} of 3904 pixels differ on average, half of the frames under {np.median(d):.0f}; changes from frame to frame: {fl(a):.0f} before, {fl(b):.0f} now; much emptier in {lost.sum()} frames, much fuller in {more.sum()}')
        pick = []; o = d.astype(float).copy()
        while len(pick) < n and o.max() > 0: i = int(o.argmax()); pick.append(i); o[max(0, i - 25):i + 26] = 0
        c = path.to_stage(S, path.load(P, v)); T = [tile(P, c, i, a[i], b[i]) for i in pick]; T += [T[0] * 0] * (-len(T) % 7); cv.imwrite(str(P.dir / f'keyboard/against_{v}.jpg'), np.vstack([np.hstack(T[k:k + 7]) for k in range(0, len(T), 7)]), [cv.IMWRITE_JPEG_QUALITY, 88])
