#!/usr/bin/env python3
"""Turns a dance video into a 32 x 128 silhouette, with a page to see and steer the camera. See README.md.

  dance.py new NAME VIDEO [--start S] [--seconds S] [--crop X,Y,W,H]   cut the dancers out and draw up a first camera path
  dance.py build NAME [VERSION ...]                                    redraw after editing shots_VERSION.py, and refresh the pages
  dance.py room NAME                                                   camera never moves: check the cutouts against the empty room (after fill)
  dance.py bones NAME                                                  fill in bodies and legs the cutouts miss, from everybody's joints (after room)
  dance.py sharp NAME [VERSION ...]                                    cut everybody out again from the video itself, close up; with versions: only who those cameras miss
  dance.py members NAME [VERSION ...]                                  find every member in every frame, for cameras that stay on one (members.py)
  dance.py fill NAME                                                   cut out again anyone the cutout missed
  dance.py sound NAME [VIDEO]                                          put the video's music on the pages (new does this too)
  dance.py keep NAME VERSION LABEL                                     put a copy of a camera path aside before changing it
"""
import argparse, base64, importlib, json, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from multiprocessing import get_context
import numpy as np, cv2 as cv
from project import DANCES, FPS, H, HERE, ROWS, Project
import camera, draft, mattes, track
def run(*a, **k): return subprocess.run([str(x) for x in a], check=True, **k)
def pool(P_, f, items, chunk=40):
    global P; P = P_; mattes.ready(P); return get_context('fork').Pool(8).imap(f, items, chunksize=chunk)
