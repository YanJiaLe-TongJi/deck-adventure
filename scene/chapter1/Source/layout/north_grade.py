"""Cross sections of the catchment. Shared by the terrain modeller and the pavement painter."""
import math
from functools import lru_cache
import north_plan as p
RECT=(-14.,22.08,47.,61.)
DECK=(-.60,30.86,18.60,35.10)
def uv(x,y):return ((x+15)/64.,(62-y)/42.)
def clamp(t):return min(1.,max(0.,t))
def ease(t):
    t=clamp(t);return t*t*(3-2*t)
def distance(x,y,rect):
    l,b,r,t=rect
    return max(l-x,b-y,x-r,y-t)
def lanes():
    for edge,r in p.ROADS.items():
        first={('post','armory'):0,('store','armory'):9,('boss','armory'):4,('high_chapel','northgate'):4}.get(edge,0)
        yield r[first:],1.28 if edge==('boss','armory') else 1.16
    yield p.approach[5:],1.32
segments=[]
for line,width in lanes():
    for a,b in zip(line,line[1:]):
        dx=b[0]-a[0];dy=b[1]-a[1];segments.append((a,b,dx,dy,1/(dx*dx+dy*dy),width))
PADS=[((18.8,33.30,46.0,38.0),p.COURT),((-15.1,47.96,1.46,50.61),5.34),((2.33,49.36,6.23,52.05),5.82)]
PADS.append(((-2.30,46.61,1.30,48.40),5.34))
@lru_cache(120000)
def section(x,y):
    options=[]
    for a,b,dx,dy,inv,w in segments:
        f=clamp(((x-a[0])*dx+(y-a[1])*dy)*inv)
        d=math.hypot(x-a[0]-dx*f,y-a[1]-dy*f)-w
        if d<5.0:options.append((d,a[2]+f*(b[2]-a[2])))
    for rect,z in PADS:
        d=distance(x,y,rect)
        if d<5.:options.append((d,z))
    if not options:return 6.,0.
    d=min(v[0] for v in options)
    nearest=[((1-(k-d)/.48)**2,z) for k,z in options if k<d+.48]
    return d,sum(w*z for w,z in nearest)/sum(w for w,z in nearest)
def sculpt(x,y,base):
    d,level=section(round(x,5),round(y,5))
    if d>=5.:return base
    weight=ease(1-max(0.,d)/4.3)
    # Let the original upper ground meet the formerly exposed stone threshold.
    edge=min(ease((x+14.)/1.5),ease((47.-x)/1.5),ease((61.-y)/2.))
    if y<23.6 and not (26.<x<33.5 or 37.<x<44.):edge*=ease((y-22.08)/1.52)
    z=base+weight*edge*(level-base)
    # The diagonal lane coming off the ring crosses the existing processional hill road.
    # Meet its surveyed grade before reaching either stone edge.
    if -11.5<x<-2. and 21.4<y<28.6:
        f=clamp((y-22.30)/5.35)
        center=-5.39-2.27*f
        altar=3.38+.21*f
        join=ease((3.75-abs(x-center))/2.23)*ease((y-21.4)/1.30)*ease((28.6-y)/1.45)
        z+=join*(altar-.047-z)
    # The deck dispatches its own tread. The rock below the middle barrel stays low.
    if DECK[1]+.001<y<DECK[3]-.001 and DECK[0]+.001<x<DECK[2]-.001:
        inward=min(x-DECK[0],DECK[2]-x,y-DECK[1],DECK[3]-y)
        z=min(z,4.66-.34-2.9*ease(inward/1.65))
    if 17.7<x<25.4 and 29.3<y<35.12:
        # Both entrances share a broad, gently graded apron down to the arsenal court.
        grade=4.66-(4.66-3.82)*ease((x-18.60)/5.34)
        blend=ease((y-29.3)/1.42)*ease((35.12-y)/1.41)*ease((x-17.7)/.85)*ease((25.4-x)/1.14)
        z+=blend*(grade-z)
    # One common level on either side of both abutments, shoulder to shoulder.
    if 30.14<y<35.83:
        apron=ease((y-30.14)/.70)*ease((35.83-y)/.67)
        abut=ease(1-min(abs(x-DECK[0]),abs(x-DECK[2]))/1.36)*apron
        z+=abut*(4.66-z)
    if -.60<x<1.92 and 35.10<=y<36.12:
        z+=ease((36.12-y)/1.02)*ease((1.92-x)/.47)*(4.66-z)
    return z

