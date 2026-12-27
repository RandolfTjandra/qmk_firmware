"""Everybody cut out of every frame of the video, at the video's own size, once and for good. dance.py cutouts NAME
Writes dances/NAME/cutouts/: the cutouts and everybody's joints, in the video's own pixels and frames. Nothing here knows about the keyboard.

A mask is only as sharp as the picture it's made from is big, so nobody is cut out of the whole frame: first a small look at all of it, to know
who is where; then everybody again from close up, with more contrast; then once more, closer still, whoever isn't all there."""
import struct, subprocess
import numpy as np, cv2 as cv
from project import HERE
SURE = .3
class Cutter:
    """The Mac's own person finder (cutter.swift), kept running. Pictures are BGRA."""
    def __init__(s):
        tool = HERE / 'cutter'
        if not tool.exists(): subprocess.run(['swiftc', '-O', str(HERE / 'cutter.swift'), '-o', str(tool)], check=True)
        s.p = subprocess.Popen([str(tool)], stdin=subprocess.PIPE, stdout=subprocess.PIPE); s.n = 0
    def ask(s, kind, a):
        h, w = a.shape[:2]; s.p.stdin.write(struct.pack('<3i', kind, w, h)); s.p.stdin.write(np.ascontiguousarray(a)); s.p.stdin.flush(); s.n += 1; return struct.unpack('<i', s.p.stdout.read(4))[0], h, w
    def mask(s, a): n, h, w = s.ask(1, a); return np.frombuffer(s.p.stdout.read(w * h), 'u1').reshape(h, w) if n else np.zeros((h, w), 'u1')
    def joints(s, a): n, h, w = s.ask(2, a); return np.frombuffer(s.p.stdout.read(n * 228), 'f4').reshape(n, 19, 3).copy()
    def close(s): s.p.stdin.close(); s.p.wait()
def small(a, side):  # no bigger than side
    k = min(1, side / max(a.shape[:2])); return (cv.resize(a, None, fx=k, fy=k, interpolation=cv.INTER_AREA) if k < 1 else a), k
def contrast(a):
    g = cv.cvtColor(a[..., :3], cv.COLOR_BGR2LAB); g[..., 0] = cv.createCLAHE(4, (6, 6)).apply(g[..., 0]); return cv.cvtColor(cv.cvtColor(g, cv.COLOR_LAB2BGR), cv.COLOR_BGR2BGRA)
def torso(p):  # middle of the shoulders, middle of the hips, distance; or None
    ok = p[:, 2] > SURE; s, h = [j for j in (6, 7) if ok[j]], [j for j in (13, 14) if ok[j]]
    if s and h: a, b = p[s, :2].mean(axis=0), p[h, :2].mean(axis=0); return a, b, max(8., float(np.hypot(*(a - b))))
    hd = p[:5][p[:5, 2] > SURE, :2]
    if s and len(hd): a = p[s, :2].mean(axis=0); t = max(8., 2.5 * float(np.hypot(*(a - hd.mean(axis=0))))); return a, a + (0, t), t  # cut off at the waist by the edge of the picture
def box(p, W, H):  # around somebody, with room for arms and feet the joints missed
    t = torso(p); q = p[p[:, 2] > .15, :2]
    if t is None or len(q) < 4: return
    if t[1][1] > q[:, 1].max(): q = np.vstack([q, t[1] + (0, t[2])])
    t = t[2]; x0, y0 = q.min(axis=0) - (.6 * t, .8 * t); x1, y1 = q.max(axis=0) + (.6 * t, .7 * t); return [max(0, x0), max(0, y0), min(W, x1), min(H, y1)]
