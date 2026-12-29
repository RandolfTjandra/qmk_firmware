"""Pick which right-screen idle screens are in the rotation, then build the firmware.

    tools/.venv/bin/python tools/screens.py        (from the keymap folder; opens your browser)

The page shows every idle screen (previews rendered from the real firmware code) with an
on/off switch. Click a picture for a big preview; that runs the
real code live, so you can type into it (tools/preview/live.c). Big files show a short clip in the grid. "Shuffle order" mixes up the play order. "Build" writes idle_rotation.h, runs `qmk compile`, and copies the result to
outputs/unicorne/boardsource_unicorne_randolf_added_<name>.uf2 in the qmk_firmware folder, ready to flash (each keyboard has its own folder
in outputs/). "Open outputs" shows that folder.
"Refresh previews" re-renders the GIFs after you change idle_screens.c (needs Pillow + cc).

A dance made with fan-cam links to its camera page and its other cameras on the fan-cam site, which has
to be running (./fan-cam site). fan-cam.json says which screen is which.

Mega screens (gold, in their own section; IDLE_MEGA in idle_screens.h) take most of the Unicorne's flash, so
switching one on switches the others off. The Corne Choc Pro has room for several, and 64x128 dances of its own
(OWN_MEGA in its choc_screens.h, dances/ and its own fan-cam.json).

A dance for both screens (it has screens/<name>/left and right) is too big for one half twice over, so Build then
makes two files, ..._L.uf2 and ..._R.uf2, one for each half. With anything else it's one file for both.

The keyboards are at the top of the page (BOARDS). They share these screens, but each has its own switches and play order
(its own idle_rotation.h) and its own firmware, and can have screens only it can show (own_screens).

Screens that are off are left out of the firmware, so they take no space. The page shows how full
the keyboard would be with what's switched on, and won't build more than fits. The server only listens on localhost.
"""
import json, re, secrets, subprocess, sys, tempfile, threading, webbrowser
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs

KM = Path(__file__).resolve().parents[1]        # keymap folder
QMK = KM.parents[4]                              # qmk_firmware (keymaps/unicorne/boardsource/keyboards/..)
OUTPUTS = QMK / 'outputs'                         # finished firmware, a folder for each keyboard
PREVIEWS = KM / 'previews'
SITE = 'http://localhost:8770'                   # fan-cam's own site
PORT = 8765
HOSTS = {f'localhost:{PORT}', f'127.0.0.1:{PORT}'}  # what this page is called; other websites can't use it
CHOC = KM.parents[3] / 'keebart/corne_choc_pro/keymaps' / KM.name
SETTINGS = 8192                                  # bytes at the end of the flash, where a keyboard keeps its settings
HEAVY = 600_000                                  # previews bigger than this (bytes) are cut to a 5 s clip in the grid
TITLES = {'HORIZON': 'Keebart Horizon', 'FAMYLIAR': 'Famyliar', 'KEEBART': 'Keebart status', 'VISUNSET': 'VI sunset', 'VIOUTLINE': 'VI outline', 'CHIIKAWA': 'Chiikawa', 'ECHO': 'Echo', 'TRAIN': 'Train sign', 'SYNTH': 'Synthwave', 'NEON': 'Neon sign',
          'RAIN': 'Katakana rain', 'HANKO': 'Hanko', 'REACTIVE': 'Typing-reactive', 'CASSETTE': 'Cassette',
          'DAY': "Chiikawa's day", 'SAKURA': 'Sakura fall', 'LAVA': 'Lava lamp', 'SCOPE': 'Oscilloscope',
          'PACHINKO': 'Pachinko', 'WANTED': 'Six stars', 'MISSION': 'Mission passed', 'DRIVE': 'Sunset drive', 'SKYLINE': 'Neon skyline',
          'POND': 'Ripple pond', 'FIREWORKS': 'Fireworks', 'SAND': 'Sand timer', 'WARP': 'Warp', 'TAPE': 'Punch tape',
          'SEISMO': 'Seismograph', 'SODA': 'Soda', 'STORM': 'Thunderstorm', 'SCRATCH': 'Scratch card', 'GARDEN': 'Garden', 'SNOW': 'Snow shake', 'BLOCKS': 'ランドルフ in 3D', 'TERRAIN': 'Terrain flyover',
          'TORII': 'Torii tunnel', 'KAI': '開 in 3D', 'LANTERNS': 'Paper lanterns', 'CRANE': 'Origami crane', 'BALLBOX': 'Ball in a box',
          'HEATMAP': 'Key heatmap', 'STATS': 'Session stats', 'FLOCK': 'Flock', 'LIFE': 'Life', 'VI': 'VI',
          'SHOOTER': 'Space shooter', 'SKYSCRAPER': 'Skyscraper', 'SHISHI': 'Shishi-odoshi', 'CANDLE': 'Candle', 'CAT': 'Sleepy cat',
          'ECG': 'Heart monitor', 'BOUNCE': 'Bouncing name tag', 'RAMEN': 'Ramen', 'BOOT': 'Computer start-up', 'ANTFARM': 'Ant farm',
          'KNITTING': 'Knitting', 'AQUARIUM': 'Aquarium', 'PENDULUM': 'Pendulum wave',
          'BALANCED': 'WANNABE · Split keyboard', 'LIKETHAT': 'How You Like That · Even screen time', 'DDD': 'DDD · Even screen time',
          'LOVEOPTIONS': 'Love Options · Even screen time', 'ABRACADABRA': 'Abracadabra · Lead in each shot',
          'ITZYCAKEDANCEPRACTICEK': 'ITZY "CAKE" Dance Practice (4K) · Balanced'}
busy = threading.Lock()
busy_one = threading.Lock()                      # single previews don't wait for a build or a full refresh


class Board:
    """A keyboard. Its folder has its idle_rotation.h; one with `own` screens has a choc_screens.h too."""
    def __init__(self, label, kb, folder, wide, flash_how, mb=2):
        self.label, self.kb, self.folder, self.wide, self.flash_how = label, kb, folder, wide, flash_how
        self.space = mb * 1024 * 1024 - SETTINGS  # bytes for firmware
        self.many = mb > 2  # room for more than one mega screen
        self.rotation = folder / 'idle_rotation.h'
        self.name = f'{kb.replace("/", "_")}_{folder.name}'  # what qmk calls its files
        self.out = OUTPUTS / kb.split('/')[1]  # the same as FIRMWARE_DIR in its rules.mk
        self.elf, self.obj = QMK / f'.build/{self.name}.elf', QMK / f'.build/obj_{self.name}'


BOARDS = {'unicorne': Board('Unicorne', 'boardsource/unicorne', KM, 32, 'double-tap reset, drag onto the drive')}
if CHOC.is_dir():
    BOARDS['choc'] = Board('Corne Choc Pro', 'keebart/corne_choc_pro/standard', CHOC, 64,
                           'through the holes underneath, hold BOOT, tap RESET, let go of BOOT, then drag it onto the drive', 16)


def screens(b=None):
    """[(enum name, description)] in order, from idle_screens.h; with a board, the ones only it has come after them."""
    all_ = re.findall(r'^\s+(IDLE_[A-Z]+),\s*//\s*(.*)$', (KM / 'idle_screens.h').read_text(), re.M)
    return all_ + own_screens() if b and b.wide > 32 else all_


