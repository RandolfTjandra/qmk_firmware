"""The video a dance comes from, and how the keyboard's small stage maps onto it. dances/NAME/source.json, made by `dance.py source NAME`.

Everything that isn't about the keyboard is in the video's own pixels, frames and seconds. The stage (400 pixels high, 20 frames a second) is
only what the keyboard output works on. Which video frame and which part of it each stage frame shows is measured from the pictures, not
assumed: a dance can have been made with another tool, cropped shot by shot, or lag here and there."""
import json, subprocess
from fractions import Fraction
from multiprocessing import get_context
import numpy as np, cv2 as cv
from project import DANCES, FPS, H
KINDS = ('.mp4', '.mov', '.m4v', '.webm', '.mkv'); TINY = 240  # width of the pictures frames are matched with
class Source:
    def __init__(s, name):
        s.dir = DANCES / name; s.cfg = c = json.loads((s.dir / 'source.json').read_text()); s.W, s.H = c['size']; s.fps = float(Fraction(c['fps'])); s.N = c['frames']; s.start = c['start']; s.cuts = c['cuts']
        st = c['stage']; s.SW, s.SN = st['width'], st['frames']; s.frame = st['first'] + np.concatenate([[0], np.cumsum([int(x) for x in st['steps']])]).astype(int); at, win = zip(*[(w[0], w[1:]) for w in st['windows']])
        s.window = np.array(win, float)[np.searchsorted(at, np.arange(s.SN), 'right') - 1]  # stage frame -> x, y, w, h in the video
        s.video = find(s.dir, c['video'])
    def scale(s, i=slice(None)): w = s.window[i]; return w[..., 2] / s.SW, w[..., 3] / H  # video pixels to a stage pixel
    def to_video(s, i, x, y): w = s.window[i]; kx, ky = s.scale(i); return w[..., 0] + x * kx, w[..., 1] + y * ky
    def to_stage(s, i, x, y): w = s.window[i]; kx, ky = s.scale(i); return (x - w[..., 0]) / kx, (y - w[..., 1]) / ky
def find(d, where): return next(f for f in sorted((d / where).iterdir()) if f.suffix.lower() in KINDS)
def times(video):  # when every frame is shown, in seconds, and the file's own start
    o = json.loads(subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v:0', '-show_entries', 'stream=width,height,avg_frame_rate:packet=pts_time:format=start_time', '-of', 'json', str(video)], capture_output=True, check=True).stdout)
    s = o['streams'][0]; f = Fraction(s['avg_frame_rate']); n = len(o['packets']); t = np.arange(n) / float(f); p = np.sort([float(q['pts_time']) for q in o['packets']])
    if abs(p - t).max() > .002: t = p  # not a steady frame rate
    return s['width'], s['height'], f, t, float(o['format'].get('start_time', 0))
def ticks(t, start, zero, n):  # the frame ffmpeg's fps filter shows at every tick
    ok = np.flatnonzero(t >= start - 1e-4); return ok[np.maximum(0, np.searchsorted(np.floor((t[ok] - zero - start) * FPS + .5 + 1e-6), np.arange(n), 'right') - 1)]
def _match(i):  # how unlike the video frames around the guess are
    g = cv.imread(str(STAGE / f'{i:04}.jpg'), 0)[CUT]; x, y, w, h = WIN[i] * K; a = cv.resize(g, (max(8, round(w)), max(8, round(h))), interpolation=cv.INTER_AREA).astype('f4'); a -= a.mean(); e = np.full(2 * REACH + 1, 9.)
    for q in range(-REACH, REACH + 1):
        if 0 <= GUESS[i] + q < len(T): b = cv.warpAffine(T[GUESS[i] + q].astype('f4'), np.array([[1, 0, x], [0, 1, y]], 'f4'), a.shape[::-1], flags=cv.INTER_LINEAR | cv.WARP_INVERSE_MAP); b -= b.mean(); e[q + REACH] = 1 - (a * b).sum() / np.sqrt((a * a).sum() * (b * b).sum() + 1e-6)
    return e
def measure(P, where='video', start=None, windows=None, reach=6):
    """windows: [[stage frame, x, y, w, h]] where the crop changes, in video pixels (default: video_crop for the whole dance)."""
    global STAGE, CUT, WIN, K, GUESS, T, REACH; REACH = reach
    video = find(P.dir, where); W, Hv, fps, t, zero = times(video); start = P.cfg['video_start'] if start is None else start; x, y = P.crop
    if windows is None:
        windows = [[0, *P.cfg['video_crop']]] if 'video_crop' in P.cfg else None
        if windows is None: h, w = cv.imread(str(P.work / 'stage/0000.jpg')).shape[:2]; windows = [[0, x * W / w, y * Hv / h, P.W * W / w, H * Hv / h]]
    at = [w[0] for w in windows]; WIN = np.array([w[1:] for w in windows], float)[np.searchsorted(at, np.arange(P.N), 'right') - 1]; th = round(TINY * Hv / W / 2) * 2; K = np.array([TINY / W, th / Hv] * 2); CUT = np.s_[y:y + H, x:x + P.W]; STAGE = P.work / 'stage'; GUESS = ticks(t, start, zero, P.N)
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', str(video), '-map', '0:v:0', '-fps_mode', 'passthrough', '-vf', f'scale={TINY}:{th}:flags=area,format=gray', '-f', 'rawvideo', '-'], capture_output=True, check=True).stdout; T = np.frombuffer(raw, 'u1').reshape(-1, th, TINY)
    with get_context('fork').Pool(6) as p: e = np.array(p.map(_match, range(P.N), chunksize=30))
    best = e.argmin(axis=1) - REACH; two = np.sort(e, axis=1)[:, :2]; sure = (two[:, 1] - two[:, 0] > .15 * two[:, 1]) & (two[:, 0] < .1); i = np.flatnonzero(sure)
    off = best[i[np.clip(np.searchsorted(i, np.arange(P.N)), 0, len(i) - 1)]]; off[sure] = best[sure]; own = e[np.arange(P.N), off + REACH]; bad = (own > two[:, 0] + .02) & (two[:, 0] < .1); off[bad] = best[bad]; frame = np.maximum.accumulate(np.clip(GUESS + off, 0, len(T) - 1))  # a still picture: like its neighbour
    steps = np.diff(frame); assert steps.max() < 10, 'the stage skips too much of the video'
    if steps.max() > 9: raise SystemExit('the stage and the video do not match')
    got = e[np.arange(P.N), np.clip(frame - GUESS + REACH, 0, 2 * REACH)]
    print(f'{video.suffix[1:]} {W}x{Hv}, {float(fps):.3f} frames a second, {len(T)} frames; {sure.mean():.1%} of the stage frames matched for certain; {(best[i] != 0).sum()} not where the clock says; worst match {got.max():.3f} at stage frame {got.argmax()}')
    c = {'video': where, 'size': [W, Hv], 'fps': str(fps), 'frames': len(T), 'start': start, 'cuts': [round(float(start + k / FPS), 3) for k in P.cfg.get('source_cuts', [])],
         'stage': {'width': P.W, 'frames': P.N, 'first': int(frame[0]), 'steps': ''.join(map(str, steps)), 'windows': [[int(w[0]), *[round(float(v), 3) for v in w[1:]]] for w in windows]}}
    (P.dir / 'source.json').write_text(json.dumps(c) + '\n'); return frame, e
