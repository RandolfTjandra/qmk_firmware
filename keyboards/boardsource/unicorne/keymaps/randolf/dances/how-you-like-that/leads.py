"""Paints out the backup dancers (white tops), who come on 2:14 into the video, and leaves the four leads (black tops).
Everybody's joints (tools/dance/poses.swift) say who is where; the colour of the top says who's who; every pixel then goes to
whoever it runs on to without crossing an edge. The frame before fills in anybody whose joints weren't found.

    python leads.py VIDEO        rewrites work/masks.cache from FIRST on (the cutouts of everybody are kept in work/everybody.npy)
"""
import subprocess, sys
from multiprocessing import get_context
from pathlib import Path
import numpy as np, cv2 as cv
HERE = Path(__file__).resolve().parent; sys.path.insert(0, str(HERE)); from hints import at as by_eye, LOW; TOOL = HERE.parents[1] / 'tools/dance'; sys.path.insert(0, str(TOOL))
from project import Project, H
P = Project(HERE.name); W, N, FIRST = P.W, P.N, 2660; BIG = P.work / 'big'
# where each lead is, second by second from 2:13 (half stage pixels, off the contact sheets), so the same joints stay with the same person
MARKS = [(133, 74, 274, 164, 194), (134, 63, 300, 133, 228), (135, 57, 309, 144, 232), (136, 64, 288, 141, 221), (137, 57, 305, 138, 223), (138, 70, 293, 148, 227), (139, 54, 299, 141, 222), (139.8, 54, 299, 141, 222),
 (139.85, 108, 245, 153, 198), (141, 110, 254, 149, 200), (142, 98, 258, 153, 204), (143, 95, 270, 152, 210), (144, 105, 245, 122, 224), (145, 149, 207, 82, 244), (146, 165, 218, 75, 253), (147, 164, 219, 110, 235),
 (148, 129, 239, 153, 183), (149, 106, 273, 187, 153), (150, 104, 295, 205, 163), (151, 113, 277, 194, 170), (152, 137, 228, 141, 215), (153, 124, 217, 154, 234), (154, 120, 221, 148, 233), (155, 162, 275, 90, 207),
 (156, 165, 285, 92, 210), (157, 164, 276, 96, 209), (158, 165, 268, 96, 203), (159, 154, 272, 84, 196), (160, 149, 289, 74, 208), (161, 142, 295, 57, 220), (162, 140, 290, 62, 215), (163, 134, 284, 64, 214),
 (164, 130, 278, 50, 223), (165, 125, 287, 38, 215), (166, 126, 291, 41, 216), (167, 118, 295, 35, 220), (168, 147, 310, 58, 228), (169, 146, 304, 56, 214), (170, 148, 308, 58, 220), (171, 148, 308, 58, 220)]
BONES = [(6, 8), (8, 10), (7, 9), (9, 11), (6, 7), (6, 13), (7, 14), (13, 14), (13, 15), (15, 17), (14, 16), (16, 18), (5, 0), (5, 12)]
KEEP, DROP, NONE = 1, 2, 3

def prepare(video):
    BIG.mkdir(exist_ok=True)
    if len(list(BIG.glob('*.jpg'))) < N - 2600:
        subprocess.run(['ffmpeg', '-y', '-v', 'error', '-ss', str(P.cfg['video_start']), '-i', video, '-vf', "fps=20,select='gte(n,2600)'", '-fps_mode', 'passthrough', '-frames:v', str(N - 2600), '-start_number', '2600', '-q:v', '3', str(BIG / '%04d.jpg')], check=True)
    if not (TOOL / 'poses').exists(): subprocess.run(['swiftc', '-O', str(TOOL / 'poses.swift'), '-o', str(TOOL / 'poses')], check=True)
    if (P.work / 'poses3.txt').exists() and (P.work / 'poses3.txt').stat().st_size: return
    ps = [subprocess.Popen([str(TOOL / 'poses'), str(BIG), str(k), '4'], stdout=(P.work / f'poses{k}.txt').open('w')) for k in range(4)]
    assert not any(p.wait() for p in ps)

def people():
    out = {}
    for k in range(4):
        for l in (P.work / f'poses{k}.txt').open():
            v = l.split(); a = np.array(v[1:], float).reshape(-1, 3); a[:, :2] *= 2 * W / 1920; out.setdefault(int(v[0]), []).append(a)
    return out

