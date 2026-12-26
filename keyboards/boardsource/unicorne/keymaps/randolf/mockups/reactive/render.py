"""Render the typing-reactive screen ideas in reactive.c to GIFs + a compare page.
    ../../tools/.venv/bin/python render.py        (from this folder)
"""
import struct, subprocess
from pathlib import Path
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
KM = HERE.parents[1]
BIN = HERE / '.rx'
S, ON, OFF, BEZEL = 5, (220, 235, 255), (20, 24, 30), (10, 11, 14)
SCREENS = [  # (name, what it does, warm-up ms)
    ('Ripple pond', 'Every key drops a stone; faster typing makes bigger, triple rings.', 0),
    ('Fireworks', 'Every key launches a rocket that bursts into falling, twinkling sparks.', 0),
    ('Sand timer', 'Every key pours sand from the spout (more when fast). Full to the spout: the floor opens and it drains.', 214000),
    ('Warp', 'Stars stream past at your typing speed; each key gives a little kick, fast typing streaks them.', 0),
    ('Punch tape', 'Every key punches one row of paper tape (spelling RANDOLF in ASCII); the chads fall into a bin.', 0),
    ('Seismograph', 'The paper scrolls past a pen; every key is a tremor, fast typing is an earthquake.', 0),
    ('Soda', 'Every key sends bubbles up from the bottom of the glass; slow typing makes fat ones, fast typing fizzes.', 0),
    ('Thunderstorm', 'Typing rains and charges the cloud (it flickers more); when it is full, lightning strikes the name.', 0),
    ('Scratch card', 'A coin scratches the foil off a little with every key, revealing the logo; finished, it flashes and the foil comes back.', 26000),
    ('Garden', 'Every key grows the plant a pixel; it branches, grows leaves and flowers, then drops its petals and starts again.', 9000),
    ('Snow shake', 'Snow settles on the logo; every key shakes it loose, so typing makes a blizzard and stopping lets it pile back up.', 0),
]


def frame_img(rows, typing):
    im = Image.new('RGB', (32 * S + 16, 128 * S + 30), BEZEL)
    px = im.load()
    for r, v in enumerate(rows):
        for c in range(32):
            col = ON if v >> c & 1 else OFF
            for a in range(S - 1):
                for b in range(S - 1):
                    px[8 + c * S + a, 8 + r * S + b] = col
    d = ImageDraw.Draw(im)
    d.text((8, 128 * S + 12), typing, fill=(140, 150, 165))
    return im


def label(i, t):
    ms = i * 50
    if t >= 340:
        return 'stopped: holds still'
    p = 0 if ms < 1000 else 30 if ms < 6000 else 0 if ms < 7500 else 55 if ms < 13000 else 12 if ms < 15000 else 0
    return {0: 'not typing', 30: 'typing ~70 wpm', 55: 'typing fast', 12: 'slowing down'}[p]


def main():
    subprocess.run(['cc', '-std=c11', '-O2', '-w', '-I', str(KM), str(HERE / 'reactive.c'), '-o', str(BIN)], check=True)
    cards = []
    for n, (name, desc, warm) in enumerate(SCREENS):
        raw = subprocess.run([str(BIN), str(n), str(warm)], capture_output=True, check=True).stdout
        frames = [struct.unpack('<128I', raw[k:k + 512]) for k in range(0, len(raw), 512)]
        ims = [frame_img(f, label(i, i)) for i, f in enumerate(frames)]
        fn = f'{n + 1}_{name.lower().replace(" ", "_")}.gif'
        ims[0].save(HERE / fn, save_all=True, append_images=ims[1:], duration=50, loop=0)
        cards.append(f'<figure><img src="{fn}"><figcaption><b>{n + 1}. {name}</b><br>{desc}</figcaption></figure>')
        print('rendered', name)
    (HERE / 'reactive.html').write_text(
        '<!doctype html><meta charset="utf-8"><title>Typing-reactive ideas</title><style>'
        'body{background:#111316;color:#e4e6ea;font:14px/1.4 -apple-system,sans-serif;margin:24px}'
        'main{display:flex;flex-wrap:wrap;gap:24px}figure{margin:0;width:176px}img{width:176px;border-radius:8px}'
        'figcaption{margin-top:8px;color:#9aa0aa}b{color:#e4e6ea}</style>'
        '<h2>Typing-reactive screen ideas</h2><p>Simulated typing: steady, a pause, fast, slowing down, stop. '
        'Last part is the still frame once you stop typing.</p><main>' + ''.join(cards) + '</main>')


if __name__ == '__main__':
    main()
