"""Make local crops where Vision missed an outside dancer during an arm crossing."""

from pathlib import Path
from PIL import Image
import sys

work = Path(sys.argv[1])
repairs = [(1074, 1076, 480, 610), (1862, 1867, 500, 635), (2599, 2604, 145, 273)]
if __name__ == "__main__":
    dest = work / "sides"
    dest.mkdir(exist_ok=True)
    for a, b, l, r in repairs:
        for i in range(a, b):
            im = Image.open(work / "stage" / f"{i:04}.jpg")
            im.crop((100 + l, 150, 100 + r, 470)).save(dest / f"{i:04}.png")