def torso(p):
    ok = p[:, 2] > .15; xy = p[:, :2]
    if not (ok[6] or ok[7]) or not (ok[13] or ok[14]): return None
    a = xy[[j for j in (6, 7) if ok[j]]].mean(axis=0); b = xy[[j for j in (13, 14) if ok[j]]].mean(axis=0); return a, b, np.hypot(*(a - b))

def colours(im, body):
    hsv = cv.cvtColor(im, cv.COLOR_BGR2HSV); lab = cv.cvtColor(im, cv.COLOR_BGR2LAB); white = (hsv[..., 1] < 95) & (hsv[..., 2] > 150) & (lab[..., 2] < 129) & body
    return (hsv[..., 2] < 95) & body, cv.morphologyEx(white.astype('uint8'), cv.MORPH_OPEN, np.ones((3, 3), 'uint8'))

def picture(i):
    im = cv.resize(cv.imread(str(BIG / f'{i:04}.jpg')), (2 * W, 2 * H), interpolation=cv.INTER_AREA)
    return im, cv.resize(EVERY[i - FIRST], (2 * W, 2 * H), interpolation=cv.INTER_LINEAR) > 100

def dark_tops(i):  # which of the people found wear black
    im, body = picture(i); dark, white = colours(im, body); out = []
    for p in ALL.get(i, []):
        t = torso(p)
        if t is None or t[2] < 12: out.append(None); continue
        a, b, tall = t; chest = np.zeros(body.shape, 'uint8'); cv.line(chest, tuple(int(v) for v in a + (b - a) * .15), tuple(int(v) for v in a + (b - a) * .5), 1, int(max(12, .4 * tall))); chest = (chest > 0) & body
        out.append(None if chest.sum() < 20 else float(dark[chest].mean() - white[chest].mean()))
    return out

def track(tops):
    """Joints of the four leads in every frame, in-between frames filled in: (frames, 4, 19, 2); how tall their torsos are; which are known."""
    n = N - FIRST; J = np.full((n, 4, 19, 2), np.nan); T = np.full((n, 4), np.nan); m = np.array(MARKS); used = {}
    at = np.stack([np.interp((np.arange(n) + FIRST) / 20, m[:, 0], m[:, k]) * 4 for k in range(1, 5)], axis=1)
    for f in range(n):
        ps = ALL.get(f + FIRST, []); c = []
        for j, p in enumerate(ps):
            d = tops[f][j]
            if d is None or d < .1: continue
            a, b, t = torso(p)
            for k in range(4):
                was = T[f - 1, k] == T[f - 1, k] and (f + FIRST != 2797) if f else False
                far = abs((a[0] + b[0]) / 2 - (np.nanmean(J[f - 1, k][[6, 7, 13, 14], 0]) if was else at[f, k]))
                if far < (60 if was else 90): rise = abs((a[1] + b[1]) / 2 - np.nanmean(J[f - 1, k][[6, 7, 13, 14], 1])) if was else 0; c.append((far + .25 * abs((a[0] + b[0]) / 2 - at[f, k]) + .7 * rise + 40 * (1 - d), j, k, t))  # blackest top, smallest jump
        done = set(), set()
        for cost, j, k, t in sorted(c):
            if j in done[0] or k in done[1]: continue
            done[0].add(j); done[1].add(k); p = ps[j]; ok = p[:, 2] > .15; J[f, k][ok] = p[ok, :2]; T[f, k] = t; used[f, j] = k
    known = ~np.isnan(T)
    for lo, hi in ((0, 2797 - FIRST), (2797 - FIRST, n)):
        x = np.arange(lo, hi)
        for k in range(4):
            s = T[lo:hi, k]; ok = ~np.isnan(s); s = np.interp(x, x[ok], s[ok]); T[lo:hi, k] = np.percentile(np.lib.stride_tricks.sliding_window_view(np.pad(s, 15, mode='edge'), 31), 75, axis=1)  # she may bend, but she stays as tall
            for j in range(19):
                for d in range(2):
                    v = J[lo:hi, k, j, d]; ok = ~np.isnan(v)
                    if ok.sum() < 2: continue
                    gap = np.minimum(x - np.maximum.accumulate(np.where(ok, x, -99)), np.minimum.accumulate(np.where(ok, x, 9999)[::-1])[::-1] - x); w = np.interp(x, x[ok], v[ok])
                    w = np.median(np.lib.stride_tricks.sliding_window_view(np.pad(w, 1, mode='edge'), 3), axis=1); J[lo:hi, k, j, d] = np.where(gap <= 12, w, np.nan)
    print('leads known in %s of the frames, missing for good in %s' % (known.mean(axis=0).round(2), np.isnan(J[:, :, [13, 14]]).all(axis=(2, 3)).mean(axis=0).round(3)))
    return J, T, used

