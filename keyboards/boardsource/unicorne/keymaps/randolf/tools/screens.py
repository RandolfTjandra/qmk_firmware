"""Pick which right-screen idle screens are in the rotation, then build the firmware.

    tools/.venv/bin/python tools/screens.py        (from the keymap folder; opens your browser)

The page shows every idle screen (previews rendered from the real firmware code) with an
on/off switch. "Shuffle order" mixes up the play order. "Build" writes idle_rotation.h, runs `qmk compile`, and copies the result to
boardsource_unicorne_randolf_added_<name>.uf2 in the qmk_firmware folder, ready to flash.
"Refresh previews" re-renders the GIFs after you change idle_screens.c (needs Pillow + cc).

Disabled screens are still built into the firmware (they're small); they're just skipped by
the half-hourly change and by typing "kai". The server only listens on localhost.
"""
import json, re, subprocess, sys, threading, webbrowser
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

KM = Path(__file__).resolve().parents[1]        # keymap folder
QMK = KM.parents[4]                              # qmk_firmware (keymaps/unicorne/boardsource/keyboards/..)
ROTATION = KM / 'idle_rotation.h'
PREVIEWS = KM / 'previews'
PORT = 8765
TITLES = {'CHIIKAWA': 'Chiikawa', 'ECHO': 'Echo', 'TRAIN': 'Train sign', 'SYNTH': 'Synthwave', 'NEON': 'Neon sign',
          'RAIN': 'Katakana rain', 'HANKO': 'Hanko', 'REACTIVE': 'Typing-reactive', 'CASSETTE': 'Cassette',
          'DAY': "Chiikawa's day", 'SAKURA': 'Sakura fall', 'LAVA': 'Lava lamp', 'SCOPE': 'Oscilloscope',
          'PACHINKO': 'Pachinko', 'WANTED': 'Six stars', 'MISSION': 'Mission passed', 'DRIVE': 'Sunset drive', 'SKYLINE': 'Neon skyline',
          'POND': 'Ripple pond', 'FIREWORKS': 'Fireworks', 'SAND': 'Sand timer', 'WARP': 'Warp', 'TAPE': 'Punch tape',
          'SEISMO': 'Seismograph', 'SODA': 'Soda', 'STORM': 'Thunderstorm', 'SCRATCH': 'Scratch card', 'GARDEN': 'Garden', 'SNOW': 'Snow shake', 'BLOCKS': 'ランドルフ in 3D', 'TERRAIN': 'Terrain flyover',
          'TORII': 'Torii tunnel', 'KAI': '開 in 3D', 'LANTERNS': 'Paper lanterns', 'CRANE': 'Origami crane', 'BALLBOX': 'Ball in a box',
          'HEATMAP': 'Key heatmap', 'STATS': 'Session stats', 'FLOCK': 'Flock', 'LIFE': 'Life', 'VI': 'VI'}
busy = threading.Lock()


def screens():
    """[(enum name, description)] in order, from idle_screens.h."""
    return re.findall(r'^\s+(IDLE_[A-Z]+),\s*//\s*(.*)$', (KM / 'idle_screens.h').read_text(), re.M)


def rotation():
    return {k: v == 'true' for k, v in re.findall(r'\[(IDLE_\w+)\]\s*=\s*(true|false)', ROTATION.read_text())}


def order():
    """Play order (enum names) from idle_order; any screen missing from it goes on the end."""
    m = re.search(r'idle_order\[\]\s*=\s*\{([^}]*)\}', ROTATION.read_text())
    names = [n for n, _ in screens()]
    got = [n for n in re.findall(r'IDLE_\w+', m.group(1)) if n in names] if m else []
    return list(dict.fromkeys(got + names))


def write_rotation(on, seq):
    names = [n for n, _ in screens()]
    seq = list(dict.fromkeys([n for n in seq if n in names] + names))  # every screen exactly once
    head = ROTATION.read_text().split('static const bool')[0]
    rows = ''.join(f'    [{name}] = {"true" if on.get(name, True) else "false"},\n' for name in names)
    ROTATION.write_text(head + 'static const bool idle_screen_on[IDLE_SCREENS] = {\n' + rows + '};\n\n'
                        "// Play order; after boot the keyboard starts on the first one that's switched on.\n"
                        'static const uint8_t idle_order[] = {\n' + ''.join(f'    {n},\n' for n in seq) + '};\n'
                        '_Static_assert(sizeof(idle_order) == IDLE_SCREENS, "idle_order must list every screen once");\n')


