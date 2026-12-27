"""Cuts everybody out again from the video itself, close up and with more contrast. dance.py sharp NAME (after fill; run room and bones again afterwards)
The first cutouts are made from a whole stage 400 pixels high. A white top on a white wall needs more than that. The cutouts before this are
kept in work/masks_stage.cache."""
import shutil, subprocess
from concurrent.futures import ThreadPoolExecutor
import numpy as np, cv2 as cv
from project import FPS, H, HERE
import track
UP, SIDE, PART = 2.4, 130, 320  # how much bigger than the stage; stage pixels either side of somebody; frames at a time
def _people(P, i):  # joints on the stage, sure or not, and the length of the torso
    for p in P._joints[i]:
        p = p - (*P.crop, 0); ok = p[:, 2] > .3; s, h = [j for j in (6, 7) if ok[j]], [j for j in (13, 14) if ok[j]]
        if s and h: a, b = p[s, :2].mean(axis=0), p[h, :2].mean(axis=0); yield p, ok, max(14., np.hypot(*(a - b))), a, b
def _windows(P, i):
    xs = sorted(float((a[0] + b[0]) / 2) for *_, a, b in _people(P, i)); out = []
    for x in xs:
        if out and x - out[-1][0] < 120: out[-1][1] = x
        else: out.append([x, x])
    return [(int(max(0, a - SIDE)), int(min(P.W, b + SIDE))) for a, b in out]
def _missing(P, i, m):  # whose head or body isn't (all) there
    for p, ok, t, a, b in _people(P, i):
        z = np.zeros((H, P.W), 'uint8'); at = lambda q: (int(q[0]), int(q[1])); hd = [j for j in range(5) if ok[j]]
        if hd: cv.circle(z, at(p[hd, :2].mean(axis=0)), max(3, int(.2 * t)), 1, -1)
        head = (m[z > 0] > 100).mean() if z.any() else 1; z[:] = 0; cv.line(z, at(a * .85 + b * .15), at(b), 1, max(3, int(.25 * t)))
        if z.any() and (head < .8 or (m[z > 0] > 100).mean() < .85): yield (a[0] + b[0]) / 2, t
def _cut(P, jobs, d):  # jobs: (frame, left, right, picture) -> masks the size of the stage's own pixels
    shutil.rmtree(d, ignore_errors=True); d.mkdir()
    with ThreadPoolExecutor(4) as t: list(t.map(lambda k: cv.imwrite(str(d / f'{k:05}.jpg'), jobs[k][3], [cv.IMWRITE_JPEG_QUALITY, 95]), range(len(jobs))))
    for p in [subprocess.Popen([str(HERE / 'people'), str(d), str(k), '4']) for k in range(4)]: p.wait()
    for k, (i, a, b, _) in enumerate(jobs):
        f = d / f'{k:05}.mask.png'; m = cv.imread(str(f), 0) if f.exists() else None  # nobody found
        if m is not None: yield i, a, b, cv.resize(m, (b - a, H), interpolation=cv.INTER_AREA)
    shutil.rmtree(d)