# ---- telling people apart: a close crop round each lead, split into persons by Vision (person.swift) ----
WHO = P.work / 'who'
def rect(f, k):  # the crop, in 2W x 2H pixels
    q, t = J[f, k], T[f, k]; q = q[~np.isnan(q[:, 0])]
    if len(q) < 3: return None
    (x0, y0), (x1, y1) = q.min(axis=0) - .75 * t, q.max(axis=0) + .75 * t
    return max(0, int(x0)), max(0, int(y0)), min(2 * W, int(x1)), min(2 * H, int(y1))
NEW = P.work / 'who_new'
def crop(job):
    f, ks = job; im = cv.imread(str(BIG / f'{f + FIRST:04}.jpg')); s = im.shape[1] / (2 * W)
    for k in ks:
        r = rect(f, k); a = im[int(r[1] * s):int(r[3] * s), int(r[0] * s):int(r[2] * s)]; z = 640 / max(a.shape); cv.imwrite(str(NEW / f'{f:04}_{k}.jpg'), cv.resize(a, None, fx=z, fy=z, interpolation=cv.INTER_CUBIC if z > 1 else cv.INTER_AREA), [cv.IMWRITE_JPEG_QUALITY, 94])
def tell_apart():
    """Crops, the persons in them (.who.png) and their skeletons (who.txt). Only what changed since last time is done again."""
    import shutil; from collections import defaultdict
    now = np.array([[rect(f, k) or (0, 0, 0, 0) for k in range(4)] for f in range(N - FIRST)]); saved, text = P.work / 'who_rects.npy', P.work / 'who.txt'
    was = np.load(saved) if saved.exists() and text.exists() else np.full_like(now, -1); stale = np.argwhere((was != now).any(axis=2)); jobs = defaultdict(list)
    if not len(stale): return
    print('looking closely at', len(stale), 'crops'); shutil.rmtree(NEW, ignore_errors=True); NEW.mkdir(); WHO.mkdir(exist_ok=True); names = {f'{f:04}_{k}' for f, k in stale}
    for f, k in stale:
        if now[f, k].any(): jobs[f].append(k)
    with get_context('fork').Pool(8) as p: p.map(crop, jobs.items(), chunksize=5)
    if not (P.work / 'person').exists(): subprocess.run(['swiftc', '-O', str(P.dir / 'person.swift'), '-o', str(P.work / 'person')], check=True)
    parts = [NEW / f'{k}.txt' for k in range(4)]
    assert not any(p.wait() for p in [subprocess.Popen([str(P.work / 'person'), str(NEW), str(k), '4']) for k in range(4)])
    assert not any(p.wait() for p in [subprocess.Popen([str(TOOL / 'poses'), str(NEW), str(k), '4'], stdout=parts[k].open('w')) for k in range(4)])
    old = [l for l in text.read_text().splitlines() if l.split()[0] not in names] if text.exists() else []; text.write_text('\n'.join(old + ''.join(p.read_text() for p in parts).splitlines()) + '\n')
    for n in names:
        for e in ('.jpg', '.who.png'):
            (WHO / (n + e)).unlink(missing_ok=True)
            if (NEW / (n + e)).exists(): (NEW / (n + e)).rename(WHO / (n + e))
    shutil.rmtree(NEW); np.save(saved, now)
