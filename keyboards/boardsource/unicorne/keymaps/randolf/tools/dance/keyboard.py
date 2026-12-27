"""The keyboard output: the cutouts through a camera path, 32 x 122 pixels, clothes white and skin black. Writes frames_VERSION.bin and dance_VERSION.h.
Everything small lives here: the 400-pixel stage, the repairs that only matter at this size, and the screen's own format."""
import importlib
from multiprocessing import get_context
import numpy as np, cv2 as cv
from project import FPS, H, ROWS
import mattes
def frame(P, i, x, top, width, m, sk):
    k = width / 128
    view = lambda m: cv.resize(cv.warpAffine(m, np.array([[k, 0, x - k * 64], [0, k, top]]), (128, ROWS * 4), flags=cv.INTER_LINEAR | cv.WARP_INVERSE_MAP), (32, ROWS), interpolation=cv.INTER_AREA)
    body = view(m) > 107; inside = cv.erode(body.astype('uint8'), np.ones((3, 3), 'uint8'), borderType=cv.BORDER_CONSTANT, borderValue=0) > 0
    _, l, st, _ = cv.connectedComponentsWithStats(((view(sk) > 91) & inside).astype('uint8'), connectivity=4); ok = st[:, 4] > 2; ok[0] = False  # no pinholes
    out = (body & ~ok[l]).astype('uint8')
    if P.cfg.get('shoes') == 'heels':
        import heels; heels.draw(out, P.heels, lambda p: (int((p[0] - x) * 32 / width + 16), int((p[1] - top) * 32 / width)))
        _, l, st, _ = cv.connectedComponentsWithStats(out, connectivity=8); out[(st[:, 4] < 4)[l]] = 0  # specks
    return np.packbits(out, axis=-1, bitorder='little').tobytes()
def _frames(i): m, sk = mattes.matte(P, i); return [frame(P, i, c['x'][i], c['top'][i], c['width'][i], m, sk) for c in CAMS]
def cutouts_for(v): return getattr(importlib.import_module('shots_' + v), 'MASKS', 'masks.cache')
def draw(P_, cams, workers=8, masks=None):
    """cams: {version: path in stage pixels}. Every version of one dance from the same cutouts at once: finding the skin is the slow part."""
    global P, CAMS; P = P_; P.out.mkdir(parents=True, exist_ok=True); sets = {}
    for v in cams: sets.setdefault(masks or cutouts_for(v), []).append(v)
    for f, vs in sets.items():
        P.use(f); mattes.ready(P); CAMS = [cams[v] for v in vs]
        with get_context('fork').Pool(workers) as p: rows = p.map(_frames, range(P.N), chunksize=40)
        for k, v in enumerate(vs): raw = b''.join(r[k] for r in rows); (P.out / f'frames_{v}.bin').write_bytes(raw); print(f'{v}: {header(P, v, raw) / 1e6:.2f} MB on the keyboard')
def header(P, v, raw):
    rows = np.frombuffer(raw, '<u4').reshape(P.N, ROWS); vocab, idx, bases = [], [], []
    for a in range(0, P.N, 940):  # a dictionary of rows per 940 frames, so an index fits 16 bits
        u, i = np.unique(rows[a:a + 940], return_inverse=True); assert len(u) < 65536; bases.append(len(vocab)); vocab += u.tolist(); idx += i.ravel().tolist()
    with (P.out / f'dance_{v}.h').open('w') as f:
        print(f'// Made by tools/dance. One index per row, {FPS} frames per second.\n#define DANCE_FRAMES {P.N}', file=f)
        for n, b, vals in (('base', 32, bases), ('pattern', 32, vocab), ('steps', 16, idx)): print(f'static const uint{b}_t dance_{n}[] = {{', *(','.join(map(hex, vals[j:j + 24])) + ',' for j in range(0, len(vals), 24)), '};', sep='\n', file=f)
    return len(vocab) * 4 + len(idx) * 2
