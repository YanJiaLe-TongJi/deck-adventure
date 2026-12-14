"""An undershot wheel with a cross-stream axle and a gravity-fed millrace."""
import math, random
from mathutils import Vector
from stone import *
from layout import ORIGINS
from catchment import banks
import existing

# Centre, surface elevation and half-width in bridge metres ordered downstream.
RACE=[(1.95,2.28,.87,.46),(-.30,2.10,.80,.48),(-2.30,.89,.72,.52),(-3.98,-.48,.65,.55),
      (-4.32,-2.10,.51,.55),(-3.90,-3.30,.40,.58),(-3.24,-3.98,.31,.59),
      (-2.55,-4.67,.225,.60),(-1.83,-5.39,.14,.61),(-.95,-5.86,.035,.66),
      (-.08,-6.12,-.075,.73),(.91,-6.27,-.17,.84)]
WHEEL=(-2.55,-4.67,1.28);RADIUS=1.39;ANGLE=-math.pi/4
VELOCITY=.98
# The bottom rim follows the water at 78% of the stream's surface speed.
OMEGA=.78*VELOCITY/RADIUS
def smooth(x):
    x=max(0,min(1,x));return x*x*(3-2*x)
def race_section(x,y):
    best=None
    for a,b in zip(RACE,RACE[1:]):
        dx,dy=b[0]-a[0],b[1]-a[1];t=max(0.,min(1.,((x-a[0])*dx+(y-a[1])*dy)/(dx*dx+dy*dy)))
        dist=math.hypot(x-a[0]-dx*t,y-a[1]-dy*t)
        if best is None or dist<best[0]:best=(dist,a[2]+t*(b[2]-a[2]),a[3]+t*(b[3]-a[3]))
    return best
def river_level(y):return .87-1.04*smooth((-.0-2.44-y)/.55)
def grade(x,y):
    X,Y,Z=ORIGINS['bridge']
    orig=existing.original_rock.ray_cast(Vector((x+X,y+Y,16)),Vector((0,0,-1)),32.)[0]
    old=orig.z-Z if orig is not None else river_level(y)-.92
    toe=banks(y+Y)[1]-X
    inset=toe-x
    shelf=river_level(y)-.43+min(4.18,max(0,inset+.28)*.37)
    shelf+=.12*math.sin(y*.85+x*.49)+.075*math.cos(x*1.33-y*.41)
    shelf=min(shelf,2.58+.11*math.sin(y*.63))
    dist,water,wide=race_section(x,y)
    channel=water-.22+.12*min(dist,wide)+max(0.,dist-wide)*.68
    h=min(shelf,channel)
    mill_gap=math.hypot(max(-6.57-x,0.,x+3.28),max(-6.18-y,0.,y+3.64))
    h=min(h,.435+.28*mill_gap+.12*mill_gap*mill_gap)
    # Raised, tapering gravel noses in the quiet strip between both currents.
    bars=max(.65*math.exp(-((x+1.36)/.82)**2-((y+3.82)/1.18)**2),
             .53*math.exp(-((x+3.97)/1.44)**2-((y+6.68)/.81)**2))
    h+=bars*smooth((dist-wide)/.58)
    # Hand the edge back to the existing rocky slope over two metres.
    edge=min((x+15.70)/2.10,(1.92-x)/1.15,(y+13.17)/2.10,(1.54-y)/1.25)
    return old+(h-old)*smooth(edge)
def riverbank():
    group('34 Mill shore / Sloped shingle, silt and rooted turf')
    rng=random.Random(5557);nx,ny=52,43
    grid=[]
    for j in range(ny+1):
        row=[]
        for i in range(nx+1):
            x=-15.7+17.62*i/nx;y=-13.17+14.71*j/ny
            if i not in (0,nx) and j not in (0,ny):
                x+=rng.uniform(-.082,.082);y+=rng.uniform(-.076,.076)
            row.append((x,y,grade(x,y)))
        grid.append(row)
    for j in range(ny):
        for i in range(nx):
            p=[grid[j][i],grid[j][i+1],grid[j+1][i+1],grid[j+1][i]]
            tris=[(0,1,2),(0,2,3)] if (i+j)%2 else [(0,1,3),(1,2,3)]
            for ids in tris:
                vs=[p[k] for k in ids];x,y,z=[sum(a[k] for a in vs)/3 for k in range(3)]
                d,water,h= race_section(x,y);level=max(river_level(y),water if d<h+1.20 else -2)
                mat='town/shingle' if z<level+.43 else ('road/wet_lip' if z<level+.69 else 'road/frost_verge')
                poly(mat,vs,[(u/2.4,-v/2.4) for u,v,t in vs])
    group('35 Mill shore / Gravel bars, wrack and bankside sedges')
    for sx,sy in [(-7.4,-7.1),(-4.1,-6.88),(-1.36,-7.11),(-8.7,-3.07),(-4.81,-8.7),(-2.85,-9.7),(-8.64,-4.88)]:
        for k in range(6):
            x=sx+rng.uniform(-.53,.53);y=sy+rng.uniform(-.34,.34);z=grade(x,y)
            r=rng.uniform(.055,.20)
            lon=rng.random()*.8;outline=[(x+r*1.45*math.cos(t+lon),y+.72*r*math.sin(t+lon),z+.018) for t in [k*math.tau/6 for k in range(6)]]
            tip=(x-.17*r,y+.08*r,z+.56*r)
            for a,b in zip(outline,outline[1:]+outline[:1]):poly(WET,[a,b,tip],[(.12,.73),(.81,.78),(.42,.20)])
        if grade(sx,sy)>river_level(sy)+.16:
            card('nodes/post/dry_grass',sx,sy,grade(sx,sy),.76,.57,.18)
    for x,y in [(-7.6,-6.73),(-4.98,-8.10),(-3.48,-7.68)]:
        beam((x,y,grade(x,y)+.08),(x+.81,y+.23,grade(x+.81,y+.23)+.07),.085,.078)
