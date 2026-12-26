"""Build the desktop driver, run one loop, write camgirl.gif (and a contact sheet, sheet.png)."""
import struct, subprocess, sys
from pathlib import Path
from PIL import Image
HERE = Path(__file__).resolve().parent
S, ON, OFF, BEZEL = 5, (215, 235, 255), (14, 16, 22), (40, 42, 48)
subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wno-unused-function', '-fsanitize=address,undefined', str(HERE / 'main.c'), '-o', str(HERE / '.cg')], check=True)
raw = subprocess.run([str(HERE / '.cg')], capture_output=True, check=True).stdout
frames = []
for k in range(0, len(raw), 512):
    rows = struct.unpack('<128I', raw[k:k + 512])
    im = Image.new('RGB', (32 * S + 16, 128 * S + 16), BEZEL)
    px = im.load()
    for r in range(128):
        for c in range(32):
            col = ON if rows[r] >> c & 1 else OFF
            for a in range(S - 1):
                for b in range(S - 1):
                    px[8 + c * S + a, 8 + r * S + b] = col
    frames.append(im)
frames[0].save(HERE / 'camgirl.gif', save_all=True, append_images=frames[1:], duration=50, loop=0)
picks = [int(x) for x in sys.argv[1:]] or list(range(0, len(frames), 12))
sheet = Image.new('RGB', (len(picks[:28]) * (32 * S + 16), 128 * S + 16))
for i, p in enumerate(picks[:28]):
    sheet.paste(frames[p], (i * (32 * S + 16), 0))
if len(picks) > 9: sheet = sheet.resize((sheet.width // 2, sheet.height // 2))
sheet.save(HERE / 'sheet.png')
print(len(frames), 'frames')
