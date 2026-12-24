"""Tileable hand-shaped pixel setts with short broken highlights and recessed joints."""
from PIL import Image,ImageDraw
import random, math
def paint(path,abbey):
    rng=random.Random(2110 if abbey else 2259);W=96;H=96;rows=8 if abbey else 7
    im=Image.new('RGB',(W,H),(70,65,66) if abbey else (77,65,64));d=ImageDraw.Draw(im)
    tones=[(116,107,111),(135,120,113),(123,117,118),(149,133,119),(108,109,109),(128,117,111)] if abbey else [(133,113,102),(143,123,107),(149,132,114),(125,109,104),(142,124,119),(123,111,108)]
    for j in range(rows):
        by=round(j*H/rows);h=round((j+1)*H/rows)-by
        widths=[rng.randint(12,22) for i in range(6)];total=sum(widths)
        x=-(j%2)*8
        for i,w in enumerate(widths):
            ww=round(sum(widths[:i+1])*W/total)-round(sum(widths[:i])*W/total);z=rng.choice(tones)
            cut=rng.randrange(1,4);ch=rng.randrange(1,4);bright=tuple(min(255,v+21) for v in z);dark=tuple(v-17 for v in z)
            pts=[(1,2+cut),(cut+1,1),(ww-3,1),(ww-1,3),(ww-2,h-ch),(ww-ch-2,h-1),(3,h-2),(1,h-4)]
            flecks=[(rng.randint(3,max(3,ww-5)),rng.randrange(3,h-3),rng.choice([-10,-7,7,11]),rng.randint(1,3)) for k in range(rng.randint(2,5))]
            for off in (-W,0,W):
                xx=x+off
                d.polygon([(xx+u,by+v) for u,v in pts],fill=z)
                d.line((xx+cut+1,by+1,xx+ww-5,by+1),fill=bright)
                d.line((xx+2,by+2+cut,xx+2,by+h-5),fill=tuple(v+8 for v in z))
                d.line((xx+4,by+h-3,xx+ww-ch-3,by+h-2),fill=dark)
                for u,v,a,l in flecks:d.line((xx+u,by+v,xx+u+l,by+v),fill=tuple(q+a for q in z))
                if (i+3*j)%11==0:
                    d.line([(xx+ww-5,by+2),(xx+ww-7,by+4),(xx+ww-7,by+7)],fill=dark)
            x+=ww
    im.save(path)

