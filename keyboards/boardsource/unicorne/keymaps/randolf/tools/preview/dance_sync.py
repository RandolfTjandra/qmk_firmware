"""Check on this computer that the dance stays in time with its song (song_dance.h), using the real code of both halves.

    python3 tools/preview/dance_sync.py
"""
import shutil, subprocess, sys, tempfile
from pathlib import Path

KM = Path(__file__).resolve().parents[2]
STUB = KM / 'tools/preview/stub'
VARS = '''#include "qmk_stub.h"
uint32_t stub_now, stub_last_key, layer_state; bool stub_master; uint8_t stub_oled[512]; rpc_fn stub_handler, stub_other;
'''
with tempfile.TemporaryDirectory() as t:
    t = Path(t)
    (t / 'vars.c').write_text(VARS)
    cc = ['cc', '-std=gnu11', '-O2', '-w', '-DNP_DESKTOP', '-DQMK_KEYBOARD_H="qmk_stub.h"', '-I', str(STUB / 'qmk'), '-I', str(STUB), '-I', str(KM), '-I', str(KM.parents[2]), '-I', str(KM.parents[3])]
    code = [*(KM / f'{f}.c' for f in ('oled_user', 'glitch', 'idle_screens', 'kai_boot', 'layer_anim', 'mod_icons', 'now_playing', 'wpm_graph')), *sorted(KM.glob('screens/*.c'))]
    subprocess.run([*cc, '-DIDLE_ALL_SCREENS', '-dynamiclib', *map(str, code), str(t / 'vars.c'), '-o', str(t / 'left.dylib')], check=True)
    for n in ('right', 'ref'):  # separate copies, so each has its own memory
        shutil.copy(t / 'left.dylib', t / f'{n}.dylib')
        subprocess.run(['install_name_tool', '-id', n, str(t / f'{n}.dylib')], check=True, capture_output=True)
        subprocess.run(['codesign', '-f', '-s', '-', str(t / f'{n}.dylib')], check=True, capture_output=True)
    subprocess.run([*cc, str(KM / 'tools/preview/dance_sync.c'), '-o', str(t / 'test')], check=True)
    sys.exit(subprocess.run([str(t / 'test'), *(str(t / f'{n}.dylib') for n in ('left', 'right', 'ref'))]).returncode)
