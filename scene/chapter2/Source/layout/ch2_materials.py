"""Repeatable pixel paintings for the winter canyon, authored at their delivery resolution."""
import math
import random
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parents[2] / 'Assets' / 'textures'
LARGE = {'cliff_granite', 'snow_cobble', 'fortress_stone'}


class Tile:
    def __init__(self, size, base):
        self.size = size
        self.image = Image.new('RGB', (size, size), '#' + base)
        self.draw = ImageDraw.Draw(self.image)

    def stroke(self, points, ink, width=0):
        """Wrap the brush itself at the tile edge, including highlight and shadow passes."""
        n = self.size
        xs, ys = zip(*points)
        for dx in range(-math.floor((max(xs)+width)/n), 1-math.floor((min(xs)-width)/n)):
            for dy in range(-math.floor((max(ys)+width)/n), 1-math.floor((min(ys)-width)/n)):
                pts = [(round(x+dx*n), round(y+dy*n)) for x,y in points]
                if width:
                    self.draw.line(pts, fill='#'+ink, width=width)
                else:
                    self.draw.polygon(pts, fill='#'+ink)

    def chips(self, rng, count, colors, span=(1,4)):
        for _ in range(count):
            x,y = rng.randrange(self.size),rng.randrange(self.size)
            self.stroke([(x,y),(x+rng.randint(*span),y-rng.choice((0,0,1)))], rng.choice(colors), 1)


def ribbon_field(n):
    y,x=np.mgrid[:n,:n]*(2*math.pi/n)
    return x,y