def contrast(im): g = cv.cvtColor(im, cv.COLOR_BGR2LAB); g[..., 0] = cv.createCLAHE(4, (6, 6)).apply(g[..., 0]); return cv.cvtColor(g, cv.COLOR_LAB2BGR)
def run(P, first=0, last=None):
    P._joints = track.joints(P); last = last or P.N; x, y, w, h = P.cfg['video_crop']; W2, H2 = int(P.W * UP), int(H * UP); d = P.work / 'sharp'
    video = next(f for f in (P.dir / 'video').iterdir() if f.suffix.lower() in ('.mp4', '.mov', '.m4v', '.webm', '.mkv')); keep = P.work / 'masks_stage.cache'
    if not keep.exists(): shutil.copy2(P.work / 'masks_bones.cache' if (P.work / 'masks_bones.cache').exists() else P.work / 'masks.cache', keep)
    old = np.memmap(keep, mode='r', shape=(P.N, H, P.W), dtype='uint8'); M = np.memmap(P.work / 'masks.cache', mode='r+', shape=(P.N, H, P.W), dtype='uint8'); again = left = 0
    p = subprocess.Popen(['ffmpeg', '-v', 'error', '-ss', str(P.cfg['video_start']), '-i', str(video), '-map', '0:v:0', '-vf', f"fps={FPS},crop={w}:{h}:{x}:{y},scale={W2}:{H2}:flags=area,select='between(n,{first},{last - 1})'", '-fps_mode', 'passthrough', '-f', 'rawvideo', '-pix_fmt', 'bgr24', '-'], stdout=subprocess.PIPE)
    piece = lambda im, a, b: im[:, int(a * UP):int(b * UP)]
    for s in range(first, last, PART):
        n = min(PART, last - s); C = [np.frombuffer(p.stdout.read(W2 * H2 * 3), 'uint8').reshape(H2, W2, 3) for _ in range(n)]; new = np.zeros((n, H, P.W), 'uint8')
        with ThreadPoolExecutor(6) as t: jobs = [j for r in t.map(lambda k: [(k, a, b, contrast(piece(C[k], a, b))) for a, b in _windows(P, s + k)], range(n)) for j in r]
        for k, a, b, m in _cut(P, jobs, d):
            l, r = 8 * (a > 0), (b - a) - 8 * (b < P.W); new[k][:, a + l:a + r] = np.maximum(new[k][:, a + l:a + r], m[:, l:r])
        jobs = []
        for k in range(n):  # anybody not all there: closer, and without the contrast
            for q, t in _missing(P, s + k, new[k]):
                for side in (1.3 * t + 20, 2.2 * t + 20): a, b = int(max(0, q - side)), int(min(P.W, q + side)); b - a > 24 and jobs.append((k, a, b, piece(C[k], a, b)))
        again += len(jobs) // 2
        for k, a, b, m in _cut(P, jobs, d): new[k][:, a:b] = np.maximum(new[k][:, a:b], m)
        for k in range(n):
            for q, t in _missing(P, s + k, new[k]): a, b = int(max(0, q - 1.1 * t)), int(min(P.W, q + 1.1 * t)); new[k][:, a:b] = np.maximum(new[k][:, a:b], old[s + k][:, a:b]); left += 1
            z = np.zeros((H, P.W), 'uint8')  # only what's part of somebody
            for u, ok, t, a, b in _people(P, s + k):
                for g, o, _ in u[ok]: cv.circle(z, (int(g), int(o)), 5, 1, -1)
            _, l, st, _ = cv.connectedComponentsWithStats((new[k] > 90).astype('uint8')); hit = np.bincount(l.ravel(), weights=(z.ravel() > 0), minlength=len(st)); same = np.bincount(l.ravel(), weights=(old[s + k].ravel() > 100), minlength=len(st))
            ok = (hit > 8) | (same > .5 * st[:, 4]) & (st[:, 4] > 300); ok[0] = False; M[s + k] = new[k] * ok[l]
            if (M[s + k] > 100).sum() < .6 * (old[s + k] > 100).sum(): M[s + k] = np.maximum(M[s + k], old[s + k])  # no joints found, so nobody was looked for
        print(f'{s + n - first} of {last - first}', flush=True)
    M.flush(); p.stdout.close(); p.wait()
    if last - first == P.N and (P.work / 'masks_bones.cache').exists(): (P.work / 'masks_bones.cache').unlink()  # bones and room start from the new ones
    if last - first == P.N and (P.work / 'masks_first.cache').exists(): (P.work / 'masks_first.cache').unlink()
    print(f'{again} people cut out a second time; {left} still not all there, so the first cutout helps out')
def followed(P, versions, xs=None):
    """Only the people these cameras are on, wherever they aren't cut out, in a copy for these cameras (MASKS = 'masks_members.cache' in their shots files): the others stay as they are. From the stage pictures. xs: {version: where its camera is}, if not in out/."""
    import json
    f = P.work / 'masks_members.cache'; P.use('masks.cache'); M = np.array(P.masks); need = set(); jobs = []
    gone = lambda i, x: 0 < (M[i] > 100).mean() and (M[i][:, max(0, int(x) - 14):int(x) + 15] > 100).sum(axis=0).max(initial=0) < 90
    for v in versions: need |= {(i, round(x / 6) * 6) for i, x in enumerate(xs[v] if xs else json.loads((P.out / f'camera_{v}.json').read_text())['x']) if gone(i, x)}
    for i, x in sorted(need):
        c = P.color(i)
        for s in (75, 130): a, b = int(max(0, x - s)), int(min(P.W, x + s)); b - a > 24 and jobs.append((i, a, b, cv.resize(c[:, a:b], None, fx=2, fy=2, interpolation=cv.INTER_CUBIC)))
    for i, a, b, m in _cut(P, jobs, P.work / 'sharp'): M[i][:, a:b] = np.maximum(M[i][:, a:b], m * (m > 60))
    M.tofile(f); print(f'{len(need)} times somebody was missing; {sum(gone(i, x) for i, x in need)} left')
