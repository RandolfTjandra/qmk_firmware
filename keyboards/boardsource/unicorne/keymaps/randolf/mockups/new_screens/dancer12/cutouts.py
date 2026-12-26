"""The cut-out dancers on the whole stage: matte(i) = (body, skin) at 760 x 400."""
import sys; from pathlib import Path
import numpy as np, cv2 as cv
sys.dont_write_bytecode=True; B=Path(__file__).resolve().parent.parent; sys.path[:0]=[str(B/'dancer10'),str(B/'dancer11')]
from outline import skin_mask; from limbs import restore
cv.setNumThreads(1); W=Path(sys.argv[1]); N=3760
C=np.memmap(W/'masks.cache',mode='r',shape=(N,400,760),dtype='uint8')
R=W/'room.npy'
if not R.exists(): np.save(R,np.median(np.stack([cv.imread(str(W/'stage'/f'{i:04}.jpg'))[100:500,100:860] for i in range(0,N,40)]),axis=0).astype('int16'))
ROOM=np.load(R)
def matte(i):
    color=cv.imread(str(W/'stage'/f'{i:04}.jpg'))[100:500,100:860]
    m=restore(i,color,C[i],(C[max(i-1,0)],C[min(i+1,N-1)]))
    # the repair step may only add what isn't part of the empty room (the door, its frame, the skirting)
    room=np.abs(color.astype('int16')-ROOM).max(axis=2)<22
    add=(m>100)&(C[i]<90)&~room; add=cv.morphologyEx(add.astype('uint8'),cv.MORPH_OPEN,np.ones((2,2),'uint8'))>0
    m=np.where(add,m,np.minimum(m,C[i])).astype('uint8')
    n,l,st,_=cv.connectedComponentsWithStats((m>100).astype('uint8')); ok=st[:,4]>250; ok[0]=False; m=m*ok[l]
    return m, skin_mask(color)
