"""Paint integrated gravel, terraced orchard loam and three low-resolution apple boughs."""
from pathlib import Path
import random
from PIL import Image,ImageDraw
import numpy as np
import orchard_plan as p
from street_palette import road_distance
ROOT=Path(__file__).resolve().parents[2]/'Assets'
def soil():
    density=64;W,H=40*density,52*density
    def tile(n):return np.asarray(Image.open(ROOT/(n+'.png')).convert('RGB'))
    grain,ward,sett,soil,green,ash=map(tile,('town/grain_road','town/east_paving','road/causeway','dirt','verge','road/frost_verge'))
    def fetch(im,u,v):return im[np.floor(v*im.shape[0]).astype(int)%im.shape[0],np.floor(u*im.shape[1]).astype(int)%im.shape[1]].astype('f4')
    def blend(a,b,t):return a+(b-a)*t[...,None]
    def ramp(t):return np.clip(t,0,1)
    out=np.zeros((H,W,3),'u1');xx=32+(np.arange(W)[None,:]+.5)/density
    for i in range(0,H,48):
        yy=-12-(i+np.arange(min(48,H-i))[:,None]+.5)/density
        U=(xx+12)/80;V=(52-yy)/80
        old=np.where((yy<-28)[...,None],fetch(grain,U,V-1),fetch(ward,U,V))
        road=np.minimum.reduce([road_distance(xx,yy,line) for line in [p.APPROACH,p.RISE,p.UPPER,p.PICK,p.INTERIOR,p.SHELTER,p.COURT]])
        road=np.minimum(road,np.maximum(abs(xx-43.57)-3.22,abs(yy+46.61)-1.77))
        moss=fetch(green,xx/2.76,-yy/2.76);dust=fetch(soil,xx/2.80,-yy/2.80)
        stone=fetch(sett,xx/2.25,-yy/2.25)*[1.07,1.00,.91]
        rim=road+.14*np.sin(2.72*xx+yy)+.13*np.sin(yy*3.81-xx*.68)+(stone[...,0]-100)*.002
        shelf=np.exp(-((np.mod(yy+42.0,5.40)-.36)/.42)**2)
        loam=blend(moss*[.87,.92,.70],dust*[.81,.72,.63],np.clip(.27+.14*np.sin(xx*.8+yy*.46)+.18*shelf,0,1))
        ruts=np.exp(-((road+.65)/.18)**2)
        crowns=blend(stone,dust*[.93,.83,.76],np.clip(.19+.38*ruts+.15*np.sin(xx*1.18-yy*.62),0,1))
        shoulder=blend(dust*[.82,.75,.63],loam,ramp((rim-.28)/.90))
        paint=blend(crowns,shoulder,ramp((rim+.18)/.87))
        # Carry old cart ruts and their precise texels across the fork-side tie-in.
        strength=ramp((xx-37)/2.8)*ramp((68-xx)/3.)*ramp((yy+58)/3)*ramp((-17-yy)/3)
        out[i:i+len(yy)]=np.uint8(np.clip(blend(old,paint,strength),0,255))
    Image.fromarray(out).save(ROOT/'town/orchard_lane.png')
def bough(seed,apples):
    rng=random.Random(seed)
    im=Image.new('RGBA',(48,36));draw=ImageDraw.Draw(im)
    colors=['#2d392e','#465237','#647239','#819240','#9da149','#b7aa4c','#d5bd65','#ebd987']
    # Shape each branch in overlapping two- and three-tone clumps. Holes between the
    # bottom twigs allow the lit apples and the deadwood to read at the normal camera size.
    lobes=[(10,20,9,9),(19,25,10,7),(30,24,9,7),(38,20,8,8),(35,13,9,8),(24,13,11,11),(14,14,8,8),(23,18,8,6)]
    for x,y,rx,ry in lobes:
        x+=rng.randrange(-2,3);y+=rng.randrange(-2,3)
        def hull(dx,dy):
            return [(x+dx+i*rx/8,y+dy+j*ry/8) for i,j in [(-8,1),(-6,-3),(-5,-6),(-1,-7),(1,-8),(4,-6),(6,-6),(6,-4),(8,-1),(7,3),(5,5),(3,5),(2,7),(-2,8),(-4,6),(-7,5)]]
        draw.polygon(hull(0,1),fill=colors[0]);draw.polygon(hull(0,0),fill=colors[2])
        for k in range(25):
            dx=rng.randrange(-rx+2,rx);dy=rng.randrange(-ry+2,ry)
            if (dx/rx)**2+(dy/ry)**2>.86:continue
            ink=3+int(dy<-1)+int(dx<-2)+rng.randrange(-1,2)
            u=x+dx;v=y+dy;draw.line([(u-1,v+1),(u,v),(u+2,v)],fill=colors[min(7,ink)])
        draw.line([(x-3,y-ry+2),(x-1,y-ry+1),(x+1,y-ry+1)],fill=colors[6])
    # Sunlit edges are stepped pixel clusters, strongest on the western side of the crown.
    for u,v in [(9,13),(14,8),(22,7),(26,5),(28,12),(34,9),(39,13),(17,18)]:
        for i in range(3):
            x=u+rng.randrange(-2,3);y=v+rng.randrange(-2,2)
            if im.getpixel((x,y))[3]:
                draw.line([(x-1,y+1),(x,y),(x+2,y)],fill=colors[6+i%2])
    palette=['#683827','#c64329','#ed5428','#f79a3d','#ffe5a2']
    for pos in [(8,21),(15,16),(18,26),(26,13),(29,24),(34,18),(39,15)][:apples]:
        x=pos[0]+rng.randrange(-2,2);y=pos[1]+rng.randrange(-2,2)
        draw.line([(x+1,y-2),(x,y)],fill=colors[0])
        draw.polygon([(x-2,y),(x+1,y-1),(x+2,y),(x+2,y+1),(x,y+3),(x-2,y+2)],fill=palette[0])
        draw.rectangle((x-1,y,x+1,y+2),fill=palette[2]);draw.point((x+1,y+2),fill=palette[1]);draw.point((x-1,y),fill=palette[4])
    return im
if __name__=='__main__':
    soil()
    flowers=Image.new('RGBA',(29,19));draw=ImageDraw.Draw(flowers)
    for x,y in [(4,10),(8,7),(12,10),(14,3),(20,7),(23,5),(17,11),(7,12)]:
        draw.line((15,18,x,y),fill='#535735',width=1)
        draw.line((x+2,y+6,x-1,y+4),fill='#8e9146',width=2)
        draw.rectangle((x-1,y,x+1,y+2),fill='#e9be63')
        draw.line((x-1,y,x+1,y),fill='#f5df96');draw.point((x,y+1),fill='#ad782c')
    flowers.save(ROOT/'town/hedge_bloom.png')
    for i,count in enumerate((6,4,2)):bough(290+i*59,count).save(ROOT/f'town/apple_bough{i}.png')

