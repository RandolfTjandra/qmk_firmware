"""Encore — cyclic pose curves, drawn at 8x before OLED quantization."""
from math import sin, pi, hypot
from pathlib import Path
from PIL import Image, ImageDraw

N, S = 160, 8
HERE = Path(__file__).resolve().parent
# frame: hip x, drop, chest x, head x, nod, left/right knee offsets,
# left elbow and wrist, right elbow and wrist, hair lift, wind
poses = {
  0: (20,0,15,14,0, 1,0,  5,53,11,62, 27,51,22,57, 0,1),
  7: (17,3,17,18,1,-2,1,  4,51, 7,60, 28,46,21,41, 0,-2),
 14: (12,0,17,19,-1,0,-2, 3,46,10,44, 29,37,22,30, 0,-4),
 20: (13,1,14,14,1,0,-3, 2,40, 9,32, 28,36,19,30, 0,3),
 27: (19,2,15,15,3,-3,1, 2,35,10,29, 29,35,21,29, .2,1),
 34: (20,0,16,19,-1,1,0, 3,31,14,24, 29,33,21,23, .6,-1),
 40: (16,0,16,12,-2,-1,1, 3,38, 7,29, 28,37,23,28, 1,0),
 45: (13,2,16,12,0,-1,-2, 3,43, 3,36, 28,42,29,35, .85,1),
 50: (12,5,14,13,2,-2,1, 4,49, 2,52, 27,49,30,52, .35,4),
 56: (16,12,13,10,5,-4,4, 3,62, 6,71, 26,61,26,71, 0,6),
 61: (18,16,17,18,6,-4,4, 4,69, 6,78, 29,68,26,78, 0,-6),
 67: (19,11,21,24,1,-3,3, 8,62, 9,72, 30,60,27,70, 0,-10),
 72: (16,6,19,21,-2,-3,2, 7,56,11,66, 29,54,24,65, 0,5),
 80: (12,1,14,16,0,0,-3, 2,51, 8,59, 26,49,18,54, 0,9),
 87: (15,3,11, 9,2,1,-2, 2,53, 8,62, 24,49,15,44, 0,7),
 93: (20,2,13,12,-1,2,0, 2,49, 4,59, 26,44,17,37, 0,-4),
100: (19,0,18,21,-1,2,0, 5,43, 2,33, 30,36,23,28, 0,-9),
107: (13,3,19,21,1,0,-3, 6,35,11,25, 30,32,23,23, 0,-3),
114: (12,0,14,15,0,0,-4, 9,27,17,17, 24,27,15,17, 0,5),
120: (17,1,13,12,0,2,-2, 6,28,10,16, 21,28,13,16, 0,6),
126: (21,3,17,16,3,3,0, 4,34,11,26, 29,33,21,25, .3,-5),
132: (17,8,20,23,5,-2,2, 7,45,17,40, 30,45,25,35, .1,-9),
138: (13,7,14,11,4,-2,2, 2,53, 9,49, 27,50,17,45, 0,11),
144: (14,2,10, 8,-1,0,-2, 1,48, 6,40, 23,45,15,36, 0,12),
151: (18,0,13,13,-1,1,0, 2,46, 8,54, 26,45,17,42, 0,-3),
156: (21,2,17,17,1,2,0, 5,52,10,61, 28,49,21,51, 0,-5),
}

def pose(t):
    t %= N
    keys = list(poses)
    i = sum(k <= t for k in keys)-1
    a,b,c,d = [keys[j % len(keys)] for j in range(i-1,i+3)]
    u = (t-b)/((c-b)%N)
    return [B + .5*u*(C-A + u*(2*A-5*B+4*C-D + u*(3*(B-C)+D-A)))
            for A,B,C,D in zip(*(poses[k] for k in (a,b,c,d)))]