def join(B, most, crowd=3):  # boxes (with who is in them) that overlap become one, if that isn't wider than most: the Mac finds four people in a picture at most
    out = []
    for b, who in sorted(B, key=lambda b: b[0][0]):
        for o in out:
            q = o[0]; w = min(q[2], b[2]) - max(q[0], b[0]); h = min(q[3], b[3]) - max(q[1], b[1]); u = [min(q[0], b[0]), min(q[1], b[1]), max(q[2], b[2]), max(q[3], b[3])]
            if w > 0 and h > 0 and len(o[1]) + len(who) <= crowd and (u[2] - u[0] <= most or w > .6 * min(q[2] - q[0], b[2] - b[0])): o[0] = u; o[1] = o[1] + who; break
        else: out.append([list(b), list(who)])
    return out
def missing(m, p):  # is their head, body and feet there? how much of each
    t = torso(p)
    if t is None: return 1, 1, 1
    a, b, t = t; hd = p[:5][p[:5, 2] > SURE, :2]; at = lambda q, r: m[max(0, int(q[1] - r)):int(q[1] + r) + 1, max(0, int(q[0] - r)):int(q[0] + r) + 1]
    share = lambda qs, r: np.mean([(v > 100).mean() if v.size else 1. for v in (at(q, r) for q in qs)]); return share([hd.mean(axis=0)], .14 * t) if len(hd) else 1, share([a + (b - a) * u for u in (.15, .35, .55, .75, .95)], .1 * t), min([share([p[j, :2] + (0, .06 * t)], .09 * t) for j in (17, 18) if p[j, 2] > .5 and p[j, 1] < m.shape[0] - .1 * t], default=1)
def paste(m, c, b, edge):  # the bigger of the two; not the rim of the window, where whoever is cut in half is unreliable
    x, y, r, d = b; H, W = m.shape; l, u = edge * (x > 0), edge * (y > 0); R, D = r - x - edge * (r < W), d - y - edge * (d < H); m[y + u:y + D, x + l:x + R] = np.maximum(m[y + u:y + D, x + l:x + R], c[u:D, l:R])
