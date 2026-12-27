"""The keyboard's small stage (400 pixels high, 20 frames a second), made from the full-size cutouts and the video. dance.py keyboard NAME
Everything goes to dances/NAME/keyboard/, apart from work/ and out/ of the older way. The repairs that only matter at this size come after: "repairs" in
project.json, any of "fill" (people whose joints are there but who were not cut out), "followed" (whoever a camera is on but was not cut out), "room", "bones" and "still" (only the part of bones that takes away things on the floor), in the order they're listed; and a dance can have its own keyboard_extra.py with extra(P, S, M) to change the cutouts M first."""
import importlib.util, json, shutil, subprocess
from multiprocessing import get_context
import numpy as np, cv2 as cv
from project import FPS, H, Project
import cutouts, keyboard, path, source, track
def shrink(S, i, m, k=1): x, y, w, h = np.round(S.window[i] * k).astype(int); return cv.resize(m[y:y + h, x:x + w], (S.SW, H), interpolation=cv.INTER_AREA)
def _masks(k):  # every stage frame whose video frame is in chunk k
    i = np.flatnonzero((S.frame >= k) & (S.frame < k + cutouts.CHUNK))
    if len(i):
        M = np.memmap(P.work / 'masks.cache', mode='r+', shape=(P.N, H, P.W), dtype='uint8'); a, b = S.frame[i[0]], S.frame[i[-1]] + 1; at = i[0]
        for f, m in enumerate(cutouts.Cutouts(S).masks(a, b), a):
            while at <= i[-1] and S.frame[at] == f: M[at] = shrink(S, at, m); at += 1
def masks(P_, S_):
    global P, S; P, S = P_, S_; np.memmap(P.work / 'masks.cache', mode='w+', shape=(P.N, H, P.W), dtype='uint8').flush()
    with get_context('fork').Pool(6) as p: p.map(_masks, range(0, S.N, cutouts.CHUNK), chunksize=1)
def joints(P, S):
    """As track.py reads them: in pixels of the uncropped stage picture. Those found in the small pictures, which are often closer crops and so more exact, and whoever was only found in the full-size video."""
    f = P.work / 'joints.txt'; near = P.work / 'joints_small.txt'
    if not near.exists(): track.joints(P); f.rename(near)
    f.write_text(near.read_text()); small = track.joints(P); J = cutouts.Cutouts(S).joints(); mid = lambda p: np.median(p[p[:, 2] > .3, :2], axis=0) if (p[:, 2] > .3).any() else np.full(2, 1e6)
    with f.open('w') as o:
        for i in range(P.N):
            here = [p for p in small[i] if (p[:, 2] > .15).any()]; at = [(mid(p), cutouts.torso(p)) for p in here]
            for p in J[S.frame[i]]:
                q = p.copy(); q[:, 0], q[:, 1] = S.to_stage(i, p[:, 0], p[:, 1]); ok = p[:, 2] > 0; q[~ok] = 0; s = q[q[:, 2] > .15]
                if not len(s) or not -40 < np.median(s[:, 0]) < P.W + 40: continue
                q[ok, :2] += P.crop; t = cutouts.torso(q)
                if t and not any(np.hypot(*(mid(q) - m)) < .5 * max(t[2], u[2] if u else 0) for m, u in at): here.append(q)
            for q in here: print(i, ' '.join('%.1f %.1f %.2f' % tuple(v) for v in q), file=o)
def even(im):  # "even_light": the backdrop always the same light grey, whatever the stage lights do
    s = cv.resize(im, (192, 108), interpolation=cv.INTER_AREA).reshape(-1, 3).astype(float); y = s.mean(axis=1); wall = np.maximum(s[(y >= np.percentile(y, 70)) & (y <= np.percentile(y, 92))].mean(axis=0), 5)
    return cv.LUT(im, np.stack([np.clip(np.arange(256) * (190 / v), 0, 255) for v in wall], axis=1).astype('u1').reshape(256, 1, 3))
