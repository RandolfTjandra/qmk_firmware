"""A camera path: dances/NAME/paths/VERSION.json. Where the camera's window is, in the video's own pixels and seconds, so any output can use it.

x and y are the middle of the window, w its width; the height follows from `window` (32 x 122 is the keyboard, 9 x 16 would be a phone).
There is one value every 1/fps s from `start`; between two of them, in between, except across `cuts`."""
import json
import numpy as np
from project import FPS, ROWS
SHAPE = (32, ROWS)
def save(S, P, v, cam):
    """cam: x, top and width per stage frame, as camera.py makes them."""
    x, top, w = (np.array(cam[k], float) for k in ('x', 'top', 'width')); i = np.arange(S.SN); X, Y = S.to_video(i, x, top + w * SHAPE[1] / SHAPE[0] / 2)
    lens = [[0, cam['lens'][0]]] + [[k, b] for k, (a, b) in enumerate(zip(cam['lens'], cam['lens'][1:]), 1) if a != b]; person = [[0, cam['person'][0]]] + [[k, b] for k, (a, b) in enumerate(zip(cam['person'], cam['person'][1:]), 1) if a != b]
    d = P.dir / 'paths'; d.mkdir(exist_ok=True); r = lambda a: np.round(a, 3).tolist()
    (d / f'{v}.json').write_text(json.dumps({'window': SHAPE, 'fps': FPS, 'start': S.start, 'cuts': S.cuts, 'who': cam['who'], 'person': person, 'lens': lens, 'x': r(X), 'y': r(Y), 'w': r(w * S.scale()[0])}) + '\n')
def load(P, v): return json.loads((P.dir / 'paths' / f'{v}.json').read_text())
def to_stage(S, c):
    """The same path in stage pixels, one x, top and width per stage frame."""
    if tuple(c['window']) != SHAPE or c['fps'] != FPS: raise SystemExit('this path is not for the keyboard')
    i = np.arange(S.SN); w = np.array(c['w']) / S.scale()[0]; x, y = S.to_stage(i, np.array(c['x']), np.array(c['y'])); r = lambda a: (np.round(a, 1) + 0.).tolist()
    spread = lambda runs: [n for (a, n), b in zip(runs, [k for k, _ in runs[1:]] + [S.SN]) for _ in range(b - a)]
    return {'fps': FPS, 'rows': ROWS, 'who': c['who'], 'x': r(x), 'top': r(y - w * SHAPE[1] / SHAPE[0] / 2), 'width': r(w), 'person': spread(c['person']), 'lens': spread(c['lens'])}