def bones(f, k, thick, limbs=None):
    a = np.zeros((2 * H, 2 * W), 'uint8'); q, t = J[f, k], T[f, k]; ok = ~np.isnan(q[:, 0])
    for u, v in BONES:
        if ok[u] and ok[v] and np.hypot(*(q[u] - q[v])) < 1.4 * t + 12: cv.line(a, tuple(int(c) for c in q[u]), tuple(int(c) for c in q[v]), 1, max(2, int(thick * t)))
    return a > 0
def crop_people():
    """People found in the close crops who aren't one of the four: the ones half hidden behind them.  {frame: [joints]}"""
    out = {}
    for l in (P.work / 'who.txt').read_text().splitlines():
        name, *v = l.split(); f, k = map(int, name.split('_')); r = rect(f, k); a = np.array(v, float).reshape(-1, 3); z = 640 / max(r[2] - r[0], r[3] - r[1]); a[:, :2] = a[:, :2] / z + r[:2]; ok = a[:, 2] > .3
        if ok.sum() < 5: continue
        near = []
        for q, t in zip(J[f], T[f]):  # how far this skeleton is from each lead's, joint by joint
            both = ok & ~np.isnan(q[:, 0]); d = np.hypot(*(a[both, :2] - q[both]).T) / t if both.any() else np.array([9.]); near.append((np.median(d), np.mean(d > .3)))
        if min(n[0] for n in near) > .4 and min(n[1] for n in near) > .6: out.setdefault(f, []).append(a)  # nobody we know, and not a mix of two people either
    return out
def persons(f, heads, tops):
    """hers: what Vision gives to one of the leads. clean: the part of that with nobody else mixed in. others: what it gives to a backup. sure: round a lead whose outline is whole.
    heads: where the backups' heads and middles are; tops: their white tops."""
    hers, clean, others, sure = (np.zeros((2 * H, 2 * W), bool) for _ in range(4)); inside = lambda m, r: sum(r[0] <= x < r[2] and r[1] <= y < r[3] and m[int(y - r[1]), int(x - r[0])] for x, y in heads)
    allbones = [bones(f, k, .1) for k in range(4)]
    for k in range(4):
        r = rect(f, k); g = WHO / f'{f:04}_{k}.who.png'
        if not r or not g.exists(): continue
        who = cv.resize(cv.imread(str(g), 0), (r[2] - r[0], r[3] - r[1]), interpolation=cv.INTER_NEAREST); s = np.s_[r[1]:r[3], r[0]:r[2]]
        mine = np.zeros(who.shape, bool)
        for n in range(1, who.max() + 1):
            m = who == n
            if m.sum() < 60: continue
            part = [(m & b[s]).sum() / max(1, b.sum()) for b in allbones]  # how much of each lead's skeleton this person covers
            mixed = inside(m, r) or (m & tops[s]).sum() > .04 * m.sum()
            if max(part) > .3:
                hers[s] |= m
                if not mixed: clean[s] |= m
            elif mixed: others[s] |= m
            if part[k] > .3: mine |= m
        if (mine & allbones[k][s]).sum() > .86 * allbones[k][s].sum(): sure[s] |= cv.dilate(bones(f, k, .9).astype('uint8')[s], np.ones((3, 3), 'uint8')) > 0  # her outline is whole: near her, what's outside it isn't hers
    return hers, clean & ~others, others & ~hers, sure

def disc(c, r, faces):  # round her face, as far as the nearest backup's face lets it
    x0, y0 = max(0, int(c[0] - r)), max(0, int(c[1] - r)); y, x = np.mgrid[y0:min(2 * H, int(c[1] + r) + 1), x0:min(2 * W, int(c[0] + r) + 1)]; m = np.zeros((2 * H, 2 * W), bool)
    if not x.size: return m
    d = np.hypot(x - c[0], y - c[1]); near = d < r
    for p in faces: near &= d < .8 * np.hypot(x - p[0], y - p[1])
    m[y0:y0 + near.shape[0], x0:x0 + near.shape[1]] = near
    return m

def twice(f, p):
    """Is this one of the four, found a second time?  Then nothing of it is a backup."""
    ok = p[:, 2] > .3
    for q, t in zip(J[f], T[f]):
        both = ok & ~np.isnan(q[:, 0])
        if both.sum() < 6: continue
        d = np.hypot(*(p[both, :2] - q[both]).T) / t
        if np.median(d) < .22 and np.mean(d < .4) > .7: return True
    return False