def build(label):
    r = subprocess.run(['qmk', 'compile', '-kb', 'boardsource/unicorne', '-km', 'randolf'], cwd=QMK, capture_output=True, text=True)
    log = (r.stdout + r.stderr).splitlines()
    problems = [l for l in log if re.search(r'\b(error|warning)\b', l, re.I)]
    if r.returncode != 0:
        return {'ok': False, 'log': '\n'.join((problems or log)[-40:])}
    safe = re.sub(r'[^a-z0-9_]+', '_', label.lower()).strip('_') or datetime.now().strftime('screens_%Y%m%d_%H%M')
    out = QMK / f'boardsource_unicorne_randolf_added_{safe}.uf2'
    out.write_bytes((QMK / 'boardsource_unicorne_randolf.uf2').read_bytes())
    return {'ok': True, 'uf2': out.name, 'log': '\n'.join(problems[-20:]) or 'Built without warnings.'}


def previews():
    r = subprocess.run([sys.executable, str(KM / 'tools/preview/render.py')], cwd=KM, capture_output=True, text=True)
    return {'ok': r.returncode == 0, 'log': (r.stdout + r.stderr)[-3000:]}


def state():
    on, files = rotation(), {}
    if (PREVIEWS / 'index.json').exists():
        files = json.loads((PREVIEWS / 'index.json').read_text())
    desc = dict(screens())
    return [{'name': n, 'title': TITLES.get(n[5:], n[5:].title()), 'desc': desc[n], 'on': on.get(n, True), 'gif': files.get(n)} for n in order()]


PAGE = r'''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Unicorne screens</title>
<style>
:root{--bg:#111316;--panel:#1b1e23;--fg:#e4e6ea;--dim:#8b9099;--on:#5fd38d;--off:#e0606a;--acc:#8ab4ff}
*{box-sizing:border-box}body{background:var(--bg);color:var(--fg);font:14px/1.4 -apple-system,system-ui,sans-serif;margin:0}
header{position:sticky;top:0;z-index:2;background:color-mix(in srgb,var(--bg) 92%,transparent);backdrop-filter:blur(6px);
 border-bottom:1px solid #2a2e35;padding:14px 22px;display:flex;flex-wrap:wrap;gap:12px;align-items:center}
h1{font-size:17px;margin:0 12px 0 0}.count{color:var(--dim)}.sp{flex:1}
input[type=text]{background:var(--panel);color:var(--fg);border:1px solid #333944;border-radius:7px;padding:7px 10px;width:220px}
button{background:var(--panel);color:var(--fg);border:1px solid #39404b;border-radius:7px;padding:7px 14px;font-weight:600;cursor:pointer}
button.primary{background:var(--acc);color:#0b1220;border-color:var(--acc)}button:disabled{opacity:.5;cursor:wait}
main{padding:22px;display:flex;flex-wrap:wrap;gap:20px}
.card{width:152px;cursor:pointer;user-select:none}.card img,.card .ph{display:block;width:152px;height:600px;object-fit:contain;border-radius:8px;background:#0d0f12}
.card .ph{display:grid;place-items:center;color:var(--dim);font-size:12px;text-align:center;padding:10px}
.card.off img{opacity:.3;filter:grayscale(1)}
.row{display:flex;align-items:center;gap:8px;margin-top:8px}.t{font-weight:600}.n{color:var(--dim)}
.sw{margin-left:auto;width:34px;height:20px;border-radius:10px;background:#3a3f48;position:relative;flex:none;transition:background .15s}
.sw::after{content:"";position:absolute;top:2px;left:2px;width:16px;height:16px;border-radius:50%;background:#fff;transition:left .15s}
.on .sw{background:var(--on)}.on .sw::after{left:16px}
.d{color:var(--dim);font-size:12px;margin-top:4px}
#log{white-space:pre-wrap;font:12px/1.45 ui-monospace,Menlo,monospace;background:var(--panel);border-top:1px solid #2a2e35;padding:12px 22px;margin:0;display:none}
.ok{color:var(--on)}.bad{color:var(--off)}
</style>
<header><h1>Right screen: idle screens</h1><span class="count" id="count"></span><span class="sp"></span>
<input type="text" id="label" placeholder="name for the .uf2 (optional)">
<button id="shuf" title="Shuffle the play order">Shuffle order</button><button id="reset" title="Back to the original order">Reset order</button>
<button id="prev">Refresh previews</button><button class="primary" id="build">Build firmware</button></header>
<pre id="log"></pre><main id="grid"></main>
<script>
let S = [], ORIG = [];
const $ = id => document.getElementById(id);
function draw() {
  $('grid').innerHTML = '';
  S.forEach((s, i) => {
    const c = document.createElement('div');
    c.className = 'card ' + (s.on ? 'on' : 'off');
    c.innerHTML = (s.gif ? `<img src="/previews/${s.gif}?v=${Date.now() % 1e6}" alt="">` : '<div class="ph">No preview yet.<br>Click “Refresh previews”.</div>') +
      `<div class="row"><span class="t"><span class="n">${i + 1}.</span> ${s.title}</span><span class="sw"></span></div><div class="d">${s.desc}</div>`;
    c.onclick = () => {
      if (s.on && S.filter(x => x.on).length === 1) return say('Keep at least one screen on.', 'bad');
      s.on = !s.on; c.className = 'card ' + (s.on ? 'on' : 'off'); count();
    };
    $('grid').appendChild(c);
  });
  count();
}
function count() { const n = S.filter(x => x.on).length; $('count').textContent = `${n} of ${S.length} in the rotation`; }
function say(t, cls) { $('log').style.display = 'block'; $('log').className = cls || ''; $('log').textContent = t; }
async function load() { S = await (await fetch('/state')).json(); ORIG = S.map(s => s.name); draw(); }
const BASE = %s;
$('shuf').onclick = () => {
  for (let i = S.length - 1; i > 0; i--) { const j = Math.floor(Math.random() * (i + 1)); [S[i], S[j]] = [S[j], S[i]]; }
  draw(); say('New order (the numbers are the play order). Click “Build firmware” to use it.');
};
$('reset').onclick = () => { S.sort((a, b) => BASE.indexOf(a.name) - BASE.indexOf(b.name)); draw(); say('Original order. Click “Build firmware” to use it.'); };
async function post(path, body) {
  const btns = ['build', 'prev', 'shuf', 'reset'].map($); btns.forEach(b => b.disabled = true);
  try { return await (await fetch(path, {method: 'POST', body: JSON.stringify(body || {})})).json(); }
  finally { btns.forEach(b => b.disabled = false); }
}
$('build').onclick = async () => {
  say('Building… (about a minute)');
  const r = await post('/build', {on: Object.fromEntries(S.map(s => [s.name, s.on])), order: S.map(s => s.name), label: $('label').value});
  say(r.ok ? `Built ${r.uf2}\nFlash it to both halves (double-tap reset, drag onto the drive).\n\n${r.log}` : 'Build failed:\n\n' + r.log, r.ok ? 'ok' : 'bad');
};
$('prev').onclick = async () => { say('Rendering previews from the firmware code… (a minute or two)'); const r = await post('/previews'); say(r.ok ? 'Previews updated.' : 'Preview render failed:\n\n' + r.log, r.ok ? 'ok' : 'bad'); load(); };
load();
</script></html>'''


