"""Builds player.html: every frame of the mockup with pause, step and scrub.  player.py [total_ms stop_ms rest_ms]"""
import base64, subprocess, sys, tempfile
from pathlib import Path
here=Path(__file__).resolve().parent; common=here.parent/'common'
with tempfile.TemporaryDirectory() as t:
    subprocess.run(['cc','-std=c11','-O2','-w','-I',str(common),f'-DSCENE="{here/"scene.c"}"',str(common/'main.c'),'-o',t+'/run'],check=True)
    raw=subprocess.run([t+'/run',*(sys.argv[1:4] or ['16000','14000','1500'])],capture_output=True,check=True).stdout
html=(here/'player.template').read_text().replace('/*FRAMES*/',base64.b64encode(raw).decode())
(here/'player.html').write_text(html); print(len(raw)//512,'frames',len(html)//1024,'KB')
