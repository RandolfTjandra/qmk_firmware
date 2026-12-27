"""One dance: dances/<name>/ has project.json and shots_<version>.py; work/ and out/ are made by the tool."""
import json, sys
from pathlib import Path
import numpy as np, cv2 as cv
sys.dont_write_bytecode = True; cv.setNumThreads(1)
HERE = Path(__file__).resolve().parent; DANCES = HERE.parent.parent / 'dances'
H, FPS, ROWS = 400, 20, 122  # stage height in pixels, frames a second, rows of the 128 used by the dancer (the rest is floor)
class Project:
    def __init__(s, name, work='work', out='out'):
        s.name = name; s.dir = DANCES / name; s.work = s.dir / work; s.out = s.dir / out; s.out.mkdir(parents=True, exist_ok=True)
        s.cfg = c = json.loads((s.dir / 'project.json').read_text()); s.W, s.N = c['width'], c['frames']; s.crop = c.get('stage_crop', [0, 0]); sys.path.insert(0, str(s.dir))
    @property
    def versions(s): return sorted((p.stem[6:] for p in s.dir.glob('shots_*.py')), key=lambda v: (v != 'first', list(s.cfg.get('labels', {})).index(v) + 1 if v in s.cfg.get('labels', {}) else 0, v))
    def color(s, i):
        x, y = s.crop; return cv.imread(str(s.work / 'stage' / f'{i:04}.jpg'))[y:y + H, x:x + s.W]
    @property
    def masks(s):
        if not hasattr(s, '_m'): s.use('masks.cache')
        return s._m
    def use(s, f): s._m = np.memmap(s.work / f, mode='r', shape=(s.N, H, s.W), dtype='uint8')  # which cutouts
