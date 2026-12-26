"""Follows one dancer frame by frame through her joints (poses.swift), for videos whose own camera moves. Used when project.json has "track": true."""
import subprocess
import numpy as np
from project import FPS, HERE
def joints(P):
    """The joints of everybody found, for every frame: a list of (19, 3) arrays of x, y (of the uncropped picture) and how sure."""
    f = P.work / 'joints.txt'
    if not f.exists():
        if not (HERE / 'poses').exists(): subprocess.run(['swiftc', '-O', str(HERE / 'poses.swift'), '-o', str(HERE / 'poses')], check=True)
        ps = [subprocess.Popen([str(HERE / 'poses'), str(P.work / 'stage'), str(k), '4'], stdout=(P.work / f'joints{k}').open('w')) for k in range(4)]; assert not any(p.wait() for p in ps)
        f.write_text(''.join((P.work / f'joints{k}').read_text() for k in range(4))); [(P.work / f'joints{k}').unlink() for k in range(4)]
    out = [[] for _ in range(P.N)]
    for l in f.open():
        v = l.split(); i = int(v[0])
        if i < P.N: out[i].append(np.array(v[1:], float).reshape(-1, 3))
    return out
def everybody(P):  # (x of her middle, length of her torso) of everybody in every frame
    out = [[] for _ in range(P.N)]
    for i, people in enumerate(joints(P)):
        for a in people:
            ok = a[:, 2] > .15; s, h = [j for j in (6, 7) if ok[j]], [j for j in (13, 14) if ok[j]]
            if s and h: s, h = a[s, :2].mean(axis=0), a[h, :2].mean(axis=0); out[i].append(((s[0] + h[0]) / 2 - P.crop[0], np.hypot(*(s - h))))
    return out
def follow(P, marks, a, b, hard=()):
    """Her x and the length of her torso in frames a to b. marks: {frame: x} from FOLLOW; in between, the smoothest way through the people found."""
    seen = everybody_cached(P); fs = np.array(sorted(marks)); mx = np.interp(np.arange(a, b), fs, [marks[f] for f in fs]); at = [i for i in range(a, b) if seen[i]]; x = np.full(b - a, np.nan); t = np.full(b - a, np.nan)
    if not at: return x, t
    # one extra candidate in every frame: "not found, she's about where the marks say". It costs a little, so a real person near the marks wins
    cand = [np.array([[p[0], p[1]] for p in seen[i]] + [[mx[i - a], np.nan]]) for i in at]; cost, back = None, []
    for n, i in enumerate(at):
        c = cand[n][:, 0]; near = min(abs(fs - i)); off = np.maximum(abs(c - mx[i - a]) - (12 if near <= 2 else 30), 0) * (1.5 if near <= 2 else .12); off[-1] = 9
        if cost is None: cost = off; back.append(None); continue
        q = at[n - 1]; step = abs(c[None] - cand[n - 1][:, 0][:, None]) / (i - q) ** .5; step = np.minimum(np.where(step > 14, 14 + (step - 14) * 3, step), 120) * (.1 if any(q < h <= i for h in hard) else 1)
        tot = cost[:, None] + step; back.append(tot.argmin(axis=0)); cost = tot.min(axis=0) + off
    k = int(cost.argmin())
    for n in range(len(at) - 1, -1, -1):
        x[at[n] - a], t[at[n] - a] = cand[n][k]
        if back[n] is not None: k = int(back[n][k])
    return x, t
def everybody_cached(P):
    if not hasattr(P, '_seen'): P._seen = everybody(P)
    return P._seen
def fill(P, last=None, first=0, M=None):
    """Cuts out again, from a close crop, everybody whose joints were found but who the cutout left out."""
    from project import H
    M = np.memmap(P.work / 'masks.cache', mode='r+', shape=(P.N, H, P.W), dtype='uint8')[first:] if M is None else M; jobs = []  # M[0] is frame `first`
    for i, ps in enumerate(everybody_cached(P)[first:last]):
        for q, t in ps:
            c = int(min(max(q, 8), P.W - 8))  # half out of the picture is still worth cutting out
            if abs(q - c) < 25 and (M[i][:, c - 8:c + 8] > 100).sum() < 13 * t: w = int(max(60, 2.6 * t)); jobs.append((i, max(0, int(q) - w), min(P.W, int(q) + w)))
    cut_out(P, M, jobs, first)
def cut_out(P, M, jobs, first=0):  # jobs: (frame, left, right) of each crop to cut somebody out of
    import shutil, cv2 as cv
    from project import H
    d = P.work / 'fill'; shutil.rmtree(d, ignore_errors=True); d.mkdir()
    for k, (i, a, b) in enumerate(jobs): cv.imwrite(str(d / f'{k:04}.jpg'), cv.resize(P.color(first + i)[:, a:b], None, fx=2, fy=2, interpolation=cv.INTER_CUBIC), [cv.IMWRITE_JPEG_QUALITY, 95])
    for p in [subprocess.Popen([str(HERE / 'people'), str(d), str(k), '4']) for k in range(4)]: p.wait()
    done = 0
    for k, (i, a, b) in enumerate(jobs):
        m = cv.imread(str(d / f'{k:04}.mask.png'), 0)
        if m is None: continue
        m = cv.resize(m, (b - a, H), interpolation=cv.INTER_AREA); M[i][:, a:b] = np.maximum(M[i][:, a:b], m * (m > 60)); done += 1
    if hasattr(M, 'flush'): M.flush()
    shutil.rmtree(d); print(f'{len(jobs)} people were missing from the cutouts; {done} put back')
