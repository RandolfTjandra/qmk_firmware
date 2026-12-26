"""Writes posed frames as motion.h, and keeps the camera from zooming past what fits across the screen."""
import math
USE='PEL SP1 SP2 SP3 NECK SKULL HEAD SHL SHR ELL ELR WRL WRR HAL HAR HIL HIR KNL KNR ANL ANR TOL TOR THL THR FACE'.split(); SC=.86
def write(path,frames,xs,zoom,FPS):
    N=len(frames); fit=[]
    for J in frames:
        X=[J[k][0] for k in USE if k!='FACE' and k[:2] not in ('HA','TH')]; fit.append(256*15.5/((max(X)-min(X))/2*SC+1.6))
    want=[max(238,min(zoom(n/FPS),fit[n])) for n in range(N)]
    want=[min(want[(n+k)%N] for k in range(-3,4)) for n in range(N)]; w=[5-abs(k) for k in range(-4,5)]
    Z=[round(sum(want[(n+k)%N]*w[k+4] for k in range(-4,5))/sum(w)) for n in range(N)]
    with open(path,'w') as o:
        print('// Generated. Joints in 1/16 px: x (right, along the floor), y (up), z (towards us).',file=o)
        print('enum { '+', '.join(USE)+', JOINTS };',file=o); print(f'#define FRAMES {N}\n#define TRAVEL {round(xs[N]*SC*16)}',file=o)
        print('static const uint16_t zoom_at[FRAMES] = {'+','.join(map(str,Z))+'}; // the camera: 256 = all of her',file=o)
        print('static const int16_t motion[FRAMES][JOINTS][3] = {',file=o)
        for n,J in enumerate(frames): print('{'+','.join('{%d,%d,%d}'%tuple(round(c*256) if k=='FACE' else round((c+(xs[n] if a==0 else 0))*SC*16) for a,c in enumerate(J[k])) for k in USE)+'},',file=o)
        print('};',file=o)
