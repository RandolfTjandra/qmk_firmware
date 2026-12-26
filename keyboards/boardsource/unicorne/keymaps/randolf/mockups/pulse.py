"""Regenerate with ../tools/.venv/bin/python -IB pulse.py (Homebrew LLVM and LLD 21)."""
import json, os, sys, subprocess
from pathlib import Path
os.chdir(Path(__file__).resolve().parent)
modules=[]
for folder in ('pawbeat','liftoff','loom'):
    subprocess.run([sys.executable,'-IB',folder+'/render.py'],check=True)
    modules.append((Path(folder)/'wasm.b64').read_text())
Path('pulse.html').write_text(Path('pulse.template').read_text().replace('/*modules*/',json.dumps(modules)))
