"""Turns shots.py (and any changes in fixes.json) into the camera's path: camera.json, one x, top and width per frame.
camera.py <work folder> [balanced]: with a name it reads shots_<name>.py and fixes_<name>.json and writes camera_<name>.json"""
import importlib, json, sys
from pathlib import Path
import numpy as np
here = Path(__file__).resolve().parent; work = Path(sys.argv[1]); tag = '_' + sys.argv[2] if len(sys.argv) > 2 else ''; shots = importlib.import_module('shots' + tag); FOLLOW, LENS, LENSES, who, QUICK, ARMS = shots.FOLLOW, shots.LENS, shots.LENSES, shots.who, getattr(shots, 'QUICK', False), getattr(shots, 'ARMS', 0); N, FPS, ROWS = 3760, 20, 122
masks = np.memmap(work / 'masks.cache', mode='r', shape=(N, 400, 760), dtype='uint8')
def runs(f):  # smooth each person's stretch on its own
    return lambda a, r: np.concatenate([f(p, r) for p in np.split(a, cuts)])
@runs
def smooth(a, r): w = np.bartlett(2 * r + 3)[1:-1]; return np.convolve(np.pad(a, r, mode='edge'), w / w.sum(), 'valid')
@runs
def median(a, r): return np.median(np.lib.stride_tricks.sliding_window_view(np.pad(a, r, mode='edge'), 2 * r + 1), axis=1)
t = np.arange(N) / FPS
sec, px, ws = zip(*FOLLOW); turn = (np.array(sec[1:]) + sec[:-1]) / 2; person = [ws[np.searchsorted(turn, s, 'right')] for s in t]
# her position: my marks, pulled onto the middle of the body that's really there
aim = np.empty(N); cuts = []
for w0 in range(len(sec)):  # marks of the same person join up; a new person is a quick pan
    a = round(sec[w0] * FPS); b = round(sec[w0 + 1] * FPS) if w0 + 1 < len(sec) else N
    x0, x1 = px[w0], px[w0 + 1] if w0 + 1 < len(sec) else px[w0]
    u = np.linspace(0, 1, b - a, endpoint=False)
    if w0 + 1 < len(sec) and ws[w0] != ws[w0 + 1] and QUICK: cuts.append((a + b) // 2); u = u >= .5
    elif w0 + 1 < len(sec) and ws[w0] != ws[w0 + 1]: u = np.clip((u - .1) / .9, 0, 1); u = u * u * (3 - 2 * u)
    aim[a:b] = x0 + (x1 - x0) * u
x = aim.copy(); top = np.empty(N); low = np.empty(N)
for i in range(N):
    m = masks[i]; near = abs(np.arange(760) - aim[i])
    ys = np.flatnonzero((m[:, near < 24] > 100).any(axis=1)); a, b = (ys[0], ys[-1]) if len(ys) else (150, 330)
    body = m[int(b - .85 * max(120, b - a)):int(b - .42 * max(120, b - a))].astype(float).sum(axis=0) * np.exp(-(near / 17) ** 2)
    if body.sum() > 0: x[i] = (body * np.arange(760)).sum() / body.sum()
    col = m[:, max(0, int(x[i]) - 9):int(x[i]) + 10]; r = np.flatnonzero((col > 100).mean(axis=1) > .45); top[i] = r[0] if len(r) else a
    low[i] = b
low = smooth(median(low, 12), 10); head = median(top, 7); size = smooth(np.clip(median(low - head, 30), 150, 300), 16)
head = smooth(np.maximum(head, low - size * 1.04), 6)
ls, ln = zip(*LENS); lens = np.exp(np.interp(t, ls, np.log([LENSES[n] for n in ln])))
width = smooth(size * lens, 7); x = smooth(median(x, 4), 7)
if ARMS:  # where her arms would be cut off at the sides, ease back until they fit, never past ARMS x her height
    from reach import reach
    arm = np.sort(np.lib.stride_tricks.sliding_window_view(np.pad(reach(x, head, low).max(axis=1), 2, mode='edge'), 5), axis=1)[:, 2]  # ignore one-frame flickers
    need = np.minimum(2 * arm * 1.06 + width / 32, size * ARMS); over = np.maximum(1, need / width)
    hold = np.lib.stride_tricks.sliding_window_view(np.pad(over, 5, mode='edge'), 11).max(axis=1); before = width.copy()
    width = width * np.exp(smooth(np.log(hold), 7))
    print('arms cut off: %d frames before, %d after; pulled back in %d, by %.2fx on average, %.2fx at most' % ((2 * arm > before * 1.05).sum(), (2 * arm > width * 1.05).sum(), (width > before * 1.05).sum(), (width / before)[width > before * 1.05].mean(), (width / before).max()))
k = width / 32
y = np.minimum(low + k * 1.5 - ROWS * k, head - 9 * k)  # feet on the floor; closer than that, keep her head in
y = smooth(y, 4)
for c in cuts:  # from where the camera is on her to where it will be on the next person
    h = int(np.clip(abs(x[c] - x[c - 1]) / 40, 4, 8)); i = np.arange(max(0, c - h), min(N, c + h)); e = (i - i[0] + 1) / (len(i) + 1); e = e * e * (3 - 2 * e)
    for arr in (x, width, y): arr[i] = arr[np.minimum(i, c - 1)] * (1 - e) + arr[np.maximum(i, c)] * e
    # if that crosses empty floor, pull back on the way (feet stay put) until somebody is always in view
    j = np.arange(max(0, c - h - 5), min(N, c + h + 5)); bump = np.sin(np.pi * (np.arange(len(j)) + 1) / (len(j) + 1)) ** 2
    seen = [(masks[f, 100:350] > 100).sum(axis=0) > 30 for f in j]
    for pull in np.arange(0, 1.5, .2):
        w = width[j] * (1 + pull * bump)
        if min(b[max(0, int(v - q / 2)):max(1, int(v + q / 2))].mean() for b, v, q in zip(seen, x[j], w)) >= .36: break
    y[j] -= (w - width[j]) / 32 * (ROWS - 1.5); width[j] = w
    if pull: print(f'pan at {c / FPS}: pulled back {1 + pull:.1f}x')
f = here / f'fixes{tag}.json'  # your corrections: {"from": s, "to": s, "x": px, "width": px, "top": px}, eased in and out over half a second
for c in json.loads(f.read_text()) if f.exists() else []:
    e = np.clip(np.minimum(t - c['from'] + .5, c['to'] + .5 - t) / .5, 0, 1); e = e * e * (3 - 2 * e)
    for name, arr in (('x', x), ('width', width), ('top', y)):
        if c.get(name) is not None: arr += (c[name] - arr) * e
speed = abs(np.diff(x)) * 32 / width[1:]
print('seconds each:', {n: person.count(k) / FPS for k, n in who.items()}, 'quick pans at', [c / FPS for c in cuts])
cut = (top < y - 1) & (top > low - size * 1.15)
print('frames with her head cut off:', cut.sum(), 'seconds:', sorted(set((np.flatnonzero(cut) / FPS).astype(int).tolist())))
print('fastest pan %.1f keyboard pixels a frame at %.1f s; frames over 3: %d' % (speed.max(), speed.argmax() / FPS, (speed > 3).sum()), '; width %.0f to %.0f' % (width.min(), width.max()))
lensname = [min(LENSES, key=lambda n: abs(np.log(LENSES[n] / v))) for v in lens]
(here / f'camera{tag}.json').write_text(json.dumps({'fps': FPS, 'rows': ROWS, 'who': who, 'x': x.round(1).tolist(), 'top': y.round(1).tolist(), 'width': width.round(1).tolist(), 'person': person, 'lens': lensname}))
