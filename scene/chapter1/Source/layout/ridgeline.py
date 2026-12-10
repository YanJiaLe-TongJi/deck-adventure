"""Distant hillside silhouettes behind the chapel, grounded on the same rock surface."""
from stone import *
import existing
def ridge():
    group('91 Distant ridge / Broken alpine tree line and scree')
    rng=random.Random(63542)
    for cx,cy in [(-31,47),(-24,50),(-8,49),(-32,57),(-13,56),(-5,59),(-24,64),(-17,69),(-36,70),(-1,67)]:
        for k in range(rng.randint(7,13)):
            x=cx+rng.uniform(-4.4,4.4);y=cy+rng.uniform(-2.25,2.6)
            p=existing.original_rock.ray_cast(Vector((x,y,30)),Vector((0,0,-1)),48.)[0]
            if p is None:continue
            h=existing.civic_grade(x,y,p.z)
            if k%4==0:
                r=rng.uniform(.45,1.38);ps=[(x+math.cos(a)*r,y+math.sin(a)*r*.70,h-.18) for a in [i*math.tau/7 for i in range(7)]]
                tip=(x-r*.16,y+.06*r,h+.60*r)
                for a,b in zip(ps,ps[1:]+ps[:1]):poly(GNEISS,[a,b,tip],[(0,.8),(1,.8),(.40,.09)])
            else:
                sz=rng.uniform(2.45,5.6);card('nodes/post/fir_broad' if k%3==1 else 'nodes/post/fir_tall',x,y,h-.08,sz*rng.uniform(.50,.65),sz,rng.uniform(-.27,.21),k%2==0)

