"""A dance of her own, written as keyframes on the beat (not traced): choreo.py -> dance.h
Moves learned from the clips (hands into hair, V arms and sway, arm over head with one round the waist, hip pops) joined by new
ones: a knee drop with a body wave, a full spin, a walk. Each part has its own keys; feet are planted and knees solved from them."""
import math, sys
from pathlib import Path
here=Path(__file__).resolve().parent; sys.path.insert(0,str(here)); import body
FPS=20; BEAT=.48; BEATS=28; LOOP=BEAT*BEATS; N=round(LOOP*FPS)
# arms for her left side (right is mirrored): upper arm, forearm. x = out from her body, y = up, z = forward
ARM=dict(down=((.32,-1,.05),(.12,-1,.3)), hip=((.85,-.62,-.25),(-.72,-.62,.4)), hair=((.78,.72,.1),(-.72,.42,-.12)), v=((.62,.85,.05),(.42,1,.05)), over=((.42,1,.05),(-.92,.42,.1)),
 waist=((.3,-1,.15),(-.96,-.12,.5)), chin=((.45,-.6,.65),(-.42,.95,.25)), side=((1,.02,.1),(1,.22,.1)), sky=((.5,1,.1),(.3,1,.05)), low=((.75,-.75,.1),(.8,-.6,.2)), chest=((.5,-.75,.4),(-.85,.35,.6)),
 thigh=((.4,-.95,.3),(-.05,-1,.35)), sweep=((.55,-.2,.8),(.3,.35,.9)), trail=((.6,-.8,-.4),(.5,-.75,-.3)))
K={k:{} for k in 'px drop yaw tilt twist leanx leanz bow nod look LA RA LF RF fyaw zoom'.split()}
def at(b,**kw):
    for k,v in kw.items(): K[k][b]=v
