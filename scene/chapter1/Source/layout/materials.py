"""Build the low-resolution game textures, retaining a nearest texel on magnification."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageOps
import random,math
root=Path(__file__).resolve().parents[2];out=root/'Assets/town';out.mkdir(exist_ok=True)
atlas=Image.open(root/'Reference/CivicAtlas.png').convert('RGB');W,H=atlas.size
for k,(name,size) in enumerate([('saint_face',72),('bell_bronze',96),('leaded_glass',96),('rose',80)]):
    x=k%2*W//2;y=k//2*H//2
    im=atlas.crop((x+4,y+4,x+W//2-4,y+H//2-4)).resize((size,size),Image.Resampling.BOX).quantize(40,dither=Image.Dither.NONE).convert('RGBA')
    if name=='leaded_glass':
        for v in range(size):
            for u in range(size):
                a,b,c,_=im.getpixel((u,v))
                if max(a,b,c)<62:im.putpixel((u,v),(a,b,c,0))
    im.save(out/(name+'.png'))
for name,source,dark,light in [('limestone','ashlars',(54,47,58),(210,198,168)),('courtstone','flagstone',(57,49,59),(177,153,128)),
                              ('vault','bond',(38,37,48),(137,123,111)),('shingle','wet_lip',(41,47,53),(131,124,104))]:
    tile=Image.open(root/'Assets/road'/(source+'.png')).convert('L')
    im=ImageOps.colorize(ImageOps.autocontrast(tile),dark,light).convert('RGB')
    if name=='shingle':
        rng=random.Random(79);D=ImageDraw.Draw(im)
        for i in range(315):
            x=rng.randrange(im.width);y=rng.randrange(im.height);c=rng.choice([(84,86,86),(117,115,106),(92,98,100),(58,60,61)])
            D.line((x,y,x+rng.randrange(1,4),y),fill=c)
    im.save(out/(name+'.png'))
watercolors=[(30,56,70),(40,71,84),(57,88,98),(76,107,112),(105,137,139)]
for name,mill in [('current',False),('millwater',True),('pool',True)]:
    rng=random.Random(502 if mill else 507);N=96;im=Image.new('RGB',(N,N));D=ImageDraw.Draw(im)
    for y in range(N):
        for x in range(N):
            signal=math.sin(2*math.pi*(x/N+2*y/N)+1.1*math.sin(4*math.pi*y/N))*.39+.28*math.cos(2*math.pi*(3*x/N-y/N))+.18*math.sin(2*math.pi*(4*x/N+5*y/N))
            i=0 if signal<-.43 else 1 if signal<.22 else 2 if signal<.64 else 3
            D.point((x,y),fill=watercolors[i])
    for k in range(66 if not mill else 37):
        x=rng.randrange(N);y=rng.randrange(N);length=rng.randrange(2,8)
        for j in range(length):
            xx=(x+int(j>length//2))%N;yy=(y+j)%N;D.point((xx,yy),fill=watercolors[3+k%2])
    im.save(out/(name+'.png'))


from paint_setts import paint
paint(out/'abbey_setts.png',True)
paint(out/'courtstone.png',False)
carving=Image.open(out/'rose.png').convert('RGBA')
for y in range(carving.height):
    for x in range(carving.width):
        if ((x+.5)/carving.width-.5)**2+((y+.5)/carving.height-.5)**2>.488**2:
            carving.putpixel((x,y),(0,0,0,0))
carving.save(out/'rose.png')
# Short downstream streaks separated by broad quiet runs.
for name in ('current','millwater'):
    rng=random.Random(14 if name=='current' else 95)
    n=96;tile=Image.new('RGB',(n,n),(43,73,84));draw=ImageDraw.Draw(tile)
    for i in range(680):
        x=rng.randint(0,n-1);y=rng.randint(0,n-1);l=rng.randint(2,13);col=rng.choice([(43,72,83),(41,70,81),(46,76,87),(48,78,88),(52,83,93),(61,91,99)])
        if i>645:col=(90,123,127) if i%4 else (114,143,140)
        width=1 if i>600 else rng.randint(1,3)
        for j in range(l):
            bend=round(.65*math.sin((y+j)*.13+x*.10))
            for k in range(width):draw.point(((x+bend+k)%n,(y+j)%n),fill=col)
    tile.save(out/(name+'.png'))

# Water breaks into uneven tongues where the bed steepens, then re-joins the pool.
rng=random.Random(8673);im=Image.new('RGB',(128,96));D=ImageDraw.Draw(im)
for j in range(96):
    for i in range(128):
        u=i/128;v=j/96
        drift=math.sin(math.tau*(v+u))*.29+math.sin(math.tau*(2*v-u))*.13
        q=math.sin(math.tau*4*u+drift)+.5*math.sin(math.tau*(7*u+v)+drift)+.36*math.cos(math.tau*(2*v+u))
        k=0 if q<-.88 else 1 if q<-.05 else 2 if q<.83 else 3
        D.point((i,j),fill=[(43,75,84),(49,83,91),(60,94,101),(74,106,111)][k])
for i in range(195):
    x=rng.randrange(128);y=rng.randrange(96);l=rng.randint(2,12)
    c=rng.choice([(77,112,118),(91,123,127),(110,140,141),(130,154,152)])
    for j in range(l):
        dx=round(1.05*math.sin((y+j)*.11+x*.09))
        D.point(((x+dx)%128,(y+j)%96),fill=c)
im.save(out/'rapids.png')
im=Image.new('RGBA',(72,64),(0,0,0,0));D=ImageDraw.Draw(im)
for k in range(33):
    x=rng.uniform(12,59);y=rng.randrange(64);l=rng.randrange(3,10)
    for j in range(l):
        t=y+j;xx=int(x+2.3*math.sin(t/64*math.tau+x*.16));col=rng.choice([(134,164,163,255),(117,151,154,255),(103,132,137,255)])
        D.point((xx,t%64),fill=col)
im.save(out/'foamline.png')
im=Image.new('RGBA',(37,30));D=ImageDraw.Draw(im)
for j in range(28):
    x=rng.randint(5,31);tx=x+rng.randint(-8,8);ty=rng.randint(2,20)
    D.line([(x,29),(x+(tx-x)//3,19),(tx,ty)],fill=rng.choice([(97,97,63,255),(142,129,77,255),(123,114,76,255),(67,73,50,255)]),width=1)
im.save(out/'sedge.png')
