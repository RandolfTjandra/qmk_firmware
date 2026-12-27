"""How a dance gets from the video to the keyboard, step by step, with pictures from the dances themselves. dance.py report NAME FRAME
What was measured and seen goes in dances/report/notes.json: {intro, after, table, dances}, see page().
Writes dances/report/index.html. It has frames of the videos in it, so it stays on this computer (git-ignored)."""
import html, json, subprocess
import numpy as np, cv2 as cv
from project import DANCES, FPS, H, ROWS, Project
import against, cutouts, keyboard, mattes, path, source
OUT = DANCES / 'report'
def jpg(name, im, side=1500): k = min(1, side / max(im.shape[:2])); cv.imwrite(str(OUT / f'{name}.jpg'), cv.resize(im, None, fx=k, fy=k, interpolation=cv.INTER_AREA) if k < 1 else im, [cv.IMWRITE_JPEG_QUALITY, 88]); return f'{name}.jpg'
def pixels(m, k=6): return cv.cvtColor(cv.resize(m.astype('u1') * 255, None, fx=k, fy=k, interpolation=cv.INTER_NEAREST), cv.COLOR_GRAY2BGR)
def grey(m): return cv.cvtColor(m, cv.COLOR_GRAY2BGR)
def rows(ims, h, gap=10):
    ims = [cv.resize(a, (max(1, round(a.shape[1] * h / a.shape[0])), h), interpolation=cv.INTER_AREA) for a in ims]; g = np.full((h, gap, 3), 24, 'u1'); return np.hstack([x for a in ims for x in (a, g)][:-1])
