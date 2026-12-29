"""Render every right-screen idle screen to a GIF, from the real firmware code.

Compiles tools/preview/harness.c with idle_screens.c for this computer (needs `cc`), runs
it per screen, and writes previews/<NN>_<name>.gif (seated view, 50 ms frames) plus
previews/index.json. Needs Pillow. The screen picker calls this; you can also run it alone:
    tools/.venv/bin/python tools/preview/render.py            # all screens
    tools/.venv/bin/python tools/preview/render.py IDLE_LAVA  # just one
    ... render.py --live OUT [cc flags]                        # builds live.c, for the picker's big preview
"""
import json, os, re, subprocess, sys
from pathlib import Path
from PIL import Image

KM = Path(__file__).resolve().parents[2]          # the keymap folder
OUT = KM / 'previews'
BIN = OUT / '.harness'
CHOC = KM.parents[3] / 'keebart/corne_choc_pro/keymaps' / KM.name  # a keyboard that shares these screens and has some of its own
CHOC_FLAGS = ['-DCHOC', '-I', str(CHOC), '-I', str(KM.parents[4] / 'drivers/oled'), '-I', str(KM.parents[4] / 'platforms'), str(CHOC / 'own_screens.c'), str(CHOC / 'own_famyliar.c'), str(CHOC / 'own_vi.c'), *map(str, sorted(CHOC.glob('dances/*.c'))), '-I', str(CHOC / 'horizon')] if CHOC.is_dir() else []
S, ON, OFF, BEZEL = 5, (215, 235, 255), (14, 16, 22), (40, 42, 48)
# how long to simulate (ms), and when typing stops (so you see the face doze off etc.)
RUNS = {'IDLE_CHIIKAWA': (20000, 4000), 'IDLE_REACTIVE': (11000, 8500), 'IDLE_PACHINKO': (45000, 45000), 'IDLE_MISSION': (30000, 30000),
        # typing-reactive screens: speed up, hold, slow down, stop (see harness.c)
        **{n: (16000, 12500) for n in ('IDLE_POND', 'IDLE_FIREWORKS', 'IDLE_SAND', 'IDLE_WARP', 'IDLE_TAPE', 'IDLE_SEISMO',
                                     'IDLE_SODA', 'IDLE_STORM', 'IDLE_GARDEN', 'IDLE_SNOW')},
        'IDLE_SCRATCH': (40000, 36500),
        **{n: (20000, 16000) for n in ('IDLE_HEATMAP', 'IDLE_STATS', 'IDLE_FLOCK', 'IDLE_LIFE')}, 'IDLE_VI': (13000, 13000),
        # screens/ (ms, stop typing)
        'IDLE_SHOOTER': (22000, 17000), 'IDLE_SKYSCRAPER': (30000, 24000), 'IDLE_SHISHI': (24000, 16000), 'IDLE_CANDLE': (20000, 12000),
        'IDLE_CAT': (20000, 12000), 'IDLE_ECG': (22000, 11000), 'IDLE_BOUNCE': (20000, 14000), 'IDLE_RAMEN': (20000, 15000),
        'IDLE_BOOT': (16000, 11000), 'IDLE_ANTFARM': (24000, 21000), 'IDLE_KNITTING': (50000, 44000), 'IDLE_AQUARIUM': (20000, 12000),
        'IDLE_PENDULUM': (34000, 14000), 'IDLE_BALANCED': (24000, 20000), 'IDLE_LIKETHAT': (24000, 20000), 'IDLE_DDD': (24000, 20000),
        'IDLE_HORIZON': (20000, 15000), 'IDLE_FAMYLIAR': (30000, 14000), 'IDLE_KEEBART': (12000, 9000), 'IDLE_VISUNSET': (27000, 27000), 'IDLE_VIOUTLINE': (14300, 14300), 'IDLE_LOVEOPTIONS': (24000, 20000), 'IDLE_ABRACADABRA': (24000, 20000)}


def screens():
    """[(enum name, description)] in order, from idle_screens.h."""
    return re.findall(r'^\s+(IDLE_[A-Z]+),\s*//\s*(.*)$', (KM / 'idle_screens.h').read_text(), re.M)


