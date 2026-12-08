"""Bake the east bank paving and its worn shoulders in world metres."""
from pathlib import Path
import numpy as np
from PIL import Image
import lowfields

ROOT = Path(__file__).resolve().parents[2] / 'Assets'
WEST, SOUTH, SIZE, PIXELS = -12., -28., 80., 4096

def road_distance(x,y,points):
    field = np.full(np.broadcast_shapes(x.shape,y.shape),99.,dtype=np.float32)
    for (a,b,r),(c,d,s) in zip(points,points[1:]):
        dx,dy=c-a,d-b
        t=np.clip(((x-a)*dx+(y-b)*dy)/(dx*dx+dy*dy),0,1)
        field=np.minimum(field,np.hypot(x-a-t*dx,y-b-t*dy)-(r+(s-r)*t))
    return field

def box_distance(x,y,l,b,r,t):
    return np.maximum(np.maximum(l-x,x-r),np.maximum(b-y,y-t))

def bake(south_floor=SOUTH,filename="east_paving"):
    tile={name:np.asarray(Image.open(ROOT/(name+'.png')).convert('RGB')).astype(np.float32)
          for name in ['setts','road/causeway','dirt','road/frost_verge','verge']}
    def sample(name,x,y,span):
        im=tile[name]
        return im[np.floor(-y*im.shape[0]/span).astype(int)%im.shape[0],
                  np.floor(x*im.shape[1]/span).astype(int)%im.shape[1]]
    def mix(a,b,t):return a+(b-a)*t[...,None]
    px=np.arange(PIXELS,dtype=np.float32)+.5
    x=WEST+SIZE*px[None,:]/PIXELS
    out=np.empty((PIXELS,PIXELS,3),np.uint8)
    paths=[
        [(-8,-2.58,1.52),(-3,-2.58,1.55),(1,-2.6,2.1),(5,-1.9,2.1),(7.7,.55,1.65),(7.5,4,1.32),(7.8,7.8,1.65),(11.9,9.15,1.75)],
        [(7.7,.55,1.65),(9.22,-1.15,1.18),(10.7,-3.35,1.38),(12.5,-4.42,1.34),(17,-4.42,1.82)],
        [(19.48,2.5,1.52),(19.5,5.25,1.5),(18.47,6.55,1.42),(16.8,6.77,1.44),(14.3,6.77,1.48),(12.75,7,1.60),(12.15,9.9,1.65)],
        [(26,-5,1.7),(32,-3,1.5),(33.4,2,1.55),(32.7,7.9,1.32),(28,9.4,1.55),(13,9.1,1.55)]]
    paths.append([(20,-52,1.6),(20,-39,2.1),(20,-31.5,1.50),(20,-23.7,2.38),(20,-18,2.04),(20,-14,2.75)])
    from ferry_survey import TOWPATH
    paths+=list(lowfields.ROADS)+[TOWPATH]
    for row in range(0,PIXELS,64):
        y=south_floor+SIZE*(1-px[row:row+64,None]/PIXELS)
        d=np.minimum.reduce([road_distance(x,y,p) for p in paths])
        for rect in [(12.0,-17.1,31.4,.85),(-4.7,-4.0,3.95,1.7),(7.2,9.04,36.6,21.1)]:
            d=np.minimum(d,box_distance(x,y,*rect))
        # Changes of surface follow the edges of individual setts rather than a geometric cut.
        a=sample('setts',x,y,2.13)
        stone_noise=(a[...,0]-99.)/145.
        noise=.42*np.sin(x*1.29+y*.73)+.24*np.sin(y*3.51-x*.83)+.18*np.cos(x*3.65+y*2.1)
        width=d+noise+.23*stone_noise
        yard=np.clip((width+.35)/1.12,0,1)
        soil=sample('dirt',x,y,2.83)*[.80,.80,.77]
        grass=sample('road/frost_verge',x,y,3.35)
        green=sample('verge',x,y,2.76)
        grass=mix(green*.78,grass*.78,np.clip(.16+.14*np.sin(x*.19+y*.26),0,1))
        shoulder=mix(soil,grass,np.clip((width-.25)/1.38,0,1))
        # One sett pattern under the market, lane, foot of stairs and smithy.
        # Forge dust and the exposed ward tint the same stone without breaking its courses.
        warm=np.clip(1-np.hypot((x-.5)/9.,(y+1)/6.9),0,1)
        ash=np.clip((y-5)/13.,0,1)
        cobble=a*(.94+.041*np.sin(x*.71+y*.37))[...,None]
        cobble+=warm[...,None]*[5.,0.,-4.]+ash[...,None]*[-3.,-2.,2.]
        # Beaten dirt takes over outside the gate; remnants of paving follow the wheel ruts.
        rural=np.clip((-y-20.)/10.,0.,1.)
        ruts=np.minimum(abs(x-19.38),abs(x-20.63))
        stubble=sample('dirt',x,y,2.19)*[.91,.81,.65]
        furrow=.89+.11*np.sin(x*6.3+.40*np.cos(y*.58))
        field=mix(shoulder,stubble*furrow[...,None],rural*np.clip((width+1.2)/3.,0,1)*.77)
        rubble=mix(cobble,soil,np.clip(rural*(.82+.12*np.cos(x*3.2+y*.5))-.35*np.exp(-ruts*ruts/.034),0,1))
        # In the fork, isolated stone crowns catch the light between bands of dirt.
        # Use signed distance to the whole curved track for paired cart ruts.
        village=np.clip((-y-42.)/6.,0,1)
        wagons=np.exp(-((d+1.06)/.18)**2)
        bed=sample('road/causeway',x,y,2.25)*[1.10,.99,.86]
        gravel=mix(bed,soil,np.clip(.36+.31*np.sin(x*1.08+y*.53)+.16*np.sin(y*1.58-x*.44),.12,.89))
        rubble=mix(rubble,gravel*(1.-.12*wagons[...,None]),village)
        golden=stubble*[1.17,1.11,.91]
        field=mix(field,golden*furrow[...,None],village*.38)
        shoulder=field;cobble=rubble
        out[row:row+len(y)]=np.uint8(np.clip(mix(cobble,shoulder,yard),0,255))
    Image.fromarray(out).save(ROOT/'town'/(filename+'.png'),compress_level=4)

if __name__=='__main__':
    bake()
    bake(SOUTH-SIZE,'grain_road')