def own_screens():
    f = CHOC / 'choc_screens.h'
    return re.findall(r'^\s+(IDLE_[A-Z]+)(?: = IDLE_SCREENS)?,\s*//\s*(.*)$', f.read_text(), re.M) if f.exists() else []


def every():
    """All there are, on any keyboard, numbered as in the live preview."""
    return screens() + own_screens()


def megas():
    """The big ones, on any keyboard. The Unicorne has room for one at a time."""
    found = []
    for f in (KM / 'idle_screens.h', CHOC / 'choc_screens.h'):
        m = re.search(r'#define (?:IDLE|OWN)_MEGA\(X\)(.*)', f.read_text()) if f.exists() else None
        found += re.findall(r'X\((IDLE_\w+)\)', m[1]) if m else []
    return found


def own_dances():
    """{screen: its file in the Choc's dances/}: the 64x128 ones made with fan-cam."""
    f = CHOC / 'own_screens.c'
    return {n: CHOC / 'dances' / f'{d}.c' for n, d in re.findall(r'^\s+DANCE\((IDLE_\w+), wide_scene_(\w+)\);', f.read_text(), re.M)} if f.exists() else {}


def title(n, desc):
    """An own dance is called what fan-cam wrote after it in choc_screens.h."""
    return desc.removesuffix(', made with fan-cam') if n in own_dances() else TITLES.get(n[5:], n[5:].title())


def folder(n):
    """screens/<name>, for a screen with a file of its own."""
    m = re.search(rf'SCREEN\({n}, idle_scene_(\w+)\)', (KM / 'idle_screens.c').read_text())
    return KM / 'screens' / m[1] if m else None


def two_sided(n):
    """A dance for both screens: it needs a build for each half."""
    d = own_dances()[n].with_suffix('') if n in own_dances() else folder(n)
    return bool(d) and all((d / s / 'scene.c').exists() for s in ('left', 'right'))


def sides(on):
    return ['LEFT', 'RIGHT'] if any(v and two_sided(n) for n, v in on.items()) else [None]


def rotation(b):
    return {k: v == 'true' for k, v in re.findall(r'\[(IDLE_\w+)\]\s*=\s*(true|false)', b.rotation.read_text())}


def order(b):
    """Play order (enum names) from idle_order; any screen missing from it goes on the end."""
    m = re.search(r'idle_order\[\]\s*=\s*\{([^}]*)\}', b.rotation.read_text())
    names = [n for n, _ in screens(b)]
    got = [n for n in re.findall(r'IDLE_\w+', m.group(1)) if n in names] if m else []
    return list(dict.fromkeys(got + names))


def rotation_text(b, on, seq):
    names = [n for n, _ in screens(b)]
    big = megas()
    seq = list(dict.fromkeys([n for n in seq if n in names] + names))  # every screen exactly once
    count = 'IDLE_COUNT' if b.wide > 32 else 'IDLE_SCREENS'
    head = b.rotation.read_text().split('static const bool')[0]
    rows = ''.join(f'    [{name}] = {"true" if on.get(name, name not in big) else "false"},\n' for name in names)
    return (head + f'static const bool idle_screen_on[{count}] = {{\n' + rows + '};\n\n'
                        "// Play order; after boot the keyboard starts on the first one that's switched on.\n"
                        'static const uint8_t idle_order[] = {\n' + ''.join(f'    {n},\n' for n in seq) + '};\n'
                        f'_Static_assert(sizeof(idle_order) == {count}, "idle_order must list every screen once");\n')


# ---- how full the keyboard gets ----
size_lock, sizes = threading.Lock(), {}          # sizes: {(keyboard, file, when it changed, which half): bytes}


def flash(f):
    """Bytes of flash a compiled file takes."""
    text, data = subprocess.run(['arm-none-eabi-size', str(f)], capture_output=True, text=True, check=True).stdout.splitlines()[1].split()[:2]
    return int(text) + int(data)


def compiled(b, src, tmp, side=None):
    """Bytes of flash a source file takes, compiled the way the last build did it."""
    out = Path(tmp) / 'size.o'
    subprocess.run(['arm-none-eabi-gcc', '-c', '-I', str(tmp), f'@{b.obj / "cflags.txt"}', *([f'-DDANCE_SIDE_{side}'] if side else []), '-I', str(KM), str(src), '-o', str(out)], cwd=QMK, capture_output=True, check=True)
    return flash(out)


def used(b, on):
    """Bytes the firmware would take with these screens on (the fuller half, if they get one each), or None if that can't be worked out (nothing built yet, or code that doesn't compile).
    It's the last build without its screens, plus these ones compiled now."""
    try:
        with size_lock, tempfile.TemporaryDirectory() as tmp:
            in_elf = subprocess.run(['arm-none-eabi-nm', str(b.elf)], capture_output=True, text=True, check=True).stdout
            own = dict(re.findall(r'SCREEN\((IDLE_\w+), idle_scene_(\w+)\)', (KM / 'idle_screens.c').read_text()))  # the ones with a file of their own
            files = {f: KM / 'screens' / f'{f}.c' for f in own.values()}
            files |= {m[1]: f for f in KM.glob('screens/*.c') if (m := re.search(r'^void idle_scene_(\w+)\(', f.read_text(), re.M))}
            total = flash(b.elf) - flash(b.obj / 'idle_screens.o') - sum(flash(b.obj / 'screens' / f'{files[f].stem}.o') for f in files if re.search(rf' idle_scene_{f}$', in_elf, re.M))
            wide = own_dances() if b.wide > 32 else {}
            total -= sum(flash(b.obj / 'dances' / f'{f.stem}.o') for f in wide.values() if re.search(rf' wide_scene_{f.stem}$', in_elf, re.M))
            (Path(tmp) / 'idle_screens.c').write_text((KM / 'idle_screens.c').read_text())
            (Path(tmp) / 'idle_rotation.h').write_text(rotation_text(b, {n: bool(on.get(n)) for n, _ in screens(b)}, order(b)))
            total += compiled(b, Path(tmp) / 'idle_screens.c', tmp)
            each = []
            for side in sides(on):
                each.append(total)
                for n, f in [*((n, files[f]) for n, f in own.items() if on.get(n)), *((n, f) for n, f in wide.items() if on.get(n))]:
                    key = b.name, f, max(p.stat().st_mtime for p in [f, *KM.glob('*.h'), *(KM / 'screens').glob('*.h'), *f.with_suffix('').rglob('*')]), side if two_sided(n) else None
                    if key not in sizes:
                        sizes[key] = compiled(b, f, tmp, side)
                    each[-1] += sizes[key]
            return max(each)
    except (OSError, subprocess.CalledProcessError, IndexError, ValueError, KeyError):
        return None


def too_big(b, n):
    return f"This won't fit on the {b.label}: it needs {n / b.space:.0%} of the space ({(n - b.space) / 1000:,.0f} KB too much). Switch some screens off."


