"""Check on this computer that the dance stays in time with its song (song_dance.h), using the real code of both halves.
A dance with a side for each half is checked on both screens, with each half's own build.

    python3 tools/preview/dance_sync.py
"""
import re, shutil, subprocess, sys, tempfile
from pathlib import Path

KM = Path(__file__).resolve().parents[2]
STUB = KM / 'tools/preview/stub'
VARS = '''#include "qmk_stub.h"
uint32_t stub_now, stub_last_key, layer_state; bool stub_master; uint8_t stub_oled[512]; rpc_fn stub_handler, stub_other;
'''
on = re.findall(r'\[(IDLE_\w+)\] = true', (KM / 'idle_rotation.h').read_text())
own = dict(re.findall(r'SCREEN\((IDLE_\w+), idle_scene_(\w+)\)', (KM / 'idle_screens.c').read_text()))
two = any((KM / 'screens' / own[n] / 'left/scene.c').exists() for n in on if n in own)
with tempfile.TemporaryDirectory() as t:
    t = Path(t)
    (t / 'vars.c').write_text(VARS)
    cc = ['cc', '-std=gnu11', '-O2', '-w', '-DNP_DESKTOP', '-DIDLE_SCREEN_MS=0', '-DQMK_KEYBOARD_H="qmk_stub.h"', '-I', str(STUB / 'qmk'), '-I', str(STUB), '-I', str(KM), '-I', str(KM.parents[2]), '-I', str(KM.parents[3])]
    code = [*(KM / f'{f}.c' for f in ('oled_user', 'glitch', 'idle_screens', 'kai_boot', 'layer_anim', 'mod_icons', 'now_playing', 'wpm_graph')), *sorted(KM.glob('screens/*.c'))]
    def lib(n, *flags): subprocess.run([*cc, *flags, '-DIDLE_ALL_SCREENS', '-dynamiclib', *map(str, code), str(t / 'vars.c'), '-o', str(t / f'{n}.dylib')], check=True)
    lib('left', *(['-DDANCE_SIDE_LEFT'] if two else []))
    if two:
        lib('right', '-DDANCE_SIDE_RIGHT')
    for n, of in [('ref', 'right'), ('refleft', 'left')] if two else [('right', 'left'), ('ref', 'left')]:  # separate copies, so each has its own memory
        shutil.copy(t / f'{of}.dylib', t / f'{n}.dylib')
        subprocess.run(['install_name_tool', '-id', n, str(t / f'{n}.dylib')], check=True, capture_output=True)
        subprocess.run(['codesign', '-f', '-s', '-', str(t / f'{n}.dylib')], check=True, capture_output=True)
    subprocess.run([*cc, str(KM / 'tools/preview/dance_sync.c'), '-o', str(t / 'test')], check=True)
    sys.exit(subprocess.run([str(t / 'test'), *(str(t / f'{n}.dylib') for n in ('left', 'right', 'ref', *(['refleft'] if two else [])))]).returncode)
