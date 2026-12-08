"""A single earthwork from the forge's quay to the market and guard stair.
The surveyed break lines also separate the Blender ownership of adjacent plots.
"""
import math, random
from mathutils import Vector
from stone import group, poly, vertical, frame, courses, block, pier, card, beam, R
from catchment import BANK,banks
from surface import clip
import lowfields,estuary
from layout import ORIGINS
MAT='town/east_paving'
def uv(x,y):return ((x+12.)/80.,(52.-y)/80.)
def sat(v):return max(0.,min(1.,v))
def grad(x,y):
    forge=.48+.18*max(0.,min(5.,y-2.2))
    alley=.48+.505*sat((y-.16)/2.99)+.395*sat((y-3.15)/4.19)
    t=sat((x-13.0)/4.4)
    return forge+(alley-forge)*t
def lip(y):
    if y< -20:
        from field_edges import shore
        return shore(y)
    river=banks(y)[0]
    terrace=6.21 if 10.6<=y<=22.1 else (6.21+max(10.6-y,y-22.1,0.)*1.75)
    return min(river,terrace)
def grade(x,y):
    from south_road import level
    h=lowfields.elevation(x,y) if y< -44 else level(y) if y< -17 else grad(x,y)
    # Backfill behind the upper ward and a small orchard berm east of its gable.
    side=sat(max((x-38.21)/2.9,(y-22.08)/3.05))
    h+=1.08*side*sat((y-9.3)/2.26)
    h+=sat((x-39.)/5.)*(.24*math.sin(y*.35+x*.17)+.20*math.sin(x*.30))
    return h

def ground(site):
    xs=sorted(set([float(i) for i in range(-12,69,2)]+[-2.50,-.80,12.20,12.30,13.,17.4,17.61,20.79,38.21]))
    ys=sorted(set([float(i) for i in range(-70,53,2)]+[b[0] for b in BANK if -28<b[0]<52]+[float(i) for i in range(-70,-12)]+[-45.50,-30.50,-15.60,-4.12,-1.04,.16,.18,1.32,2.20,3.15,6.41,7.20,7.34,9.27,10.6,11.56,22.08,22.1]))
    group('60 Joined east bank / Paved courts, lanes and earthen shoulders')
    for y0,y1 in zip(ys,ys[1:]):
        for x0,x1 in zip(xs,xs[1:]):
            x=(x0+x1)/2;y=(y0+y1)/2
            owner='post' if y>=7.34 else 'market' if x>=12.30 else 'forge'
            if y< -15.6:owner='toll' if y< -30.50 else 'south'
            if y< -45.50:owner=lowfields.district(x,y)
            if -54.0<=y<-26.0 and x<-.80:owner="wood"
            if x0>=34. and -60.<=y0 and y1<=-16.:continue
            if x0>=30. and y0>=-16. and y1<=22.08:continue
            if owner!=site or x1<=min(lip(y0),lip(y1)):continue
            if x1<=-2.50 and -4.12<=y0 and y1<=-1.04:continue
            # Under a raised stair the landing owns the paved cap; bed below is solid fill.
            if 17.61<=x0 and x1<=20.79 and .18<=y0 and y1<=3.15:continue
            pts=[(x0,y0),(x1,y0),(x1,y1),(x0,y1)]
            pts=clip(pts,lambda p:p[0]-(lip(y0)+(p[1]-y0)/(y1-y0)*(lip(y1)-lip(y0))))
            if len(pts)<3:continue
            vs=[(a,b,grade(a,b)) for a,b in pts]
            for i in range(1,len(vs)-1):
                tri=[vs[0],vs[i],vs[i+1]]
                mat='town/grain_road' if y1<=-28 else MAT
                pieces=estuary.trim(tri,False) if x0<-6 and -43<y<-37 else [tri]
                for ps in pieces:
                    for j in range(1,len(ps)-1):
                        face=[ps[0],ps[j],ps[j+1]]
                        coords=[uv(a,b) for a,b,z in face]
                        if y1<=-28:coords=[(u,v-1) for u,v in coords]
                        poly(mat,face,coords)
    # Foot of the river bluff follows the surveyed bank even at an oblique angle.
    group('60 Joined east bank / Guard terrace battered return and mortared footing')
    for y0,y1 in zip(ys,ys[1:]):
        if site!='post' or y1<=7.34:continue
        p0,p1=(lip(y0),y0),(lip(y1),y1)
        if max(banks(y0)[0]-p0[0],banks(y1)[0]-p1[0])<.01:continue
        a,b=(*p0,grade(*p0)),(*p1,grade(*p1))
        low=[(p[0]-.22,p[1],-2.75) for p in (p0,p1)]
        ps=[low[1],low[0],a,b]
        poly('road/bond',ps,[(p[1]/2.6,-p[2]/2.6) for p in ps])
def streetside():
    group('63 Alley gardens / Market back lane, ash bins and herb beds')
    rng=random.Random(730)
    # Quiet service yards beyond the two east houses carry the eye around their gables.
    for x,y,length in [(35.7,-5.53,2.70),(35.43,-.66,2.14)]:
        z=grade(x,y)
        with frame(x,y,z,math.pi/2,seed=int(x*11)):
            courses(-length/2,length/2,0,-.13,.51,.36)
            for side in [-1,1]:pier(side*length/2,0,-.12,.45,.61)
        for i in range(10):
            px=x+.42+rng.uniform(0.,1.2);py=y+rng.uniform(-length*.47,length*.47)
            h=rng.uniform(.28,.60)
            card('nodes/post/dry_grass',px,py,grade(px,py)-.024,h*.9,h,.14)
    for x,y in [(35.49,-3.16),(33.82,-1.03)]:
        h=rng.uniform(2.8,4.1)
        card('nodes/post/fir_broad',x,y,grade(x,y)-.055,h*.74,h,.09)

