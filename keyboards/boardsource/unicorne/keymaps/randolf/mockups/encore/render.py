"""Run with ../../tools/.venv/bin/python render.py to rebuild all assets."""
import struct, subprocess, sys, tempfile, os
from PIL import Image
from art import HERE, N, frame

os.chdir(HERE)
subprocess.run([sys.executable, 'art.py'], check=True)
with tempfile.TemporaryDirectory() as tmp:
    exe = tmp + '/encore'
    subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-fsanitize=address,undefined',
                    'main.c','-o',exe],check=True)
    raw = subprocess.check_output([exe])
assert len(raw)==(N+1)*512 and raw[:512]==raw[-512:]
off, on, bezel = (14,16,22),(215,235,255),(40,42,48)
frames, native = [], []
sheet = Image.new('RGB',(10*102,4*390),bezel)
for i in range(N):
    rows = struct.unpack_from('<128I',raw,512*i)
    pixels = [row>>x & 1 for row in rows for x in range(32)]
    assert bytes(p*255 for p in pixels)==frame(i).tobytes()
    im = Image.new('RGB',(32,128),off)
    big = Image.new('RGB',(176,656),bezel)
    big.paste(off,(8,8,168,648))
    for j,p in enumerate(pixels):
        if p:
            x,y = j%32,j//32
            im.putpixel((x,y),on)
            big.paste(on,(8+x*5,8+y*5,12+x*5,12+y*5))
    if i%4==0:
        sheet.paste(im.resize((96,384),0),(3+i//4%10*102,3+i//40*390))
    native.append(im)
    frames.append(big)
sheet.save('sheet.png')
atlas = Image.new('RGB',(32*16,128*10))
for i, im in enumerate(native):
    atlas.paste(im,(i%16*32,i//16*128))
atlas.save('atlas.png')
art = Image.new('L',(340,256))
for i in range(20):
    art.paste(frame(i*8),(34*(i%10),128*(i//10)))
art.resize((1020,768),0).save('art.png')
for name,seq in [('encore',frames),('native',native)]:
    seq[0].save(name+'.gif',save_all=True,append_images=seq[1:],duration=50,loop=0)
print(N,'frames verified against source, including wrap')
