"""Finds impossible anatomy in the recordings (where the capture lost the dancer) and the longest clean stretches.
check.py <motions.zip> <name part>...   Also imported by bake.py, which refuses a stretch that fails."""
import sys, math
from mocap import *
sub=lambda a,b:[x-y for x,y in zip(a,b)]; dot=lambda a,b:sum(x*y for x,y in zip(a,b)); ln=lambda a:math.sqrt(dot(a,a)) or 1e-9
ang=lambda a,b:math.degrees(math.acos(max(-1,min(1,dot(a,b)/ln(a)/ln(b)))))
cross=lambda a,b:[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
def problems(p,J,prev):
    """what's impossible about this pose (prev = the joints 1/20 s earlier)"""
    r=[]; hip=sub(J[1],J[2]); sho=sub(J[16],J[17]); up=sub(J[12],J[6]); chest=cross(sho,up); front=cross(hip,sub(J[3],J[0]))
    if ang(hip,sho)>65: r.append('twist %d'%ang(hip,sho))
    if ang(chest,J[25])>100: r.append('head %d'%ang(chest,J[25]))
    if ang(sub(J[3],J[0]),up)>75: r.append('spine %d'%ang(sub(J[3],J[0]),up))
    for n,h,k,a in (('L',1,4,7),('R',2,5,8)):
        x,y,z=p[k*3:k*3+3]
        if x<-.3: r.append('knee%s back'%n)
        if math.hypot(y,z)>.9: r.append('knee%s sideways'%n)
    for n,e in (('L',18),('R',19)):
        if ln(p[e*3:e*3+3])>2.9: r.append('elbow%s'%n)
    if prev:
        if ang(sho,sub(prev[16],prev[17]))>48: r.append('shoulders jump')
        if ang(hip,sub(prev[1],prev[2]))>48: r.append('hips jump')
        if max(ln(sub(sub(J[k],J[0]),sub(prev[k],prev[0]))) for k in (16,17,4,5,12))>13: r.append('jerk')
    return r
def scan(args):
    zp,name=args; P,T=load(zp,name); prev=None; bad=[]; J=[]
    for f in range(0,len(P),3):
        j=pose(P[f],T[f]); bad.append(problems(P[f],j,prev)); prev=j; J.append(j)
    runs=[]; s=None
    for i,b in enumerate(bad+[['end']]):
        if not b and s is None: s=i
        if b and s is not None: runs.append((s,i-1)); s=None
    K=[4,5,7,8,9,24,18,19,20,21,1,16]; V=[[j[k][a]-(j[0][a] if a!=1 else 0) for k in K for a in range(3)] for j in J]; best=None
    for a0,b0 in runs:
        if b0-a0<200: continue
        for a in range(a0+15,b0-180,2):
            for b in range(a+180,min(b0-3,a+480),2):
                e=sum((x-y)**2 for x,y in zip(V[a],V[b]))
                if best and e>best[3]: continue
                e+=2*sum(((V[a+1][i]-V[a-1][i])-(V[b+1][i]-V[b-1][i]))**2 for i in range(len(V[a])))
                if not best or e<best[3]: best=[name,a/20,b/20,e]
    lo=max(runs,key=lambda r:r[1]-r[0]) if runs else (0,0)
    return name,sum(map(bool,bad))/len(bad),lo[0]/20,lo[1]/20,best and [best[1],best[2],round(best[3]**.5)],bad
if __name__=='__main__':
    from multiprocessing import Pool
    zp=sys.argv[1]; N=[n.split('/')[-1] for n in zipfile.ZipFile(zp).namelist() if n.startswith('motions/') and n.endswith('.pkl')]
    N=sorted(n for n in N if any(q in n for q in sys.argv[2:]))
    with Pool(5) as p: R=p.map(scan,[(zp,n) for n in N],1)
    for r in sorted(R,key=lambda r:r[1]): print('%-36s bad %4.1f%%  longest clean %5.1f-%5.1f  loop %s'%(r[0],100*r[1],r[2],r[3],r[4]))
    if len(R)==1: print([(i/20,b) for i,b in enumerate(R[0][5]) if b])
