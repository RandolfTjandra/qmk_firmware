"""Traces dance clips into roto.h, one after another:  roto.py <work folder>
A clip is a dict: file; order (which of its frames, in playing order); fps (how fast the clip runs; in-between frames bring it to 20); size (clip pixels
per screen pixel at the closest the camera goes); fit (1 = always pull back until all of her fits across, lower =
let hands and elbows run off the sides); dark (red level that splits hair from skin and clothes); push {place in
order: how much closer the camera goes there}; sides {clip frame: (left, right)} trims neighbours touching her; crown: clip frames where
what the top of the picture cuts off is her head, not a hand; bun: her
hair bun may touch the top; mirror: flip the clip left to right; matte/holes, add/gaps: hand-drawn masks (keep/cut away, put in/cut away)."""
import hashlib, subprocess, sys, shutil, os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFilter
import mattes, fixes, json, math
from concurrent.futures import ThreadPoolExecutor
DL='~/Downloads/'
HOODIE=DL+'vxnyhg.gif'
CLIPS=[
 dict(file=DL+'twice-dancing.gif',flow={0},add=mattes.HAIR,gaps=mattes.GAPS,order=range(56),fps=10,size=3.1,fit=.93,dark=95,push={0:1,12:1,14:1.35,18:1.35,21:1,55:1}),
 dict(file=HOODIE,order=range(0,13),fps=8,size=1.75,fit=.93,dark=80,push={}),
 dict(file=DL+'twice-dance-practicethe-feels-iy5sewr8p61v6ezj.gif',order=range(4,41),fps=17,size=7.4,fit=.76,dark=120,push={},matte=mattes.PRACTICE,holes=mattes.HOLES),
 dict(file=DL+'1d0b88191abe212bdd5fbfb7a29b663e.gif',bun=True,order=[round(i*57/34) for i in range(35)],fps=20,size=8.6,fit=.97,dark=105,push={},crown=(*range(7,17),*range(34,50)),
      sides={8:(56,467),9:(45,482),10:(30,467),11:(45,490),12:(60,480),13:(60,512),14:(60,512),15:(45,512),16:(45,512),17:(55,505),18:(50,507),19:(45,500),20:(45,500),21:(65,500),22:(60,500),23:(60,515),24:(60,520),25:(40,520),26:(40,528),27:(30,513),28:(30,500)}),
 dict(file=DL+'28298437fd5f6962bec27509c8cc9875.gif',order=[5,6,7,8,9,10,11,12,13,0],fps=10,size=3.4,fit=.93,dark=95,push={},mirror=True),
 dict(file=HOODIE,order=range(31,40),fps=8,size=2.6,fit=.78,dark=80,push={},matte=mattes.HOODIE),
]
ROWS=112; FEET=ROWS-5; TALL=96   # rows drawn, the row her feet stand on, and the tallest she may be
here=Path(__file__).resolve().parent; work=Path(sys.argv[1]); work.mkdir(parents=True,exist_ok=True)
exe=work/'cutout'
if not exe.exists() or exe.stat().st_mtime<(here/'cutout.swift').stat().st_mtime: subprocess.run(['swiftc','-O',str(here/'cutout.swift'),'-o',str(exe)],check=True)
tw=work/'tween'
if not tw.exists() or tw.stat().st_mtime<(here/'tween.swift').stat().st_mtime: subprocess.run(['swiftc','-O',str(here/'tween.swift'),'-o',str(tw)],check=True)
ps=work/'pose'
if not ps.exists() or ps.stat().st_mtime<(here/'pose.swift').stat().st_mtime: subprocess.run(['swiftc','-O',str(here/'pose.swift'),'-o',str(ps)],check=True)
VN={'head_joint':'head','neck_1_joint':'neck','root':'root'}
for side in ('left','right'):
    for a,b in (('shoulder_1_joint','S'),('forearm_joint','E'),('hand_joint','W'),('upLeg_joint','H'),('leg_joint','K'),('foot_joint','A')): VN[f'{side}_{a}']=side[0]+b