def frame(t):
    im = Image.new('L',(32*S,128*S))
    draw = ImageDraw.Draw(im)
    def poly(points, ink=255):
        draw.polygon([(round(x*S),round(y*S)) for x,y in points],ink)
    def oval(x,y,w,h,ink=255):
        draw.ellipse(tuple(round(v*S) for v in (x-w,y-h,x+w,y+h)),ink)
    def stroke(points,ink=255):
        for x,y,r in points:
            oval(x,y,r,r,ink)
        for (x,y,r),(X,Y,R) in zip(points,points[1:]):
            l = hypot(X-x,Y-y) or 1
            a,b = (Y-y)/l,(x-X)/l
            poly([(x+a*r,y+b*r),(X+a*R,Y+b*R),(X-a*R,Y-b*R),(x-a*r,y-b*r)],ink)
    hip,drop,ch,hx,nod,kl,kr,*arms,lift,wind = pose(t)
    hy = 61+drop
    cy = 39+drop+.34*abs(ch-hip)
    head = cy-12+nod
    waist = .52*hip+.48*pose(t-2)[2]
    # A side part and one sweep down the back. Keep the crown round even
    # when the ends are thrown sideways. Outer strands peel away first.
    turn=sum(10*sin(pi*(t-a)/(b-a))**2 for a,b in [(54,76),(94,108),(126,139)] if a<=t<=b)
    for j in range(5):
        strand=[]
        for k in range(17):
            u=k/16
            lag=pose(t-5*u)
            f=lag[-2]
            trail=lag[3]-hx
            sweep=7+lag[-1]*1.05+trail*.55+f*6-turn
            x=hx+(j-2)*1.5+u*sweep+sin(pi*u)*(2+f*3)
            x+=u*u*((j-2)*.8+1.3*sin(6*u+t*pi/10+j*.65))
            y=head-1+u*(26-j*2-f*(10+j*1.3))-f*sin(pi*u)*3
            strand.append((x,y,1.85*(1-u**2)+.12))
        stroke(strand)
    for s,knee in ((-1,kl),(1,kr)):
        step=max(0,1-abs(t-(115 if s==1 else 91))/12)
        ankle=16+s*(8-7*sin(step*pi/2)**2)
        k=.46*hip+.54*ankle+s*2.6+knee
        ky=85+.47*drop
        thigh=hip+s*4.35
        stroke([(thigh,hy,4.5),(thigh*.76+k*.24,hy+.24*(ky-hy),4.05),
                (k,ky-2,2.25),(k,ky,2.15),(k*.66+ankle*.34,ky+.34*(106-ky),2.65),
                (ankle,106,1.55),(ankle+s*1.6,109,1.65)])
        poly([(ankle-1.4*s,106),(ankle+1.4*s,105),(ankle+s*5.5,110),
              (ankle+s*5.5,111.5),(ankle+s,111.5),(ankle-.45*s,109),
              (ankle-.65*s,111.5),(ankle-1.5*s,111.5)])
    # Negative space around the neck and under the hair.
    stroke([(hx,head+2,4.5),(ch,cy,4.25)],0)
    stroke([(hx,head+3,2.1),(ch,cy,2.75)])
    oval(hx,head-1,4.95,5.65)
    oval(hx+.14*(hx-ch),head+1.6,3.75,4.6)
    tilt=(ch-hip)*.21
    def edge(s):
        return [(ch+s*3,cy-2),(ch+s*7.1,cy+s*tilt),(ch+s*7,cy+5),
                (waist+s*5,cy+11),(waist+s*5.4,hy-7),
                (hip+s*8.5,hy-2),(hip+s*8.9,hy+2),(hip+s*4,hy+5)]
    poly(edge(-1)+edge(1)[::-1])
    poly([(waist-4,hy-8),(waist+4,hy-9-tilt),(waist+4,hy-7.5-tilt),(waist-4,hy-7)],0)
    for s,(ex,ey,wx,wy) in zip((-1,1),(arms[:4],arms[4:])):
        sx,sy=ch+s*6.7,cy+s*tilt+2
        l=max(4,hypot(wx-ex,wy-ey))
        dx,dy=(wx-ex)/l,(wy-ey)/l
        arm=[(sx,sy,2.38),(ex,ey,1.72),(wx,wy,1.12),
             (wx+dx*1.6,wy+dy*1.6,1.47),(wx+dx*4,wy+dy*4,.55)]
        stroke([((sx+ex)/2,(sy+ey)/2,3.1)]+[(x,y,r+1.15) for x,y,r in arm[1:]],0)
        stroke(arm)
    return im.resize((32,128),Image.Resampling.BOX).point(lambda x:255 if x>=124 else 0)

if __name__ == '__main__':
    # Dictionary of horizontal scanlines. Repeat a row with the high bit set.
    rows, data, offsets = {}, [], []
    for t in range(N):
        im=frame(t)
        offsets.append(len(data))
        prev=None
        for y in range(128):
            bits=sum(bool(im.getpixel((x,y)))<<x for x in range(32))
            if bits==prev:
                if data[-1]<32768:
                    data.append(32768)
                data[-1]+=1
            else:
                data.append(rows.setdefault(bits,len(rows)))
            prev=bits
    offsets.append(len(data))
    assert len(rows)<32768 and len(data)<65536
    with (HERE/'art.h').open('w') as out:
        out.write('// Generated by art.py\n#define FRAME_COUNT %d\n'%N)
        for name,width,values in [('lines',32,list(rows)),('commands',16,data),('offsets',16,offsets)]:
            out.write(f'static const uint{width}_t {name}[] = {{\n')
            for i in range(0,len(values),12):
                out.write(','.join(map(str,values[i:i+12]))+',\n')
            out.write('};\n')
    print(4*len(rows)+2*(len(data)+len(offsets)), 'bytes')
