"""One dancer out of several clips:  combine.py <work folder>
Reads her joints in each clip (pose.swift, plus fixes.py where the detector lost her), turns every limb into a direction on one
timeline, moves smoothly from each move into the next, and poses one body with fixed bone lengths. Writes motion.h."""
import json, math, subprocess, sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent)); import fixes
here=Path(__file__).resolve().parent; work=Path(sys.argv[1]); exe=work/'pose'
if not exe.exists(): subprocess.run(['swiftc','-O',str(here/'pose.swift'),'-o',str(exe)],check=True)
FPS=20
# folder, fixes, frame order, seconds per frame, torso length in clip px (by frame), mirrored, seconds to flow into the next move
SEQ=[('twice-dancing',fixes.C,range(56),.1,{0:88},False,.35),
     ('1d0b88191abe212bdd5fbfb7a29b663e',fixes.B,range(60),.033,{0:214,5:232,10:246,15:262,20:300,25:330,30:352,36:350,41:322,47:305,51:285,54:240,59:225},False,.30),
     ('28298437fd5f6962bec27509c8cc9875',fixes.A,[4,5,6,7,8,9,10,11,12,13,0,1,2,3],.1,{0:115},True,.40)]
VN={'head_joint':'head','neck_1_joint':'neck','root':'root'}
for s in ('left','right'):
    for a,b in (('shoulder_1_joint','S'),('forearm_joint','E'),('hand_joint','W'),('upLeg_joint','H'),('leg_joint','K'),('foot_joint','A')): VN[f'{s}_{a}']=s[0]+b
BONES={'torso':('root','neck'),'head':('neck','head'),'sh':('rS','lS'),'hip':('rH','lH')}
for s in 'lr': BONES.update({s+'ua':(s+'S',s+'E'),s+'fa':(s+'E',s+'W'),s+'th':(s+'H',s+'K'),s+'sh':(s+'K',s+'A')})
def curve(K,x):
    a=max((q for q in K if q<=x),default=min(K)); b=min((q for q in K if q>=x),default=a); return K[a]+(K[b]-K[a])*((x-a)/(b-a) if b>a else 0)
tracks={b:[] for b in BONES}; tracks.update(lhand=[],rhand=[]); t=0; marks=[]
for folder,fix,order,dt,torso,mirror,flow in SEQ:
    d=work/folder
    if not (d/'pose.json').exists(): subprocess.run([str(exe),str(d)],check=True)
    P=json.load(open(d/'pose.json')); marks.append(t)
    for i,f in enumerate(order):
        people=P[f]['d2']; q=max(people,key=lambda j:sum(v[2] for v in j.values())) if people else {}
        J={VN[k]:(v[0],v[1]) for k,v in q.items() if k in VN and v[2]>(.4 if VN[k][1:] in 'EW' else .22)}
        for k,v in fix.get(f,{}).items():
            if v is None: J.pop(k,None)
            else: J[k]=v
        s=curve(torso,f)*(-1 if mirror else 1); now=t+i*dt
        for b,(p,c) in BONES.items():
            if p in J and c in J:
                v=((J[c][0]-J[p][0])/s,-(J[c][1]-J[p][1])/abs(s)); n=b
                if mirror and b[0] in 'lr' : n='rl'['lr'.index(b[0])]+b[1:]
                if mirror and b in ('sh','hip'): v=(-v[0],-v[1])
                tracks[n].append((now,)+v)
        for h in P[f]['hands']:
            w=h.get('VNHLKWRI'); m=h.get('VNHLKMTIP') or h.get('VNHLKMMCP')
            if not w or not m or min(w[2],m[2])<.3: continue
            for side in 'lr':
                if side+'W' in J and math.dist(J[side+'W'],w[:2])<.18*abs(s):
                    v=(m[0]-w[0],m[1]-w[1]); l=math.hypot(*v) or 1; n=('rl'['lr'.index(side)] if mirror else side)
                    tracks[n+'hand'].append((now,v[0]/l*(-1 if mirror else 1),-v[1]/l))
    t+=(len(order)-1)*dt+flow
LOOP=t; N=round(LOOP*FPS)
for b,l in tracks.items():
    if b in ('lhand','rhand'): continue
    # legs that are out of the picture: a soft-kneed stand, or a crouch under bent knees
    if b in ('lsh','rsh'):
        for a in [x/10 for x in range(int(LOOP*10))]:
            if all(abs(a-k[0])>.17 for k in l) and a>=marks[1]:
                th=min(tracks[b[0]+'th'],key=lambda k:abs(k[0]-a)); l.append((a,-.55*th[1]-.02,-.70))
    if b in ('lth','rth'):
        for a in [x/10 for x in range(int(LOOP*10))]:
            if marks[1]+.75<a<marks[1]+1.5 and all(abs(a-k[0])>.12 for k in l): l.append((a,(.06 if b[0]=='l' else -.02),-.79))
    l.sort()
def sample(l,x,sig=.055):
    """smooth local fit through the readings round the loop: follows her closely where there are plenty, glides across gaps"""
    K=[(a+o-x,p,q) for a,p,q in l for o in (-LOOP,0,LOOP) if abs(a+o-x)<1.6]
    lo=max((k[0] for k in K if k[0]<=0),default=-9); hi=min((k[0] for k in K if k[0]>=0),default=9); g=max(sig,(hi-lo)*.42)
    W=[math.exp(-k[0]**2/(2*g*g)) for k in K]; S0=sum(W); S1=sum(w*k[0] for w,k in zip(W,K)); S2=sum(w*k[0]**2 for w,k in zip(W,K)); D=S0*S2-S1*S1+1e-9
    out=[]
    for c in (1,2):
        T0=sum(w*k[c] for w,k in zip(W,K)); T1=sum(w*k[c]*k[0] for w,k in zip(W,K)); out.append((T0*S2-T1*S1)/D)
    return out
