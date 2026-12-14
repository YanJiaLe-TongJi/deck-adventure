"""The far face of the orchard gate, the ravine parapet, and the raised warehouse street."""
from stone import *
from farmstead import roof_tile
from landing_sets import crate,barrel
from rural_detail import boulder
from ferry_banks import fence
from stock_land import surface
import stock_plan as s

def retaining(a,b,toe,top,depth=.47,battlement=False,seed=0):
    dx=b[0]-a[0];dy=b[1]-a[1];length=math.hypot(dx,dy);n=math.ceil(length/.83)
    for j in range(n):
        t=(j+.5)/n;x=a[0]+t*dx;y=a[1]+t*dy;z=toe(x,y);h=max(.32,top(x,y)-z);levels=max(1,round(h/.35))
        with frame(x,y,z,math.atan2(dy,dx),seed=seed+j):
            for i in range(levels):
                block(0,0,h*i/levels,length/n-.013,depth+max(0.,.10*(1-i/levels)),h/levels-.008,BOND if i==0 else ASH)
            block(0,0,h,length/n-.01,depth+.09,.12,ASH)
            if battlement and j%3==0:block(0,0,h+.12,.39,depth-.015,.27,BOND)
    with frame((a[0]+b[0])/2,(a[1]+b[1])/2,0,math.atan2(dy,dx)):barrier(0,0,length,depth)
def rampart():
    group('180 East gate / Flared ravine parapet, ledge foundations and storm-worn buttresses')
    points=[(57.35,-26.45),(58.20,-24.80),(58.97,-22.65),(58.74,-20.8),(58.48,-18.66),(58.48,-16.48),(58.73,-14.05),(58.69,-12.43)]
    z=surface
    for j,(a,b) in enumerate(zip(points,points[1:])):
        retaining(a,b,lambda x,y:z(x,y)-.34,lambda x,y:z(x,y)+.42,.43,j%2==0,1104+17*j)
        if j in (1,3,5):
            x,y=b;h=z(x,y)
            with frame(x,y,h,seed=117+j):
                for n,w in enumerate((.90,.79,.66,.56)):
                    block(.10-n*.03,0,-.91+.48*n,w,.68,.47)
                if j==3:lantern(0,0,1.08);light(0,-.16,1.36,.64)
    rng=random.Random(11104)
    for j in range(36):
        y=rng.uniform(-25.40,-9.82);x=s.cliff_x(y)+rng.uniform(1.83,5.89)
        h=z(x,y);rh=rng.uniform(.35,.89)
        boulder(x,y,h-.11,rh,rh*rng.uniform(.52,.90),121+j,True)
        if j%4==1 and x>s.cliff_x(y)+2.96:
            t=rng.uniform(1.64,2.60);card('nodes/post/fir_broad',x,y,h-.048,t*.74,t,.08)
def gate_back():
    group('181 Receiving court / Toll bench, dismounted gate leaf and porter light')
    x,y=51.03,-20.18
    with frame(x,y,surface(x,y),-.07,seed=1125):
        for a in (-.76,.76):
            for b in (-.26,.26):beam((a,b,-.15),(a,b,.72),.11,.10)
        box(0,0,.66,1.83,.72,.12,'postwood')
        box(.47,-.03,.785,.42,.34,.10,'crateboards')
        for j in range(3):cylinder(-.41+.09*j,-.07,.78,[(0,.028),(.13,.031)],'wick',6)
        lantern(-.70,.15,.78);light(-.70,.07,1.07,.48);barrier(0,0,1.87,.74)
    # The secondary portal is seen from the back as well. Bars rest against the building,
    # leaving room for the character to continue round the bend towards the warehouse.
    x,y=56.73,-18.95
    with frame(x,y,surface(x,y),.13,seed=1119):
        for i in range(5):
            a=-.49+i*.24
            beam((a,-.36,-.05),(a+.02,.42,1.54-(i%2)*.10),.195,.115,'postwood')
        for h in (.32,1.13):beam((-.62,-.36+h*.45,h),(.65,-.36+h*.45,h),.095,.082,'iron')
        crate(.88,-.31,-.018,.54);barrier(.09,0,1.67,.88)
def upper_street():
    group('182 Upper warehouse street / Stone retaining face, coping, rail and patrol road')
    for i,(a,b) in enumerate([((35.63,7.95),(42.81,7.95)),((42.81,7.95),(49.54,7.83)),((49.54,7.83),(50.16,7.50))]):
        retaining(a,b,lambda x,y:surface(x,y-.67)-.21,lambda x,y:surface(x,y+.74)+.20,.59,False,1942+i*23)
    # Upper parapet borders the road on the outside of the turn, keeping its entrance from the ward open.
    for i,(a,b) in enumerate([((42.77,12.02),(47.43,12.23)),((47.43,12.23),(51.80,11.29)),((51.80,11.29),(53.83,8.98)),((53.83,8.98),(54.02,5.64))]):
        retaining(a,b,lambda x,y:surface(x,y)-.27,lambda x,y:surface(x,y)+.39,.43,True,1992+i*11)
    for x,y in [(50.26,8.02),(40.60,9.63)]:
        z=surface(x,y)
        with frame(x,y,z):
            pier(0,0,-.14,.46,.88);lantern(0,0,.89);light(0,-.12,1.19,.65);barrier(0,0,.51,.50)
    group('183 Warehouse street / Stripped wool wagon, cordage and tied rain canvas')
    x,y=38.95,7.01;z=surface(x,y)
    from south_road import wheel
    with frame(x,y,z,.10,seed=1932):
        for xx in (-.64,.64):wheel(xx,-.05,.39,.40)
        beam((-.76,-.05,.39),(.76,-.05,.39),.15,.15)
        for i in range(7):box((i-3)*.17,0,.48,.16,1.49,.12,'postwood')
        for side in (-1,1):
            beam((side*.52,-.71,.56),(side*.49,-1.69,.12),.09,.094)
            for j in range(3):beam((side*.60,-.72,.60+j*.11),(side*.60,.72,.60+j*.11),.08,.075)
        crate(.04,.22,.61,.61);barrier(0,-.23,1.47,2.03)
def roadside():
    group('184 Town east verge / Grazed embankments, turned handrail and fire-damaged coppice')
    fence([(42.24,-9.24),(44.00,-8.65),(45.44,-7.98)],surface)
    rng=random.Random(19418)
    for i in range(29):
        x=rng.uniform(56.3,61.8);y=rng.uniform(-7.66,14.55);h=rng.uniform(.27,.57)
        card('town/sedge',x,y,surface(x,y)-.044,h*1.1,h,rng.uniform(-.28,.28),i%2==1)
    for x,y,h in [(57.24,-4.72,2.81),(58.83,-6.03,2.43),(59.48,2.94,3.26),(59.65,8.68,2.87),(55.16,14.47,2.50)]:
        card('nodes/post/fir_broad',x,y,surface(x,y)-.049,h*.81,h,.07)