def _pictures(a):  # colours, straight from the video
    k, e = a; i = np.arange(k, e); f = S.frame[k]; n = S.frame[e - 1] - f + 1; seek = ['-ss', f'{(f - .5) / S.fps:.5f}'] if f else []; ox, oy = P.crop; d = P.work / 'stage'
    read = ['ffmpeg', '-v', 'fatal', '-threads', '3', *seek, '-i', str(S.video), '-map', '0:v:0']; end = ['-fps_mode', 'passthrough', '-frames:v', str(n)]
    if (S.window == S.window[0]).all() and not P.cfg.get('even_light'):  # the same crop all along: ffmpeg does it all
        (x, y, w, h), (kx, ky) = S.window[0], S.scale(0); x, y, w, h = (round(v) for v in (x - ox * kx, y - oy * ky, w + ox * kx, h + oy * ky)); o = subprocess.run([*read, '-vf', f'crop={w}:{h}:{x}:{y},scale={P.W + ox}:{H + oy}', *end, '-c:v', 'mjpeg', '-q:v', '2', '-f', 'image2pipe', '-'], capture_output=True, check=True).stdout
        pics = o.split(b'\xff\xd9\xff\xd8'); assert len(pics) == n
        for j in i: g = S.frame[j] - f; (d / f'{j:04}.jpg').write_bytes((b'\xff\xd8' if g else b'') + pics[g] + (b'\xff\xd9' if g < n - 1 else b''))
        return
    q = min(1, 1920 / S.W); W_, H_ = round(S.W * q), round(S.H * q)  # no need for more to make something this small
    p = subprocess.Popen([*read, '-vf', f'scale={W_}:{H_}:flags=area', *end, '-f', 'rawvideo', '-pix_fmt', 'bgr24', '-'], stdout=subprocess.PIPE)
    for g in range(f, f + n):
        im = np.frombuffer(p.stdout.read(W_ * H_ * 3), 'u1').reshape(H_, W_, 3); at = i[S.frame[i] == g]
        if len(at) and P.cfg.get('even_light'): im = even(im)
        for j in at: c = np.zeros((H + oy, P.W + ox, 3), 'u1'); c[oy:, ox:] = shrink(S, j, im, q); cv.imwrite(str(d / f'{j:04}.jpg'), c, [cv.IMWRITE_JPEG_QUALITY, 96])
    p.stdout.close(); p.wait()
def pictures(P_, S_):
    global P, S; P, S = P_, S_; (P.work / 'stage').mkdir(exist_ok=True)
    with get_context('fork').Pool(3) as p: p.map(_pictures, [(k, min(P.N, k + 200)) for k in range(0, P.N, 200)], chunksize=1)
def make(name, fresh=False):
    """The stage for this dance, repaired and ready to draw."""
    P = Project(name, 'keyboard/work', 'keyboard/out'); S = source.Source(name); w = P.work
    if fresh or not (w / 'stage').exists() or (P.dir / 'source.json').stat().st_mtime > (w / 'stage/0000.jpg').stat().st_mtime: shutil.rmtree(w, ignore_errors=True); w.mkdir(parents=True); pictures(P, S)
    for f in w.glob('*'):
        if f.is_file() and f.name not in ('members.npy', 'joints_small.txt'): f.unlink()  # all made from the cutouts, so all made again
    if P.cfg.get('bare') and not (w / 'members.npy').exists(): shutil.copy2(P.dir / 'work/members.npy', w)  # who is who, from dance.py members
    masks(P, S); joints(P, S); e = P.dir / 'keyboard_extra.py'
    if e.exists(): s = importlib.util.spec_from_file_location('keyboard_extra', e); m = importlib.util.module_from_spec(s); s.loader.exec_module(m); M = np.memmap(w / 'masks.cache', mode='r+', shape=(P.N, H, P.W), dtype='uint8'); m.extra(P, S, M); M.flush()
    if P.cfg.get('still') or P.cfg.get('shoes') == 'heels': import room; room.empty(P)
    for r in P.cfg.get('repairs', []):
        if r == 'fill': track.fill(P)
        elif r == 'followed': pass  # when the cameras are known, in draw
        elif r == 'still': importlib.import_module('bones').run(P, fill=False)
        else: importlib.import_module(r).run(P)
    return P, S
def draw(name, versions=None):
    P = Project(name, 'keyboard/work', 'keyboard/out'); S = source.Source(name); cams = {v: path.to_stage(S, path.load(P, v)) for v in versions or P.versions}; use = 'masks.cache'
    if 'followed' in P.cfg.get('repairs', []): import sharp; sharp.followed(P, list(cams), {v: c['x'] for v, c in cams.items()}); use = 'masks_members.cache'
    keyboard.draw(P, cams, masks=use); return P