def everyone(C, im):  # joints from the whole picture; in a crowd, from its left, middle and right too
    s, k = small(im, 1280); J = list(C.joints(s))
    for side in (712, 480):  # somebody very big is easier to see in a small picture
        if any(torso(p) for p in J): break
        c, q = small(s, side); J = [np.c_[p[:, :2] / q, p[:, 2]] for p in C.joints(c)]
    if len(J) > 4:
        w = s.shape[1]
        for x in (0, w * 3 // 10, w * 6 // 10):
            for p in C.joints(s[:, x:x + w * 4 // 10]):
                p[p[:, 2] > 0, 0] += x; t = torso(p)
                if t and t[0][0] - x > .4 * t[2] and x + w * 4 // 10 - t[0][0] > .4 * t[2] and all(q is None or np.hypot(*(q[0] - t[0])) + np.hypot(*(q[1] - t[1])) > .8 * t[2] for q in map(torso, J)): J.append(p)
    J = np.array(J, 'f4').reshape(-1, 19, 3); J[..., :2] /= k; return J, s, k
def first(C, s):  # the whole picture, then each half, where the Mac notices people it passes over in a wide one
    m = C.mask(s).copy(); w = s.shape[1]; h = w * 11 // 20; e = w // 50
    if w > s.shape[0]: l, r = C.mask(s[:, :h]), C.mask(s[:, -h:]); m[:, :h - e] = np.maximum(m[:, :h - e], l[:, :-e]); m[:, e - h:] = np.maximum(m[:, e - h:], r[:, e:])
    return m
def lift(im):  # a dark picture, lighter
    p = np.percentile(im[::16, ::16, :3].max(axis=2), 85)
    if p > 120: return im
    g = max(.4, np.log(.62) / np.log(max(p, 8) / 255)); im = cv.LUT(im, np.clip(255 * (np.arange(256) / 255) ** g, 0, 255).astype('u1')); im[..., 3] = 255; return im
def cut(C, im, side=1100):
    """im: the frame, BGRA. Returns the mask and everybody's joints, both in its own pixels, then how it got there."""
    im = lift(im)
    H, W = im.shape[:2]; J, s, k = everyone(C, im); coarse = first(C, s); m = np.zeros((H, W), 'u1'); edge = max(2, int(.008 * H)); n, l, st, _ = cv.connectedComponentsWithStats((coarse > 100).astype('u1')); B = []; seen = np.zeros_like(coarse); inside = {}
    more = []
    for j in range(1, n):  # somebody without joints: look for them from closer by. A face that fills the screen has none in the whole picture
        x, y, w, h, a = st[j]; T = [q[:2] for q in map(torso, J) if q]
        if a > .004 * coarse.size and not any(x <= (u[0] + v[0]) / 2 * k <= x + w and y <= (u[1] + v[1]) / 2 * k <= y + h + 5 for u, v in T):
            g = h // 7; x0, y0 = max(0, x - g), max(0, y - g)
            for side in (640, 360):
                c, q = small(s[y0:y + h + g, x0:x + w + g], side); got = C.joints(c)
                if len(got): got[..., :2] = (got[..., :2] / q + (x0, y0)) / k; more += [p for p in got if torso(p)]
                if more: break
    if more: J = np.concatenate([J, np.array(more, 'f4')])
    for p in J:
        b = box(p, W, H)
        if b is None: continue
        a, h, t = torso(p); at = tuple(int(v) for v in (a + h) / 2); B.append((b, [(at, t)])); j = l[min(l.shape[0] - 1, max(0, int(at[1] * k))), min(l.shape[1] - 1, max(0, int(at[0] * k)))]; inside.setdefault(j, []).append(len(B) - 1)
    for j, who in inside.items():  # as far as the first look saw them reach
        if j and len(who) == 1: x, y, w, h, _ = st[j]; b, a = B[who[0]]; g = .1 * h; b[:] = [max(0, min(b[0], (x - g) / k)), max(0, min(b[1], (y - g) / k)), min(W, max(b[2], (x + w + g) / k)), min(H, max(b[3], (y + h + g) / k))]
    for (x0, y0, x1, y1), _ in B: seen[int(y0 * k):int(y1 * k) + 1, int(x0 * k):int(x1 * k) + 1] = 1
    for j in range(1, n):  # somebody without joints
        x, y, w, h, a = st[j]
        if a > .0004 * coarse.size and (seen[l == j] > 0).mean() < .9: g = .15 * h; r = np.argwhere(l == j); r = r[len(r) // 2]; B.append(([max(0, (x - g) / k), max(0, (y - g) / k), min(W, (x + w + g) / k), min(H, (y + h + g) / k)], [((int(r[1] / k), int(r[0] / k)), h / k / 4)]))
    def look(b, who, f, rim):
        b = [int(b[0]), int(b[1]), int(np.ceil(b[2])), int(np.ceil(b[3]))]
        for more in (1, 1, 0):  # wider, if one of them reaches the edge
            c = C.mask(f(small(im[b[1]:b[3], b[0]:b[2]], side)[0])); h, w = c.shape; q = (b[2] - b[0]) / w; e = int(np.ceil(rim / q)) + 1; _, lab = cv.connectedComponents((c > 100).astype('u1')); own = {int(lab[min(h - 1, max(0, int((y - b[1]) / q))), min(w - 1, max(0, int((x - b[0]) / q)))]) for (x, y), _ in who} - {0}
            hit = [np.isin(v, list(own)).sum() > .006 * h for v in (lab[:, :e], lab[:e], lab[:, -e:], lab[-e:])]; g = .5 * max(t for _, t in who); new = [int(max(0, b[0] - g * hit[0])), int(max(0, b[1] - g * hit[1])), int(min(W, b[2] + g * hit[2])), int(min(H, b[3] + g * hit[3]))]
            if new == b or not more: break
            b = new
        c = cv.resize(c, (b[2] - b[0], b[3] - b[1]), interpolation=cv.INTER_LINEAR); paste(m, near(b) if wall(c, b, rim) else c, b, rim); return b
    def near(b): return cv.resize(coarse, (W, H), interpolation=cv.INTER_LINEAR)[b[1]:b[3], b[0]:b[2]]  # what the first look saw there
    def wall(c, b, rim):  # a piece of wall taken for somebody: it stops dead at the window's edge, where the picture doesn't change, and the first look saw nobody beyond
        far = 6 + rim; long = .04 * H
        for line, i, o, full in ((c[rim + 1], b[1] + rim + 1, b[1] - far, 0), (c[-rim - 2], b[3] - rim - 2, b[3] + far, 0), (c[:, rim + 1], b[0] + rim + 1, b[0] - far, 1), (c[:, -rim - 2], b[2] - rim - 2, b[2] + far, 1)):
            if not 0 <= o < (W if full else H): continue
            t = np.s_[b[1]:b[3]] if full else np.s_[b[0]:b[2]]; a, z = (im[t, i, :3], im[t, o, :3]) if full else (im[i, t, :3], im[o, t, :3]); q = np.minimum((np.arange(t.start, t.stop) * k).astype(int), (coarse.shape[0] if full else coarse.shape[1]) - 1); seen = coarse[q, min(coarse.shape[1] - 1, int(o * k))] if full else coarse[min(coarse.shape[0] - 1, int(o * k)), q]
            if ((line > 100) & (seen < 60) & (np.abs(a.astype('i2') - z).max(axis=1) < 12)).sum() > long: return True
        return False
    V = [look(b, who, contrast, edge) for b, who in join([(b, w) for b, w in join(B, .42 * H)], .42 * H)]; again = []
    for p in J:
        hd, bd, ft = missing(m, p); b = box(p, W, H)
        if b and (hd < .8 or bd < .85 or ft < .3) and b[2] - b[0] > 16 and b[3] - b[1] > 16: a, h, t = torso(p); again.append(look(b, [(tuple(int(v) for v in (a + h) / 2), t)], lambda a: a, 2))
    for p in J:  # still not there: only them, without whoever is next to them
        hd, bd, _ = missing(m, p); t = torso(p)
        if t and (hd < .5 or bd < .5):
            a, h, t = t; q = p[p[:, 2] > SURE, :2]; r = (int(max(0, q[:, 0].min() - .3 * t)), int(max(0, min(q[:, 1].min(), a[1]) - .7 * t)), int(min(W, q[:, 0].max() + .3 * t)), int(min(H, max(q[:, 1].max(), h[1]) + .6 * t)))
            if r[2] - r[0] > 16 and r[3] - r[1] > 16: paste(m, cv.resize(C.mask(small(im[r[1]:r[3], r[0]:r[2]], side)[0]), (r[2] - r[0], r[3] - r[1]), interpolation=cv.INTER_LINEAR), r, 2); again.append(r)
    big = np.flatnonzero(st[:, 4] > .12 * coarse.size); big = big[big > 0]
    if len(big): m = np.maximum(m, cv.resize(coarse * np.isin(l, big), (W, H), interpolation=cv.INTER_LINEAR))  # a face filling the screen: the first look is sharp enough
    return m, J, coarse, V, again
CHUNK = 240  # frames to a file; every one of them can be read on its own
def _chunk(a):
    """One stretch of the video, from decoding to the finished files. Whatever is already there is left alone, so it can be stopped at any time."""
    S, k, n, only = a; global C; d = S.dir / 'cutouts'; C = globals().get('C') or Cutter(); size = S.W * S.H * 4; seek = ['-ss', f'{(k - .5) / S.fps:.5f}'] if k else []
    p = subprocess.Popen(['ffmpeg', '-v', 'fatal', '-threads', '3', *seek, '-i', str(S.video), '-map', '0:v:0', '-fps_mode', 'passthrough', '-frames:v', str(n), '-f', 'rawvideo', '-pix_fmt', 'bgra', '-'], stdout=subprocess.PIPE); J, T, V, got = [], [], [], 0
    was = None if only is None else (Cutouts(S).masks(k, k + n), dict(np.load(d / f'{k:06}.npz')))
    q = subprocess.Popen(['ffmpeg', '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'gray', '-s', f'{S.W}x{S.H}', '-r', str(S.fps), '-i', '-', '-c:v', 'ffv1', '-level', '3', '-g', '1', '-slices', '16', '-f', 'matroska', str(d / f'{k:06}.part')], stdin=subprocess.PIPE)
    for i in range(n):
        b = p.stdout.read(size)
        if len(b) < size: break
        im = np.frombuffer(b, 'u1').reshape(S.H, S.W, 4); old = was and next(was[0])
        if was and k + i not in only: m = old; J += [tuple(r) for r in was[1]['joints'] if r[0] == k + i]; V += [tuple(r) for r in was[1]['windows'] if r[0] == k + i]; j = v = again = ()
        else: m, j, _, v, again = cut(C, im)
        q.stdin.write(np.ascontiguousarray(m)); J += [(k + i, *p_.ravel()) for p_ in j]; V += [(k + i, 0, *b) for b in v] + [(k + i, 1, *b) for b in again]; T.append(cv.resize(cv.cvtColor(im, cv.COLOR_BGRA2GRAY), (48, 27), interpolation=cv.INTER_AREA)); got += 1
    p.stdout.close(); p.wait(); q.stdin.close(); assert q.wait() == 0 and got == n, f'only {got} of {n} frames from {k}'
    np.savez_compressed(d / f'{k:06}.npz', joints=np.array(J, 'f4').reshape(-1, 58), windows=np.array(V, 'i4').reshape(-1, 6), tiny=np.array(T)); (d / f'{k:06}.part').rename(d / f'{k:06}.mkv'); return k, n
def run(S, workers=4, only=None):
    """only: video frames to do over, in cutouts that are already there."""
    import time
    from multiprocessing import get_context
    d = S.dir / 'cutouts'; d.mkdir(exist_ok=True); todo = [(S, k, min(CHUNK, S.N - k), only) for k in range(0, S.N, CHUNK) if (not (d / f'{k:06}.mkv').exists() if only is None else any(k <= f < k + CHUNK for f in only))]; t = time.time(); done = 0
    with get_context('spawn').Pool(workers) as p:
        for k, n in p.imap_unordered(_chunk, todo): done += n; print(f'{S.dir.name}: {done} of {sum(a[2] for a in todo)} frames, {done / (time.time() - t):.1f} a second', flush=True)
    print(f'{S.dir.name}: {sum(f.stat().st_size for f in d.iterdir()) / 1e6:.0f} MB for {S.N} frames of {S.W}x{S.H}')
class Cutouts:
    """Reads them back: masks(first, last) one after the other, or mask(i)."""
    def __init__(s, S): s.S = S; s.d = S.dir / 'cutouts'
    def masks(s, a, b):
        while a < b:
            k = a // CHUNK * CHUNK; v = cv.VideoCapture(str(s.d / f'{k:06}.mkv'), cv.CAP_FFMPEG); v.set(cv.CAP_PROP_CONVERT_RGB, 0); e = min(b, k + CHUNK)
            if a > k: v.set(cv.CAP_PROP_POS_FRAMES, a - k)
            for i in range(a, e): ok, m = v.read(); assert ok, f'no cutout for frame {i}'; yield m.reshape(-1, m.shape[-1])[:s.S.H] if m.ndim == 2 else m[..., 0]
            v.release(); a = e
    def mask(s, i): return next(s.masks(i, i + 1))
    def table(s, key): return np.concatenate([np.load(f)[key] for f in sorted(s.d.glob('*.npz'))])
    def joints(s):  # one list of (19, 3) arrays a frame
        out = [[] for _ in range(s.S.N)]
        for r in s.table('joints'): out[int(r[0])].append(r[1:].reshape(19, 3))
        return out