def frame(S, i): return np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', *(['-ss', f'{(S.frame[i] - .5) / S.fps:.5f}'] if S.frame[i] else []), '-i', str(S.video), '-map', '0:v:0', '-frames:v', '1', '-f', 'rawvideo', '-pix_fmt', 'bgra', '-'], capture_output=True, check=True).stdout, 'u1').reshape(S.H, S.W, 4)
def path_chart(S, c, i, wide=1000, tall=150):  # across the video, over time
    x, w = np.array(c['x']) / S.W, np.array(c['w']) / S.W / 2; n = len(x); st = max(1, n // 900); k = np.arange(0, n, st); X = k / n * wide; pt = lambda y: ' '.join(f'{a:.1f},{b:.1f}' for a, b in zip(X, np.clip(y[k], 0, 1) * tall)); at = i / n * wide
    band = pt(x - w) + ' ' + ' '.join(pt(x + w).split()[::-1]); return f'<svg viewBox="0 0 {wide} {tall}" role="img" aria-label="Where the camera is across the picture over the whole dance"><polygon class="band" points="{band}"/><polyline class="line" points="{pt(x)}"/><line class="now" x1="{at:.1f}" x2="{at:.1f}" y1="0" y2="{tall}"/></svg>'
def steps(name, i, v='balanced'):
    P = Project(name); K = Project(name, 'keyboard/work', 'keyboard/out'); S = source.Source(name); im = frame(S, i); C = cutouts.Cutter(); m, J, coarse, V, again = cutouts.cut(C, im); C.close(); c = path.load(P, v); sc = path.to_stage(S, c); t = max(2, S.H // 360); pre = f'{name}_'
    look = im[..., :3].copy(); found = look // 3 + (grey(cv.resize(coarse, (S.W, S.H))) // 3)
    for p in J:
        for x, y, ok in p:
            if ok > .3: cv.circle(found, (int(x), int(y)), 2 * t, (80, 220, 255), -1)
    for b in V: cv.rectangle(found, b[:2], b[2:], (255, 170, 60), t)
    for b in again: cv.rectangle(found, b[:2], b[2:], (90, 90, 255), t)
    close = [rows([im[b[1]:b[3], b[0]:b[2], :3], cutouts.contrast(im[b[1]:b[3], b[0]:b[2]])[..., :3], grey(m[b[1]:b[3], b[0]:b[2]])], 420, 3) for b in (V + again)[:4]]
    old = P.masks[i]; b = max(V, key=lambda b: b[3] - b[1]); h = (b[3] - b[1]) * 45 // 100; q = [b[0], b[1], b[2], b[1] + h]; X0, Y0 = S.to_stage(i, float(q[0]), float(q[1])); X1, Y1 = S.to_stage(i, float(q[2]), float(q[3])); y0, y1, x0, x1 = (int(max(0, u)) for u in (Y0, Y1, X0, X1)); piece = lambda a: cv.resize(a, (q[2] - q[0], q[3] - q[1]), interpolation=cv.INTER_NEAREST)
    zoom = rows([im[q[1]:q[3], q[0]:q[2], :3], grey(piece(old[y0:y1, x0:x1])), grey(m[q[1]:q[3], q[0]:q[2]])], 460)
    w = c['w'][i]; hh = w * ROWS / 32; cam = im[..., :3].copy(); r = [int(u) for u in (c['x'][i] - w / 2, c['y'][i] - hh / 2, c['x'][i] + w / 2, c['y'][i] + hh / 2)]; dark = cam // 3; y0, x0 = max(0, r[1]), max(0, r[0]); dark[y0:r[3], x0:r[2]] = cam[y0:r[3], x0:r[2]]; cv.rectangle(dark, r[:2], r[2:], (255, 170, 60), t)
    mattes.ready(K); body, sk = mattes.matte(K, i); st = K.color(i).copy(); clothes = grey(body.astype('u1')); clothes[(sk > 100) & (body > 100)] = (90, 120, 230)
    a, n = (against.bits(d / f'frames_{v}.bin', P.N)[i] for d in (P.out, K.out)); show = rows([against.view(K, sc, i, 6), pixels(a), pixels(n)], ROWS * 6, 16)
    f = {k: jpg(pre + k, x) for k, x in dict(video=look, found=found, closeups=rows(close, 420), full=grey(m), zoom=zoom, camera=dark, stage=np.hstack([st, grey(K.masks[i]), clothes]), screen=show).items()}
    return P, S, c, f, dict(asks=C.n, people=len(J), windows=len(V), again=len(again), seconds=i / FPS)
CSS = '''*{box-sizing:border-box}:root{--bg:#f6f4ef;--ink:#1d1c1a;--dim:#6d685f;--line:#d9d4c8;--card:#fffdf8;--hot:#b4531a}@media(prefers-color-scheme:dark){:root{--bg:#161514;--ink:#ece8df;--dim:#a09a8e;--line:#35322d;--card:#1f1d1b;--hot:#ff9d5c}}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.55 ui-sans-serif,-apple-system,"Helvetica Neue",sans-serif}main{max-width:1080px;margin:auto;padding:48px 24px 96px}h1{font-size:34px;line-height:1.15;margin:0 0 12px;letter-spacing:-.02em}h2{font-size:22px;margin:0 0 6px}p{margin:0 0 14px;max-width:68ch}.dim{color:var(--dim)}
section{border-top:1px solid var(--line);padding:32px 0;display:grid;grid-template-columns:52px minmax(0,1fr);gap:0 16px}section>b{font:600 15px/1.9 ui-monospace,Menlo,monospace;color:var(--hot)}img,svg{display:block;width:100%;height:auto;border-radius:6px;background:#111}img.tall{width:auto;max-width:100%;max-height:640px}figure{margin:12px 0 0}figcaption{color:var(--dim);font-size:14px;margin-top:8px}
.band{fill:#ffaa3c;opacity:.35}.line{fill:none;stroke:#ffaa3c;stroke-width:1.5}.now{stroke:#fff;stroke-width:1.5}.scroll{overflow-x:auto}table{border-collapse:collapse;width:100%;font-size:14.5px;font-variant-numeric:tabular-nums}th,td{text-align:right;padding:7px 10px;border-bottom:1px solid var(--line);white-space:nowrap}th:first-child,td:first-child{text-align:left}th{color:var(--dim);font-weight:500}details{margin-top:16px}summary{cursor:pointer;color:var(--hot)}'''
def page(name, i, notes):
    """notes: {'intro': html, 'after': html, 'table': [[...]], 'dances': [name, ...]} what was measured and seen, written by hand."""
    OUT.mkdir(exist_ok=True); P, S, c, f, k = steps(name, i); e = html.escape; fig = lambda src, cap, cls='': f'<figure><a href="{src}"><img src="{src}" class="{cls}" alt="{e(cap)}" loading="lazy"></a><figcaption>{e(cap)}</figcaption></figure>'; s = lambda n, h, t, *g: f'<section><b>{n}</b><div><h2>{e(h)}</h2><p>{e(t)}</p>{"".join(g)}</div></section>'
    body = [s(1, 'The video', f'{S.W} x {S.H}, {S.fps:.2f} frames a second, {S.N} frames. This is {int(k["seconds"]) // 60}:{k["seconds"] % 60:04.1f} into the dance.', fig(f['video'], 'One frame, untouched')),
        s(2, 'First look: who is where', f'A small look at the whole frame finds the people (light shapes) and their joints (dots): {k["people"]} here. Each blue box becomes a close-up; a red box is somebody who needed a second one.', fig(f['found'], 'What the first look found, and the close-ups it asks for')),
        s(3, 'Close-ups', f'Everybody is cut out again from close by, at full size and with more contrast, so white clothes stand out from a white wall. {k["asks"]} looks for this frame.', fig(f['closeups'], 'For each close-up: the picture, with more contrast, the cutout')),
        s(4, 'The full cutout, kept', 'The pieces go back together at the size of the video. This is made once for every frame of the video and kept, for any output later.', fig(f['full'], f'The cutout, {S.W} x {S.H}'), fig(f['zoom'], 'The same place: the video, the cutout before, the cutout now')),
        s(5, 'The camera path', "Kept on its own, in the video's own pixels and seconds. The cutouts don't know about it, and it doesn't care what shape the output is.", fig(f['camera'], 'The camera\'s window on this frame'), f'<figure>{path_chart(S, c, i)}<figcaption>Left to right across the picture (up and down here) over the whole dance; the band is the width of the window, the white line is this frame</figcaption></figure>'),
        s(6, 'The keyboard\'s small stage', 'Only now does it get small: 400 pixels high, 20 frames a second. The repairs that only matter at this size happen here, and skin is told apart from clothes.', fig(f['stage'], 'The small picture, the shrunk cutout, and clothes (white) and skin (red)')),
        s(7, 'The screen', '32 x 122 pixels: clothes white, skin black.', fig(f['screen'], 'What the window sees, the screen before, the screen now', 'tall'))]
    table = '' if not notes.get('table') else '<div class="scroll"><table><tr>' + ''.join(f'<th>{e(x)}</th>' for x in notes['table'][0]) + '</tr>' + ''.join('<tr>' + ''.join(f'<td>{e(str(x))}</td>' for x in r) + '</tr>' for r in notes['table'][1:]) + '</table></div>'; comp = ''
    for n in notes.get('dances', []):
        g = DANCES / n / 'keyboard/against_balanced.jpg'
        if g.exists(): im = cv.imread(str(g)); comp += f'<details><summary>{e(json.loads((DANCES / n / "project.json").read_text())["title"])}</summary>' + fig(jpg(f'against_{n}', im, 2600), 'The moments that changed most, balanced camera. For each: the video, the screen before, the screen now') + '</details>'
    (OUT / 'index.html').write_text(f'<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>From video to keyboard</title><style>{CSS}</style><main><h1>From video to keyboard</h1>{notes.get("intro", "")}<div>{"".join(body)}</div><section><b>8</b><div><h2>All five dances</h2>{notes.get("after", "")}{table}{comp}</div></section></main></html>'); print('open', OUT / 'index.html')
