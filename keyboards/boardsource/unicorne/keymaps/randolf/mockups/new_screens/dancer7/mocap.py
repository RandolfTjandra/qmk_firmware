"""Real dance motion for the dancer: reads AIST++ motions (SMPL joint rotations, CC BY 4.0, Google LLC)
and applies them to her own proportions. No numpy, and the pickles are read with a parser that can only
build plain arrays (pickle files can otherwise run code)."""
import pickle, zipfile, io, struct, math
class Arr:
    def __init__(s,*a): pass
    def __setstate__(s,st): _,s.shape,s.dt,s.fortran,s.raw=st
    def floats(s):
        n=len(s.raw)//s.dt.size; return struct.unpack('<%d%s'%(n,'f' if s.dt.size==4 else 'd'),s.raw)
class DT:
    def __init__(s,n,*a): s.size=int(n[1:])
    def __setstate__(s,st): pass
def recon(cls,shape,t): return Arr()
class Safe(pickle.Unpickler):
    def find_class(s,m,n):
        if n=='_reconstruct': return recon
        if n=='ndarray': return Arr
        if n=='dtype': return DT
        if n=='encode' and m=='_codecs': return lambda t,e: t.encode(e)
        raise pickle.UnpicklingError('refused '+m+'.'+n)
import functools
def load(zp,name):
    d=Safe(io.BytesIO(zipfile.ZipFile(zp).read('motions/'+name)),encoding='latin1').load()
    for a in d.values():
        if isinstance(a,Arr) and isinstance(a.raw,str): a.raw=a.raw.encode('latin1')
    P=d['smpl_poses'].floats(); T=d['smpl_trans'].floats(); sc=d['smpl_scaling'].floats()[0]
    n=len(T)//3
    return [P[i*72:i*72+72] for i in range(n)],[[v/sc for v in T[i*3:i*3+3]] for i in range(n)]
PARENT=[-1,0,0,0,1,2,3,4,5,6,7,8,9,9,9,12,13,14,16,17,18,19,20,21]
# bone offsets in px, T-pose: x = her left, y up, z forward
OFF=[(0,0,0),(3.6,-2,0),(-3.6,-2,0),(0,5.5,-.5),(0,-21.5,0),(0,-21.5,0),(0,6.5,0),(0,-21,-.6),(0,-21,-.6),(0,3,0),(.6,-3.5,5),(-.6,-3.5,5),
     (0,10,-.5),(3.2,6.6,-.5),(-3.2,6.6,-.5),(0,4,.8),(4.3,1.2,-.3),(-4.3,1.2,-.3),(13.2,0,0),(-13.2,0,0),(12.2,0,0),(-12.2,0,0),(7,0,0),(-7,0,0)]
def rot(v):
    a=math.sqrt(sum(c*c for c in v)) or 1e-9; x,y,z=(c/a for c in v); c=math.cos(a); s=math.sin(a); t=1-c
    return [[t*x*x+c,t*x*y-s*z,t*x*z+s*y],[t*x*y+s*z,t*y*y+c,t*y*z-s*x],[t*x*z-s*y,t*y*z+s*x,t*z*z+c]]
mul=lambda A,B:[[sum(A[i][k]*B[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
app=lambda A,v:[sum(A[i][k]*v[k] for k in range(3)) for i in range(3)]
PXM=50.0
def pose(p,t):
    """-> 24 joints, head centre, face direction, two thumb tips, px: x (screen right), y up, z towards the viewer"""
    R=[];J=[]
    for j in range(24):
        r=rot(p[j*3:j*3+3])
        if j==0: R.append(r); J.append([t[0]*PXM,0,t[2]*PXM]); continue
        q=PARENT[j]; R.append(mul(R[q],r)); J.append([a+b for a,b in zip(J[q],app(R[q],OFF[j]))])
    J.append([a+b for a,b in zip(J[15],app(R[15],(0,4.2,.8)))])   # head centre
    J.append(app(R[15],(0,0,1)))                                    # where the face points
    for w,sx in((20,1),(21,-1)): J.append([a+b for a,b in zip(J[w],app(R[w],(sx*3.4,-.3,3.1)))])   # thumb tips: which way the hands are turned
    low=min(J[10][1],J[11][1],J[7][1]-3,J[8][1]-3)
    for k in range(28):
        if k!=25: J[k][1]-=low
    return J