def own_screens():
    """The same, for the ones only the Corne Choc Pro has (64x128). They're numbered after the others."""
    f = CHOC / 'choc_screens.h'
    return re.findall(r'^\s+(IDLE_[A-Z]+)(?: = IDLE_SCREENS)?,\s*//\s*(.*)$', f.read_text(), re.M) if f.exists() else []


def two_sided(name):
    """A dance for both screens: screens/<name>/left and right."""
    m = re.search(rf'SCREEN\({name}, idle_scene_(\w+)\)', (KM / 'idle_screens.c').read_text())
    base = KM / 'screens'
    if not m and (CHOC / 'own_screens.c').exists():
        m, base = re.search(rf'DANCE\({name}, wide_scene_(\w+)\)', (CHOC / 'own_screens.c').read_text()), CHOC / 'dances'
    return bool(m) and all((base / m[1] / s / 'scene.c').exists() for s in ('left', 'right'))


def build_harness(out, *flags, main='harness.c'):
    OUT.mkdir(exist_ok=True)
    subprocess.run(['cc', '-std=c11', '-O2', '-w', '-DIDLE_ALL_SCREENS', *flags, *CHOC_FLAGS, '-I', str(KM), str(KM / 'tools/preview' / main), str(KM / 'idle_screens.c'), *map(str, sorted(KM.glob('screens/*.c'))), '-o', str(out)], check=True)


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


def to_wide_image(buf):  # 64x128, upright: 16 rows of 64 bytes, 8 dots down each
    im = Image.new('RGB', (64 * S + 16, 128 * S + 16), BEZEL)
    for r in range(128):
        for c in range(64):
            im.paste(ON if buf[(r >> 3) * 64 + c] >> (r & 7) & 1 else OFF, (8 + c * S, 8 + r * S, 8 + c * S + S - 1, 8 + r * S + S - 1))
    return im


def render(index, name):
    ms, stop = RUNS.get(name, (24000, 20000) if name.startswith('IDLE_WIDE') else (12000, 12000))
    def frames_of(b):
        raw = subprocess.run([str(b), str(index), str(ms), str(stop)], capture_output=True, check=True).stdout
        if name in dict(own_screens()):
            return [to_wide_image(raw[k:k + 1024]) for k in range(0, len(raw), 1024)]
        return [to_image(raw[k:k + 512]) for k in range(0, len(raw), 512)]
    frames = frames_of(BIN)
    if two_sided(name):  # both screens, with a gap
        left = Path(f'{BIN}_left')
        build_harness(left, '-DDANCE_SIDE_LEFT')
        pairs = zip(frames_of(left), frames)
        frames = []
        for a, b in pairs:
            im = Image.new('RGB', (a.width * 2 + 8 * S, a.height), (13, 15, 18))
            im.paste(a, (0, 0)), im.paste(b, (a.width + 8 * S, 0))
            frames.append(im)
    fn = f'{name[5:].lower()}.gif' if name in dict(own_screens()) else f'{index:02d}_{name[5:].lower()}.gif'
    frames[0].save(OUT / fn, save_all=True, append_images=frames[1:], duration=50, loop=0)
    return fn


def save_index(name, fn):  # after every screen, so each preview shows up as soon as it's drawn
    p = OUT / 'index.json'
    files = json.loads(p.read_text()) if p.exists() else {}
    files[name] = fn
    tmp = OUT / f'.index.{os.getpid()}'
    tmp.write_text(json.dumps(files, indent=1))
    tmp.replace(p)


def main(only=None):
    global BIN
    if only: BIN = OUT / '.harness_one'  # its own copy, so one preview can be drawn while all of them are being redrawn
    build_harness(BIN)
    for i, (name, _) in enumerate(screens() + own_screens()):
        if only and name not in only:
            continue
        save_index(name, render(i, name))
        print('rendered', name, flush=True)


if __name__ == '__main__':
    if sys.argv[1:2] == ['--live']:
        try:
            sys.exit(build_harness(sys.argv[2], *sys.argv[3:], main='live.c'))
        except subprocess.CalledProcessError as e:  # cc has said what's wrong
            sys.exit(e.returncode)
    main(set(sys.argv[1:]) or None)
