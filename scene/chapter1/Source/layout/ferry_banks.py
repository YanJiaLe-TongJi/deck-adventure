"""Tidal marks, rough banks, river-front boundaries and the dockside crane."""
import random
from stone import *
from estuary import section,boundary_point
from rural_detail import boulder
import ferry_survey as s
from landing_sets import rope,barrel

def level(row,x):
    if x<=row[5][0]:
        from west_survey import ground
        return ground(x,row[0][1])
    for a,b in zip(row,row[1:]):
        if a[0]<=x<=b[0]:
            t=(x-a[0])/(b[0]-a[0]);return a[2]+t*(b[2]-a[2])
    return row[-1][2] if x>=row[-1][0] else row[0][2]
def fence(points,base):
    for j,(a,b) in enumerate(zip(points,points[1:])):
        dx=b[0]-a[0];dy=b[1]-a[1];n=math.ceil(math.hypot(dx,dy)/1.46)
        ps=[]
        for k in range(n+1):
            x=a[0]+k/n*dx;y=a[1]+k/n*dy;z=base(x,y);ps.append((x,y,z))
            if not j or k:
                beam((x,y,z-.17),(x+.026,y,z+.78),.119,.119,OAK)
        with frame((a[0]+b[0])/2,(a[1]+b[1])/2,0,math.atan2(dy,dx)):
            barrier(0,0,math.hypot(dx,dy),.105)
        for first,last in zip(ps,ps[1:]):
            for h in (.30,.59):
                p=(*first[:2],first[2]+h);q=(*last[:2],last[2]+h-.015)
                beam(p,q,.081,.094,'postwood')
def shore_detail(side):
    rng=random.Random(335 if side=='wood' else 612)
    near=side=='wood'
    lo,hi=(-52,-26)
    group('129 Bank revetment / Broken shelves, gravel and reeds at surveyed waterline')
    for j in range(49):
        y=lo+(hi-lo)*(j+.28)/49+rng.uniform(-.13,.13)
        bank=section(y);datum=s.water(y)
        a,b=(bank[9],bank[10]) if near else (bank[7],bank[8])
        edge=boundary_point(a,b,datum)[0];sign=1 if near else -1
        for k in range(rng.choice([1,2,3])):
            x=edge+sign*rng.uniform(-.52,.69);d=rng.uniform(.15,.55)
            if not near and -45.6<y<-41.2 and x>-21.6:continue
            z=level(bank,x)
            boulder(x,y,z-.09,d,d*rng.uniform(.68,1.24),1208+j*7+k+int(near)*324)
            if j%4==1 and k==0:
                xw=x+sign*(-.27);yw=y-.43;ww=d*1.8
                ps=[(xw+sx*ww,yw+sy*.37,s.water(yw+sy*.37)+.024) for sx,sy in [(-.5,-1),(.5,-1),(.5,1),(-.5,1)]]
                poly('town/foamline',ps,[(0,1),(1,1),(1,0),(0,0)])
        if j%3==1 or j%5==0:
            x=(bank[12][0] if near else bank[5][0])+sign*rng.uniform(-.25,.37)
            if abs(y-s.axis(x))<2.3 or (not near and -45.9<y<-41.1):continue
            for k in range(3):
                xx=x+rng.uniform(-.22,.25);yy=y+rng.uniform(-.17,.17)
                h=rng.uniform(.36,.69)
                card('town/sedge',xx,yy,level(section(yy),xx)-.045,h*1.16,h,rng.uniform(-.26,.26))
    group('130 Wharf boundaries / Hewn rails and worn landing stones')
    top=lambda x,y:level(section(y),x)
    if near:
        from east_bank import grade
        fence([(-6.86,-41.94),(-6.86,-44.30),(-6.85,-46.75)],grade)
        fence([(-6.80,-38.38),(-6.77,-34.87),(-6.59,-32.58)],grade)
        fence([(-1.04,-39.30),(.26,-38.72),(.74,-35.94)],grade)
        for j in range(12):
            x=-.27+.67*j;y=-32.60+.37*math.sin(j*.74)
            d=rng.uniform(.29,.60);z=grade(x,y)
            boulder(x,y,z-.13,d,d*.66,3322+j,True)
            if j%3==0:card('town/orchard_tree',x,y+.42,grade(x,y+.42)-.03,2.0,2.35,.16)
    else:
        fence([(-21.33,-37.54),(-21.24,-34.80),(-20.92,-32.95)],top)
        fence([(-21.68,-40.70),(-21.70,-41.68)],top)
        fence([(-25.18,-45.44),(-27.91,-45.30),(-29.09,-44.38)],top)
        for j in range(5):
            x=-29.6+j*.77;y=-31.0+.59*math.sin(j*.55);z=top(x,y)
            d=rng.uniform(.33,.94)
            boulder(x,y,z-.13,d,d*.64,4422+j,True)
            if j%2==0:
                h=rng.uniform(1.7,2.8);card('nodes/post/fir_broad',x,y+.26,top(x,y+.26)-.05,h*.75,h,.13)
def crane():
    group('131 Quay crane / Braced lifting mast, twin sheaves and slung cask')
    x,y=-20.32,-44.63
    with frame(x,y,s.LOW,-.04,seed=336):
        for xx in (-.23,.23):
            beam((xx,.10,-.06),(xx,.10,3.08),.18,.20)
            beam((xx,.38,.06),(xx,.10,1.45),.11,.13)
        for z in (.35,1.47,2.87):beam((-.39,.10,z),(.37,.10,z),.13,.17)
        beam((0,.10,2.98),(.10,-1.53,3.24),.17,.22)
        beam((0,.10,1.59),(.08,-1.22,3.16),.14,.15)
        for xx in [-.10,.20]:beam((xx,-1.53,3.22),(xx,-1.53,2.96),.047,.066,'iron')
        rope([(-.12,.16,1.31),(-.12,.19,2.88),(.04,-1.53,3.13),(.04,-1.53,1.32)],.037)
        for t in [-1,1]:rope([(.04,-1.53,1.32),(.04+.30*t,-1.53,.94),(.04+.29*t,-1.53,.43)],.031)
        barrel(.04,-1.53,.36,.29,.62)
        barrier(0,.12,.58,.59)

