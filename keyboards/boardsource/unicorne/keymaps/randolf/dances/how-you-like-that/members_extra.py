"""From FIRST on there are backup dancers too, and leads.py knows who the four are. (dance.py members how-you-like-that)"""
import sys
from multiprocessing import get_context
from pathlib import Path
import numpy as np
def extra(P, out):
    sys.path.insert(0, str(Path(__file__).resolve().parent)); import leads; leads.load()
    with get_context('fork').Pool(8) as p: tops = p.map(leads.dark_tops, range(leads.FIRST, leads.N), chunksize=20)
    out[leads.FIRST:] = np.nanmean(leads.track(tops)[0][:, :, [6, 7, 13, 14], 0], axis=2) / 2; return out