# how long each limb looks when it lies flat to the camera, against the torso; her own bone lengths in px
FLAT=dict(torso=1,sh=.52,hip=.38,ua=.44,fa=.44,th=.80,sn=.78); BONE=dict(sh=15,hip=8.4,ua=13.2,fa=12.2,th=21.5,sn=21)
def lift(v,kind,sign):
    x,y=(c/FLAT[kind]*BONE[kind] for c in v); L=BONE[kind]; d=math.hypot(x,y)
    return [x*L/d,y*L/d,0] if d>=L else [x,y,sign*math.sqrt(L*L-d*d)]
add=lambda a,b,k=1:[p+q*k for p,q in zip(a,b)]
def cross(a,b): return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
def unit(a): l=math.sqrt(sum(c*c for c in a)) or 1e-9; return [c/l for c in a]
frames=[]
for n in range(N):
    x=n/FPS; g={b:sample(l,x) for b,l in tracks.items() if l}
    sh=lift(g['sh'],'sh',-1); hip=lift(g['hip'],'hip',-1); J={}
    up=unit([g['torso'][0],g['torso'][1],0]); ln=23*min(1.03,max(.86,math.hypot(*g['torso'])))
    fwd=unit(cross(sh,up)); hf=unit(cross(hip,[0,1,0])); J['PEL']=[0,0,0]
    bow=lambda k:[c*k for c in unit(add(fwd,hf))]
    J['SP1']=add([c*ln*.24 for c in up],bow(1.6)); J['SP2']=add([c*ln*.52 for c in up],bow(2)); J['SP3']=add([c*ln*.66 for c in up],bow(1.2)); mid=[c*ln for c in up]
    J['NECK']=add(mid,up,2.2)
    hd=[g['head'][0]-fwd[0]*.10,g['head'][1],0]; hu=unit(add(unit(hd),up,.35)); J['SKULL']=add(J['NECK'],hu,4.2); J['HEAD']=add(J['SKULL'],hu,4.2)
    J['FACE']=unit(add(fwd,[g['head'][0]*1.2-up[0]*.4,-.1,.25]))
    for s,k in (('l',.5),('r',-.5)):
        S=s.upper(); J['SH'+S]=add(mid,sh,k); J['HI'+S]=add([0,-2,0],hip,k)
        J['EL'+S]=add(J['SH'+S],lift(g[s+'ua'],'ua',.8)); fa=lift(g[s+'fa'],'fa',1); J['WR'+S]=add(J['EL'+S],fa); fu=unit(fa)
        l=tracks[s+'hand']; near=min((min(abs(a-x),LOOP-abs(a-x)) for a,_,_ in l),default=9); w=max(0,1-near/.25); hv=sample(l,x,.09) if w else (0,0)
        hu2=unit([fu[0]*(1-w)+hv[0]*w,fu[1]*(1-w)+hv[1]*w,fu[2]*(1-w*.7)]); J['HA'+S]=add(J['WR'+S],hu2,7)
        side=unit([-hu2[1],hu2[0],.55]); side=[c*(1 if side[0]*(-1 if s=='l' else 1)>0 else -1) for c in side]; J['TH'+S]=add(add(J['WR'+S],hu2,3.4),side,3.1)
        J['KN'+S]=add(J['HI'+S],lift(g[s+'th'],'th',1)); sn=lift(g[s+'sh'],'sn',-1); J['AN'+S]=add(J['KN'+S],sn); su=unit(sn)
        J['TO'+S]=add(J['AN'+S],[hf[0]*4.6+su[0]*2,-3+(su[1]+1)*2.2,hf[2]*4.6])
    low=min(J['TOL'][1],J['TOR'][1],J['ANL'][1]-3,J['ANR'][1]-3)
    for k in J:
        if k!='FACE': J[k][1]-=low
    frames.append(J)
# her feet hold the floor: whichever carries her weight stays put, and she travels over it
xs=[0.]
for n in range(1,N+1):
    a,b=frames[n-1],frames[n%N]; w={s:math.exp(-(min(a['TO'+s][1],a['AN'+s][1]-3)+min(b['TO'+s][1],b['AN'+s][1]-3))/2/1.2) for s in 'LR'}
    step=sum(w[s]*(a['AN'+s][0]-b['AN'+s][0]) for s in 'LR')/sum(w.values()); xs.append(xs[-1]+max(-3,min(3,step)))
xs=[sum(xs[max(0,min(N,i+k))] for k in (-1,0,1))/3 for i in range(N+1)]
ZOOM={0:256,1.0:256,1.4:350,1.9:350,2.4:256,marks[1]+.15:256,marks[1]+.5:330,marks[1]+1.45:350,marks[1]+1.9:270,marks[2]+.1:270,marks[2]+.6:330,marks[2]+.95:300,marks[2]+1.3:256,LOOP:256}
def zoom(x):
    a=max(q for q in ZOOM if q<=x); b=min((q for q in ZOOM if q>=x),default=a); u=(x-a)/(b-a) if b>a else 0; return round(ZOOM[a]+(ZOOM[b]-ZOOM[a])*u*u*(3-2*u))
import body; body.write(here/'motion.h',frames,xs,zoom,FPS)
jump=max((math.dist(frames[n][k],frames[n-1][k]),n,k) for n in range(N) for k in body.USE if k!='FACE' and k[:2] not in ('HA','TH'))
print(N,'frames',round(LOOP,2),'s; moves start at frames',[round(m*FPS) for m in marks],'; travel',round(xs[N]*.86,1),'px; biggest joint step',jump,'; flash',N*len(body.USE)*6//1000,'KB')