def snow(t,r):
    x,y=ribbon_field(t.size)
    bends=y*3 + 1.28*np.sin(x+y)+.53*np.cos(2*x-y)+.19*np.sin(5*x+2*y)
    drift=np.cos(bends)+.29*np.sin(y-x)+.15*np.cos(3*x-2*y)
    pal=np.array([list(bytes.fromhex(h)) for h in
        ('72899f','8ca8bc','a5bdcc','b9ceda','cbdce3','d8e7ea','e7eff0')],dtype='uint8')
    t.image=Image.fromarray(pal[np.digitize(drift,[-1.14,-.75,-.29,.15,.70,1.13])])
    t.draw=ImageDraw.Draw(t.image)
    for _ in range(t.size*2):
        px,py=r.randrange(t.size),r.randrange(t.size)
        length=r.randrange(2,13)
        t.stroke([(px,py),(px+length//2,py),(px+length,py-1)],r.choice(('c2d4de','dbe8ed','b1c8d6')),1)


def masonry(t,r,kind):
    n=t.size
    courses={'fortress_stone':16,'snow_cobble':10,'stone_step':11,'ancient_stone':22,'slate_roof':8}
    spacing=courses[kind]
    rows=round(n/spacing)
    palette={
        'fortress_stone':'586772 65737b 738088 596b79 697887 737c87 506270',
        'snow_cobble':'8c9eaa 9fb0ba 8296a6 aebdc3 94a8b4 788f9f',
        'stone_step':'8496a3 728797 97a8b2 9ca9ad 657d8c',
        'ancient_stone':'536768 607575 687c7c 586a70 6d7f82 697983',
        'slate_roof':'2e4256 36495b 405568 48596a 38495e' }[kind].split()
    for row in range(rows):
        y=round(row*n/rows);h=round((row+1)*n/rows)-y
        count=round(n/({'fortress_stone':32,'snow_cobble':16,'stone_step':45,'ancient_stone':38,'slate_roof':15}[kind]))
        shift=r.randrange(round(n/count))
        walls=[round(i*n/count)+(r.randint(-3,3) if i else 0) for i in range(count)]+[n]
        for left,right in zip(walls,walls[1:]):
            a=left+shift+1;b=right+shift-1;w=b-a
            clip=r.choice((1,1,2,3))
            body=r.choice(palette)
            shape=[(a+clip,y+1),(b-2,y+1),(b,y+3),(b,y+h-3),(b-2,y+h-1),(a+2,y+h-1),(a,y+h-3),(a,y+3)]
            t.stroke(shape,body)
            t.stroke([(a,y+3),(a+clip,y+1),(b-3,y+1)],'a0adb0' if kind!='slate_roof' else '728497',1)
            t.stroke([(a+3,y+h-2),(b-2,y+h-2),(b,y+h-4)],'485a67' if kind!='slate_roof' else '263646',1)
            for _ in range(max(2,w//5)):
                xx=a+r.randint(1,max(2,w-5));yy=y+r.randint(2,h-3)
                t.stroke([(xx,yy),(min(b-1,xx+r.randint(1,6)),yy)],r.choice(palette),1)
            if r.random()<.38:
                xx=a+r.randint(3,max(4,w-5));base=y+2
                t.stroke([(xx,base),(xx-2,base+3),(xx+1,base+4),(xx,base+6)],'465966',1)
            chance={'snow_cobble':.84,'stone_step':.77,'slate_roof':.31,'ancient_stone':.39,'fortress_stone':.29}[kind]
            if r.random()<chance:
                nw=r.randint(max(3,w//4),max(4,w-2)); px=a+r.randint(0,max(0,w-nw))
                lip=r.choice((2,2,3,4))
                t.stroke([(px,y+1),(px+nw,y+1),(px+nw-2,y+lip),(px+nw*.6,y+lip),(px+nw*.48,y+lip+2),(px+2,y+lip)],'91aebf')
                t.stroke([(px,y),(px+nw,y),(px+nw-3,y+2),(px+nw*.45,y+2),(px+2,y+lip-1)],r.choice(('c6d9df','dbe6e7','b9d1db')))
            if kind=='ancient_stone' and r.random()<.65:
                cx=a+w//2;cy=y+h//2
                rune=r.choice([[(0,-5),(0,5),(0,-2),(4,-5)], [(-4,0),(0,-4),(4,0),(0,4),(-4,0)], [(-3,-4),(3,-1),(-3,2),(3,5)],[(0,-6),(0,5),(-4,1),(0,-2),(3,1)]])
                t.stroke([(cx+x+1,cy+v+1) for x,v in rune],'91ada7',1)
                t.stroke([(cx+x,cy+v) for x,v in rune],'324d54',2)
                for _ in range(4):
                    xx=a+r.randrange(max(1,w-2)); yy=y+h-r.randrange(2,5)
                    t.stroke([(xx,yy),(xx+3,yy-1)],r.choice(('81998a','647e72','91a598')),1)
    if kind=='snow_cobble':
        overlay=Tile(n,'cadce4');snow(overlay,r)
        x,y=ribbon_field(n)
        drift=.77*np.cos(2*x+y)+.71*np.sin(x-3*y)+.31*np.cos(4*x+3*y)+.18*np.sin(8*x-y)
        t.image.paste(overlay.image, mask=Image.fromarray(np.select([drift>.96,drift>.68,drift>.41],[241,179,85],0).astype('uint8')))
        t.draw=ImageDraw.Draw(t.image)


def granite(t,r):
    n=t.size;x,y=ribbon_field(n)
    bedding=y*13+1.34*np.sin(x*2)+.66*np.sin(5*x+y)+.50*np.cos(x-y)+.21*np.sin(12*x+2*y)
    joints=np.cos(7*x-.6*y+.69*np.sin(2*x+3*y))
    value=np.sin(bedding)*.48+np.cos(3*x-y)*.26+np.sin(8*x+2*y)*.21+joints*.19
    pal=np.array([list(bytes.fromhex(h)) for h in ('293b4f','394b5e','47596b','536677','637482','70818c','8697a0')],dtype='uint8')
    t.image=Image.fromarray(pal[np.digitize(value,[-.77,-.48,-.20,.13,.45,.74])]);t.draw=ImageDraw.Draw(t.image)
    for i in range(640):
        a,b=r.randrange(n),r.randrange(n);w=r.randint(6,43)
        pts=[(a,b),(a+w*.23,b-2),(a+w*.62,b-2),(a+w*.76,b-4),(a+w,b-4)]
        t.stroke(pts,r.choice(('344754','435767','81919a','6f808a')),1)
        if i%6==0:
            t.stroke([(u,v-1) for u,v in pts[1:]],'a3b6c1',2)
            t.stroke([(u,v-2) for u,v in pts[2:]],'c9dae0',1)
        if i%7==0:t.stroke([(a,b),(a-2,b+7),(a+2,b+10),(a,b+16)],'324453',2)
    t.chips(r,840,['546c7c','93a5af','3e5465'])


def ice(t,r,kind):
    n=t.size;Y,X=np.mgrid[:n,:n];x,y=ribbon_field(n)
    if kind=='glacier_ice':
        sites=[(i*32+r.randrange(5,27),j*32+r.randrange(5,27)) for i in range(n//32) for j in range(n//32)]
        d=np.array([np.hypot((X-a+n/2)%n-n/2,(Y-b+n/2)%n-n/2) for a,b in sites])
        near=np.partition(d,1,axis=0);gap=near[1]-near[0];v=np.argmin(d,axis=0)%6
        palette=['4394ac','67aebf','8bc6d1','74bcca','a7d8de','6baabc']
        base=np.asarray([list(bytes.fromhex(h)) for h in palette],dtype='uint8')[v]
        base[gap<3.5]=[178,224,228];base[gap<1.35]=[65,127,150];base[gap<.52]=[220,241,237]
        t.image=Image.fromarray(base);t.draw=ImageDraw.Draw(t.image)
        for _ in range(62):
            a,b=r.randrange(n),r.randrange(n)
            pts=[(a,b),(a+4,b+5),(a+9,b+7),(a+14,b+13),(a+14,b+16)]
            t.stroke(pts,'aadce1',1);t.stroke(pts[2:4],'deeeeb',1)
    elif kind=='icicle_crystal':
        val=np.cos(x*17+np.sin(y)*.8)+.47*np.cos(7*x-y)+.23*np.sin(3*y)+.25*np.cos(38*x)
        pal=['427a96','548ba8','65a7bc','84bfcd','a2d3dc','c7e8e8','e1f4ef']
        pix=np.array([list(bytes.fromhex(h)) for h in pal],dtype='uint8')[np.digitize(val,[-1.20,-.74,-.30,.14,.66,1.23])]
        t.image=Image.fromarray(pix);t.draw=ImageDraw.Draw(t.image)
    for i in range(540 if kind!='glacier_ice' else 90):
        a,b=r.randrange(n),r.randrange(n);l=r.randint(2,28);j=r.choice((-2,-1,1,2))
        pts=[(a,b),(a+l//3,b),(a+l//3+2,b+j),(a+l,b+j)]
        if kind in ('frozen_falls','icicle_crystal'):pts=[(v,u) for u,v in pts]
        shades={'glacier_water':'256b81 317f91 4592a0 59a6ae 80bfc1 19465e',
                'frozen_falls':'3d83a0 5da8be 84c9d5 b8e3e5 d3eae7',
                'icicle_crystal':'92c8d4 b3dfe2 dcf0ec','glacier_ice':'91c8d2 b4dbde 7db5c5'}[kind].split()
        t.stroke(pts,r.choice(shades),r.choice((1,1,1,2)))


def timber(t,r):
    for row in range(16):
        y=row*16
        t.stroke([(0,y+1),(255,y+1),(255,y+14),(0,y+14)],r.choice('674d40 765747 62493e 785c49 715441'.split()))
        for _ in range(39):
            x=r.randrange(256);b=y+r.randint(2,14);l=r.randint(4,34)
            t.stroke([(x,b),(x+l*.3,b),(x+l*.52,b-1),(x+l,b-1)],r.choice(('493b37','8d6c52','a28161','6e5141')),1)
        x=r.randrange(24,226)
        for radius in (9,6,3):
            t.draw.ellipse((x-radius,y+8-radius//3,x+radius,y+8+radius//3),outline='#564339')
        t.stroke([(x-18,y+6),(x-9,y+4),(x-3,y+3)],'aa8869',1)
        t.stroke([(x+30,y),(x+65,y),(x+60,y+2),(x+39,y+2)],'a5b9bf')


def textiles(t,r,flag):
    n=t.size;x,y=ribbon_field(n);bands=np.cos(x*(9 if flag else 5)+.32*np.sin(y*3))+.29*np.sin(2*y+x)
    pal=('562a39','73303c','873944','9a4650','ae5559') if flag else ('242b37','32303a','48303a','65343f','783c47')
    t.image=Image.fromarray(np.array([list(bytes.fromhex(h)) for h in pal],dtype='uint8')[np.digitize(bands,[-.82,-.25,.33,.88])])
    t.draw=ImageDraw.Draw(t.image)
    for u in range(0,n,32):
        t.stroke([(u,0),(u,255)],'523443' if flag else '221e29',2)
        for yy in range(r.randrange(3),n,6):t.stroke([(u+1,yy),(u+2,yy+2)],'ac8070' if flag else '937067',1)
    if flag:
        # Eight heraldic repeats across, four down. One pennon samples one badge.
        mask=Image.new('L',(n,n),255);md=ImageDraw.Draw(mask)
        for y0 in range(0,n,64):
            for x0 in range(0,n,32):
                for s in (-1,1):
                    pts=[(16,31),(16+2*s,23),(16+8*s,18),(16+11*s,11),(16+10*s,23),(16+4*s,29)]
                    t.stroke([(x0+a,y0+b) for a,b in pts],'d5b38c')
                t.stroke([(x0+16,y0+13),(x0+18,y0+21),(x0+16,y0+39),(x0+14,y0+23)],'e4caa7')
                for a in (1,29):t.stroke([(x0+a,y0),(x0+a,y0+56)],'bf9372',1)
                for a in range(0,32,4):
                    h=r.randint(2,11);md.polygon([(x0+a,63+y0),(x0+a+2,63+y0-h),(x0+a+4,63+y0)],fill=0)
        t.image.putalpha(mask)
    else:
        for _ in range(92):
            a,b=r.randrange(n),r.randrange(n);w=r.randint(2,12)
            t.stroke([(a,b),(a+w,b-1),(a+w-3,b+1)],r.choice(('8d878a','666d78','a5b5bd')))
        t.chips(r,450,['6a4249','36323e','81545b'],(1,2))


def slate_scales(t,r):
    for row in range(-1,26):
        y=row*10
        for x in range(-(row%2)*8,256,16):
            a=x+r.choice((0,0,1))
            pts=[(a,y),(a+15,y),(a+15,y+6),(a+10,y+10),(a+6,y+10),(a,y+6)]
            t.stroke(pts,r.choice('415060 4b5b68 536472 3d4c5b 46596a'.split()))
            t.stroke(pts[2:],'2d3c4b',1);t.stroke([(a+2,y+6),(a+6,y+8),(a+10,y+8)],'778997',1)
            if r.random()<.30:
                t.stroke([(a+1,y+4),(a+5,y+5),(a+10,y+6),(a+8,y+8),(a+4,y+7)],r.choice(('b2c9d3','90aabb','d0dee0')))


def warm(t,r,window):
    n=t.size;Y,X=np.mgrid[:n,:n]
    if window:
        xx=X%12;yy=Y%22
        glow=np.exp(-((xx-5.5)/5.5)**2-((yy-14)/12)**2)+.11*np.sin(2*math.pi*Y/n)
        pal=['94533b','b66a40','d28042','e39a4b','edb45c','f4ce7d']
        pix=np.array([list(bytes.fromhex(h)) for h in pal],dtype='uint8')[np.digitize(glow,[.12,.31,.52,.71,.86])]
        pix[(xx==0)|(yy==0)]=[45,48,53];pix[(xx==1)|(yy==1)]=[90,68,59]
    else:
        x,y=ribbon_field(n)
        vein=np.abs(np.sin(4*x+np.sin(3*y)+.7*np.cos(4*x-y))+.4*np.sin(10*y+x))
        val=(np.cos(y*3+x*2)+np.sin(6*x-2*y))*.23+np.clip(1-vein*5,0,1)*.90
        pal=['262431','312930','423038','643c39','8a4c3a','c47242','e6a45c']
        pix=np.array([list(bytes.fromhex(h)) for h in pal],dtype='uint8')[np.digitize(val,[-.29,-.07,.19,.42,.67,.89])]
    t.image=Image.fromarray(pix);t.draw=ImageDraw.Draw(t.image)


def needles(t,r):
    im=Image.new('RGBA',(256,256));d=ImageDraw.Draw(im)
    # A transparent spray mosaic. The bough cards have their own profiled silhouettes.
    for by in range(0,256,32):
        for bx in range(0,256,32):
            for j in range(13):
                xx=bx+16+(j%2);y=by+2+j*2;w=(1-j/15)*12
                for sg in (-1,1):
                    end=(int(xx+sg*w*r.uniform(.70,1.1)),int(y+r.randrange(3,8)))
                    d.polygon([(xx,y-2),end,(xx+sg*2,y+4)], fill=r.choice(('#25464c','#32595a','#416766','#26474d')))
                    d.line([(xx+sg*2,y),end], fill=r.choice(('#719091','#93a8a6','#597a79')))
                    if j%3==0:d.line([(xx,y-1),(int(xx+sg*w*.63),y+1)],fill='#b4c8cb',width=2)
            d.line((bx+16,by+1,bx+16,by+28),fill='#607375')
    t.image=im


def mist(t,r):
    x,y=ribbon_field(t.size)
    flow=np.cos(2*y+1.2*np.sin(x)+.54*np.cos(x-y))+.44*np.cos(3*x+2*y)+.22*np.cos(4*y-2*x)
    alpha=np.clip(56+37*flow,3,124).astype('uint8')
    pix=np.zeros((t.size,t.size,4),dtype='uint8')
    for i,base in enumerate((147,179,195)):pix[:,:,i]=base+np.rint(flow*6).astype('int16')
    pix[:,:,3]=alpha;t.image=Image.fromarray(pix)


def pine_portrait(variant):
    """Paint overlapping sprays back to front. Each card has a solid, ground-touching root."""
    rng=random.Random(3119+variant*247)
    im=Image.new('RGBA',(128,192))
    d=ImageDraw.Draw(im)
    bark=['#394b52','#556466','#7c807a','#a2a09a']
    shadow=['#182e36','#223d43','#2d4a50','#3c5a60']
    needles=['#274749','#345651','#466763','#68857b']
    snow=['#748e9e','#91aabb','#afc4ce','#cadbdc','#e3edeb','#eff3ee']
    def poly(points,color):
        d.polygon([(round(x),round(y)) for x,y in points],fill=color)
    def spine(y):
        return 63+(variant-1)*(1-y/192)**2*9+2*math.sin(y/67+variant)
    poly([(spine(3),3),(spine(175)-3,176),(55,191),(69,191),(spine(183)+2,182)],bark[0])
    for y in range(7,191,5):
        x=spine(y)
        d.line((int(x),y,int(x-1),min(191,y+8)),fill=bark[1+y%3],width=1+(y>120))
    for tier in reversed(range(15)):
        t=tier/14
        y=8+151*t
        radius=3+52*t**(.77+variant*.08)*(1-.09*t)
        branches=[]
        for j in range(9):
            a=2*math.pi*(j/9+tier*.287+variant*.12)+rng.uniform(-.13,.13)
            length=radius*rng.uniform(.77,1.14)
            branches.append((math.sin(a),math.cos(a)*length,length))
        for depth,dx,length in sorted(branches):
            x=spine(y)
            drop=length*(.20+.13*(depth+1))+1
            end=(x+dx,y+drop+depth*length*.12)
            def point(f):
                return x+dx*f,y+(end[1]-y)*(.48*f+.52*f*f)
            width=max(1.0,(2.1+length*.13)*(.83+.18*depth))
            mid=point(.57)
            poly([(x,y-1),(mid[0],mid[1]-width*.48),end,
                  (end[0]-.05*dx,end[1]+width*.7),(mid[0],mid[1]+width),(x,y+2)],shadow[1+(depth>.1)])
            for k in range(1,10):
                f=k/10
                bx,by=point(f)
                s=width*(.5+.84*math.sin(math.pi*f))*rng.uniform(.85,1.25)
                spread=math.copysign(1,dx)*(1+abs(dx)/length)*s*.73
                poly([(bx-spread*.8,by-2),(bx+spread*.42,by),(bx+spread,by+s*.48),
                      (bx+spread*.71,by+s*.37),(bx+spread*.88,by+s*1.40),
                      (bx+spread*.12,by+s*.77),(bx,by+s*1.13)],rng.choice(shadow if depth<-.35 else needles))
                if rng.random()<.77-.30*f:
                    sy=by-.45*s
                    tag=max(0,min(4,round(2.1-depth*.35-dx/length*.85+rng.uniform(-.9,.9))))
                    poly([(bx-spread*.75,sy),(bx,sy-.34*s),(bx+spread*.63,sy+.35*s),
                          (bx+spread*.28,sy+.48*s),(bx+spread*.45,sy+.80*s),
                          (bx-.20*spread,sy+.55*s)],snow[tag])
                    if tag>=2 and rng.random()<.64:
                        d.line((round(bx-spread*.45),round(sy),round(bx),round(sy-.22*s)),fill=rng.choice(snow[4:]))
    for y in range(2,17):
        x=spine(y)
        d.line((int(x),y,int(x-1-(y%4==0)),y+1),fill=snow[4 if y%4 else 5])
    return im.resize((256,384),Image.Resampling.NEAREST)


def ridge_portrait(width,height,seed,valley=False):
    """Periodic alpine relief projected onto a panorama. Broken ribs separate snow bowls."""
    rng=np.random.default_rng(seed)
    w,h=width//2,height//2
    x=np.arange(w)*1024/w
    z=np.linspace(0,225,248)[:,None]
    xx=np.broadcast_to(x,(len(z),w))
    im=np.zeros((h,w,4),'uint8')
    for bank in range(3):
        terrain=np.zeros_like(xx)
        for j in range(13):
            peak_x=(j+rng.uniform(-.31,.31))*1024/13
            peak_z=rng.uniform(72,177)
            dx=(xx-peak_x+512)%1024-512
            dz=(z-peak_z)*rng.uniform(.75,1.18)
            az=np.arctan2(dz,dx)
            phase=rng.uniform(0,math.tau,4)
            radial=np.hypot(dx,dz)
            ribs=(.99+.17*np.cos(3*az+phase[0])+.10*np.cos(5*az+phase[1])+
                  .08*abs(np.sin(6*az+radial*.009+phase[2]))+
                  .055*np.cos(10*az+radial*.012+phase[3]))
            amplitude=rng.uniform(100,170)*(1-bank*.16)
            shoulder=np.maximum(0,1-radial*ribs/rng.uniform(83,130))
            terrain=np.maximum(terrain,amplitude*shoulder**1.18)
        coarse=np.sin(xx*math.tau/128+z*.044)+.61*np.sin(xx*math.tau/61-z*.071)
        striae=np.sin(xx*math.tau/32+z*.13+coarse)+.55*np.cos(xx*math.tau/13-z*.17)
        terrain+=coarse*2.8+striae*1.28+.40*np.sin(xx*math.tau/7+z*.37)
        dz,dx=np.gradient(terrain,225/(len(z)-1),1024/w)
        length=np.sqrt(dx*dx+dz*dz+1)
        light=np.clip((.68*dx-.31*dz+.66)/length,-.48,1)
        elevation=np.clip(terrain/155,0,1)
        cornice=1/length+.13*elevation+.048*striae+.038*coarse+.04*light
        snow=np.clip((cornice-(.55+bank*.018))*8,0,1)
        if valley:snow*=.79
        rocklight=np.clip(.38+.44*light+.04*striae,0,1)
        snowlight=np.clip(.50+.49*light+.03*striae,0,1)
        rocklo=np.array((48,70,95))+np.array((11,14,18))*(2-bank)
        rockhi=np.array((130,151,169))
        snowlo=np.array((97,125,152))+6*(2-bank)
        snowhi=np.array((216,228,232))-3*bank
        rock=rocklo+(rockhi-rocklo)*rocklight[:,:,None]
        powder=snowlo+(snowhi-snowlo)*snowlight[:,:,None]
        rgb=rock*(1-snow[:,:,None])+powder*snow[:,:,None]
        haze=.14*(2-bank)+.13*(z/225)
        rgb=np.uint8(np.clip(np.round((rgb*(1-haze[:,:,None])+np.array((140,161,180))*haze[:,:,None])/3)*3,0,255))
        # Orthographic crest-to-toe projection with a front-to-back depth buffer.
        level=(.83,.99,1.18)[bank]
        projection=np.rint(h*(level-(terrain+(z-100)*.09)/(218 if not valley else 234))).astype(int)
        horizon=np.full(w,h,'i')
        for j in range(len(z)):
            y=np.clip(projection[j],0,h)
            for dy in range(int(np.maximum(horizon-y,0).max())):
                cols=np.flatnonzero(y+dy<horizon)
                im[y[cols]+dy,cols,:3]=rgb[j,cols];im[y[cols]+dy,cols,3]=255
            horizon=np.minimum(horizon,y)
    return Image.fromarray(im).resize((width,height),Image.Resampling.NEAREST)


def stream_cards():
    OUT.mkdir(parents=True,exist_ok=True)
    for i in range(3):
        pine_portrait(i).save(OUT/f'pine_card{i}.png',optimize=True)
    for name,w,h,seed,valley in [('ch2_peaks_backdrop',2048,768,9267,False),
                                ('ch2_valley_horizon',1536,512,5837,True)]:
        ridge_portrait(w,h,seed,valley).save(OUT/(name+'.png'),optimize=True)
    y,x=np.mgrid[:256,:512];x=x/512*2*np.pi;y=y/255
    drift=.54+.080*np.sin(x*2)+.037*np.sin(x*7+.2)+.021*np.sin(x*17+y*6)
    veil=np.exp(-((y-drift)/.18)**2)
    curls=.54+.19*np.sin(11*x+15*y+1.7*np.sin(3*x))+.14*np.cos(6*x-28*y)+.08*np.cos(25*x-9*y)
    pix=np.empty((256,512,4),'uint8')
    pix[:,:,:3]=np.array([101,136,163])+np.rint(curls[:,:,None]*39)
    pix[:,:,3]=np.clip(veil*(28+100*curls),0,255)
    Image.fromarray(pix).resize((1024,512),Image.Resampling.NEAREST).save(OUT/'ch2_abyss_mist_card.png',optimize=True)


def generate():
    recipes={'cliff_granite':granite,'snow_cobble':masonry,'glacier_ice':ice,'glacier_water':ice,'frozen_falls':ice,
             'cliff_timber':timber,'fortress_stone':masonry,'slate_roof':masonry,'demon_banner':lambda t,r:textiles(t,r,True),
             'iron_chain':lambda t,r:t.chips(r,1950,['455562','64717a','33414e','52616b','76838a']),
             'snow_drift':snow,'stone_step':masonry,'ancient_stone':masonry,'icicle_crystal':ice,
             'dome_slate':slate_scales,'window_glow':lambda t,r:warm(t,r,True),'cavern_ember':lambda t,r:warm(t,r,False),
             'tent_canvas':lambda t,r:textiles(t,r,False),'pine_foliage':needles,'mist_ribbon':mist}
    bases={'glacier_water':'225b73','frozen_falls':'589db7','iron_chain':'43515e','snow_cobble':'576b7b',
           'ancient_stone':'3e5057','stone_step':'586c79','fortress_stone':'384c5b'}
    OUT.mkdir(parents=True,exist_ok=True)
    for i,(name,recipe) in enumerate(recipes.items()):
        tile=Tile(512 if name in LARGE else 256,bases.get(name,'304353'))
        args=(tile,random.Random(5834+i))
        if recipe in (masonry,ice):recipe(*args,name)
        else:recipe(*args)
        tile.image.save(OUT/(name+'.png'),optimize=True)
    print(f'{len(recipes)} pixel paintings written to {OUT}')
    stream_cards()
    from ch2_winter_paint import generate as winter_paint
    winter_paint(OUT)


if __name__=='__main__':
    import sys
    stream_cards() if '--cards' in sys.argv else generate()
