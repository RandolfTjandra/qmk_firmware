bells={}
for k in range(6):
    im=Image.new('1',(29,24))
    d=ImageDraw.Draw(im)
    r=14-k
    h=14+k
    d.ellipse((14-r,0,14+r,2*h),1)
    d.ellipse((16-r,2,12+r,2*h-2),0)
    d.rectangle((0,h+1,28,23),0)
    for x in range(-r,r+1):
        y=h-round(3*(1-(x/r)**2))
        d.line((14+x,y,14+x,y+1+(abs(x)%6 in [2,3,4])),1)
        for b in range(4,y):
            if (x+b)%2 and b>y-4: d.point((14+x,b),1)
    d.line((10,5,8,7),1)
    d.point((12,4),1)
    d.line((17,6,18,6),1)
    bells['bell'+str(k)]=im
art(**bells)