def steady(kept, small):
    """Two out of three: what's kept in one frame only is a slip, and so is what's missing in one frame only."""
    out = [kept[0]]; yy, xx = np.mgrid[0:H, 0:W].astype('float32')
    def moved(a, b, m): w = FLOW.calc(a, b, None); return cv.remap(m.astype('float32'), xx + w[..., 0], yy + w[..., 1], cv.INTER_LINEAR)
    for n in range(1, len(kept) - 1):
        a, b = moved(small[n], small[n - 1], kept[n - 1]), moved(small[n], small[n + 1], kept[n + 1]); near = cv.dilate(np.maximum(a, b), np.ones((5, 5), 'uint8')); sure = cv.erode(np.minimum(a, b), np.ones((3, 3), 'uint8'))
        m = kept[n].astype('float32'); m = np.where(near < 60, 0, m); out.append(np.where(sure > 200, 255, m).astype('uint8'))
    return out + ([kept[-1]] if len(kept) > 1 else [])

def frame(i, before):
    im, body = picture(i); f = i - FIRST; dark, white = colours(im, body); pt = lambda v: tuple(int(c) for c in v)
    keep, drop, room = (np.zeros(body.shape, 'uint8') for _ in range(3)); lost = False; legs = np.zeros(body.shape, 'uint8'); tall = float(np.median(T[f]))
    for j, p in enumerate(ALL.get(i, [])):
        if (f, j) in USED or twice(f, p): continue
        t = torso(p); t = t[2] if t else tall * .7; ok = p[:, 2] > .15
        for u, v in BONES:
            if ok[u] and ok[v] and np.hypot(*(p[u, :2] - p[v, :2])) < 1.3 * t + 12: cv.line(drop, pt(p[u, :2]), pt(p[v, :2]), 1, max(3, int(.09 * t)))
    for p in EXTRA.get(f, []):  # the ones half hidden
        ok = p[:, 2] > .3; t = torso(p); t = min(t[2], 1.2 * tall) if t else tall * .8
        for u, v in BONES:
            if ok[u] and ok[v] and np.hypot(*(p[u, :2] - p[v, :2])) < 1.3 * t: cv.line(drop, pt(p[u, :2]), pt(p[v, :2]), 1, max(3, int(.12 * t)))
        if ok[:5].any(): cv.circle(drop, pt(p[:5][ok[:5], :2].mean(axis=0)), int(.2 * t), 1, -1)
    backs = [p for j, p in enumerate(ALL.get(i, [])) if (f, j) not in USED and not twice(f, p)] + EXTRA.get(f, []); heads = []; faces = []
    for p in backs:
        ok = p[:, 2] > .3; b = torso(p)
        if ok[:5].any(): faces.append(p[:5][ok[:5], :2].mean(axis=0))
        if b: heads.append((b[0] + b[1]) / 2)
    mine = [np.nanmean(q[:5], axis=0) for q in J[f] if not np.isnan(q[:5]).all()]
    faces = [p for p in faces if all(np.hypot(*(p - q)) > .3 * tall for q in mine)]; heads = [h for h in heads if all(np.hypot(*(h - np.nanmean(q[[6, 7, 13, 14]], axis=0))) > .4 * tall for q in J[f] if not np.isnan(q[[6, 7, 13, 14]]).all())] + faces
    head = np.zeros(body.shape, bool); flesh = np.zeros(body.shape, 'uint8')  # flesh: as thick as her own body is
    hair = np.zeros(body.shape, 'uint8'); light = np.zeros(body.shape, 'uint8')
    for k in range(4):
        q, t = J[f, k], T[f, k]; ok = ~np.isnan(q[:, 0])
        if not (ok[13] or ok[14]): lost = True; continue
        for u, v in BONES:
            if not (ok[u] and ok[v]) or np.hypot(*(q[u] - q[v])) > 1.4 * t + 12: continue
            end = q[v] + (q[v] - q[u]) * (.3 if v in (17, 18) else .35 if v in (10, 11) else 0)  # on to the foot, or the hand
            cv.line(keep, pt(q[u]), pt(end), 1, max(3, int(.1 * t))); arm = v in (8, 9, 10, 11); cv.line(room, pt(q[u]), pt(end), 1, int(t * (.5 if arm else .8 if k == 3 else .62)))
            thick = {13: .3, 14: .3, 15: .34, 16: .34, 17: .24, 18: .24, 8: .2, 9: .2, 10: .16, 11: .16}.get(v, 0) * (1.35 if k == 3 and v > 12 else 1)
            if thick: cv.line(flesh, pt(q[u]), pt(end), 1, max(3, int(thick * t)))
            if v in (15, 16, 17, 18): cv.line(legs, pt(q[u]), pt(end), 1, int(.5 * t))
            if v in (17, 18): cv.circle(room, pt(end), int(.45 * t), 1, -1); cv.circle(legs, pt(end), int(.45 * t), 1, -1); cv.circle(keep, pt(q[v] + (q[v] - q[u]) * .2), max(2, int(.1 * t)), 1, -1)
        s = [q[n] for n in (6, 7) if ok[n]]; h = [q[n] for n in (13, 14) if ok[n]]
        if s: cv.line(room, pt(np.mean(s, axis=0)), pt(np.mean(h, axis=0)), 1, int(.95 * t))
        face = [q[n] for n in range(5) if ok[n]]
        if face or s:
            c = np.mean(face, axis=0) if face else np.mean(s, axis=0) - (0, .35 * t); cv.circle(room, pt(c), int(.5 * t), 1, -1); cv.circle(hair, pt(c), int(1.15 * t), 1, -1); cv.circle(light, pt(c), int((1.1 if k == 3 else .45 if k == 1 else 0) * t), 1, -1); head |= (disc(c, .34 * t, faces) & (True if k == 3 else white == 0 if k == 1 else dark)) if face else False; cv.circle(keep, pt(c), max(2, int(.14 * t)), 1, -1)
            if face: cv.circle(flesh, pt(c), int(.2 * t), 1, -1)
    _, l, st, _ = cv.connectedComponentsWithStats(cv.erode(white & (legs == 0), np.ones((3, 3), 'uint8'))); top = (st[:, 4] > (.25 * tall) ** 2) & (st[:, 3] > .18 * tall); top[0] = False; tops = top[l]
    bits = (st[:, 4] > (.11 * tall) ** 2) & (np.minimum(st[:, 2], st[:, 3]) > .1 * tall); bits[0] = False; tops |= bits[l] & (cv.dilate(keep, np.ones((3, 3), 'uint8')) == 0) & (light == 0)  # smaller bits of a white top, but not light hair
    lab = cv.cvtColor(im, cv.COLOR_BGR2LAB); room |= hair & (dark | (lab[..., 2] < 125))  # long hair flies further than her head
    marks = np.zeros(body.shape, 'int32'); gone = np.zeros(body.shape, bool)
    if before is not None:  # where everybody was a moment ago, moved along
        old, was = before; g = lambda a: cv.cvtColor(cv.resize(a, (W, H)), cv.COLOR_BGR2GRAY); flow = FLOW.calc(g(im), g(old), None)
        yy, xx = np.mgrid[0:H, 0:W].astype('float32'); go = lambda m: cv.resize(cv.remap(cv.resize(m.astype('float32'), (W, H), interpolation=cv.INTER_AREA), xx + flow[..., 0], yy + flow[..., 1], cv.INTER_LINEAR), (2 * W, 2 * H))
        k = np.ones((7, 7), 'uint8'); moved = (cv.erode((go(was == KEEP) > .6).astype('uint8'), k) > 0) & body
        marks[moved & ((room > 0) | lost)] = KEEP; gone = (cv.erode((go(was == DROP) > .6).astype('uint8'), k) > 0) & body
        if lost: room |= cv.dilate(moved.astype('uint8'), np.ones((9, 9), 'uint8'))
    thin = lambda a, n: cv.erode(a.astype('uint8'), np.ones((n, n), 'uint8')) > 0
    hers, clean, others, sure = persons(f, heads, tops)
    marks[thin(clean, 5) & body] = KEEP; hold = flesh == 0; marks[gone & hold] = DROP; marks[thin(others, 5) & body & hold] = DROP; gap = max(5, int(.1 * tall)) | 1
    marks[sure & body & hold & (cv.dilate(hers.astype('uint8'), np.ones((gap, gap), 'uint8')) == 0)] = DROP
    if by_eye(i): drop[flesh > 0] = 0
    marks[(drop > 0) & body] = DROP; marks[head & ~others & body] = KEEP; marks[(keep > 0) & body] = KEEP; marks[tops] = DROP
    mine = np.zeros(body.shape, 'uint8'); theirs = mine.copy()
    for n, ps in by_eye(i).items(): cv.polylines(mine if n[0] == '+' else theirs, [np.array(ps, 'int32')], False, 1, 7)
    far = cv.dilate(room, cv.getStructuringElement(cv.MORPH_ELLIPSE, (int(.5 * tall) | 1,) * 2)) == 0; marks[body & far] = DROP  # in between: whoever it runs on to
    marks[(theirs > 0) & body] = DROP; marks[(mine > 0) & body] = KEEP
    if LOW[0] <= i <= LOW[1]: x0, x1, y0 = LOW[2:]; marks[y0:, x0:x1][body[y0:, x0:x1]] = KEEP  # nobody else is down there
    marks[cv.dilate(body.astype('uint8'), np.ones((5, 5), 'uint8')) == 0] = NONE
    soft = cv.bilateralFilter(im, 5, 30, 3); m = marks.copy(); cv.watershed(soft, m); edge = m < 0  # the lines between people go to the lead
    was = np.where(body, m, NONE); near = cv.dilate((m == KEEP).astype('uint8'), np.ones((3, 3), 'uint8')) > 0; was[edge & near & body] = KEEP
    _, l, st, _ = cv.connectedComponentsWithStats((was == KEEP).astype('uint8')); big = st[:, 4] > (.4 * tall) ** 2; big[0] = False
    return big[l], (im, was)

