"""Test + preview the now-playing display (now_playing.c) on this computer.

Builds the messages the helper would send for a title strip (PNG from
`qmk-now-playing render ... --out x.png`, at 23 px for the card and 16 px for the ticker),
runs tools/preview/np_test.c against the real now_playing.c, and writes previews/now_playing.gif.
    tools/.venv/bin/python tools/preview/np_preview.py card.png ticker.png
"""
import re, struct, subprocess, sys
from pathlib import Path
from PIL import Image

KM = Path(__file__).resolve().parents[2]
ROOT = KM.parents[4]
OUT = KM / 'previews'
S, ON, OFF, BEZEL = 5, (215, 235, 255), (14, 16, 22), (40, 42, 48)


def strip(png):  # pixels back out of the helper's preview PNG (6 px per dot, 4 px border)
    im = Image.open(png).convert('L')
    w, h = (im.width - 8) // 6, (im.height - 8) // 6
    return w, h, [[im.getpixel((4 + x * 6 + 2, 4 + y * 6 + 2)) > 128 for x in range(w)] for y in range(h)]


def packets(kind, png):  # begin + data, exactly as the protocol in now_playing.h
    w, h, px = strip(png)
    cb = (h + 7) // 8
    data = bytearray(w * cb)
    for x in range(w):
        for y in range(h):
            if px[y][x]:
                data[x * cb + y // 8] |= 1 << (y % 8)
    out = [bytes([2, kind]) + struct.pack('<H', w) + bytes([h])]
    for off in range(0, len(data), 27):
        chunk = data[off:off + 27]
        out.append(bytes([3, kind]) + struct.pack('<H', off) + bytes([len(chunk)]) + chunk)
    return out


def layer_art():
    s = (ROOT / 'keyboards/boardsource/lib/oled.h').read_text()
    v = [int(x, 0) for x in re.findall(r'0x[0-9A-Fa-f]+|\d+', re.search(r'layer0_img\[\] = \{(.*?)\};', s, re.S).group(1))]
    return bytes(v)


def to_image(buf):  # left screen: upright (r, c) = panel (127 - r, c)
    im = Image.new('RGB', (32 * S + 16, 128 * S + 16), BEZEL)
    px = im.load()
    for r in range(128):
        for c in range(32):
            x, y = 127 - r, c
            col = ON if buf[(y >> 3) * 128 + x] >> (y & 7) & 1 else OFF
            for a in range(S - 1):
                for b in range(S - 1):
                    px[8 + c * S + a, 8 + r * S + b] = col
    return im


def main(card_png, ticker_png):
    OUT.mkdir(exist_ok=True)
    pk = packets(0, card_png) + packets(1, ticker_png) + [bytes([4])]
    print(len(pk), 'messages')
    (OUT / '.np_track.bin').write_bytes(b''.join(p.ljust(32, b'\0') for p in pk))
    (OUT / '.np_layer.bin').write_bytes(layer_art())
    exe = OUT / '.np_test'
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-DNP_DESKTOP', '-I', str(KM), str(KM / 'tools/preview/np_test.c'),
                    str(KM / 'now_playing.c'), str(KM / 'wpm_graph.c'), '-o', str(exe)], check=True)
    r = subprocess.run([str(exe), str(OUT / '.np_track.bin'), str(OUT / '.np_layer.bin'), str(OUT / '.np_frames.bin')])
    raw = (OUT / '.np_frames.bin').read_bytes()
    frames = [to_image(raw[k + 1:k + 513]) for k in range(0, len(raw), 513)]
    frames[0].save(OUT / 'now_playing.gif', save_all=True, append_images=frames[1:], duration=50, loop=0)
    print('wrote', OUT / 'now_playing.gif', len(frames), 'frames')
    sys.exit(r.returncode)


if __name__ == '__main__':
    main(*sys.argv[1:3])