def _picture(i): return mattes.stage_picture(P, i).tobytes()
def _raw(i): return P.color(i).tobytes()
def video(P, name, f, w, h, fmt):
    p = subprocess.Popen(['ffmpeg', '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', fmt, '-s', f'{w}x{h}', '-r', str(FPS), '-i', '-', '-c:v', 'libx264', '-preset', 'veryfast', '-crf', '20', '-g', '10', '-bf', '0', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', str(P.out / name)], stdin=subprocess.PIPE)
    for b in pool(P, f, range(P.N)): p.stdin.write(b)
    p.stdin.close(); assert p.wait() == 0
def sheet(P):  # one picture a second with a ruler in stage pixels, 48 to a sheet
    for k in range(0, P.N, 48 * FPS):
        T = []
        for i in range(k, min(P.N, k + 48 * FPS), FPS):
            a = P.color(i)
            for x in range(0, P.W, 50): cv.line(a, (x, 0), (x, 8 if x % 100 else 18), (0, 255, 255), 2)
            cv.putText(a, str(i // FPS), (6, 44), 0, 1, (0, 255, 255), 2); T.append(cv.resize(a, None, fx=.5, fy=.5, interpolation=cv.INTER_AREA))
        T += [T[0] * 0] * (-len(T) % 6); cv.imwrite(str(P.out / f'sheet{k // (48 * FPS)}.jpg'), np.vstack([np.hstack(T[j:j + 6]) for j in range(0, len(T), 6)]))
def new(a):
    d = DANCES / a.name
    if d.exists(): sys.exit(f'{d} is already there; pick another name')
    p = json.loads(run('ffprobe', '-v', 'error', '-select_streams', 'v:0', '-show_entries', 'stream=width,height:format=duration', '-of', 'json', a.video, capture_output=True).stdout); s = p['streams'][0]
    x, y, w, h = map(int, a.crop.split(',')) if a.crop else (0, 0, s['width'], s['height']); W = round(w * H / h / 2) * 2
    n = int(min(a.seconds or 1e9, float(p['format']['duration']) - a.start) * FPS); (d / 'work/stage').mkdir(parents=True)
    run('ffmpeg', '-v', 'error', '-ss', a.start, '-i', a.video, '-map', '0:v:0', '-vf', f'fps={FPS},crop={w}:{h}:{x}:{y},scale={W}:{H}', '-frames:v', n, '-start_number', '0', '-q:v', '2', d / 'work/stage/%04d.jpg')
    n = len(list((d / 'work/stage').glob('*.jpg'))); (d / 'project.json').write_text(json.dumps({'title': a.name, 'width': W, 'frames': n, 'video_start': a.start, 'video_crop': [x, y, w, h], 'height_range': [120, 390], 'skin': True, 'fill_gaps': False}, indent=2) + '\n')
    (d / 'video').mkdir(); shutil.copy2(a.video, d / 'video')  # so everything about this dance is in one folder
    P = Project(a.name); print(n, 'pictures; cutting the dancers out')
    tool = HERE / 'people'
    if not tool.exists(): run('swiftc', '-O', HERE / 'people.swift', '-o', tool)
    with ThreadPoolExecutor(4) as t: list(t.map(lambda k: run(tool, P.work / 'stage', k, 4), range(4)))
    M = np.memmap(P.work / 'masks.cache', mode='w+', shape=(n, H, W), dtype='uint8'); lost = []
    for i in range(n):
        m = cv.imread(str(P.work / 'stage' / f'{i:04}.mask.png'), 0)
        if m is None: lost.append(i); M[i] = M[i - 1] if i else 0; continue
        _, l, st, _ = cv.connectedComponentsWithStats((m > 96).astype('uint8')); ok = st[:, 4] > 350; ok[0] = False; M[i] = m * ok[l]
    M.flush(); [f.unlink() for f in (P.work / 'stage').glob('*.mask.png')]
    if lost: print('nobody found in', len(lost), 'pictures, first at', lost[0] / FPS, 's')
    sheet(P); draft.draft(P); video(P, 'footage.mp4', _raw, W, H, 'bgr24'); video(P, 'cutouts.mp4', _picture, W * 2, H * 2, 'gray'); sound(P, a.video); build(P, ['first'])
def _frame(a):
    i, x, top, width = a; k = width / 128
    view = lambda m: cv.resize(cv.warpAffine(m, np.array([[k, 0, x - k * 64], [0, k, top]]), (128, ROWS * 4), flags=cv.INTER_LINEAR | cv.WARP_INVERSE_MAP), (32, ROWS), interpolation=cv.INTER_AREA)
    m, sk = mattes.matte(P, i); body = view(m) > 107; inside = cv.erode(body.astype('uint8'), np.ones((3, 3), 'uint8'), borderType=cv.BORDER_CONSTANT, borderValue=0) > 0
    _, l, st, _ = cv.connectedComponentsWithStats(((view(sk) > 91) & inside).astype('uint8'), connectivity=4); ok = st[:, 4] > 2; ok[0] = False  # no pinholes
    out = (body & ~ok[l]).astype('uint8')
    if P.cfg.get('shoes') == 'heels':
        import heels; heels.draw(out, P.heels, lambda p: (int((p[0] - x) * 32 / width + 16), int((p[1] - top) * 32 / width)))
        _, l, st, _ = cv.connectedComponentsWithStats(out, connectivity=8); out[(st[:, 4] < 4)[l]] = 0  # specks
    return np.packbits(out, axis=-1, bitorder='little').tobytes()
def panel(P, dance, tag):  # what the keyboard's own code shows for a dance.h
    with tempfile.TemporaryDirectory() as t:
        for f in ('panel.c', 'scene.c', 'kit.h'): shutil.copy(HERE / f, t)
        shutil.copy(dance, t + '/dance.h'); run('cc', '-std=c11', '-O2', '-Wall', '-Wno-unused-function', '-fsanitize=address,undefined', t + '/panel.c', '-o', t + '/panel')
        o = np.frombuffer(run(t + '/panel', P.N, 40, capture_output=True).stdout, '<u4').reshape(-1, 128)
    assert (o[P.N:] == o[P.N]).all(), 'moves while the keyboard is at rest'; o[:P.N].tofile(P.out / f'screen_{tag}.bin'); return o[:P.N]
def build(P, versions):
    for v in versions:
        print('---', v); P.use(getattr(importlib.import_module('shots_' + v), 'MASKS', 'masks.cache')); camera.build(P, v); cam = json.loads((P.out / f'camera_{v}.json').read_text()); draft.report(P, v, cam)
        raw = b''.join(pool(P, _frame, zip(range(P.N), cam['x'], cam['top'], cam['width']))); (P.out / f'frames_{v}.bin').write_bytes(raw)
        rows = np.frombuffer(raw, '<u4').reshape(P.N, ROWS); vocab, idx, bases = [], [], []
        for a in range(0, P.N, 940):  # a dictionary of rows per 940 frames, so an index fits 16 bits
            u, i = np.unique(rows[a:a + 940], return_inverse=True); assert len(u) < 65536; bases.append(len(vocab)); vocab += u.tolist(); idx += i.ravel().tolist()
        with (P.out / f'dance_{v}.h').open('w') as f:
            print(f'// Made by tools/dance. One index per row, {FPS} frames per second.\n#define DANCE_FRAMES {P.N}', file=f)
            for n, b, vals in (('base', 32, bases), ('pattern', 32, vocab), ('steps', 16, idx)): print(f'static const uint{b}_t dance_{n}[] = {{', *(','.join(map(hex, vals[j:j + 24])) + ',' for j in range(0, len(vals), 24)), '};', sep='\n', file=f)
        o = panel(P, P.out / f'dance_{v}.h', v); assert ((o[:, :ROWS] & rows) == rows).all(), 'the screen does not show the frames'
        print(f'space on the keyboard: {(len(vocab) * 4 + len(idx) * 2) / 1e6:.2f} MB; nearly blank frames:', np.flatnonzero(np.unpackbits(np.frombuffer(raw, 'uint8').reshape(P.N, -1)[:, 80:], axis=1).mean(axis=1) < .05).tolist())
    pages(P)
def sound(P, video=None):  # the music under both videos; the page starts with it off
    video = video or next(f for f in (P.dir / 'video').iterdir() if f.suffix.lower() in ('.mp4', '.mov', '.m4v', '.webm', '.mkv'))
    for f in ('footage.mp4', 'cutouts.mp4'):
        run('ffmpeg', '-y', '-v', 'error', '-i', P.out / f, '-ss', P.cfg['video_start'], '-t', P.N / FPS, '-i', video, '-map', '0:v', '-map', '1:a:0?', '-c:v', 'copy', '-c:a', 'aac', '-b:a', '160k', '-movflags', '+faststart', P.out / ('_' + f)); (P.out / ('_' + f)).replace(P.out / f)
def pages(P):
    b = lambda f: base64.b64encode(f.read_bytes()).decode(); vs = [v for v in P.versions if (P.out / f'camera_{v}.json').exists()]; others = {l: f for l, f in P.cfg.get('compare', {}).items() if (P.dir / f).exists()}
    for k, (label, f) in enumerate(others.items()): panel(P, P.dir / f, f'other{k}')
    meta = 'const META=' + json.dumps({'name': P.name, 'title': P.cfg['title'], 'labels': P.cfg.get('labels', {}), 'screens': P.cfg.get('screens', {}), 'w': P.W, 'h': H, 'n': P.N, 'fps': FPS, 'sound': b'audio' in run('ffprobe', '-v', 'error', '-show_entries', 'stream=codec_type', P.out / 'footage.mp4', capture_output=True).stdout}) + ';\n'
    (P.out / 'data.js').write_text(meta + 'const CAMS={' + ','.join('%s:{cam:%s,oled:"%s"}' % (json.dumps(v), (P.out / f'camera_{v}.json').read_text(), b(P.out / f'frames_{v}.bin')) for v in vs) + '};\n')
    (P.out / 'screens.js').write_text(meta + 'const SCREENS=' + json.dumps([[l, '', b(P.out / f'screen_other{k}.bin')] for k, l in enumerate(others)] + [[P.cfg.get('labels', {}).get(v) or v.capitalize(), v, b(P.out / f'screen_{v}.bin')] for v in vs]) + ';\n')
    for f in ('camera.html', 'compare.html'): shutil.copy(HERE / f, P.out)
    print('open', P.out / 'camera.html')
def keep(a):
    P = Project(a.name); k = P.dir / 'kept'; k.mkdir(exist_ok=True); to = [k / f'shots_{a.version}_{a.label}.py', k / f'camera_{a.version}_{a.label}.json']
    if any(t.exists() for t in to): sys.exit(f'{a.label} is already there; pick another label')
    shutil.copy(P.dir / f'shots_{a.version}.py', to[0]); shutil.copy(P.out / f'camera_{a.version}.json', to[1]); print('kept', *to)
if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); s = p.add_subparsers(dest='do', required=True)
    q = s.add_parser('new'); q.add_argument('name'); q.add_argument('video'); q.add_argument('--start', type=float, default=0); q.add_argument('--seconds', type=float); q.add_argument('--crop')
    q = s.add_parser('fill'); q.add_argument('name'); q.add_argument('--until', type=int, help='leave frames from here on alone')
    q = s.add_parser('sound'); q.add_argument('name'); q.add_argument('video', nargs='?')
    q = s.add_parser('room'); q.add_argument('name')
    q = s.add_parser('bones'); q.add_argument('name')
    q = s.add_parser('sharp'); q.add_argument('name'); q.add_argument('versions', nargs='*')
    q = s.add_parser('members'); q.add_argument('name'); q.add_argument('--fill', action='store_true'); q.add_argument('versions', nargs='*')
    q = s.add_parser('build'); q.add_argument('name'); q.add_argument('versions', nargs='*')
    q = s.add_parser('keep'); q.add_argument('name'); q.add_argument('version'); q.add_argument('label'); a = p.parse_args()
    if a.do == 'new': new(a)
    elif a.do == 'sound': P = Project(a.name); sound(P, a.video); pages(P)
    elif a.do == 'fill': P = Project(a.name); track.fill(P, a.until)
    elif a.do == 'room': import room; room.run(Project(a.name))
    elif a.do == 'bones': import bones; bones.run(Project(a.name))
    elif a.do == 'sharp': import sharp; P = Project(a.name); sharp.followed(P, a.versions) if a.versions else sharp.run(P)
    elif a.do == 'members': import members; P = Project(a.name); members.find(P, a.versions or ('balanced',)); a.fill and members.fill(P)
    elif a.do == 'keep': keep(a)
    else: P = Project(a.name); build(P, a.versions or P.versions)