F=lambda x,z=0,lift=0:(x,z,lift)
# 0-4: hips side to side; one hand rests on her hip while the other climbs her body
at(0,px=-5.6,drop=1.5,yaw=-26,tilt=-9,twist=10,leanx=2,leanz=0,bow=1,nod=-4,look=14,LA='hip',RA='thigh',LF=F(4.6,1),RF=F(-3.8),fyaw=0,zoom=256)
at(.5,drop=.2); at(1,px=6.2,drop=1.5,yaw=22,tilt=10,twist=-12,leanx=-2.4,nod=5,RA='waist'); at(1.5,drop=.2)
at(2,px=-6,drop=1.8,yaw=-28,tilt=-10,twist=14,leanx=2.4,nod=-5,LA='hip',RA='chest',zoom=280); at(2.5,drop=.2)
at(3,px=6,drop=1.6,yaw=24,tilt=9,twist=-8,leanx=-2,nod=4,LA='chest',RA='chin',look=-6); at(3.5,drop=.2)
# 4-8: both hands into her hair, knees drop, and a wave brings her back up: hips, ribs, chest, head
at(4,px=-1,drop=1,yaw=16,tilt=-6,twist=6,leanx=0,leanz=0,bow=2.5,nod=-3,LA='hair',RA='hair',look=10,zoom=335)
at(5,px=4.6,drop=5,yaw=38,tilt=8,bow=-1.5,leanz=3,nod=5); at(6,px=0,drop=14,yaw=52,tilt=-3,bow=-2.4,leanz=6,nod=3,look=20,zoom=325,LF=F(6,1),RF=F(-5,-1))
at(6.6,drop=9,leanz=-3,bow=1,LA='hair'); at(7.2,yaw=46,drop=3,leanz=-5,bow=5,nod=-6,RA='hair'); at(8,px=-1,drop=.5,yaw=10,tilt=0,leanz=0,bow=2.6,nod=0,look=0,twist=0,LA='chin',RA='chin',zoom=270)
# 9-12: step out wide, arms thrown up, big sway; then one arm over her head and one round her waist
at(8.5,LF=F(9.5,1,3)); at(9,px=3,drop=1.5,yaw=0,tilt=7,twist=-6,leanx=-2,bow=2.5,nod=4,LA='v',RA='v',LF=F(13,0),RF=F(-5),zoom=250)
at(10,px=9.5,drop=2.5,tilt=11,leanx=-3.5,nod=6,twist=6); at(11,px=-1.5,drop=2.5,tilt=-11,leanx=3.5,nod=-6,twist=-6,LA='v',RA='v')
at(11.6,RA='over',LA='sweep'); at(12,px=9.5,drop=2,yaw=-8,tilt=12,leanx=-4,twist=-10,bow=2,nod=8,look=-10,RA='over',LA='waist',zoom=300)
at(13,px=8.6,drop=3,tilt=10,leanx=-4.6,nod=9,RA='over',LA='waist'); 
# 13.5-16: gathers in, spins all the way round and lands with a hip
at(13.5,px=8,drop=4,yaw=-34,tilt=0,leanx=0,twist=-18,nod=0,look=0,bow=1,LA='sweep',RA='low',LF=F(13),RF=F(1,1,2),fyaw=0,zoom=256); at(14,RF=F(6,1),LF=F(12,0),fyaw=20,yaw=30,twist=-6,drop=2,LA='chest',RA='chest')
at(15,px=9,yaw=250,drop=0,fyaw=240,LA='chest',RA='chest',twist=8,LF=F(11.5,0,.6),RF=F(6,0,.6)); at(15.7,yaw=378,fyaw=360,twist=0,LA='low',RA='low')
at(16,px=3.4,drop=3,yaw=336,tilt=-12,leanx=3,twist=-10,bow=2.4,nod=-8,look=-8,LA='hip',RA='hip',LF=F(14),RF=F(4),fyaw=360,zoom=290); at(16.5,drop=.8,tilt=-8)
at(17,px=14.4,drop=2.6,yaw=384,tilt=12,leanx=-3,twist=8,nod=7,look=8,LA='hip',RA='hip'); at(17.5,drop=.6)
# 18-21: side on: two waves through her spine, a hand sliding down her thigh, the other over her head
at(18,px=9,drop=1,yaw=418,tilt=0,leanx=0,leanz=1,twist=0,bow=0,nod=0,look=5,LF=F(13,2),RF=F(5,-2),fyaw=395,LA='thigh',RA='hair',zoom=320)
at(18.6,drop=7,bow=-2.4,leanz=5); at(19.2,drop=4,bow=3,leanz=-3); at(19.7,drop=1,bow=5,leanz=-5,nod=-5); at(20,LA='sweep',RA='hair',drop=1.5,leanz=0,bow=1)
at(20.5,drop=6,bow=-2,leanz=4,nod=2,LA='sweep'); at(21.1,drop=2.5,bow=4.5,leanz=-4,nod=-5,LA='sky',RA='low'); at(21.7,drop=.5,bow=3,leanz=-2)
# 22-28: points up and away, flicks a heel, then walks it back across the floor to where she began
at(22,px=11,drop=1.5,yaw=378,tilt=10,leanx=-3.6,leanz=0,twist=-6,bow=2.4,nod=8,look=12,LA='sky',RA='hip',LF=F(14),RF=F(3),fyaw=368,zoom=256)
at(22.6,RF=F(5,-7,10)); at(23,px=12,drop=.6,tilt=4,nod=2,RF=F(6,-8,15),LA='over',RA='low'); at(23.5,RF=F(1,2,3),LA='low')
at(24,px=3.6,drop=2.6,yaw=332,tilt=-11,leanx=2.4,twist=14,nod=-6,look=-14,RF=F(-3,1),LF=F(14),LA='low',RA='trail',fyaw=352); at(24.5,LF=F(6,3,4),drop=.4)
at(25,px=3.8,drop=2.6,yaw=382,tilt=10,leanx=-2,twist=-14,nod=5,LF=F(2,3),RF=F(-3,-1),LA='trail',RA='sweep'); at(25.5,RF=F(-7,3,4),drop=.4)
at(26,px=-7.5,drop=2.6,yaw=334,tilt=-11,leanx=2.4,twist=14,nod=-5,RF=F(-6,2),LF=F(3,-1),LA='sweep',RA='trail',bow=2,look=8); at(26.5,drop=.3,LF=F(5,0,3))
at(27,px=4.4,drop=2,yaw=380,tilt=8,leanx=-2,twist=-8,nod=5,LF=F(4.8),RF=F(-4),LA='chest',RA='low',fyaw=360,bow=1.4,look=0); at(27.5,drop=.3,LA='hip')
def val(k,v,side=0): return v if k not in('LA','RA') else [c*(1 if a%3 else (1 if k=='LA' else -1)) for a,c in enumerate(ARM[v][0]+ARM[v][1])]
TR={}
for k,d in K.items():
    P=[(b*BEAT,(lambda v:list(v) if isinstance(v,(tuple,list)) else [v])(val(k,v))) for b,v in sorted(d.items())]; turn=360 if k in('yaw','fyaw') else 0
    TR[k]=[(t-LOOP,[c-turn for c in v]) for t,v in P]+P+[(t+LOOP,[c+turn for c in v]) for t,v in P]
def ev(k,t): # smooth through the keys without overshooting, so she flows through poses and only settles where she turns back
    P=TR[k]; i=max(n for n in range(len(P)-1) if P[n][0]<=t); (t0,a),(t1,b)=P[i],P[i+1]; h=t1-t0; u=(t-t0)/h; r=[]
    p,q=P[max(0,i-1)],P[min(len(P)-1,i+2)]
    for c in range(len(a)):
        d=(b[c]-a[c])/h; d0=(a[c]-p[1][c])/((t0-p[0]) or 1); d1=(q[1][c]-b[c])/((q[0]-t1) or 1)
        m0=0 if d0*d<=0 else 2*d0*d/(d0+d); m1=0 if d1*d<=0 else 2*d1*d/(d1+d)
        r.append(a[c]+h*u*(1-u)**2*m0+(b[c]-a[c])*u*u*(3-2*u)-h*u*u*(1-u)*m1)
    return r
