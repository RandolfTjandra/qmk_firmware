"""Burn-in audit: which OLED pixels stay lit for most of the time, per screen, while typing.
    tools/.venv/bin/python tools/preview/burnin_audit.py        (from the keymap folder)

Compiles burnin_audit.c with the real screen code and runs every screen (both halves) through
16 minutes of simulated non-stop typing. Prints, per screen, how many pixels are lit more than
90% / 50% of the time, and where the >90% ones are (seated-view rows, top = 0). Those are the
parts that don't move and could burn in. Also prints the right screen's total across the
rotation (every enabled screen gets equal time).
"""
import re, struct, subprocess
from pathlib import Path

KM = Path(__file__).resolve().parents[2]
BIN = KM / 'previews' / '.burnin_audit'


def names():
    return re.findall(r'^\s+IDLE_([A-Z]+),', (KM / 'idle_screens.h').read_text(), re.M)


def enabled():
    txt = (KM / 'idle_rotation.h').read_text()
    return {k[5:] for k, v in re.findall(r'\[(IDLE_\w+)\]\s*=\s*(true|false)', txt) if v == 'true'}


def run():
    BIN.parent.mkdir(exist_ok=True)
    subprocess.run(['cc', '-std=c11', '-O2', '-w', '-DIDLE_ALL_SCREENS', '-I', str(KM / 'tools/preview/stub'), '-I', str(KM), '-I', str(KM.parents[2]),
                    str(KM / 'tools/preview/burnin_audit.c'), str(KM / 'idle_screens.c'), *map(str, sorted(KM.glob('screens/*.c'))), str(KM / 'wpm_graph.c'),
                    '-o', str(BIN)], check=True)
    raw = subprocess.run([str(BIN)], capture_output=True, check=True).stdout
    out, rec, scr = [], 32 + 8192, names()
    for k in range(0, len(raw), rec):
        tag = raw[k:k + 32].split(b'\0')[0].decode()
        duty = struct.unpack('<4096H', raw[k + 32:k + rec])
        side, name = ('right', scr[int(tag[1:])]) if tag[0] == 'R' else ('left', f'layer {tag[1:]}')
        out.append((side, name, duty))
    return out


def seated_row(side, p):  # panel pixel -> seated row (right: x = r; left: x = 127 - r)
    x = p % 128
    return x if side == 'right' else 127 - x


def bands(side, duty, thresh=900):
    rows = sorted({seated_row(side, p) for p, v in enumerate(duty) if v >= thresh})
    out, start = [], None
    for i, r in enumerate(rows):
        if start is None: start = r
        if i + 1 == len(rows) or rows[i + 1] > r + 2:
            out.append(f'{start}-{r}' if r > start else f'{r}')
            start = None
    return ', '.join(out)


def main():
    rows, on = run(), enabled()
    print(f'{"screen":<22}{">90%":>6}{">50%":>6}   rows with pixels lit >90% (seated, top = 0)')
    for side, name, d in rows:
        tag = '' if side == 'left' or name in on else ' (off)'
        print(f'{side + " " + name.title() + tag:<22}{sum(v >= 900 for v in d):>6}{sum(v >= 500 for v in d):>6}   {bands(side, d)}')
    right = [d for side, name, d in rows if side == 'right' and name in on]
    total = [sum(d[p] for d in right) / len(right) for p in range(4096)]
    print(f'\nright screen across the rotation ({len(right)} screens, equal time): most-lit pixel {max(total) / 10:.0f}%, '
          f'{sum(v >= 500 for v in total)} pixels lit >50%, {sum(v >= 250 for v in total)} >25%')


if __name__ == '__main__':
    main()
