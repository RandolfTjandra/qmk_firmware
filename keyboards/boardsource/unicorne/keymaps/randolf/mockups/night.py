"""Run with ../tools/.venv/bin/python -IB night.py to regenerate the desktop previews."""
import subprocess, sys, os
from pathlib import Path
os.chdir(Path(__file__).resolve().parent)
data = []
for name in ['mooncat','kurage','yatai']:
    subprocess.run([sys.executable,'-IB',name+'/render.py'],check=True)
    data.append((Path(name)/'frames.b64').read_text())
import json
Path('night.html').write_text(Path('night.template').read_text().replace('/*frames*/',json.dumps(data)))
