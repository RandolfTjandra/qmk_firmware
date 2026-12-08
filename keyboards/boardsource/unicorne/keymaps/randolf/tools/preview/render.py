"""Render every right-screen idle screen to a GIF, from the real firmware code.

Compiles tools/preview/harness.c with idle_screens.c for this computer (needs `cc`), runs
it per screen, and writes previews/<NN>_<name>.gif (seated view, 50 ms frames) plus
previews/index.json. Needs Pillow. tools/screens.py calls this; you can also run it alone:
    tools/.venv/bin/python tools/preview/render.py            # all screens
    tools/.venv/bin/python tools/preview/render.py IDLE_LAVA  # just one
"""
import json, re, subprocess, sys
from pathlib import Path
from PIL import Image

KM = Path(__file__).resolve().parents[2]          # the keymap folder
OUT = KM / 'previews'
BIN = OUT / '.harness'
S, ON, OFF, BEZEL = 5, (215, 235, 255), (14, 16, 22), (40, 42, 48)
# how long to simulate (ms), and when typing stops (so you see the face doze off etc.)
RUNS = {'IDLE_CHIIKAWA': (20000, 4000), 'IDLE_REACTIVE': (11000, 8500), 'IDLE_PACHINKO': (45000, 45000), 'IDLE_MISSION': (30000, 30000),
        # typing-reactive screens: speed up, hold, slow down, stop (see harness.c)
        **{n: (16000, 12500) for n in ('IDLE_POND', 'IDLE_FIREWORKS', 'IDLE_SAND', 'IDLE_WARP', 'IDLE_TAPE', 'IDLE_SEISMO',
                                     'IDLE_SODA', 'IDLE_STORM', 'IDLE_GARDEN', 'IDLE_SNOW')},
        'IDLE_SCRATCH': (40000, 36500),
        **{n: (20000, 16000) for n in ('IDLE_HEATMAP', 'IDLE_STATS', 'IDLE_FLOCK', 'IDLE_LIFE')}, 'IDLE_VI': (13000, 13000)}


def screens():
    """[(enum name, description)] in order, from idle_screens.h."""
    return re.findall(r'^\s+(IDLE_[A-Z]+),\s*//\s*(.*)$', (KM / 'idle_screens.h').read_text(), re.M)


def build_harness():
    OUT.mkdir(exist_ok=True)
    subprocess.run(['cc', '-std=c11', '-O2', '-w', '-I', str(KM), str(KM / 'tools/preview/harness.c'), str(KM / 'idle_screens.c'), '-o', str(BIN)], check=True)


def to_image(buf):  # right screen: upright (row r, col c) = panel (x = r, y = 31 - c)
    im = Image.new('RGB', (32 * S + 16, 128 * S + 16), BEZEL)
    px = im.load()
    for r in range(128):
        for c in range(32):
            y = 31 - c
            col = ON if buf[(y >> 3) * 128 + r] >> (y & 7) & 1 else OFF
            for a in range(S - 1):
                for b in range(S - 1):
                    px[8 + c * S + a, 8 + r * S + b] = col
    return im


def render(index, name):
    ms, stop = RUNS.get(name, (12000, 12000))
    raw = subprocess.run([str(BIN), str(index), str(ms), str(stop)], capture_output=True, check=True).stdout
    frames = [to_image(raw[k:k + 512]) for k in range(0, len(raw), 512)]
    fn = f'{index:02d}_{name[5:].lower()}.gif'
    frames[0].save(OUT / fn, save_all=True, append_images=frames[1:], duration=50, loop=0)
    return fn


def main(only=None):
    build_harness()
    files = {}
    for i, (name, _) in enumerate(screens()):
        if only and name not in only:
            continue
        files[name] = render(i, name)
        print('rendered', name, flush=True)
    old = json.loads((OUT / 'index.json').read_text()) if (OUT / 'index.json').exists() else {}
    old.update(files)
    (OUT / 'index.json').write_text(json.dumps(old, indent=1))


if __name__ == '__main__':
    main(set(sys.argv[1:]) or None)