def build(b, label):
    """One firmware file for both halves, or one for each if the dance that's on has two sides."""
    safe = re.sub(r'[^a-z0-9_]+', '_', label.lower()).strip('_') or datetime.now().strftime('screens_%Y%m%d_%H%M')
    made, notes = [], []
    for side in sides(rotation(b)):
        target = b.name + (f'_{side}' if side else '')  # each half has its own build folder, so neither slows the other down
        r = subprocess.run(['qmk', 'compile', '-kb', b.kb, '-km', b.folder.name, *(['-e', f'DANCE_SIDE={side}', '-e', f'TARGET={target}'] if side else [])], cwd=QMK, capture_output=True, text=True)
        log = (r.stdout + r.stderr).splitlines()
        problems = [l for l in log if re.search(r'\b(error|warning)\b', l, re.I)]
        if r.returncode != 0:
            return {'ok': False, 'log': '\n'.join((problems or log)[-40:])}
        if (n := flash(QMK / f'.build/{target}.elf')) > b.space:  # the linker doesn't know about the settings at the end
            return {'ok': False, 'log': too_big(b, n)}
        notes += problems
        made.append((b.out / f'{target}.uf2', b.out / f'{b.name}_added_{safe}{"_" + side[0] if side else ""}.uf2'))
    for new, out in made:  # only once both have worked, so there's never half a pair
        out.write_bytes(new.read_bytes())
        if len(made) > 1:
            new.unlink()  # qmk's own copy, under a name that would only confuse
    return {'ok': True, 'files': [str(out.relative_to(QMK)) for _, out in made], 'log': '\n'.join(notes[-20:]) or 'Built without warnings.'}


def open_outputs():
    OUTPUTS.mkdir(exist_ok=True)
    r = subprocess.run(['open' if sys.platform == 'darwin' else 'xdg-open', str(OUTPUTS)], capture_output=True, text=True)
    return {'ok': r.returncode == 0, 'log': r.stderr}


def previews(*names):
    r = subprocess.run([sys.executable, str(KM / 'tools/preview/render.py'), *names], cwd=KM, capture_output=True, text=True)
    if r.returncode == 0:
        make_shorts()
    return {'ok': r.returncode == 0, 'log': (r.stdout + r.stderr)[-3000:]}


short_lock = threading.Lock()


def make_shorts():
    for s in (s for b in BOARDS.values() for s in state(b)):
        if s.get('heavy'):
            short(PREVIEWS / s['gif'])


