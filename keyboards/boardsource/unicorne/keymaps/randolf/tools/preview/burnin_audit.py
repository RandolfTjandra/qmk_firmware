"""Burn-in audit: which OLED pixels stay lit for most of the time, per screen, while typing.
    tools/.venv/bin/python tools/preview/burnin_audit.py        (from the keymap folder)

Compiles burnin_audit.c with the real screen code and burnin.c (orbit sped up so two full
orbits fit in the simulation), then prints a table: for each screen, the most-lit pixel and how
many pixels are lit more than 90% / 50% of the time, without and with the orbit.
Pass --png to also write previews/burnin.png (heat maps, worst screens first).
"""
import re, struct, subprocess, sys
from pathlib import Path

KM = Path(__file__).resolve().parents[2]
BIN = KM / 'previews' / '.burnin_audit'


def names():
    return re.findall(r'^\s+IDLE_([A-Z]+),', (KM / 'idle_screens.h').read_text(), re.M)


def run():
    BIN.parent.mkdir(exist_ok=True)
    subprocess.run(['cc', '-std=c11', '-O2', '-w', '-DBURNIN_STEP_MS=10000',
                    '-I', str(KM / 'tools/preview/stub'), '-I', str(KM), '-I', str(KM.parents[2]),
                    str(KM / 'tools/preview/burnin_audit.c'), str(KM / 'idle_screens.c'), str(KM / 'burnin.c'), str(KM / 'wpm_graph.c'),
                    '-o', str(BIN)], check=True)
    raw = subprocess.run([str(BIN)], capture_output=True, check=True).stdout
    out, rec, scr = [], 32 + 2 * 8192, names()
    for k in range(0, len(raw), rec):
        tag = raw[k:k + 32].split(b'\0')[0].decode()
        a = struct.unpack('<4096H', raw[k + 32:k + 32 + 8192])
        b = struct.unpack('<4096H', raw[k + 32 + 8192:k + rec])
        label = f'right  {scr[int(tag[1:])].title()}' if tag[0] == 'R' else f'left   layer {tag[1:]}'
        out.append((label, a, b))
    return out


def stats(d):
    return max(d) / 10, sum(v >= 900 for v in d), sum(v >= 500 for v in d)


def main():
    rows = run()
    print(f'{"screen":<24}{"without orbit":>28}   {"with orbit":>26}')
    print(f'{"":<24}{"max %":>8}{">90%":>8}{">50%":>8}      {"max %":>8}{">90%":>8}{">50%":>8}')
    for label, a, b in rows:
        m, n90, n50 = stats(a)
        m2, o90, o50 = stats(b)
        print(f'{label:<24}{m:>8.0f}{n90:>8}{n50:>8}      {m2:>8.0f}{o90:>8}{o50:>8}')
    if '--png' in sys.argv:
        from PIL import Image
        rows.sort(key=lambda r: -stats(r[1])[2])
        S = 3
        im = Image.new('RGB', (len(rows) * (32 * S + 6), 2 * 128 * S + 10), (30, 30, 30))
        for i, (_, a, b) in enumerate(rows):
            for j, d in enumerate((a, b)):
                for p, v in enumerate(d):
                    x, y = p % 128, p // 128   # panel -> upright-ish view: 32 wide, 128 tall
                    g = int(255 * v / 1000)
                    for u in range(S):
                        for w in range(S):
                            im.putpixel((i * (32 * S + 6) + y * S + u, j * (128 * S + 10) + x * S + w), (g, g // 2 if v < 500 else g, 0 if v < 900 else g))
        im.save(KM / 'previews' / 'burnin.png')
        print('wrote previews/burnin.png')


if __name__ == '__main__':
    main()
