"""Preview the main layer's idle animations (layer_anim.c) from the real firmware code.
    tools/.venv/bin/python tools/preview/lanim_preview.py        (from the keymap folder)
Writes previews/lanim_<name>.gif for each animation, and previews/lanim_timeline.gif: idle
from 3 s to 64 s on main, with the real schedule (nothing until 5 s, then number / title
alternating every 5 s, nothing after 60 s so the screen can time out).
"""
import subprocess
from pathlib import Path
from PIL import Image, ImageDraw

KM = Path(__file__).resolve().parents[2]
OUT = KM / 'previews'
BIN = OUT / '.lanim_preview'
S, ON, OFF, BEZEL = 5, (220, 235, 255), (20, 24, 30), (10, 11, 14)
NAMES = ['tumble', 'odometer', 'jump', 'tiles', 'printer', 'rotate', 'liquid', 'shadow', 'tv', 'pendulum', 'shred', 'melt',
         'wave', 'retype', 'flap', 'flip', 'drop', 'shuffle', 'marquee', 'highlight']
MS = [3200, 2000, 2200, 2000, 3600, 1800, 3000, 2600, 2400, 3200, 2200, 3600, 1700, 2500, 2000, 1800, 2400, 2400, 1800, 1600]


def to_image(buf, caption=''):  # left screen: seated (r, c) = panel (x = 127 - r, y = c)
    im = Image.new('RGB', (32 * S + 16, 128 * S + (30 if caption else 16)), BEZEL)
    d = ImageDraw.Draw(im)
    for r in range(128):
        for c in range(32):
            on = buf[(c >> 3) * 128 + 127 - r] >> (c & 7) & 1
            x, y = 8 + c * S, 8 + r * S
            d.rectangle([x, y, x + S - 2, y + S - 2], fill=ON if on else OFF)
    if caption:
        d.text((8, 128 * S + 12), caption, fill=(140, 150, 165))
    return im


def frames(*args):
    raw = subprocess.run([str(BIN), *map(str, args)], capture_output=True, check=True).stdout
    return [raw[k:k + 512] for k in range(0, len(raw), 512)]


def main():
    OUT.mkdir(exist_ok=True)
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-I', str(KM / 'tools/preview/stub'), '-I', str(KM), '-I', str(KM.parents[2]),
                    str(KM / 'tools/preview/lanim_preview.c'), str(KM / 'layer_anim.c'), '-o', str(BIN)], check=True)
    for n, (name, ms) in enumerate(zip(NAMES, MS)):
        fs = frames('anim', n, ms // 50)
        ims = [to_image(fs[0])] * 12 + [to_image(f) for f in fs] + [to_image(fs[-1])] * 12
        ims[0].save(OUT / f'lanim_{name}.gif', save_all=True, append_images=ims[1:], duration=50, loop=0)
    fs = frames('timeline')
    ims = [to_image(f, f'idle {3 + i * 0.05:4.1f} s') for i, f in enumerate(fs)]
    ims[0].save(OUT / 'lanim_timeline.gif', save_all=True, append_images=ims[1:], duration=50, loop=0)
    print('wrote previews/lanim_*.gif')


if __name__ == '__main__':
    main()
