"""Packs the camera paths and pictures for camera.html (data.js) and compare.html (screens.js)."""
import base64
from pathlib import Path
h = Path(__file__).resolve().parent
b = lambda f: '"' + base64.b64encode((h / f).read_bytes()).decode() + '"'
(h / 'data.js').write_text('const CAMS={' + ','.join(f"{n}:{{cam:{(h / f'camera{t}.json').read_text()},oled:{b(f'frames{t}.bin')}}}" for n, t in (('first', ''), ('balanced', '_balanced'))) + '};\n')
(h / 'screens.js').write_text('const SCREENS=[' + ','.join(b(f'screen{t}.bin') for t in ('_chatgpt', '', '_balanced')) + '];\n')
