"""Field-edge stones, planted backs, and provision fittings outside the palisade."""
from stone import *
from farmstead import split_rail
import lowfields as field

def boulder(x,y,z,r,h,seed,soil=False):
    rng=random.Random(seed);n=rng.randrange(6,10)
    rays=[(i*math.tau/n+rng.uniform(-.09,.09),rng.uniform(.80,1.17)) for i in range(n)]
    rings=[]
    for f,d,shift in [(1.,-.24,0),(.92,.34,.07),(.68,.82,.16),(.27,1.03,.22)]:
        rings.append([(x+r*(math.cos(a)*f*b+shift),y+r*math.sin(a)*f*b*.80,z+h*(d+rng.uniform(-.06,.06))) for a,b in rays])
    for j,(low,high) in enumerate(zip(rings,rings[1:])):
        for k in range(n):
            t=(k+1)%n;ps=[low[k],low[t],high[t],high[k]]
            m='road/frost_verge' if soil and j==2 else ('nodes/forge/basalt' if k%3 else 'road/gneiss')
            for tri in ([ps[0],ps[1],ps[2]],[ps[0],ps[2],ps[3]]):
                poly(m,tri,[(.67*p[0]+.38*p[1],(-p[2]+.31*p[1])*.84) for p in tri])
    poly('road/frost_verge' if soil else 'nodes/forge/wet_rock',rings[-1],[(a/2.1,-b/2.1) for a,b,_ in rings[-1]])
def rough_wall(pts):
    rng=random.Random(3201)
    for (ax,ay),(bx,by) in zip(pts,pts[1:]):
        dx,dy=bx-ax,by-ay;le=math.hypot(dx,dy);n=max(2,round(le/.63));angle=math.atan2(dy,dx)
        for k in range(n):
            t=(k+.5)/n;x=ax+t*dx;y=ay+t*dy;h=field.elevation(x,y)
            with frame(x,y,h,angle):
                block(0,0,-.14,le/n+.016,.38,.30+rng.uniform(-.055,.07),'road/bond')
                if k%4!=2:block(.025,0,.13,le/n*.94,.32,.134+rng.uniform(0,.09),'road/bond')
def fork_verge():
    group('112 Outer approach / Rubble banks, stone edging, clumps and orchard beyond')
    rng=random.Random(415)
    rough_wall([(17.4,-54.88),(19.21,-54.22),(20.05,-50.57)])
    rough_wall([(25.20,-54.82),(27.82,-54.33),(31.55,-53.01)])
    rough_wall([(14.6,-60.7),(18.14,-61.3),(19.05,-61.87)])
    rough_wall([(25.25,-62.13),(28.22,-61.13),(30.55,-60.28)])
    for side in (-1,1):
        for k in range(16):
            x=22.2+side*rng.uniform(3.4,10.2);y=-65.1+rng.uniform(-1.12,.97)
            r=rng.uniform(.29,.85)
            boulder(x,y,field.elevation(x,y)-.072,r,r*rng.uniform(.46,.81),k+415+(side+1)*91,True)
            if k%3==0:card('nodes/post/dry_grass',x-.32,y-.19,field.elevation(x,y)-.02,.66,.48)
    # Opposite field boundary and broken orchard hedge, seen behind the sentry's hut.
    split_rail([(29.65,-44.36),(33.48,-43.3),(36.18,-42.4)])
    for x,y,h in [(32.08,-42.15,2.16),(33.3,-40.12,2.43)]:
        card('town/orchard_tree',x,y,field.elevation(x,y)-.05,h*1.03,h,.08)
    with frame(16.02,-50.05,field.elevation(16.02,-50.05),seed=422):
        for xx,yy in [(-.68,-.68),(-.62,.12)]:
            cylinder(xx,yy,0,[(0,.31),(.10,.335),(.66,.35),(.84,.30)],'staves',12)
            for z in (.14,.59):cylinder(xx,yy,z,[(0,.348),(.061,.35)],'iron',12)
        for xx,yy,hh in [(-1.75,.83,0),(-2.45,.84,0),(-2.1,.81,.63)]:
            box(xx,yy,hh,.69,.63,.62,'crateboards')
            beam((xx-.27,yy-.334,hh+.04),(xx+.26,yy-.334,hh+.54),.066,.059,'beamwood')
def pasture():
    group('113 Scorched pasture / Fallow headland, broken wooded ridge and cattle hedge')
    rng=random.Random(418)
    from field_edges import verge_plot
    for rect in [(-1.28,-38.15,7.1,4.4,-.11,610),(5.50,-39.97,4.4,4.1,.05,612),
                 (1.4,-33.15,7.2,2.9,.14,613),(8.8,-35.8,3.17,3.88,.06,614)]:
        verge_plot(*rect)
    split_rail([(-3.12,-43.23),(-1.51,-43.15),(1.1,-42.84),(4.25,-42.6),(7.55,-42.23)])
    for k in range(24):
        x=-5.9+rng.uniform(-.72,1.38);y=-47.0+k*.87
        if __import__("ferry_survey").protected(x,y):continue
        h=field.elevation(x,y) if y<-44 else __import__('south_road').level(y)
        boulder(x,y,h-.10,rng.uniform(.33,.85),rng.uniform(.24,.75),844+k,True)
        if k in (3,6,10,12,14,18,21):
            hh=rng.uniform(2.6,4.0)
            card('nodes/post/fir_broad',x-.17,y,h-.04,hh*.72,hh,.10)