class Handler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):  # keep the terminal quiet
        pass

    def send(self, body, ctype='application/json', code=200):
        data = body if isinstance(body, bytes) else body.encode()
        self.send_response(code)
        self.send_header('Content-Type', ctype)
        self.send_header('Cache-Control', 'no-store')
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        path = self.path.split('?')[0]
        if path == '/':
            return self.send(PAGE.replace('%s', json.dumps([n for n, _ in screens()]), 1), 'text/html; charset=utf-8')
        if path == '/state':
            return self.send(json.dumps(state()))
        if path.startswith('/previews/'):
            f = (PREVIEWS / path[len('/previews/'):]).resolve()
            if f.parent == PREVIEWS.resolve() and f.is_file() and f.suffix == '.gif':
                return self.send(f.read_bytes(), 'image/gif')
        self.send('{"error": "not found"}', code=404)

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers.get('Content-Length') or 0)) or b'{}')
        if not busy.acquire(blocking=False):
            return self.send(json.dumps({'ok': False, 'log': 'Already working on something; try again in a moment.'}))
        try:
            self.route(body)
        except Exception as e:  # report it on the page instead of dropping the request
            self.send(json.dumps({'ok': False, 'log': f'{type(e).__name__}: {e}'}))
        finally:
            busy.release()

    def route(self, body):
        if True:
            if self.path == '/build':
                on = {k: bool(v) for k, v in body.get('on', {}).items()}
                if not any(on.values()):
                    return self.send(json.dumps({'ok': False, 'log': 'Keep at least one screen on.'}))
                write_rotation(on, body.get('order') or order())
                return self.send(json.dumps(build(body.get('label', ''))))
            if self.path == '/previews':
                return self.send(json.dumps(previews()))
            self.send('{"error": "not found"}', code=404)


if __name__ == '__main__':
    if '--no-browser' not in sys.argv:
        threading.Timer(0.6, webbrowser.open, [f'http://localhost:{PORT}/']).start()
    print(f'Unicorne screens: http://localhost:{PORT}/  (Ctrl-C to stop)')
    ThreadingHTTPServer(('127.0.0.1', PORT), Handler).serve_forever()
