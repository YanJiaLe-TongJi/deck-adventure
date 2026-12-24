"""Winter ground and registered cutouts. Paint at native pixel size, with integer brushes."""
import math
import random
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parents[2] / 'Assets/textures'
SPRITES = {'frost_grass': (36, 30), 'snow_shrub': (48, 35),
           'fire_strip': (192, 40), 'icicle_fringe': (48, 24)}


def palette(inks):
    return np.array([list(bytes.fromhex(s)) for s in inks.split()], dtype=np.uint8)


def field(n, seed):
    """A periodic field with most variation at the scale of a boot or a block."""
    y, x = np.mgrid[:n, :n] * (math.tau / n)
    rng = np.random.default_rng(seed)
    out = np.zeros((n, n))
    for freq, amp in ((2, .44), (5, .32), (10, .19), (21, .11), (38, .055)):
        for _ in range(3):
            a, b = rng.integers(1, freq + 1, 2)
            out += amp * np.sin(a*x + rng.choice([-1, 1])*b*y + rng.random()*math.tau)
    return out


def ground(out):
    from ch2_materials import Tile, masonry
    n = 256
    snow_inks = palette('606f88 708196 8190a3 90a0ae 9fadb8 acbac2 bac6cc c5cfd1')
    # Periodic, rounded deposition pockets. Their contours cross the terrain triangulation.
    noise=np.random.default_rng(182);yy,xx=np.mgrid[:n,:n];drift=np.zeros((n,n))
    for nx,ny,weight in ((4,5,.42),(9,12,.30),(18,24,.17),(45,40,.08),(83,91,.03)):
        knots=noise.normal(size=(ny,nx));u=xx*nx/n;v=yy*ny/n
        ix=u.astype(int);iy=v.astype(int);u-=ix;v-=iy;u=u*u*(3-2*u);v=v*v*(3-2*v)
        low=knots[iy,ix]*(1-u)+knots[iy,(ix+1)%nx]*u
        high=knots[(iy+1)%ny,ix]*(1-u)+knots[(iy+1)%ny,(ix+1)%nx]*u
        drift+=weight*(low*(1-v)+high*v)
    tone=np.clip(np.round((drift*3.15+3.8)*3)/3,0,7)
    snow=np.stack([np.interp(tone,np.arange(8),ch) for ch in snow_inks.T],axis=2).astype('uint8')
    rng = random.Random(503)
    # Fractured crust, blue lee edges and small wind-packed snow grains.
    for _ in range(1550):
        x, y = rng.randrange(n), rng.randrange(n)
        length = rng.choice([1, 1, 2, 3, 5])
        shade = rng.choice([-13, -10, 7, 11])
        for i in range(length):
            j = (y - (i > 2)) % n
            snow[j, (x+i) % n] = np.clip(snow[j, (x+i) % n].astype(int)+shade, 0, 209)
    Image.fromarray(snow).save(out/'snow_drift.png')
    pavers = Tile(512, '414957')
    masonry(pavers, random.Random(7204), 'snow_cobble')
    ink = np.asarray(pavers.image).astype(float)
    patina = field(512, 55)[:, :, None]
    # Mineral blue in the seams; warm, exposed slate on the crown of wheel-worn stones.
    ink = ink*np.array([.83,.82,.84])+np.array([3,3,8])+patina*np.array([9,6,3])
    Image.fromarray(np.clip(ink, 0, 202).astype('uint8')).save(out/'snow_cobble.png')
    lanes = np.arange(n)[None, :] - n/2
    y = np.arange(n)[:, None]*math.tau/n
    rut = np.minimum(abs(lanes-15-2*np.sin(2*y)), abs(lanes+15-1.6*np.sin(2*y+.8)))
    shoulder = np.exp(-(lanes/(26+3*np.cos(2*y)))**4)
    wear = .70*shoulder + .63*np.exp(-(rut/3.4)**2) + field(n, 91)*.27
    grit = palette('494751 585157 665e60 746b69 807b7b 8c8c90 9aa7b2 aebbc4')
    earth = grit[np.digitize(-wear+field(n, 67)*.33, [-1.5,-1.18,-.96,-.70,-.49,-.28,-.06])]
    mix = np.clip((wear+.09)*1.45, 0, 1)[:, :, None]
    trail = Image.fromarray((snow*(1-mix) + earth*mix).astype('uint8'))
    d = ImageDraw.Draw(trail)
    for _ in range(1150):
        x, yy = rng.randrange(n), rng.randrange(n)
        if wear[yy,x] < .2 or not 4 <= x < n-4 or not 3 <= yy < n-3:continue
        w = rng.choice([1,1,2,3]); c = trail.getpixel((x,yy))
        d.line((x, yy+1, x+w-1, yy+1), fill=tuple(max(0,k-19) for k in c))
        d.line((x, yy, x+w-1, yy), fill=tuple(min(203,k+19) for k in c))
    trail.save(out/'winter_track.png')
    frost=field(n,109)
    frozen=palette('537688 668b9a 779ca8 87aeb7 9dbec3 b7cdd0')
    top=frozen[np.digitize(frost,[-.97,-.52,-.09,.39,.88])]
    ice=Image.fromarray(top);d=ImageDraw.Draw(ice)
    for _ in range(95):
        a,b=rng.randrange(4,n-14),rng.randrange(5,n-8);ell=rng.randrange(2,8)
        d.line([(a,b),(a+ell,b-1),(a+ell+2,b-3)],fill=rng.choice(['#a8c3c9','#708e9d','#c0d1d1']))
    for _ in range(18):
        x,y=rng.randrange(12,n-28),rng.randrange(14,n-14)
        path=[(x,y)]
        for j in range(rng.randint(2,4)):
            x+=rng.randrange(2,8);y+=rng.randrange(-3,4);path.append((x,y))
        d.line(path,fill='#718e9b');d.line([(a,b+1) for a,b in path[1:]],fill='#b4cbd1')
    ice.save(out/'shore_ice.png')
    tide=field(n,575)
    cold=palette('294b5c 305563 345d6b 3b6672 456d77')
    water=Image.fromarray(cold[np.digitize(tide,[-.84,-.31,.24,.85])]);d=ImageDraw.Draw(water)
    for _ in range(380):
        a,b=rng.randrange(n),rng.randrange(n);ell=rng.randrange(2,11)
        d.line([(a,b),(a+ell//2,b),(a+ell//2+1,b-1),(a+ell,b-1)],fill=rng.choice(['#427582','#497b86','#57909a','#356371']))
    water.save(out/'glacier_water.png')


def grass():
    im = Image.new('RGBA', SPRITES['frost_grass']); d = ImageDraw.Draw(im); r = random.Random(574)
    for depth in range(3):
        for j in range(20):
            root = r.randint(8, 28); tip = max(1,min(34,root+r.randint(-13,13)))
            y = r.randint(4,19)+depth; foot = 25+r.randint(0,3)
            bend = ((root+tip)//2, y+(foot-y)//3)
            d.line([(root,foot), bend, (tip,y)], fill=['#455450','#645d49','#858063'][depth], width=2)
            d.line([(root,foot-1), bend, (tip,y)], fill=r.choice(['#777354','#9b8d64','#b5a376','#87978a']))
            if j%3 == 0:
                for k in (0,2,4):
                    dx = (k//2)%2
                    d.line((tip-dx,y+k,tip+2-dx,y+k-1), fill=r.choice(['#bcab7c','#d1c096','#c5d1c6']))
            elif j%3 == 1:d.point((tip,y),fill='#d2d8c8')
    return im


def shrub():
    im = Image.new('RGBA', SPRITES['snow_shrub']); d=ImageDraw.Draw(im); r=random.Random(745)
    for j in range(26):
        x,y=r.randint(3,44),r.randint(6,23); base=(24+r.randint(-4,4),33)
        bend=((base[0]+x)//2,25+r.randint(-2,3))
        d.line([base,bend,(x,y)],fill='#514746',width=2)
        d.line([bend,(x+2,y)],fill='#8d7a65')
        d.line([bend,(x-3,y+2)],fill='#695b4e')
        for k in range(4):
            xx=max(2,min(45,x+r.randint(-4,4))); yy=y+r.randint(-4,4); w=r.randint(2,5)
            d.polygon([(xx-w,yy),(xx-1,yy-2),(xx+w-1,yy-1),(xx+w,yy+1),(xx,yy+3)],fill=r.choice(['#56645c','#4c5a57','#667461']))
            d.line((xx-w+1,yy-1,xx+1,yy-2),fill=r.choice(['#adbac2','#c9d3d2','#93a5b2']))
            if k==2:d.point((xx+1,yy+1),fill='#a75e49')
    return im


def flames():
    out=Image.new('RGBA',SPRITES['fire_strip'])
    for i in range(6):
        im=Image.new('RGBA',(32,40));d=ImageDraw.Draw(im);phase=i*math.tau/6
        for x,h,w,bend,col in [(15,29,11,4,'#ad3520'),(20,21,7,-3,'#da4b1e'),(11,24,6,-3,'#ef6621'),
                               (16,23,7,3,'#ff932b'),(18,15,5,-2,'#ffc354'),(14,11,4,2,'#ffe395')]:
            drift=round(bend*math.sin(phase+x)); high=h+round(3*math.cos(phase+x))
            d.polygon([(x-w,35),(x-w,29),(x-w+2,26),(x-w+1,20),(x-1,25),
                       (x+drift,36-high+5),(x+drift-1,36-high),(x+drift+3,38-high),
                       (x+3,24),(x+w-1,22),(x+w,29),(x+w-2,34),(x+1,37)],fill=col)
        for k in range(3):
            yy=3+(k*6-i*2)%14;xx=6+(k*9+i)%19;d.line((xx,yy+1,xx+1,yy-1),fill='#ffa23d')
        out.paste(im,(32*i,0))
    return out


def fringe():
    im=Image.new('RGBA',SPRITES['icicle_fringe']); d=ImageDraw.Draw(im);r=random.Random(704)
    for x in range(1,47,3):
        y=r.randint(7,21);w=r.randint(2,5)
        d.polygon([(x-w//2,2),(x+w,1),(x+2,8),(x, y),(x-1, y-2)],fill='#6f9aac')
        d.line([(x,2),(x,7),(x,y-2)],fill=r.choice(['#b2d3dc','#d2e2df','#a0c3d0']))
    d.polygon([(0,0),(47,0),(47,3),(35,4),(25,2),(15,4),(0,3)],fill='#c5d5d9')
    return im


def generate(out=OUT):
    out.mkdir(parents=True,exist_ok=True);ground(out)
    for name,paint in [('frost_grass',grass),('snow_shrub',shrub),('fire_strip',flames),('icicle_fringe',fringe)]:
        paint().save(out/(name+'.png'))


if __name__ == '__main__':
    generate()
