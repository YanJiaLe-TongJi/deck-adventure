"""Reproject the original riverbank paint, then blend locally drawn snow/stone road shoulders into it."""
from pathlib import Path
import numpy as np
from PIL import Image
import north_grade as g
from street_palette import road_distance
root=Path(__file__).resolve().parents[2];assets=root/'Assets';D=48;W,H=64*D,42*D
def paint():
    cache={}
    def tex(mat,u,v):
        if mat not in cache:cache[mat]=np.array(Image.open(assets/(mat+'.png')).convert('RGB'))
        img=cache[mat];h,w=img.shape[:2]
        return img[np.floor(v*h).astype(int)%h,np.floor(u*w).astype(int)%w]
    scan=np.load(Path(__file__).with_name('north-survey.npz'));ids=scan['ids'];labels=scan['labels']
    zbuf=np.full((H,W),-99,'f4');out=np.full((H,W,3),64,'u1')
    for tri,idx in zip(scan['faces'],ids):
        x0,y0=tri[:,:2].min(axis=0);x1,y1=tri[:,:2].max(axis=0)
        i=max(0,int((x0+15)*D));j=max(0,int((62-y1)*D));k=min(W,int((x1+15)*D)+1);l=min(H,int((62-y0)*D)+1)
        if k<=i or l<=j:continue
        a,b,c=tri;ab=b-a;ac=c-a;det=ab[0]*ac[1]-ab[1]*ac[0]
        if abs(det)<1e-8:continue
        dx=-15+(np.arange(i,k)[None,:]+.5)/D-a[0];dy=62-(np.arange(j,l)[:,None]+.5)/D-a[1]
        u=(dx*ac[1]-dy*ac[0])/det;v=(ab[0]*dy-ab[1]*dx)/det
        z=a[2]+u*ab[2]+v*ac[2];hit=(u>=-.00001)&(v>=-.00001)&(u+v<=1.00001)&(z>=zbuf[j:l,i:k])
        if hit.any():
            zbuf[j:l,i:k][hit]=z[hit]
            out[j:l,i:k][hit]=tex(str(labels[idx]),a[3]+u[hit]*ab[3]+v[hit]*ac[3],a[4]+u[hit]*ab[4]+v[hit]*ac[4])
    sat=lambda t:np.clip(t,0,1)
    def mix(a,b,t):return a+(b-a)*t[...,None]
    x=-15+(np.arange(W)[None,:]+.5)/D
    for i in range(0,H,32):
        y=62-(np.arange(i,min(i+32,H))[:,None]+.5)/D
        dist=np.minimum.reduce([road_distance(x,y,[(a,b,width) for a,b,z in line]) for line,width in g.lanes()])
        for (l,b,r,t),z in g.PADS:
            dist=np.minimum(dist,np.maximum(np.maximum(l-x,x-r),np.maximum(b-y,y-t)))
        old=out[i:i+len(y)].astype('f4')
        flag=tex('road/causeway',x/2.50,-y/2.50).astype('f4')
        dirt=tex('road/frost_verge',x/2.17,-y/2.17).astype('f4')
        sett=tex('setts',x/2.12,-y/2.12).astype('f4')
        snow=tex('town/alpine_snow',x/2.44,-y/2.44).astype('f4')
        paved=mix(flag,sett,sat(.44+(x-15)*.08)*.79)
        n=.16*np.sin(x*2.1+y*.47)+.18*np.sin(y*2.24+x*.73)+(sett[...,0]-77)*.0021
        missing=zbuf[i:i+len(y)] < -95.
        old=np.where(missing[...,None],dirt,old)
        # Contiguous parade ground, gravel at the walls, and a single paved approach.
        yard=np.maximum(np.maximum(18.45-x,x-46.8),np.maximum(29.55-y,y-37.70))
        dist=np.minimum(dist,yard)
        edge=dist+n;frost=sat((y-39)/13)*sat(.58+.46*np.sin(x*.76+y*.81)+.34*np.cos(x*.55-y*.80))*.75
        verge=mix(dirt,snow,frost);new=mix(paved,verge,sat((edge+.16)/.94))
        strength=sat((2.32-edge)/1.57)*sat((x+14)/1.50)*sat((47.-x)/1.50)*sat((61-y)/2)
        # Existing ward deck abutment and the southern backfill preserve the incoming texels.
        strength*=sat((y-22.08)/1.73)
        color=mix(old,new,strength)
        # Share the incoming texels at the landing, then change paving along the
        # contour of the cartway. Never assign a contrasting strip at the plot line.
        south=tex('town/east_paving',(x+12.)/80.,(52.-y)/80.).astype('f4')
        join=sat((25.30-y)/3.20)*sat((x-6.)/3.)*sat((46.85-x)/1.35)
        color=mix(color,south,join)
        out[i:i+len(y)]=np.uint8(np.clip(color,0,255))
    Image.fromarray(out).save(assets/'town/north_lanes.png',compress_level=3)
def alpine_materials():
    import random
    from PIL import ImageDraw
    rng=random.Random(25124)
    im=Image.new('RGB',(64,64),'#a4b2bc');d=ImageDraw.Draw(im)
    for i in range(155):
        x,y=rng.randrange(64),rng.randrange(64);span=rng.randrange(2,10)
        col=rng.choice(('#bac7cd','#cdd8d6','#aebdc5','#8e9eae','#7f91a2'))
        for dy in (-64,0,64):
            for dx in (-64,0,64):
                xx=x+dx;yy=y+dy;d.polygon([(xx,yy),(xx+span,yy-1),(xx+span-2,yy+1),(xx+1,yy+2)],fill=col)
    im.save(assets/'town/alpine_snow.png')
    im=Image.new('RGB',(64,96),'#426b7e');d=ImageDraw.Draw(im)
    for i in range(200):
        x=rng.randrange(64);y=rng.randrange(96);ln=rng.randrange(4,31);ww=rng.choice([1,1,2,3])
        col=rng.choice(['#2f556c','#426c80','#537f90','#6595a4','#86aebb','#a8c7cc'])
        for off in (-96,0,96):
            for ox in (-64,0,64):
                xx=x+ox;yy=y+off;d.line([(xx,yy),(xx,yy+ln//2),(xx-1,yy+ln)],fill=col,width=ww)
    for j in range(35):
        x=rng.randrange(64);y=rng.randrange(96)
        for dy in (-96,0):
            d.line((x,y+dy,x,y+dy+rng.randrange(2,9)),fill='#c6d9de')
    im.save(assets/'town/cascade.png')
if __name__=='__main__':
    import ridge_paint
    alpine_materials();ridge_paint.paint();paint()

