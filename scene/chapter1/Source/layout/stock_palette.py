"""Paint the stone yard into the surveyed east-bank surface with incoming materials at its perimeter."""
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from street_palette import road_distance
import stock_plan as s
ROOT=Path(__file__).resolve().parents[2]/'Assets'
def bake():
    width,height=2688,3328
    names=('town/east_paving','town/orchard_lane','road/causeway','setts','dirt','verge','road/gneiss','road/wet_lip','road/frost_verge')
    tiles={k:np.asarray(Image.open(ROOT/(k+'.png')).convert('RGB')) for k in names}
    def tex(k,u,v):
        im=tiles[k];return im[np.floor(v*im.shape[0]).astype(int)%im.shape[0],np.floor(u*im.shape[1]).astype(int)%im.shape[1]].astype('f4')
    def merge(a,b,t):return a+(b-a)*t[...,None]
    sat=lambda v:np.clip(v,0,1)
    xx=28+(np.arange(width)[None,:]+.5)/64
    out=np.zeros((height,width,3),'u1')
    for row in range(0,height,48):
        yy=24-(np.arange(row,min(height,row+48))[:,None]+.5)/64
        old=tex('town/east_paving',(xx+12)/80,(52-yy)/80)
        orchard=tex('town/orchard_lane',(xx-32)/40,(-12-yy)/52)
        old=np.where(((yy<-16)&(xx>=34))[...,None],orchard,old)
        dist=np.minimum.reduce([road_distance(xx,yy,[v[:3] for v in path]) for path in [*s.ROADS.values(),s.YARD,s.COOPER,s.GATE_YARD]])
        import north_plan
        spur=road_distance(xx,yy,[(x,y,1.16) for x,y,z in north_plan.store[9:14]])
        dist=np.minimum(dist,spur)
        court=np.maximum(abs(xx-43.45)-6.17,abs(yy-1.75)-3.58)
        dist=np.minimum(dist,court)
        sett=tex('setts',xx/2.13,-yy/2.13);flag=tex('road/causeway',xx/2.55,-yy/2.55)
        step=sat((yy+12.)/11)
        mortar=(.765+.105*np.sin(.64*xx+.42*yy)+.047*np.sin(2.37*yy-.55*xx))
        paved=merge(flag*[1.04,.995,.94],sett*[1.04,.97,.91],sat(mortar)*step)
        dirt=tex('dirt',xx/2.83,-yy/2.83)*[.86,.79,.69];grass=tex('verge',xx/2.76,-yy/2.76)*[.81,.86,.72]
        edge=dist+.19*np.sin(2.3*xx-.23*yy)+.13*np.sin(2.18*yy+xx*.82)+(sett[...,0]-90)*.002
        shoulder=merge(dirt,grass,sat((edge-.21)/1.10))
        lane=merge(paved,shoulder,sat((edge+.21)/.84))
        # Outside the gate the road sits on a narrow rock spur; strata follow the bluff in world space.
        cliff=59.24+.63*np.sin((yy+22.)*.34)+.24*np.cos((yy+18.)*.79)
        t=xx-cliff
        mask=sat((yy+26)/3)*sat((-6.9-yy)/3.2)*sat((xx-cliff+.34)/1.51)*sat((67.-xx)/1.99)
        rock=tex('road/gneiss',yy/2.17,(t*.92+.19*np.sin(yy*.43))/1.95)
        damp=tex('road/wet_lip',yy/2.50,(t-.19*np.sin(yy*.51))/2.44)
        moss=tex('road/frost_verge',xx/2.93,-yy/2.93)*[.80,.85,.84]
        rocky=merge(rock,damp,sat((t-2.)/2.1)*.71)
        rocky=merge(rocky,moss,sat((.27+np.cos(t*4.7+yy*.65)*.45))*.50)
        lane=merge(lane,rocky,mask)
        floor_edge=np.where(yy<-16,34.,30.)
        weight=sat((xx-floor_edge)/2.45)*sat((68.-xx)/2.4)*sat((yy+26.)/1.58)*sat((22.08-yy)/2.13)
        weight*=1.-sat((yy-11.55)/.67)*sat((22.08-yy)/.90)*sat((40.23-xx)/2.03)
        out[row:row+len(yy)]=np.uint8(np.clip(merge(old,lane,weight),0,255))
    Image.fromarray(out).save(ROOT/'town/east_street.png',compress_level=3)
def slate():
    # Staggered slate courses; broken toes, iron nails and lichen sit in the drawn texture.
    import random
    rng=random.Random(1992);w,h=64,48;im=Image.new('RGB',(w,h),'#2c2c37');d=ImageDraw.Draw(im)
    for j in range(-1,5):
        for k in range(-1,5):
            x=k*16+(j%2)*8;y=j*12;f=rng.randrange(-8,10)
            tone=tuple(a+f for a in (80,82,101));rad=rng.randrange(2,5)
            d.polygon([(x,y+1),(x+14,y+1),(x+14,y+9),(x+12,y+11),(x+2,y+11),(x,y+9)],fill=tone)
            d.line((x+1,y+9,x+3,y+10,x+11,y+10),fill=(105+f,107+f,124+f))
            d.line((x+3,y+3,x+4+rad,y+2),fill=(92+f,94+f,115+f));d.point((x+8,y+2),fill='#34323a')
            if (j+2*k)%4==0:d.line((x+10,y+6,x+12,y+5),fill='#968b66')
    im.save(ROOT/'town/store_slate.png')
def endgrain():
    import math
    im=Image.new('RGB',(32,32),'#6e4830');d=ImageDraw.Draw(im)
    for j,col in enumerate(['#a37b4c','#b38b53','#967044','#c19960','#a17d4e','#cfa96e','#af854f']):
        r=14-j*1.79
        ps=[]
        for i in range(28):
            ang=math.tau*i/28;v=r+.31*math.sin(3*ang+.38*j)
            ps.append((15.5+v*math.cos(ang),15.9+v*.93*math.sin(ang)))
        d.polygon(ps,fill=col)
    d.line([(5,7),(8,10),(9,10),(12,14)],fill='#60452e')
    d.line([(27,22),(23,21),(20,19)],fill='#795b37')
    im.save(ROOT/'town/log_end.png')
if __name__=='__main__':bake();slate();endgrain()

