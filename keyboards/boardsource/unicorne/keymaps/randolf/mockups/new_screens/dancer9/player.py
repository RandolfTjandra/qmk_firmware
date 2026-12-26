"""Builds player.html: frame-by-frame page with the combined dancer and her own dance."""
import base64, subprocess, tempfile
from pathlib import Path
here=Path(__file__).resolve().parent; common=here.parent/'common'; html=(here/'player.template').read_text()
for k,(m,a) in enumerate((('motion.h',('11300','9800','1500')),('dance.h',('15000','13500','1500')))):
    with tempfile.TemporaryDirectory() as t:
        subprocess.run(['cc','-std=c11','-O2','-w','-I',str(common),f'-DSCENE="{here/"scene.c"}"',f'-DMOTION="{here/m}"',str(common/'main.c'),'-o',t+'/run'],check=True)
        html=html.replace(f'/*FRAMES{k}*/',base64.b64encode(subprocess.run([t+'/run',*a],capture_output=True,check=True).stdout).decode())
(here/'player.html').write_text(html); print(len(html)//1024,'KB')
