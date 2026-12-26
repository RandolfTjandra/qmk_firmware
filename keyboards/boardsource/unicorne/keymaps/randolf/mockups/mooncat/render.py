import os, sys
from pathlib import Path
os.chdir(Path(__file__).resolve().parent)
sys.path.insert(0, str(Path.cwd().parent))
from night_preview import art, preview, Image, ImageDraw
exec(Path("art.py").read_text())
preview('Moon watch','Clouds slide by. A meteor streaks overhead. The cat flicks its tail.')
