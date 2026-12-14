"""Small 3-D agricultural fittings, the levy barn and weathered cart load."""
from stone import *

def bundle(x,y,z,r,h,tilt):
    with frame(x,y,z,tilt):
        ring=[(0,r*.78),(.08*h,r),(.33*h,r*.72),(.48*h,r*.70),(.72*h,r*.95),(h,r*.75)]
        cylinder(0,0,0,ring,'town/cut_straw',9)
        for a in [.37,.425]:
            cylinder(0,0,h*a,[(0,r*.744),(.021,r*.746)],'postwood',9)
        for k in range(4):
            a=k*1.54+.22;dx=r*math.cos(a);dy=r*math.sin(a)
            beam((dx*.45,dy*.46,h-.08),(dx*1.22,dy*1.07,h+.07+.045*math.sin(k)),.034,.032,'town/cut_straw')
def sack(x,y,z,h):
    cylinder(x,y,z,[(0,.17),(.12*h,.32),(.55*h,.34),(.77*h,.25),(.85*h,.12),(.94*h,.10),(h,.149)],'sack',9)
    cylinder(x,y,z+.85*h,[(0,.13),(.03,.137)],'postwood',8)

def barn():
    group('99 Granary / Plank threshing barn, exposed trusses, split doors and hoist')
    with frame(-7.25,4.12,0,-.07,seed=617):
        w=4.85;dy=2.85;front=-dy/2
        box(0,0,-.23,w+.26,dy+.30,.36,BOND)
        # Leave the wagon door open. Its reveal and the sacks are visible from the road.
        for x,span in [(-1.71,1.43),(1.70,1.45)]:
            box(x,front,.12,span,.19,2.39,'crateboards')
        for s in (-1,1):box(s*w/2,0,.12,.18,dy,2.37,OAK)
        box(0,dy/2,.12,w,.17,2.4,'postwood')
        for x in [-2.40,-1.01,1.01,2.40]:
            beam((x,front-.11,.10),(x,front-.11,2.69),.15,.18,OAK)
        beam((-2.58,front-.11,2.45),(2.58,front-.11,2.45),.21,.22)
        for s in [-1,1]:
            with frame(s*1.07,front-.07,.14,s*.49):
                for k in range(3):
                    xx=s*(k+.5)*.31
                    box(xx,0,0,.295,.105,2.26-.06*(k%2),'crateboards')
                beam((s*.09,-.09,.29),(s*.82,-.09,1.9),.095,.082)
        for yy in [front,.04,dy/2]:
            beam((-2.73,yy,2.42),(0,yy,3.85),.19,.18)
            beam((0,yy,3.85),(2.73,yy,2.42),.19,.18)
        for side in [-1,1]:
            for k in range(6):
                a=-1.74+k*.58;b=a+.60
                for row in range(3):
                    if side<0 and k in (1,2) and row in (0,1):continue
                    x=side*(row/3)*2.82;u=side*((row+1)/3)*2.82
                    z=3.87-row*.48;t=z-.48
                    pts=[(x,a,z),(u,a,t),(u,b,t),(x,b,z)]
                    if side<0:pts.reverse()
                    poly('shingles',pts,[(i/1.28,j/1.14) for i,j,_ in pts])
        for x in [-1.30,.34,1.21]:sack(x,.51,.13,.76)
        for i in range(4):bundle(-1.85+i*.42,-1.85,0,.24,.79+.10*(i%2),.12*i)
        beam((1.85,front,2.27),(1.85,front-.98,2.41),.11,.115)
        beam((1.85,front-.94,2.38),(1.85,front-.94,1.80),.033,.033,'iron')
        lantern(1.85,front-.94,1.29);light(1.85,front-.97,1.54,.64)
        barrier(0,0,w,dy)
    group('99 Granary / Confiscation pennant and scattered grain sacks')
    with frame(2.08,3.20,0):
        beam((0,0,2.58),(1.14,0,2.69),.12,.13)
        card('road/pennon',.58,-.065,1.16,.83,1.46,.03)
    sack(3.0,2.31,.015,.81);sack(3.48,2.44,.015,.63)
    for i in range(12):
        x=3.0+R.uniform(-.91,.23);y=2.20+R.uniform(-.89,.04)
        block(x,y,.007,.07,.043,.025,'town/cut_straw')

