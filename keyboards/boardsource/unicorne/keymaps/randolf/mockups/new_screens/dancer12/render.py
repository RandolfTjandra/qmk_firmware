"""Draws the keyboard's picture along the camera's path: frames.bin (3760 frames x 122 rows of 32 bits).  render.py <work folder> [balanced]"""
import json, sys
from multiprocessing import Pool
from pathlib import Path
import numpy as np, cv2 as cv
from cutouts import matte
here = Path(__file__).resolve().parent; tag = '_' + sys.argv[2] if len(sys.argv) > 2 else ''; cam = json.loads((here / f'camera{tag}.json').read_text()); ROWS = cam['rows']
def view(m, i):
    k = cam['width'][i] / 128
    g = cv.warpAffine(m, np.array([[k, 0, cam['x'][i] - k * 64], [0, k, cam['top'][i]]]), (128, ROWS * 4), flags=cv.INTER_LINEAR | cv.WARP_INVERSE_MAP)
    return cv.resize(g, (32, ROWS), interpolation=cv.INTER_AREA)
def frame(i):
    m, sk = matte(i); body = view(m, i) > 107; skin = view(sk, i) > 91
    inside = cv.erode(body.astype('uint8'), np.ones((3, 3), 'uint8'), borderType=cv.BORDER_CONSTANT, borderValue=0) > 0
    hole = (skin & inside).astype('uint8'); n, l, st, _ = cv.connectedComponentsWithStats(hole, connectivity=4); ok = st[:, 4] > 2; ok[0] = False  # no pinholes
    return np.packbits(body & ~ok[l], axis=-1, bitorder='little').tobytes()
if __name__ == '__main__':
    with Pool(8) as p: (here / f'frames{tag}.bin').write_bytes(b''.join(p.imap(frame, range(len(cam['x'])), chunksize=40)))