add=lambda a,b,k=1:[p+q*k for p,q in zip(a,b)]
def unit(a): l=math.sqrt(sum(c*c for c in a)) or 1e-9; return [c/l for c in a]
def turn(v,deg): c,s=math.cos(math.radians(deg)),math.sin(math.radians(deg)); return [v[0]*c+v[2]*s,v[1],-v[0]*s+v[2]*c]
frames=[]
for n in range(N):
    t=n/FPS; g=lambda k,lag=0:ev(k,t-lag)[0]; J={}; yaw=g('yaw'); sy=yaw+g('twist',.03); px=g('px'); feet={}; free={}
    fy=g('fyaw'); fc=(ev('LF',t)[0]+ev('RF',t)[0])/2
    hipax=turn([math.cos(math.radians(g('tilt')*1.3)),math.sin(math.radians(g('tilt')*1.3)),0],yaw)
    side_w=(px-fc)/6 # which leg carries her: the other softens, heel up and knee in
    for s in 'LR':
        x,z,l=ev(s+'F',t); r=turn([x-fc,0,z],fy); free[s]=max(0,min(1,-side_w*(1 if x>fc else -1)-.25)) if l<1 else 0; feet[s]=[fc+r[0],3+l+free[s]*2.6,r[2]]
    off={s:[c*(4.2 if s=='L' else -4.2) for c in hipax] for s in 'LR'}
    h=min(feet[s][1]+math.sqrt(max(100,41.6**2-(px+off[s][0]-feet[s][0])**2-(off[s][2]-feet[s][2])**2))-off[s][1]+2 for s in 'LR' if feet[s][1]<6.5)-g('drop')
    P=J['PEL']=[px,h,0]
    lean=turn([0,0,g('leanz')],yaw); up=unit([g('leanx')*1.75/23+lean[0]/23,1,lean[2]/23]); f=turn([0,0,1],(yaw+sy)/2); bow=g('bow'); low=ev('bow',t+.10)[0] # the wave reaches her belly before her chest
    J['SP1']=add(add(P,up,5.5),f,low*.55); J['SP2']=add(add(P,up,12),f,(low+bow)*.42); J['SP3']=add(add(P,up,15.2),f,bow*.5); mid=add(add(P,up,22.6),f,bow*.12); J['NECK']=add(mid,up,2.2)
    a=math.radians(g('nod',.08)*3); hu=unit(add([math.sin(a),math.cos(a),0],up,.5)); J['SKULL']=add(J['NECK'],hu,4.2); J['HEAD']=add(J['SKULL'],hu,4.2); J['FACE']=unit(add(turn([0,0,1],yaw+g('look',.05)),[0,-.12,0]))
    st=math.radians(-g('tilt')*.6); shax=turn([math.cos(st),math.sin(st),0],sy)
    for s,k in (('L',1),('R',-1)):
        S=J['SH'+s]=add(mid,shax,7.2*k); A=ev(s+'A',t); ua=turn(unit(A[:3]),sy); fa=turn(unit(ev(s+'A',t-.05)[3:]),sy); ha=turn(unit(ev(s+'A',t-.10)[3:]),sy)
        E=J['EL'+s]=add(S,ua,13.2); W=J['WR'+s]=add(E,fa,12.2); hd=unit(add(fa,ha,.8)); hd=unit(add(hd,[.25*k*(1 if fa[1]>.5 else 0),0,0])); J['HA'+s]=add(W,hd,7)
        side=unit([-hd[1],hd[0],.5]); side=[c*(-1 if side[0]*k>0 else 1) for c in side]; J['TH'+s]=add(add(W,hd,3.4),side,3.1)
        H=J['HI'+s]=add(add(P,off[s]),[0,-2,0]); An=feet[s]; v=add(An,H,-1); d=min(42.3,math.sqrt(sum(c*c for c in v))); v=unit(v); An=J['AN'+s]=add(H,v,d)
        ahead=turn([(.30-free[s]*1.1)*k,0,1],(yaw+fy)/2); dot=sum(p*q for p,q in zip(ahead,v)); ahead=unit(add(ahead,v,-dot)); c=(21.5**2+d*d-21**2)/(2*d); J['KN'+s]=add(add(H,v,c),ahead,math.sqrt(max(0,21.5**2-c*c)))
        lift=min(1,(An[1]-3)/8); J['TO'+s]=add(An,turn([1.8*k,-3-lift*2.5,4.4-lift*2],fy))
    frames.append(J)
body.write(here/'dance.h',frames,[0]*(N+1),lambda x:ev('zoom',x)[0],FPS)
jump=max((math.dist(frames[n][k],frames[n-1][k]),n,k) for n in range(N) for k in body.USE if k!='FACE' and k[:2] not in('HA','TH'))
print(N,'frames',round(LOOP,2),'s; biggest joint step',jump,'; flash',N*26*6//1000,'KB')
