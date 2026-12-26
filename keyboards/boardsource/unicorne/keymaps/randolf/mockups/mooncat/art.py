moon=Image.new('1',(24,24))
d=ImageDraw.Draw(moon)
d.ellipse((0,0,23,23),1)
for x,y,r in [(5,7,2),(8,4,1),(4,11,1),(17,17,3),(14,20,1),(20,12,1)]:
    for a in range(-r,r+1):
        for b in range(-r,r+1):
            if a*a+b*b<=r*r and (a+b)%2==0:d.point((x+a,y+b),0)
cat=Image.new('1',(17,24))
d=ImageDraw.Draw(cat)
d.polygon([(2,0),(7,4),(10,4),(14,0),(15,8),(13,11),(11,12),(14,16),(16,21),(15,23),(1,23),(0,21),(2,16),(5,12),(2,10),(1,8)],1)
d.line((3,4,3,6),0)
d.line((13,4,13,6),0)
d.line((4,12,12,12),0)
d.line((3,19,5,16),0)
d.line((13,19,11,16),0)
cloud=Image.new('1',(28,6))
d=ImageDraw.Draw(cloud)
for x,y,z in [(0,3,25),(5,2,21),(10,1,18),(12,0,16),(13,5,27),(3,5,9)]:d.line((x,y,z,y),1)
art(moon=moon,cat=cat,cloud=cloud)
