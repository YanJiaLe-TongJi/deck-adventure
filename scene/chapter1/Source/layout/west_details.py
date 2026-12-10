"""Terraced wall returns and shelter planting around the two exposed landmarks."""
from stone import *
from landing_sets import barrel,crate
from rural_detail import boulder
from ferry_banks import fence
import west_survey as s
import terrace_plan
def verge(x,y):
    return terrace_plan.deform(x,y,s.ground(x,y))
def traffic(x,y):
    for a,b,dx,dy,ll in terrace_plan.segments:
        k=max(0.,min(1.,((x-a[0])*dx+(y-a[1])*dy)/ll))
        if math.hypot(x-a[0]-k*dx,y-a[1]-k*dy)<a[3]*(1-k)+b[3]*k+.31:return True
    return False
def rough_return(points,seed):
    rng=random.Random(seed)
    for a,b in zip(points,points[1:]):
        dx=b[0]-a[0];dy=b[1]-a[1];n=math.ceil(math.hypot(dx,dy)/.75);angle=math.atan2(dy,dx)
        for i in range(n):
            t=(i+.5)/n;x=a[0]+t*dx;y=a[1]+t*dy;z=verge(x,y);length=math.hypot(dx,dy)/n
            if traffic(x,y):continue
            with frame(x,y,z,angle):
                block(0,0,-.17,length+.018,.49,.45,BOND)
                if i%4!=2:block(.012,-.01,.27,length*.96,.45,rng.uniform(.25,.35),ASH)
def planting(x,y,w,d,n,seed):
    rng=random.Random(seed)
    for k in range(n):
        a=x+rng.uniform(-w/2,w/2);b=y+rng.uniform(-d/2,d/2)
        h=rng.uniform(.25,.64);mat='town/sedge' if k%3 else 'nodes/post/dry_grass'
        card(mat,a,b,s.ground(a,b)-.043,h*1.08,h,rng.uniform(-.32,.32),k%2==1)
def gate():
    group('142 Waterside ward / Bonded wall wings, sedge at the cliff and orchard above')
    rough_return([(-26.1,-26.55),(-28.27,-27.02),(-29.85,-29.15),(-30.44,-31.96)],562)
    rough_return([(-18.8,-22.92),(-16.62,-22.49),(-15.55,-21.83)],565)
    for a,b,w,d,n in [(-26.41,-27.80,2.06,.87,44),(-29.25,-29.1,1.70,2.34,34),(-17.22,-32.18,2.20,1.22,38)]:
        planting(a,b,w,d,n,round(-a*75))
    for x,y,r in [(-25.44,-21.53,.59),(-26.73,-21.88,.82),(-21.46,-22.40,.61),(-16.51,-22.30,.53)]:
        if traffic(x,y):continue
        boulder(x,y,verge(x,y)-.14,r,.70*r,int(-x*26),True)
    for x,y,h in [(-27.77,-21.37,2.47),(-29.62,-21.57,2.27),(-17.17,-21.11,1.96)]:
        if traffic(x,y):continue
        card('town/orchard_tree',x,y,verge(x,y)-.055,h,h,.12)
def mill():
    group('143 Mill close / Orchard belt, terrace lip, grain-handling yard and verge')
    rough_return([(-48.8,-31.10),(-47.95,-26.66),(-45.67,-25.85),(-41.14,-25.59)],151)
    rough_return([(-38.25,-24.52),(-35.82,-23.97),(-33.92,-23.67)],152)
    for x,y,h in [(-49.47,-27.43,3.20),(-47.12,-25.37,2.72),(-43.69,-24.72,2.37),(-41.16,-23.95,2.97),(-38.29,-22.13,2.43)]:
        if traffic(x,y):continue
        card('town/orchard_tree',x,y,verge(x,y)-.045,h*1.08,h,.13)
    planting(-46.52,-28.56,1.26,2.04,39,631)
    planting(-36.1,-29.47,1.20,.80,30,632)
    planting(-45.53,-33.46,1.83,1.09,39,633)
    fence([(-43.9,-35.51),(-41.96,-36.19),(-39.59,-36.48)],s.ground)
    fence([(-30.64,-31.16),(-30.61,-33.23),(-30.89,-34.92)],s.ground)
    for x,y in [(-33.27,-32.12),(-33.39,-30.57),(-34.63,-32.97)]:
        barrel(x,y,s.ground(x,y),.27,.66)