def stretch(a):
    global FLOW
    cv.setNumThreads(1); FLOW = cv.DISOpticalFlow_create(cv.DISOPTICAL_FLOW_PRESET_FAST); before = None; out = []; small = []
    for i in range(a[0], min(a[1] + 1, N if a[1] != 2797 else 2797)):  # one more, for the look ahead
        lead, before = frame(i, before)
        if i >= a[2] - 1: small.append(cv.cvtColor(cv.resize(before[0], (W, H)), cv.COLOR_BGR2GRAY)); out.append(np.minimum(EVERY[i - FIRST], cv.resize(cv.GaussianBlur(lead.astype('float32') * 255, (3, 3), 0), (W, H), interpolation=cv.INTER_AREA)).astype('uint8'))
    first = a[2] - max(a[0], a[2] - 1); return steady(out, small)[first:first + a[1] - a[2]]

def load():
    global ALL, EVERY
    f = P.work / 'everybody.npy'
    if not f.exists(): np.save(f, np.array(P.masks[FIRST:N]))
    if not (P.work / 'everybody_filled.npy').exists():  # with the people the cutout skipped put back
        import track as follow
        a = np.load(f); follow.fill(P, first=FIRST, M=a); np.save(P.work / 'everybody_filled.npy', a)
    f = P.work / 'everybody_filled.npy'
    EVERY = np.load(f, mmap_mode='r'); ALL = people()

if __name__ == '__main__':
    prepare(sys.argv[1]); load(); cut = 2797; jobs = []
    with get_context('fork').Pool(8) as p: tops = p.map(dark_tops, range(FIRST, N), chunksize=20)
    J, T, USED = track(tops); tell_apart(); EXTRA = crop_people(); print('half-hidden people found in', len(EXTRA), 'frames')
    for a in range(FIRST, N, 48):  # each stretch warms up on the frames before it, but never across the cut
        for s, e in ([(a, cut), (cut, a + 48)] if a < cut < a + 48 else [(a, min(N, a + 48))]): jobs.append((max(FIRST, cut if s >= cut else FIRST, s - 16), e, s))
    with get_context('fork').Pool(8) as p: new = np.concatenate(p.map(stretch, jobs, chunksize=1))
    M = np.memmap(P.work / 'masks.cache', mode='r+', shape=(N, H, W), dtype='uint8'); assert len(new) == N - FIRST; M[FIRST:] = new; M.flush()
    print('kept %.0f%% of what was there' % (100 * (new > 100).sum() / (EVERY[:] > 100).sum()))
