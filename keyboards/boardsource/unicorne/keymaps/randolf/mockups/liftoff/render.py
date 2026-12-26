import os, sys
from pathlib import Path
os.chdir(Path(__file__).resolve().parent)
sys.path.insert(0, str(Path.cwd().parent))
from night_preview import art, preview, Image, ImageDraw
exec(Path("art.py").read_text())
preview("Liftoff","Each key fires the engine. Keep typing to climb, then coast back down.")
import subprocess,tempfile,base64
with tempfile.TemporaryDirectory() as tmp:
    target=tmp+'/preview.wasm'
    subprocess.run(['/opt/homebrew/opt/llvm@21/bin/clang','--target=wasm32','-fuse-ld=/opt/homebrew/opt/lld@21/bin/wasm-ld','-nostdlib','-fno-builtin','-I.','-O2','-Wl,--no-entry','-Wl,--export=step','main.c','-o',target],check=True)
    Path('wasm.b64').write_bytes(base64.b64encode(Path(target).read_bytes()))
p=Path(Path.cwd().name+'.html')
p.write_text(p.read_text().replace('../night.html','../pulse.html'))