def rotor():
    wx,wy,wz=WHEEL
    group('53 Mill / Rotor with fourteen wet paddles')
    with frame(wx,wy,wz,ANGLE,seed=9901):
        def ring(i,r,y):
            t=math.tau*i/14
            return (r*math.cos(t),y,r*math.sin(t))
        for i in range(14):
            for side in (-.29,.29):
                beam(ring(i,RADIUS-.16,side),ring(i+1,RADIUS-.16,side),.18,.15)
                beam(ring(i,RADIUS-.062,side),ring(i+1,RADIUS-.062,side),.064,.067,'wheelrim')
                if i%2==0:beam(ring(i,.13,side),ring(i,RADIUS-.20,side),.135,.137)
            vs=[ring(i,RADIUS-.28,-.35),ring(i+.14,RADIUS,-.35),ring(i+.14,RADIUS,.35),ring(i,RADIUS-.28,.35)]
            poly(OAK,vs,[(0,1),(1,1),(1,0),(0,0)])
            beam(ring(i,RADIUS-.17,-.35),ring(i,RADIUS-.17,.35),.103,.105)
        beam((0,-.44,0),(0,.44,0),.34,.34,'wheelrim')
    group('52 Mill / Fixed axle, mortised bearing trestles')
    with frame(wx,wy,0,ANGLE):
        beam((0,-.72,wz),(0,1.15,wz),.17,.17)
        for y in (-.56,.59):
            for sign in (-1,1):
                beam((sign*.49,y,-.27),(sign*.16,y,wz-.09),.155,.16)
            beam((-.46,y,wz-.16),(.46,y,wz-.16),.19,.18)
            block(0,y,wz-.052,.34,.24,.079,'wheelrim')
def water():
    group('54 Mill / Oriented flowing race and intake')
    starts=[0.]
    for a,b in zip(RACE,RACE[1:]):starts.append(starts[-1]+math.dist(a[:2],b[:2]))
    pairs=[]
    for i,(x,y,z,w) in enumerate(RACE):
        a,b=RACE[max(0,i-1)],RACE[min(len(RACE)-1,i+1)]
        delta=Vector((b[0]-a[0],b[1]-a[1])).normalized();n=Vector((-delta.y,delta.x))
        pairs.append([(x+n.x*w*side,y+n.y*w*side,z) for side in (-1,1)])
    for i,(a,b) in enumerate(zip(pairs,pairs[1:])):
        vs=[a[0],b[0],b[1],a[1]];v,vv=starts[i]/2.15,starts[i+1]/2.15
        poly('town/millwater',vs,[(0,v),(0,vv),(1,vv),(1,v)])
    group('52 Mill / Low stone culvert and pegged oak sluice')
    with frame(-3.91,-2.85,0,ANGLE):
        for sign in (-1,1):
            for j in range(3):block(0,sign*.70,.16+.24*j,1.25,.34,.24,WET)
            beam((-.35,sign*.69,.34),(-.35,sign*.69,1.22),.112,.13)
        beam((-.35,-.84,1.17),(-.35,.84,1.17),.15,.19)
    group('52 Mill / Stone footings, sacks and barrel on an oak landing')
    for x in (-6.34,-3.53):
        for y in (-5.90,-3.96):
            bottom=grade(x,y)-.22
            block(x,y,bottom,.53,.56,max(.22,.48-bottom),BOND)
    for x in (-6.1,-4.95):
        for y in (-4.21,-4.73):
            beam((x,y,grade(x,y)-.16),(x,y,.55),.17,.17)
    for i in range(6):
        beam((-6.38,-4.06-.15*i,.55),(-4.65,-4.06-.15*i,.55),.145,.13)
    for x,y,r in [(-5.92,-4.30,.24),(-5.38,-4.52,.21)]:
        cylinder(x,y,.625,[(0,r*.83),(.11,r),(.43,r),(.54,r*.85)],OAK,12)
        for z in (.70,1.04):cylinder(x,y,z,[(0,r+.01),(.036,r+.01)],'wheelrim',12)
def make():
    with frame(*ORIGINS['bridge'],seed=4701):
        riverbank();rotor();water()

