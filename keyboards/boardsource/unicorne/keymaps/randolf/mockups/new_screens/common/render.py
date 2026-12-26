"""Build and preview one idea:  ../../../tools/.venv/bin/python -I render.py <idea_dir> [total_ms stop_ms rest_ms]
Compiles common/main.c with <idea_dir>/scene.c, writes <idea_dir>/<name>.gif and <idea_dir>/sheet.png
(contact sheet, every 12th frame), and checks the frames hold still once rest is true."""
import struct, subprocess, sys
from pathlib import Path
from PIL import Image
HERE = Path(__file__).resolve().parent
S, ON, OFF, BEZEL = 5, (215, 235, 255), (14, 16, 22), (40, 42, 48)
idea = Path(sys.argv[1]).resolve(); name = idea.name
args = sys.argv[2:5] or ['16000', '11000', '3000']
exe = idea / '.bin'
subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wno-unused-function', '-fsanitize=address,undefined', '-I', str(HERE),
                f'-DSCENE="{idea / "scene.c"}"', str(HERE / 'main.c'), '-o', str(exe)], check=True)
p = subprocess.run([str(exe), *args], capture_output=True, check=True)
raw, rest = p.stdout, p.stderr
def img(rows):
    im = Image.new('RGB', (32 * S + 16, 128 * S + 16), BEZEL); q = im.load()
    for r in range(128):
        for c in range(32):
            col = ON if rows[r] >> c & 1 else OFF
            for a in range(S - 1):
                for b in range(S - 1): q[8 + c * S + a, 8 + r * S + b] = col
    return im
frames = [struct.unpack('<128I', raw[k:k + 512]) for k in range(0, len(raw), 512)]
moving_at_rest = sum(1 for i in range(1, len(frames)) if rest[i] and rest[i - 1] and frames[i] != frames[i - 1])
ims = [img(f) for f in frames]
ims[0].save(idea / f'{name}.gif', save_all=True, append_images=ims[1:], duration=50, loop=0, optimize=True)
picks = list(range(0, len(ims), 12))[:28]
sheet = Image.new('RGB', (len(picks) * (32 * S + 16), 128 * S + 16))
for i, k in enumerate(picks): sheet.paste(ims[k], (i * (32 * S + 16), 0))
sheet.resize((sheet.width // 2, sheet.height // 2)).save(idea / 'sheet.png')
lit = sum(bin(v).count('1') for f in frames for v in f) / max(1, len(frames))
print(f'{name}: {len(frames)} frames, avg lit {lit:.0f}/4096, frames changing while at rest: {moving_at_rest}')