HAND={'twice-dancing':fixes.C,'1d0b88191abe212bdd5fbfb7a29b663e':fixes.B,'28298437fd5f6962bec27509c8cc9875':fixes.A} # joints placed by hand
OUT=20 # frames a second on the board
def glide(v,n=2): # eased over neighbouring frames, not across a cut
    w=[n+1-abs(k) for k in range(-n,n+1)]; L=len(v)
    return [sum(v[min(max(i+k-n,0),L-1)]*w[k] for k in range(2*n+1))/sum(w) for i in range(L)]
def keyed_line(K,y):
    a=max(q for q in K if q<=y); b=min((q for q in K if q>=y),default=a); return K[a]+(K[b]-K[a])*((y-a)/(b-a) if b>a else 0)
def keyed(K,k):
    if not K: return 1
    a=max(q for q in K if q<=k); b=min((q for q in K if q>=k),default=a); u=(k-a)/(b-a) if b>a else 0
    return K[a]+(K[b]-K[a])*u*u*(3-2*u)
out=[]; cuts=[]; made=held=0
for C in CLIPS:
    d=work/Path(C['file']).stem
    if not list(d.glob('*.mask.png')) or (d/'0001.mask.png').stat().st_mtime<exe.stat().st_mtime:
        shutil.rmtree(d,ignore_errors=True); d.mkdir()
        subprocess.run(['ffmpeg','-v','error','-i',str(Path(C['file']).expanduser()),'-fps_mode','passthrough',str(d/'%04d.png')],check=True)
        subprocess.run([str(exe),str(d)],check=True)
    O=list(C['order']); M=[]; box=[]
    def matte(f,m): # the hand-drawn mask at this frame, between its two nearest keys
        K=C['matte']; a=max(q for q in K if q<=f); b=min(q for q in K if q>=f); u=(f-a)/(b-a) if b>a else 0; q=ImageDraw.Draw(m)
        for y in range(m.height):
            l,r=[keyed_line(K[a][e],y)*(1-u)+keyed_line(K[b][e],y)*u for e in (0,1)]
            q.line((0,y,l,y),fill=0); q.line((r,y,m.width,y),fill=0)
        for h in C.get('holes',{}).get(f,[]): q.polygon(h,fill=0)
    for f in O:
        m=Image.open(d/f'{f+1:04d}.mask.png').convert('L')
        for h in C.get('add',{}).get(f,[]): ImageDraw.Draw(m).polygon(h,fill=255)
        for h in C.get('gaps',{}).get(f,[]): ImageDraw.Draw(m).polygon(h,fill=0)
        if f in C.get('sides',{}):
            a,b=C['sides'][f]; q=ImageDraw.Draw(m); q.rectangle((0,0,a,m.height),fill=0); q.rectangle((b,0,m.width,m.height),fill=0)
        if 'matte' in C:
            matte(f,m); g=m.point(lambda v:255*(v>127)); px=g.load() # then only the piece that's her: grown from her middle
            sy=int(m.height*.6); k=C['matte'][min(C['matte'],key=lambda q:abs(q-f))]; mid=(keyed_line(k[0],sy)+keyed_line(k[1],sy))/2
            lit=[x for x in range(m.width) if px[x,sy]]
            if not lit: sys.exit(f"nothing of her left in {C['file']} frame {f}: check its mask")
            sx=min(lit,key=lambda x:abs(x-mid))
            ImageDraw.floodfill(g,(sx,sy),128); m=ImageChops.multiply(m,g.point(lambda v:255*(v==128)))
        if C.get('mirror'): m=m.transpose(Image.FLIP_LEFT_RIGHT)
        M.append(m); box.append(m.point(lambda v:255*(v>127)).getbbox())
    # line her up from frame to frame, then make the frames in between by following how she moves
    H=M[0].height; T=work/('tween_'+d.name+f'_{O[0]}'); T.mkdir(exist_ok=True); pad=M[0].width//4; real=[]
    if not (d/'pose.json').exists(): subprocess.run([str(ps),str(d)],check=True,capture_output=True)
    pose=json.loads((d/'pose.json').read_text())
    for i,(f,m) in enumerate(zip(O,M)):
        rgb=Image.open(d/f'{f+1:04d}.png').convert('RGB'); rgb=rgb.transpose(Image.FLIP_LEFT_RIGHT) if C.get('mirror') else rgb
        col=m.resize((m.width,1),Image.BOX); v=[col.getpixel((x,0)) for x in range(m.width)]; dx=round(m.width/2-sum(x*c for x,c in enumerate(v))/sum(v))
        a=Image.new('L',(m.width+2*pad,H)); a.paste(m,(pad+dx,0)); r=Image.new('L',a.size); r.paste(rgb.split()[0],(pad+dx,0))
        inside=lambda q:sum(v[2] for v in q.values() if 0<=v[0]<m.width and 0<=v[1]<H and m.getpixel(((m.width-1-int(v[0])) if C.get('mirror') else int(v[0]),int(v[1])))>127)
        who=max(pose[f]['d2'],key=inside,default={}); J={VN[k]:v[:2] for k,v in who.items() if k in VN and v[2]>.3}
        for k,v in HAND.get(d.name,{}).get(f,{}).items():
            if v is None: J.pop(k,None)
            else: J[k]=v
        (T/f'{i}.j').write_text(''.join(f"{k} {(m.width-1-x if C.get('mirror') else x)+pad+dx:.1f} {y:.1f}\n" for k,(x,y) in J.items()))
        a.save(T/f'{i}.m.png'); r.save(T/f'{i}.r.png'); real.append((a,r))
    when=[k*C['fps']/OUT for k in range(int(len(O)*OUT/C['fps']+1e-6))]; plan=[]; jobs=[]
    for k,p in enumerate(when):
        i=int(p+1e-6); u=p-i
        if i>=len(O)-1 or u<.15: plan.append((min(i,len(O)-1),None))
        elif u>.85: plan.append((i+1,None))
        else: plan.append((i if u<=.5 else i+1,f't{k}')); jobs.append(f'{i} {i+1} {u:.3f} t{k}'+' flow'*(i in C.get('flow',())))
    parts=[jobs[k*len(jobs)//4:(k+1)*len(jobs)//4] for k in range(4)] # four at a time
    def tween(part): return subprocess.run([str(tw),str(T)],input='\n'.join(part)+'\n',text=True,capture_output=True,check=True).stdout if part else ''
    # nothing about this clip changed since last time: keep its in-between frames
    key=hashlib.sha1(b''.join((T/f'{i}.{e}').read_bytes() for i in range(len(O)) for e in ('m.png','r.png','j'))+'\n'.join(jobs).encode()+(here/'tween.swift').read_bytes()).hexdigest()
    if (T/'key').exists() and (T/'key').read_text()==key: said=(T/'said.txt').read_text()
    else:
        (T/'key').unlink(missing_ok=True)
        with ThreadPoolExecutor(4) as pool: said=''.join(pool.map(tween,parts))
        (T/'said.txt').write_text(said); (T/'key').write_text(key)
    sure={l.split()[0]:float(l.split()[1]) for l in said.splitlines()}; pics=[]
    for i,name in plan:
        if name and sure[name]>=.6: # the two sides agree about where she is
            made+=1; m=Image.open(T/f'{name}.m.png').convert('L').filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.MinFilter(3)).filter(ImageFilter.MedianFilter(5)); pics.append((m,Image.open(T/f'{name}.r.png').convert('L')))
        else: held+=bool(name); pics.append(real[i])
    M=[m for m,_ in pics]; O=[O[i] for i,_ in plan]; box=[m.point(lambda v:255*(v>127)).getbbox() for m in M]; wide=max(1,round(OUT/C['fps'])); cuts.append(len(out))
    need=[max(C['size'],(b[2]-b[0])*C['fit']/32,(b[3]-b[1])/TALL) for b in box]
    need=[max(need[max(0,i-1):i+2]) for i in range(len(O))]
    size=[s/keyed(C['push'],min(when[i],max(C['push'],default=0))) for i,s in enumerate(glide(need,3*wide))]
    mid=glide([(b[0]+b[2])/2 for b in box],2*wide); foot=glide([float(b[3]) for b in box],2*wide); crown=glide([float(b[1]) for b in box],2*wide)
    for i,(f,m) in enumerate(zip(O,M)):
        s=size[i]; half=16*s; c=mid[i]; b=box[i]
        if b[2]-b[0]<=2*half: c=min(max(c,b[2]-half),b[0]+half)
        cut=foot[i]>H-3                                    # legs run out of the picture: so do hers
        y0=foot[i]-(ROWS if cut else FEET)*s
        y0=min(y0,crown[i]-(ROWS-TALL-4)*s)                  # close up: keep her head in, let her legs run off the bottom
        small=lambda im:im.transform((32*8,ROWS*8),Image.AFFINE,(s/8,0,c-half,0,s/8,y0),Image.BILINEAR).resize((32,ROWS),Image.BOX).load()
        red=pics[i][1]
        p=small(m); q=small(ImageChops.multiply(m,red.point(lambda v:255*(v>C['dark']))))
        head=(b[1]-y0)/s; lines=head+(b[3]-b[1])/s*(.27 if not cut else .32)
        on=lambda x,y:0<=x<32 and 0<=y<ROWS and p[x,y]>112
        skin=lambda x,y:on(x,y) and q[x,y]>120
        def keep(x,y): # a thin dark line where hair meets skin or clothes, around her head and arms only
            if not on(x,y): return False
            if skin(x,y) or not on(x,y-1) or y>lines: return True
            return not any(skin(x+a,y+e) for a,e in ((1,0),(-1,0),(0,1),(0,-1)))
        g=[[keep(x,y) for x in range(32)] for y in range(ROWS)]
        t=int(-y0/s)+1                                     # arms cut off by the top of the clip: finish the hand
        if b[1]<=1 and 9<t<ROWS-30:
            x=0
            while x<32:
                if not on(x,t): x+=1; continue
                e=x
                while on(e+1,t): e+=1
                thin=lambda y:0<sum(on(z,y) for z in range(max(0,x-3),min(32,e+4)))<=9
                if e-x+1>8: # the crown of her head: round it off
                    for k,cutin in ((1,1),(2,3),(3,5)):
                        for z in range(x+cutin,e+1-cutin):
                            if t-k>=0: g[t-k][z]=True
                elif f not in C.get('crown',()) and not (C.get('bun') and abs((x+e)/2-16)<5) and e-x>=2 and all(thin(t+k) for k in range(1,8)):
                    n=min(5,ROWS-t-1); L=[z for z in range(max(0,x-4),min(32,e+5)) if on(z,t+n)]
                    lean=((x+e)/2-(sum(L)/len(L) if L else (x+e)/2))/n; lean=max(-.6,min(.6,lean))
                    for k in range(0,9):
                        w=(1.3,1.3,1.5,1.9,2,1.8,1.5,1.1,.6)[k]; cx=(x+e)/2+lean*(k+1)
                        for z in range(32):
                            if abs(z-cx)<=w and t-1-k>=0: g[t-1-k][z]=True
                x=e+1
        out.append([sum(1<<x for x in range(32) if g[y][x]) for y in range(ROWS)])
    print(Path(C['file']).name,len(O),'frames; size',round(min(size),1),'to',round(max(size),1))
rows=[]; at=[]; top=[]; seen={}
for r in out: # only the rows she covers, and repeats only once
    a=next(y for y in range(ROWS) if r[y]); key=tuple(r[a:])
    if key not in seen: seen[key]=len(rows); rows+=key
    at.append(seen[key]); top.append(a)
t='// made by roto.py: her outline in each frame, 20 a second, bottom rows of the screen\n#pragma once\n#include <stdint.h>\n'
t+=f'#define ROTO_FRAMES {len(out)}\n#define ROTO_ROWS {ROWS}\n#define ROTO_CUTS {len(cuts)}\nstatic const uint16_t roto_cut[ROTO_CUTS] = {{{", ".join(map(str,cuts))}}}; // where each clip starts\n'
t+=f'static const uint8_t roto_top[ROTO_FRAMES] = {{{",".join(map(str,top))}}}; // the first row she covers\nstatic const uint16_t roto_at[ROTO_FRAMES] = {{{",".join(map(str,at))}}}; // where that row is in roto\n'
t+=f'static const uint32_t roto[{len(rows)}] = {{\n'+''.join(','.join(hex(v) for v in rows[k:k+16])+',\n' for k in range(0,len(rows),16))+'};\n'
assert len(rows)<65536
(here/'roto.h').write_text(t); print('cuts at',cuts,';',len(out),'frames,',len(out)/OUT,'s;',made,'made in between,',held,'too fast to follow and held;',(len(rows)*4+len(out)*3)//1000,'KB')