def short(f):
    """A 5-second clip of a long preview, for the grid. Made once, kept in previews/short/."""
    from PIL import Image
    out = PREVIEWS / 'short' / f.name
    fresh = lambda: out.exists() and out.stat().st_mtime >= f.stat().st_mtime
    if fresh():
        return out.read_bytes()
    with short_lock:  # one at a time; whoever waited finds it ready
        if fresh():
            return out.read_bytes()
        im, frames = Image.open(f), []
        first = max(0, min(im.n_frames // 3, im.n_frames - 100))
        for k in range(first, min(first + 100, im.n_frames)):
            im.seek(k)
            frames.append(im.convert('RGB'))
        out.parent.mkdir(exist_ok=True)
        tmp = out.with_name('.new.gif')
        frames[0].save(tmp, save_all=True, append_images=frames[1:], duration=50, loop=0)
        tmp.replace(out)
    return out.read_bytes()


# ---- live preview: the real firmware code (tools/preview/live.c), one process per open preview ----
LIVE = PREVIEWS / '.live'
LIVE_LEFT = PREVIEWS / '.live_left'               # the same with the left half's side of the dances for both screens
LIVE_NAMES = PREVIEWS / '.live_names'            # the screens in it, in order
live, live_lock, live_build = {}, threading.Lock(), threading.Lock()


def build_live(name=None):
    """Compile it if any of the code is newer. Returns the compiler's complaint, or None."""
    with live_build:
        names = [n for n, _ in every()]
        src = [KM / 'tools/preview/live.c', KM / 'idle_screens.c', *sorted(KM.glob('screens/*.c')), *([CHOC / 'own_screens.c', CHOC / 'own_famyliar.c', CHOC / 'own_vi.c', *sorted(CHOC.glob('dances/*.c'))] if CHOC.is_dir() else [])]
        choc = ['-DCHOC', '-I', str(CHOC), '-I', str(CHOC / 'horizon'), '-I', str(QMK / 'drivers/oled'), '-I', str(QMK / 'platforms')] if CHOC.is_dir() else []
        newest = max(p.stat().st_mtime for p in [*src, *KM.glob('*.h'), *KM.glob('screens/**/*.h'), *KM.glob('screens/*/**/*.c'), *CHOC.glob('**/*.[ch]')] if p.name != 'idle_rotation.h')
        if LIVE.exists() and LIVE.stat().st_mtime > newest:
            return None
        PREVIEWS.mkdir(exist_ok=True)
        tmp, left = PREVIEWS / '.live_new', PREVIEWS / '.live_new_left'
        cc = lambda out, *flags: subprocess.run(['cc', '-std=c11', '-O2', '-w', '-DIDLE_ALL_SCREENS', *flags, *choc, '-I', str(KM), *map(str, src), '-o', str(out)], capture_output=True, text=True)
        r = cc(tmp)
        if not r.returncode and any(two_sided(n) for n in names):
            r = cc(left, '-DDANCE_SIDE_LEFT')
        if r.returncode:  # one broken screen mustn't stop the others: carry on with the last build that worked
            built = LIVE_NAMES.read_text().split() if LIVE.exists() and LIVE_NAMES.exists() else []
            return None if name and name in built and built.index(name) == names.index(name) else r.stderr[-2000:]
        if left.exists():
            left.replace(LIVE_LEFT)
        tmp.replace(LIVE)
        LIVE_NAMES.write_text(' '.join(names))


def reacts(name, awake=True):
    """Does this screen's code look at your typing? awake=False: not counting one that only falls asleep when you stop."""
    if name in dict(own_screens()):
        return name not in own_dances() and name not in ('IDLE_VISUNSET', 'IDLE_VIOUTLINE')
    code = (KM / 'idle_screens.c').read_text()
    fn = re.search(rf'SCREEN\({name}, (\w+)\)', code)
    if not fn:
        return True
    m = re.search(rf'^static void {fn[1]}\(.*?^}}', code, re.M | re.S)
    if m:
        body = m[0]
        for helper in set(re.findall(r'(\w+)\(in[,)]', body)):  # what it hands its input to
            h = re.search(rf'^static \w+ {helper}\(.*?^}}', code, re.M | re.S)
            body += h[0] if h else ''
    else:
        folder = KM / 'screens' / fn[1].replace('idle_scene_', '')
        body = ''.join(p.read_text() for p in folder.rglob('scene.c'))
    return bool(re.search(r'in->(key|nkeys|keys|wpm' + ('|idle' if awake else '') + r')\b|\bks_', body))


def live_start(name):
    log = build_live(name)
    if log:
        return {'ok': False, 'log': log}
    index = [n for n, _ in every()].index(name)
    sid = secrets.token_hex(8)
    seed = str(secrets.randbelow(10**6))
    p = [subprocess.Popen([str(b), str(index), seed], stdin=subprocess.PIPE, stdout=subprocess.PIPE) for b in ([LIVE_LEFT, LIVE] if two_sided(name) else [LIVE])]
    with live_lock:
        old = [live.pop(k) for k in list(live)[:-3]]  # at most four at a time (other tabs)
        live[sid] = (p, threading.Lock(), 1032 if name in dict(own_screens()) else 520)
    for q in (q for ps, *_ in old for q in ps):
        q.kill()
    return {'ok': True, 'sid': sid, 'reacts': reacts(name)}


def live_step(body):
    p, lock, size = live[body['sid']]
    keys = [int(k) & 255 for k in body.get('keys', [])][:30]
    n, wpm = max(1, min(int(body.get('n', 1)), 12000)), max(-1, min(int(body.get('auto', 0)), 200))
    with lock:
        for q in p:
            q.stdin.write((' '.join(map(str, [n, wpm, *keys])) + '\n').encode())
            q.stdin.flush()
        out = [q.stdout.read(size) for q in p]
        return b''.join(out) if all(len(o) == size for o in out) else b''  # (left half, if it has a side of its own,) right half


def live_stop(sid):
    with live_lock:
        p = live.pop(sid, None)
    for q in p[0] if p else []:
        q.kill()
        q.wait()


def dances():
    """{screen: its page on the fan-cam site}, for the screens made with fan-cam (fan-cam.json)"""
    made = {k: v.split('/', 1) for f in (CHOC / 'fan-cam.json', KM / 'fan-cam.json') if f.exists() for k, v in json.loads(f.read_text()).items()}
    return {k: {'url': f'{SITE}/outputs/{name}/', 'version': v} for k, (name, v) in made.items()}


def preview_info(fn):
    f = PREVIEWS / fn if fn else None
    if not f or not f.is_file():
        return {'gif': None}
    st = f.stat()
    return {'gif': fn, 'v': int(st.st_mtime), 'heavy': st.st_size > HEAVY}


def state(b):
    on, files = rotation(b), {}
    if (PREVIEWS / 'index.json').exists():
        files = json.loads((PREVIEWS / 'index.json').read_text())
    own = dict(own_screens())
    desc, big, dance = dict(screens(b)), megas(), dances()
    return [{'name': n, 'mega': n in big, 'typed': n not in big and reacts(n, awake=False), 'two': two_sided(n), 'own': n in own, 'dance': dance.get(n), 'title': title(n, desc[n]), 'desc': desc[n], 'on': on.get(n, n not in big), **preview_info(files.get(n))} for n in order(b)]


PAGE = r'''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>@LABEL@ screens</title>
<style>
:root{--bg:#111316;--panel:#1b1e23;--fg:#e4e6ea;--dim:#8b9099;--on:#5fd38d;--off:#e0606a;--acc:#8ab4ff;--gold:#e9b949}
*{box-sizing:border-box}body{background:var(--bg);color:var(--fg);font:14px/1.4 -apple-system,system-ui,sans-serif;margin:0}
header{position:sticky;top:0;z-index:2;background:color-mix(in srgb,var(--bg) 92%,transparent);backdrop-filter:blur(6px);
 border-bottom:1px solid #2a2e35;padding:12px 22px;display:flex;flex-wrap:wrap;gap:12px 20px;align-items:center}
nav{display:flex;gap:3px;padding:3px;border-radius:9px;background:var(--panel)}nav a{padding:6px 13px;border-radius:7px;color:var(--dim);text-decoration:none;font-weight:600}nav a:hover{color:var(--fg)}nav a[aria-current]{background:#39404b;color:var(--fg)}
h1{font-size:17px;margin:0 auto 0 0}.group{display:flex;flex-wrap:wrap;gap:8px;align-items:center}.build{margin-left:auto}.tools{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin-bottom:20px}
input[type=text]{background:var(--panel);color:var(--fg);border:1px solid #333944;border-radius:7px;padding:7px 10px;width:170px}
button{background:var(--panel);color:var(--fg);border:1px solid #39404b;border-radius:7px;padding:7px 14px;font-weight:600;cursor:pointer}
button.primary{background:var(--acc);color:#0b1220;border-color:var(--acc)}button:disabled{opacity:.5;cursor:wait}
main{padding:22px}.cards{display:flex;flex-wrap:wrap;gap:20px}
/* always takes the same room, so nothing moves when the size comes in */
#stat{width:250px;font-size:13px;font-variant-numeric:tabular-nums;white-space:nowrap}#stat .line{display:flex;justify-content:space-between;gap:12px}#fulln{color:var(--dim);transition:opacity .2s}
#stat .bar{height:5px;border-radius:3px;background:#ffffff1c;overflow:hidden;margin-top:5px}#fullb{display:block;height:100%;width:0;background:var(--on);transition:width .2s,opacity .2s}
#stat.wait #fulln,#stat.wait #fullb{opacity:.5}#stat.over #fulln{color:var(--off)}#stat.over #fullb{background:var(--off)}
#mega{border:1px solid #6b5520;background:linear-gradient(#e9b94912,#e9b94905);border-radius:14px;padding:16px 18px 18px;margin:0 0 26px;width:fit-content;max-width:100%}
h2{font-size:15px;margin:0}.kind{border-top:1px solid #2a2e35;padding-top:20px;margin-bottom:34px}.kind h2 .n{font-weight:400;font-size:13px;margin-left:4px}#mega h2{color:var(--gold)}.sub{color:var(--dim);font-size:13px;margin:2px 0 14px}
.mega .pic{box-shadow:0 0 0 2px #8a6d28}.mega.on .pic{box-shadow:0 0 0 3px var(--gold),0 0 22px #e9b94955}.mega.on .sw{background:var(--gold)}#zoom.mega{border-color:var(--gold)}#zoom.mega #zc{border-color:#a9842f}
.card{width:152px;user-select:none}.card .pic{position:relative;display:block;width:152px;padding:0;border:0;border-radius:8px;background:#0d0f12;cursor:zoom-in}
.card img,.card .ph{display:block;width:152px;height:600px;object-fit:contain;border-radius:8px;background:#0d0f12}
.tap{position:absolute;left:50%;top:50%;transform:translate(-50%,-50%);white-space:nowrap;background:#000c;color:#fff;border-radius:99px;padding:7px 12px;font-size:12px;font-weight:600}
:focus-visible{outline:2px solid var(--acc);outline-offset:2px}
.pic:not(.big) .tap{opacity:0}.pic:hover .tap,.pic:focus-visible .tap{opacity:1}
dialog{background:var(--panel);color:var(--fg);border:1px solid #39404b;border-radius:12px;padding:16px;max-width:96vw;max-height:96vh;overflow:auto}dialog::backdrop{background:#000b}
#zin{display:flex;gap:20px;flex-wrap:wrap;justify-content:center}#zc{display:block;height:min(86vh,800px);aspect-ratio:1/4;background:#0d0f12;border-radius:8px;border:6px solid #2a2c31;box-sizing:border-box}
#zside{width:300px;display:flex;flex-direction:column;gap:12px}#zside .row{margin:0;font-size:16px}#zd,#znote,.lab{color:var(--dim);font-size:12px}#zstat{font-variant-numeric:tabular-nums}
#zdance a{display:block;color:var(--acc);padding:5px 0}#zdance .lab{margin-top:4px}
.btns{display:flex;gap:8px;flex-wrap:wrap}.btns button{padding:7px 11px}.btns button[aria-pressed=true]{background:var(--acc);color:#0b1220;border-color:var(--acc)}
#keys{display:flex;gap:14px;touch-action:manipulation}.half{display:grid;grid-template-columns:repeat(6,1fr);gap:3px;flex:1}
.half button{padding:0;height:24px;font-size:10px;font-weight:500;border-radius:4px;min-width:0}.half button.hit,.half button:active{background:var(--on);color:#06210f}
#only{width:auto;margin:0 10px 0 0}#hid{margin:-10px 0 18px}.only .card.shared{display:none}
#zside .end{margin-top:auto}[hidden]{display:none!important}
@media(max-width:620px){#zc{height:50vh}#zside{width:100%}}
.card .ph{display:grid;place-items:center;color:var(--dim);font-size:12px;text-align:center;padding:10px}
.card.two,.card.two .pic,.card.two img{width:332px}.card.off img{opacity:.3;filter:grayscale(1)}
.wide .card,.wide .card .pic,.wide .card img,.wide .card .ph{width:220px}.wide .card img,.wide .card .ph{height:424px;border:6px solid #28292f}.wide .card.two,.wide .card.two .pic,.wide .card.two img{width:440px}
.row{display:flex;width:100%;align-items:center;gap:8px;margin-top:8px;padding:0;border:0;background:none;text-align:left;font-weight:400;cursor:pointer}.t{font-weight:600}.n{color:var(--dim)}
.sw{margin-left:auto;width:34px;height:20px;border-radius:10px;background:#3a3f48;position:relative;flex:none;transition:background .15s}
.sw::after{content:"";position:absolute;top:2px;left:2px;width:16px;height:16px;border-radius:50%;background:#fff;transition:left .15s}
.on .sw{background:var(--on)}.on .sw::after{left:16px}
.d{color:var(--dim);font-size:12px;margin-top:4px}
#toast{position:fixed;inset:auto 20px 20px auto;margin:0;width:min(400px,calc(100vw - 40px));background:#262b33;color:var(--fg);border:1px solid #4a5260;border-left:4px solid var(--acc);border-radius:10px;padding:14px 44px 14px 16px;box-shadow:0 10px 30px #000a}
#toast.ok{border-left-color:var(--on)}#toast.bad{border-left-color:var(--off)}#tt{font-weight:600;overflow-wrap:anywhere}#tb{white-space:pre-wrap;overflow-wrap:anywhere;font-size:12px;color:#b6bcc7;max-height:40vh;overflow:auto}#tb:not(:empty){margin-top:6px}
#tx{position:absolute;top:8px;right:8px;padding:2px 9px;border:0;background:none;font-size:18px;line-height:1.3}
.ok{color:var(--on)}.bad{color:var(--off)}
</style>
<header><nav aria-label="Keyboard">@TABS@</nav>
<div id="stat" class="wait" title="How much of the keyboard’s space the firmware would take with these screens on"><div class="line"><span id="count"></span><span id="fulln" role="status"></span></div><div class="bar"><i id="fullb"></i></div></div>
<div class="group build"><button id="outs" title="Open the folder the firmware files are in">Open outputs</button><input type="text" id="label" aria-label="Firmware file name (optional)" placeholder="file name (optional)"><button class="primary" id="build">Build firmware</button></div></header>
<div id="toast" popover="manual" role="status"><div id="tt"></div><div id="tb"></div><button id="tx" aria-label="Dismiss">×</button></div><main><div class="tools"><h1>Right screen</h1><button class="row" id="only" role="switch" aria-checked="false" hidden><span class="t">Only @LABEL@ screens</span><span class="sw"></span></button><button id="shuf" title="Shuffle the play order">Shuffle order</button><button id="reset" title="Back to the original order">Reset order</button><button id="prev" title="Draw all the pictures again from the code">Refresh previews</button></div><div class="sub" id="hid" role="status" hidden></div><section id="mega" hidden><h2>Mega screens</h2><div class="sub" id="megan">These take up most of the keyboard’s space, so only one can be on. Picking one switches the others off. Each starts by itself when its song plays in Apple Music. One for both screens gets a firmware file for each half.</div><div class="cards" id="megas"></div></section>
<div class="sub">Any number of the screens below can be on. The numbers are the play order, across all sections.<span id="mid" hidden> Most were made for a screen half as wide, so they sit in the middle of this one.</span></div>
<section class="kind"><h2><span aria-hidden="true">⌨</span> React to your typing <span class="n" id="typedn"></span></h2><div class="sub">Your keys or typing speed change what happens. Click a picture to try it.</div><div class="cards" id="typed"></div></section>
<section class="kind"><h2><span aria-hidden="true">▶</span> Play by themselves <span class="n" id="gridn"></span></h2><div class="sub">Typing doesn’t change these, except that Chiikawa and Echo fall asleep when you stop.</div><div class="cards" id="grid"></div></section></main>
<dialog id="zoom" aria-labelledby="zt"><div id="zin"><canvas id="zc" width="192" height="768" tabindex="0" aria-label="Live preview; type to send it keys"></canvas><div id="zside">
<div id="zsww"><button class="row" id="zsw" role="switch"><span class="t" id="zt"></span><span class="sw"></span></button></div><div id="zd"></div><div id="zdance" hidden></div>
<div id="zstat"></div>
<div class="btns"><button id="zpause">Pause</button><button id="zstep">Next frame</button><button id="zrestart">Restart</button><button id="zskip">Skip 10 s</button></div>
<div id="ztype"><div class="lab">Type on your keyboard, or tap these keys:</div><div id="keys" style="margin:8px 0 12px"></div>
<div class="lab" style="margin-bottom:6px">Or type by itself:</div><div class="btns" id="auto"><button data-w="0">Off</button><button data-w="40">Slow</button><button data-w="110">Fast</button></div></div>
<div id="znote"></div><div class="btns"><button id="zrest">Stop typing for a minute</button></div>
<div class="btns end"><button id="zre">Redraw grid picture</button><button id="zx">Close</button></div></div></div></dialog>
<script>
const KB = @KB@, DRAFT = 'draft-' + KB.id; // the keyboard this page is about
let S = [], ORIG = [];
const $ = id => document.getElementById(id);
function draw() {
  $('grid').innerHTML = $('typed').innerHTML = $('megas').innerHTML = ''; 
  S.forEach((s, i) => {
    const c = document.createElement('div');
    s.card = c; face(s);
    c.innerHTML = `<button class="pic${!s.gif || s.heavy ? ' big' : ''}" aria-label="Preview ${s.title}">` + (!s.gif ? '<span class="ph"></span>' : `<img loading="lazy" src="/${s.heavy ? 'short' : 'previews'}/${s.gif}?v=${s.v}" alt="">`) +
      `<span class="tap">▶ ${s.gif ? 'Full preview' : 'Click to preview'}</span>` + `</button>` +
      `<button class="row" role="switch" aria-checked="${s.on}"><span class="t"><span class="n">${i + 1}.</span> ${s.title}</span><span class="sw"></span></button><div class="d">${s.two ? 'Both screens while its song plays. ' : ''}${s.desc}</div>`;
    c.querySelector('.pic').onclick = () => zoom(s);
    c.querySelector('.row').onclick = () => toggle(s);
    $(s.mega ? 'megas' : s.typed ? 'typed' : 'grid').appendChild(c);
  });
  count();
}
function face(s) { s.card.className = 'card ' + (s.two ? 'two ' : '') + (s.on ? 'on' : 'off') + (s.mega ? ' mega' : '') + (s.own ? '' : ' shared'); s.card.querySelector('.row')?.setAttribute('aria-checked', s.on); }
function toggle(s) {
  if (s.on && S.filter(x => x.on).length === 1) return say('Keep at least one screen on.', 'bad');
  s.on = !s.on; face(s);
  if (s.mega && s.on && !KB.many) S.filter(x => x.mega && x.on && x !== s).forEach(x => { x.on = false; face(x); say(`${s.title} is on\n${x.title} is off now: only one mega screen fits.`); });
  if (Z === s) zswitch(); count();
}
// ---- the big preview: the real firmware code, live ----
let Z = null, sid = null, run = 0, paused = false, auto = 0, queue = []; // Z: the screen that's open
const ctx = $('zc').getContext('2d'), sleep = ms => new Promise(r => setTimeout(r, ms));
const ROWS = [['Tab', 'KeyQ', 'KeyW', 'KeyE', 'KeyR', 'KeyT'], ['CapsLock', 'KeyA', 'KeyS', 'KeyD', 'KeyF', 'KeyG'], ['ShiftLeft', 'KeyZ', 'KeyX', 'KeyC', 'KeyV', 'KeyB'], ['', '', '', 'AltLeft', 'MetaLeft', 'Enter'],
  ['KeyY', 'KeyU', 'KeyI', 'KeyO', 'KeyP', 'Backspace'], ['KeyH', 'KeyJ', 'KeyK', 'KeyL', 'Semicolon', 'Quote'], ['KeyN', 'KeyM', 'Comma', 'Period', 'Slash', 'ShiftRight'], ['Space', 'MetaRight', 'AltRight', '', '', '']];
const POS = {}, FACE = {Semicolon: ';', Quote: "'", Comma: ',', Period: '.', Slash: '/', Space: '␣', Enter: '⏎', Backspace: '⌫'};
[0, 1].forEach(h => { // the keyboard, as in IDLE_KEY(half, row, col)
  const el = document.createElement('div'); el.className = 'half'; $('keys').appendChild(el);
  for (let r = 0; r < 4; r++) ROWS[h * 4 + r].forEach((code, c) => {
    if (!code) return el.appendChild(document.createElement('span'));
    const b = document.createElement('button'), k = h << 7 | r << 3 | c; POS[code] = [k, b];
    b.textContent = FACE[code] || (code.startsWith('Key') ? code[3] : ''); b.tabIndex = -1; b.setAttribute('aria-label', code);
    b.onpointerdown = () => press(code); el.appendChild(b);
  });
});
function press(code) {
  const [k, b] = POS[code] || POS.KeyF; queue.push(k); b.classList.add('hit'); setTimeout(() => b.classList.remove('hit'), 120);
}
function paint(d) {
  const own = d.length % 1032 === 0, two = d.length === 1040 || d.length === 2064, size = own ? 1032 : 520, W = KB.wide, edge = own ? 0 : (W - 32) / 2; // two: the left half's picture, then the right's
  ctx.clearRect(0, 0, $('zc').width, 768);
  for (let k = 0; k < (two ? 2 : 1); k++) {
    const o = k * size, X = k * (W * 6 + 48); ctx.fillStyle = '#121418'; ctx.fillRect(X, 0, W * 6, 768);
    for (let r = 0; r < 128; r++) for (let c = 0; c < W; c++) {
      const x = c - edge, y = 31 - x, on = own ? d[o + (r >> 3) * 64 + c] >> (r & 7) & 1 : x >= 0 && x < 32 && d[o + (y >> 3) * 128 + r] >> (y & 7) & 1;
      ctx.fillStyle = on ? '#d7ebff' : '#1b1e24'; ctx.fillRect(X + c * 6, r * 6, 5, 5);
    }
  }
  const T = size - 8;
  const s = (d[T] | d[T + 1] << 8 | d[T + 2] << 16 | d[T + 3] << 24) / 1000;
  $('zstat').textContent = `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, '0')} · ${d[T + 4]} wpm${d[T + 5] ? ' · holding still' : ''}`;
}
let chain = Promise.resolve(); // one request at a time, in order
function step(n = 1) {
  const id = sid;
  return chain = chain.then(async () => {
    if (!id || id !== sid) return;
    const keys = queue.splice(0, 30), r = await fetch('/live/step', {method: 'POST', body: JSON.stringify({sid: id, n, auto, keys})});
    if (id !== sid) return;
    if (!r.ok) { stop(); $('zstat').textContent = 'The preview stopped. Click Restart.'; return; }
    paint(new Uint8Array(await r.arrayBuffer()));
  }).catch(() => { if (id === sid) { stop(); $('zstat').textContent = 'Lost touch with the server. Is it still running?'; } });
}
function stop() { run++; if (sid) fetch('/live/stop', {method: 'POST', body: JSON.stringify({sid}), keepalive: true}).catch(() => {}); sid = null; queue = []; }
function setPaused(p) { paused = p; $('zpause').textContent = p ? 'Play' : 'Pause'; }
function setAuto(w) { auto = w; $('auto').querySelectorAll('button').forEach(b => b.setAttribute('aria-pressed', +b.dataset.w === w)); }
async function start(s) {
  stop(); setPaused(false); const me = run; $('zstat').textContent = 'Starting…'; const one = KB.wide * 6; $('zc').width = s.two ? one * 2 + 48 : one; $('zc').style.aspectRatio = $('zc').width + '/768'; $('zc').style.background = s.two ? 'none' : '';
  let r; try { r = await (await fetch('/live/start', {method: 'POST', body: JSON.stringify({name: s.name})})).json(); } catch (e) { r = {ok: false, log: String(e)}; }
  if (me !== run) { if (r.sid) fetch('/live/stop', {method: 'POST', body: JSON.stringify({sid: r.sid})}); return; }
  if (!r.ok) { $('zstat').textContent = 'Couldn’t start it: ' + r.log; return; }
  sid = r.sid; $('ztype').hidden = $('zrest').hidden = !r.reacts; $('znote').textContent = r.reacts ? '' : 'This one plays by itself; typing doesn’t change it.' + (s.two ? ' On the keyboard both halves play it while its song is on. When its turn comes up without music, only the right one does.' : '');
  if (!r.reacts) setAuto(-1); // stay awake, or it would hold still after a minute without typing
  for (let next = performance.now(); me === run;) {
    if (!paused) await step();
    next = Math.max(next + 50, performance.now()); await sleep(next - performance.now());
  }
}
function zswitch() { $('zoom').className = Z.mega ? 'mega' : ''; $('zsww').className = Z.on ? 'on' : 'off'; $('zsw').setAttribute('aria-checked', Z.on); }
function zoom(s) {
  Z = s; $('zt').textContent = s.title; $('zd').textContent = s.desc; $('znote').textContent = ''; $('ztype').hidden = $('zrest').hidden = true;
  $('zdance').hidden = !s.dance;
  if (s.dance) {
    const {url, version} = s.dance;
    $('zdance').innerHTML = `<a href="${url}camera.html?video#${encodeURIComponent(version)}">See how the camera follows the original video</a>` +
      `<a href="${url}compare.html#${encodeURIComponent(version)}">Compare the cameras next to the original video</a><div class="lab">These open on the fan-cam site, if it’s running.</div>`;
  }
  history.replaceState(0, '', '#' + s.name); // so Back, and the pages' own way back, open it again
  zswitch(); setAuto(0); $('zoom').showModal(); $('zc').focus(); start(s);
  if (!s.gif) redraw(s);
}
async function redraw(s) { // the picture in the grid: just this one, even while all of them are being refreshed
  $('zre').disabled = true; $('zre').textContent = 'Drawing grid picture…';
  let r; try { r = await (await fetch('/preview', {method: 'POST', body: JSON.stringify({kb: KB.id, name: s.name})})).json(); } catch (e) { r = {ok: false}; }
  $('zre').disabled = false; $('zre').textContent = r.ok ? 'Redraw grid picture' : 'Couldn’t draw it; try again';
  if (r.ok) { s.gif = r.screen.gif; s.v = r.screen.v; s.heavy = r.screen.heavy; draw(); }
}
$('zsw').onclick = () => toggle(Z); $('zre').onclick = () => redraw(Z); $('zx').onclick = () => $('zoom').close();
$('zpause').onclick = () => setPaused(!paused); $('zstep').onclick = () => { setPaused(true); step(); }; $('zrestart').onclick = () => start(Z);
$('zskip').onclick = () => step(200); $('zrest').onclick = () => { setAuto(0); step(1220); };
$('auto').onclick = e => { if (e.target.dataset.w) setAuto(+e.target.dataset.w); };
$('zoom').onclick = e => { if (e.target === $('zoom')) $('zoom').close(); else if (e.detail && $('zoom').open) $('zc').focus({preventScroll: true}); }; // after a mouse click, typing goes to the screen again
$('zoom').onkeydown = e => {
  if (e.key === 'Escape' || e.key === 'Tab' || e.metaKey || e.ctrlKey || e.altKey) return;
  if (e.target.tagName === 'BUTTON' && (e.key === ' ' || e.key === 'Enter')) return; // these work the button
  e.preventDefault(); if (!e.repeat && !$('ztype').hidden) press(e.code);
};
$('zoom').onclose = () => { if ($('zoom').open) return; stop(); history.replaceState(0, '', location.pathname + location.search); // (already open again on another screen)
  Z = null; };
addEventListener('pagehide', stop); addEventListener('pageshow', e => { if (e.persisted && Z) start(Z); });
// switches and order you've changed but not built yet survive a visit to a dance's pages
let SAVED = '';
const picks = () => JSON.stringify(S.map(s => [s.name, s.on]));
function keep() { sessionStorage[DRAFT] = JSON.stringify([SAVED, picks()]); }
function count() { keep(); const n = S.filter(x => x.on).length; $('count').textContent = `${n} of ${S.length} on`; tally(); weigh(); }
// "Only Corne Choc Pro screens": hides the ones shared with the narrower keyboard. It doesn't switch them off.
let only = KB.wide > 32 && localStorage.only === '1';
function tally() {
  const shown = S.filter(s => !only || s.own), away = S.filter(s => only && !s.own), on = a => a.filter(s => s.on).length;
  for (const [k, a] of [['typed', shown.filter(s => !s.mega && s.typed)], ['grid', shown.filter(s => !s.mega && !s.typed)]]) { $(k + 'n').textContent = `${on(a)} of ${a.length} on`; $(k).parentElement.hidden = !a.length; }
  $('mega').hidden = !shown.some(s => s.mega); $('mid').hidden = KB.wide < 64 || only;
  document.body.classList.toggle('only', only); $('only').hidden = !S.some(s => s.own); $('only').classList.toggle('on', only); $('only').setAttribute('aria-checked', only);
  $('hid').hidden = !away.length; $('hid').textContent = `${away.length} screens made for the Unicorne are hidden. ${on(away)} of them are still on and will be in the firmware.`;
}
$('only').onclick = () => { only = !only; localStorage.only = only ? '1' : ''; tally(); };
let FULL = null, asked = 0; // how full the keyboard would be: {full: 0.7, why: ''}
const ons = () => Object.fromEntries(S.map(s => [s.name, s.on]));
async function weigh() {
  const me = ++asked; FULL = null; $('stat').classList.add('wait'); await sleep(150); if (me !== asked) return; // still switching
  let r = {}; try { r = await (await fetch('/size', {method: 'POST', body: JSON.stringify({kb: KB.id, on: ons()})})).json(); } catch (e) {}
  if (me !== asked) return;
  if (r.ok === false) { await sleep(1000); return me === asked && weigh(); } // busy with something else (a build, or another page's size): ask again
  FULL = r; $('stat').className = r.why ? 'over' : '';
  if (!r.full) { $('fulln').textContent = 'size unknown'; $('fullb').style.width = 0; return; } // nothing built yet to measure from
  const p = r.why ? Math.max(101, Math.round(r.full * 100)) : Math.min(100, Math.round(r.full * 100));
  $('fulln').textContent = `about ${p}% full`; $('fullb').style.width = Math.min(p, 100) + '%';
}
let tick = 0;
function say(t, cls, stay) { // a toast: first line is the title; it goes away by itself unless it should stay
  const [title, ...rest] = t.split('\n'); clearTimeout(tick);
  $('tt').textContent = title; $('tb').textContent = rest.join('\n').trim(); $('toast').className = cls || '';
  $('toast').hidePopover(); $('toast').showPopover(); // again, so it's above a preview that has opened since
  if (!stay) tick = setTimeout(() => $('toast').hidePopover(), 6000);
}
$('tx').onclick = () => $('toast').hidePopover();
async function load() {
  S = await (await fetch('/state?kb=' + KB.id)).json(); ORIG = S.map(s => s.name); SAVED = picks();
  try {
    const [was, now] = JSON.parse(sessionStorage[DRAFT]);
    if (was === SAVED) S = JSON.parse(now).map(([n, on]) => Object.assign(S.find(s => s.name === n), {on}));
  } catch (e) {} // nothing kept
  draw();
}
const BASE = %s;
$('shuf').onclick = () => {
  for (let i = S.length - 1; i > 0; i--) { const j = Math.floor(Math.random() * (i + 1)); [S[i], S[j]] = [S[j], S[i]]; }
  draw(); say('New order\nThe numbers are the play order. Click “Build firmware” to use it.');
};
$('reset').onclick = () => { S.sort((a, b) => BASE.indexOf(a.name) - BASE.indexOf(b.name)); draw(); say('Original order\nClick “Build firmware” to use it.'); };
async function post(path, body) {
  const btns = ['build', 'prev', 'shuf', 'reset'].map($); btns.forEach(b => b.disabled = true);
  try { return await (await fetch(path, {method: 'POST', body: JSON.stringify({kb: KB.id, ...body})})).json(); }
  catch (e) { return {ok: false, log: 'Lost touch with the server. Is it still running?'}; }
  finally { btns.forEach(b => b.disabled = false); }
}
$('build').onclick = async () => {
  if (FULL?.why) return say('Too big to build\n' + FULL.why, 'bad', true);
  say('Building the firmware…\nAbout a minute. You can keep looking around.', '', true);
  const r = await post('/build', {on: ons(), order: S.map(s => s.name), label: $('label').value});
  if (r.ok) { SAVED = picks(); keep(); }
  say(r.ok ? (r.files.length > 1 ? `Firmware built: one file for each half\nLeft half:\n${r.files[0]}\n\nRight half:\n${r.files[1]}\n\nFlash each half with its own file (${KB.flash}), and keep the USB cable in the left half.` : `Firmware built\n${r.files[0]}\n\nFlash it to both halves (${KB.flash}).`) + `\n\n${r.log}` : 'Build failed\n' + r.log, r.ok ? 'ok' : 'bad', true);
};
$('outs').onclick = async () => { // not with post(): this works during a build too
  let r; try { r = await (await fetch('/outputs', {method: 'POST', body: '{}'})).json(); } catch (e) { r = {ok: false, log: 'Lost touch with the server. Is it still running?'}; }
  if (!r.ok) say('The outputs folder didn’t open\n' + r.log, 'bad', true);
};
$('prev').onclick = async () => { say('Redrawing all the previews…\nThis takes several minutes. Clicking a picture still works.', '', true); const r = await post('/previews'); say(r.ok ? 'Previews updated' : 'Redrawing the previews failed\n' + r.log, r.ok ? 'ok' : 'bad', true); load(); };
document.body.classList.toggle('wide', KB.wide > 32);
if (KB.many) $('megan').textContent = 'These are the big ones. Several can be on, as long as they fit. Each starts by itself when its song plays in Apple Music. If a song has a wide one and a narrow one, the wide one plays.';
load().then(() => { const s = S.find(s => '#' + s.name === location.hash); if (s && !Z) zoom(s); }).catch(() => say('The screens didn’t load\nIs the picker still running? Reload the page to try again.', 'bad', true));
</script></html>'''


class Handler(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'  # keep the connection open: a live preview asks for 20 frames a second

    def handle(self):
        try:
            super().handle()
        except ConnectionError:  # the page was closed or reloaded
            pass

    def log_message(self, format, *args):  # keep the terminal quiet
        pass

    def send(self, body, ctype='application/json', code=200, cache='no-store'):
        data = body if isinstance(body, bytes) else body.encode()
        self.send_response(code)
        self.send_header('Content-Type', ctype)
        self.send_header('Cache-Control', cache)
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def ours(self):
        """Only this page may ask for anything: any website that's open could send a build otherwise."""
        origin = self.headers.get('Origin')
        if self.headers.get('Host') in HOSTS and (origin is None or origin.removeprefix('http://') in HOSTS):
            return True
        self.close_connection = True  # what it sent isn't read
        self.send('{"error": "no"}', code=403)

    def do_GET(self):
        if not self.ours():
            return
        path, _, query = self.path.partition('?')
        kb = parse_qs(query).get('kb', [''])[0]
        kb = kb if kb in BOARDS else next(iter(BOARDS))
        b = BOARDS[kb]
        if path == '/':
            tabs = ''.join(f'<a href="/?kb={k}"{" aria-current=page" if k == kb else ""}>{v.label}</a>' for k, v in BOARDS.items())
            about = {'id': kb, 'wide': b.wide, 'many': b.many, 'flash': b.flash_how}
            return self.send(PAGE.replace('@LABEL@', b.label).replace('@TABS@', tabs).replace('@KB@', json.dumps(about)).replace('%s', json.dumps([n for n, _ in screens(b)]), 1), 'text/html; charset=utf-8')
        if path == '/state':
            return self.send(json.dumps(state(b)))
        if path.startswith(('/previews/', '/short/')):
            f = (PREVIEWS / path.split('/', 2)[2]).resolve()
            if f.parent == PREVIEWS.resolve() and f.is_file() and f.suffix == '.gif':
                keep = 'max-age=86400' if '?v=' in self.path else 'no-store'  # v changes when the preview does
                return self.send(short(f) if path.startswith('/short/') else f.read_bytes(), 'image/gif', cache=keep)
        self.send('{"error": "not found"}', code=404)

    def do_POST(self):
        if not self.ours():
            return
        try:
            body = json.loads(self.rfile.read(max(0, min(int(self.headers.get('Content-Length') or 0), 1_000_000))) or b'{}')
        except ValueError:
            body = None
        if not isinstance(body, dict):
            self.close_connection = True
            return self.send('{"ok": false, "log": "That request made no sense.", "error": "bad"}', code=400)
        if self.path.startswith('/live/'):
            return self.live(body)
        if self.path == '/outputs':  # doesn't wait for a build
            try:
                return self.send(json.dumps(open_outputs()))
            except OSError as e:
                return self.send(json.dumps({'ok': False, 'log': str(e)}))
        lock = busy_one if self.path == '/preview' else busy
        if not lock.acquire(blocking=False):
            return self.send(json.dumps({'ok': False, 'log': 'Already working on something; try again in a moment.'}))
        try:
            self.route(body)
        except Exception as e:  # report it on the page instead of dropping the request
            self.send(json.dumps({'ok': False, 'log': f'{type(e).__name__}: {e}'}))
        finally:
            lock.release()

    def live(self, body):
        try:
            if self.path == '/live/step':
                data = live_step(body)
                return self.send(data, 'application/octet-stream') if data else self.send('{"error": "stopped"}', code=410)
            if self.path == '/live/start' and body.get('name') in dict(every()):
                return self.send(json.dumps(live_start(body['name'])))
            if self.path == '/live/stop':
                live_stop(body.get('sid'))
                return self.send('{"ok": true}')
        except (KeyError, OSError, ValueError, TypeError):  # closed, or replaced by newer ones
            return self.send('{"error": "stopped"}', code=410)
        self.send('{"error": "not found"}', code=404)

    def route(self, body):
        b = BOARDS[body.get('kb') or next(iter(BOARDS))]
        if True:
            if self.path == '/build':
                on = {k: bool(v) for k, v in body.get('on', {}).items()}
                if not any(on.values()):
                    return self.send(json.dumps({'ok': False, 'log': 'Keep at least one screen on.'}))
                if not b.many and sum(on.get(n, False) for n in megas()) > 1:
                    return self.send(json.dumps({'ok': False, 'log': 'Only one mega screen fits at a time. Switch the others off.'}))
                if (n := used(b, on)) and n > b.space:
                    return self.send(json.dumps({'ok': False, 'log': too_big(b, n)}))
                new = b.rotation.with_name('.idle_rotation.new')  # swapped in whole, so a stop halfway can't leave half of it
                new.write_text(rotation_text(b, on, body.get('order') or order(b)))
                new.replace(b.rotation)
                return self.send(json.dumps(build(b, body.get('label', ''))))
            if self.path == '/size':
                n = used(b, body.get('on', {}))
                return self.send(json.dumps({'full': n and n / b.space, 'why': too_big(b, n) if n and n > b.space else ''}))
            if self.path == '/preview':  # just one
                name = body.get('name')
                if name not in dict(screens(b)):
                    return self.send(json.dumps({'ok': False, 'log': 'No such screen.'}))
                return self.send(json.dumps({**previews(name), 'screen': next(s for s in state(b) if s['name'] == name)}))
            if self.path == '/previews':
                return self.send(json.dumps(previews()))
            self.send('{"error": "not found"}', code=404)


if __name__ == '__main__':
    try:
        server = ThreadingHTTPServer(('127.0.0.1', PORT), Handler)
    except OSError as e:
        sys.exit(f'Port {PORT} is in use, so the picker is probably running already: http://localhost:{PORT}/' if e.errno in (48, 98) else str(e))
    if '--no-browser' not in sys.argv:
        threading.Timer(0.6, webbrowser.open, [f'http://localhost:{PORT}/']).start()
    for job in (build_live, make_shorts):  # get these ready, so the page is quick
        threading.Thread(target=job, daemon=True).start()
    print(f'Keyboard screens: http://localhost:{PORT}/  (Ctrl-C to stop)')
    server.serve_forever()
