"""Sculpted civic landmarks, laid out against the chapter-one overview."""
from stone import *
from joins import arch_section
from streets import CENTER,RADIUS,RIM_Z,BELL,BELL_Z

LIME='town/limestone'
BRONZE='town/bell_bronze'
def ringwall(x,y,profile,m,n=32,gaps=0):
    # A closed meridian creates a hollow vessel with an inner and an outer wall.
    for k in range(n):
        a=k*math.tau/n+gaps;b=(k+1)*math.tau/n-gaps
        def pt(r,z,t):return (x+r*math.cos(t),y+r*math.sin(t),z)
        for (z0,r0),(z1,r1) in zip(profile,profile[1:]+profile[:1]):
            vs=[pt(r0,z0,a),pt(r0,z0,b),pt(r1,z1,b),pt(r1,z1,a)]
            poly(m,vs,[(k/4,.95),((k+1)/4,.95),((k+1)/4,.09),(k/4,.09)])
        if gaps:
            for t in (a,b):
                vs=[pt(r,z,t) for z,r in profile]
                poly(m,vs,[(r,z) for z,r in profile])
def robe(rings,material):
    rr=[]
    for z,rx,ry,cx,cy,fold in rings:
        rr.append([(cx+(rx+fold*(1+math.cos(8*t))*.5)*math.cos(t),cy+(ry+fold*(1+math.cos(8*t))*.5)*math.sin(t),z) for t in [i*math.tau/32 for i in range(32)]])
    for j,(lo,hi) in enumerate(zip(rr,rr[1:])):
        for i in range(32):
            k=(i+1)%32
            poly(material,[lo[i],lo[k],hi[k],hi[i]],[(i/16,lo[i][2]/2),(1/16+i/16,lo[i][2]/2),(1/16+i/16,hi[i][2]/2),(i/16,hi[i][2]/2)])
    poly(material,rr[-1],[(x+.5,y+.5) for x,y,z in rr[-1]])
def fountain():
    with frame(*CENTER,RIM_Z,seed=21021):
        group('72 Riven fountain / Chipped hollow basin and ring plinth')
        cylinder(0,0,0,[(0,2.21),(.11,2.21),(.18,2.13)],LIME,36)
        ringwall(0,0,[(.18,2.08),(.32,2.09),(.37,2.00),(.67,1.94),(.70,1.66),(.22,1.56)],'town/vault',36,.002)
        ringwall(0,0,[(.66,1.95),(.69,2.06),(.80,2.06),(.835,1.99),(.835,1.63),(.78,1.59),(.69,1.62)],LIME,36,.003)
        p=[(1.66*math.cos(i*math.tau/48),1.66*math.sin(i*math.tau/48),.586) for i in range(48)]
        poly('town/pool',p,[(x/2.1,y/2.1) for x,y,z in p])
        wallpoly([(2.12*math.cos(i*math.tau/32),2.12*math.sin(i*math.tau/32)) for i in range(32)])
        cylinder(0,.08,.54,[(0,.66),(.12,.72),(.21,.72),(.29,.60),(.72,.55),(.80,.66),(.91,.66),(.95,.51)],LIME,8)
        group('73 Saint of the spring / Carved mantle hood and stone ewer')
        with frame(0,.08,1.48):
            robe([(0,.47,.30,0,0,.073),(.22,.43,.29,-.02,0,.08),(.76,.28,.22,.02,.02,.06),(1.02,.30,.20,.02,.02,.035),(1.38,.39,.20,0,.03,.05),(1.50,.17,.14,-.02,.02,.025)],LIME)
            for side in (-1,1):
                beam((.31*side,.03,1.30),(.43*side,-.16,.95),.30,.29,LIME)
                beam((.42*side,-.15,.97),(.19*side,-.32,1.06+.12*side),.21,.21,LIME)
            robe([(1.36,.24,.20,-.04,.03,.018),(1.52,.29,.22,-.04,.035,.017),(1.84,.255,.23,-.04,.035,.016),(2.00,.17,.16,-.06,.05,.01),(2.10,.045,.07,-.09,.065,0)],LIME)
            card('town/saint_face',-.04,-.205,1.48,.375,.467)
            cylinder(.08,-.32,.78,[(0,.10),(.09,.16),(.29,.21),(.40,.12),(.44,.13)],LIME,12)
        group('74 Spring / Four carved overflow spouts and streams')
        for k in (0,1,3):
            with frame(0,.08,0,k*math.pi/2):
                beam((0,-.46,1.24),(0,-.68,1.20),.17,.13,LIME)
                points=[(0,-.67-.72*t,1.22-.65*t*t) for t in [i/7 for i in range(8)]]
                for a,b in zip(points,points[1:]):beam(a,b,.041,.036,'town/millwater')
        group('75 Western turret / Red shingle lookout and arrow loops')
        with frame(-7.99,.91,0):
            cylinder(0,0,0,[(0,1.02),(.36,1.05),(.53,.93),(3.28,.89),(3.38,1.05),(3.61,1.06)],'town/vault',12)
            for x in (-.26,.26):
                card('closed',x,-.88,1.72,.16,.76)
            cylinder(0,0,3.55,[(0,1.39),(.14,1.32),(1.19,.23),(1.44,.07)],'shingles',10)
            cylinder(0,0,4.94,[(0,.10),(.39,.05)],'iron',8)
            barrier(0,0,2.01,1.95)
        group('76 Occupation / Signal grate, red standards and shattered rail')
        for x,y in [(-6.51,2.7),(6.72,3.5)]:
            beam((x,y,.04),(x,y,3.75),.12,.15)
            beam((x-.75,y,3.54),(x+.79,y,3.54),.10,.11)
            card('road/pennon',x,y-.025,1.34,1.3,2.21);barrier(x,y,.25,.24)
        with frame(7.30,-.54,0):
            pier(0,0,0,.87,.36)
            for x,y in [(-.56,-.38),(.55,-.38),(0,.57)]:
                beam((x,y,.515),(-.23*x,-.23*y,2.51),.13,.14,'iron')
            cylinder(0,0,.74,[(0,.43),(.14,.60),(.24,.65)],'wheelrim',12)
            card('fire_strip',0,-.025,.92,1.18,1.97)
            light(0,-.19,1.68,1.65);barrier(0,0,1.38,1.15)
        for x,y in [(-4.6,-5.8),(4.75,-5.6)]:brazier(x,y,0)

def porch():
    group('84 Broken campanile / Open triplet porch and receding nave')
    portals=[(-3.29,.94,1.83,.96),(0,1.22,2.08,1.35),(3.29,.94,1.83,.96)]
    for x,r,spring,rise in portals:
        for sign in (-1,1):
            k=x+sign*(r+.16);block(k,0,0,.54,1.18,.24,LIME)
            for j in range(5):block(k,0,.24+j*(spring-.24)/5,.38,1.00,(spring-.24)/5-.013,LIME)
            block(k,0,spring-.17,.51,1.12,.16,LIME)
            barrier(k,0,.46,1.07)
        arch_section(x,0,spring,r,rise,.31,1.06,LIME,17)
    # Broken silhouette and two open storeys are cut from masonry courses.
    rng=random.Random(22613);row=.35
    for j in range(25):
        z=j*row;x=-5.17
        while x<5.13:
            wd=min(5.17-x,rng.uniform(.49,.90))
            if wd<.08:break
            xx=x+wd/2;zz=z+row/2
            crown=8.71-abs(xx+.04)*1.63+.26*math.sin(3.4*xx)
            if xx>1.4:crown-=.62
            solid=zz<crown
            for cx,r,base,rise in portals:
                if abs(xx-cx)<r+.35 and (zz<base or ((xx-cx)/(r+.39))**2+((zz-base)/(rise+.37))**2<1):solid=False
            if abs(xx)<.94 and (4.91<zz<6.22 or (zz>=6.22 and (xx/1.04)**2+((zz-6.22)/1.29)**2<1)):solid=False
            if solid:
                block(xx,.14,z,wd-.012,.67+(.09 if j%7==0 else 0),row-.013,'town/vault')
                if j<6:barrier(xx,.14,wd,.66)
            x+=wd
    arch_section(0,-.04,6.18,.96,1.21,.24,.98,LIME,15)
    for side in (-1,1):
        with frame(side*4.65,.45,0):
            for j in range(4):
                w=.95-.12*j;block(0,-.16*j,j*.73,w,1.6-.17*j,.72,LIME)
            barrier(0,-.16,.98,1.54)
        with frame(side*4.84,2.44,0,math.pi/2):
            courses(-1.6,1.35,0,0,1.36 if side>0 else 2.27,.52)
            barrier(-.12,0,3.2,.58)
    # Only the side lights keep glass; the central bell aperture is empty.
    for x in (-3.29,3.29):
        card('town/leaded_glass',x,.30,1.71,1.64,1.13)
    card('town/rose',0,-.385,3.88,.97,.96)
    beam((-1.12,.19,5.82),(1.18,.19,5.55),.18,.22)
    beam((.54,.19,5.63),(.17,.19,4.95),.105,.12)
def belfry():
    with frame(*BELL,BELL_Z,seed=22022):
        group('80 Bell close / Stone court on its own hillside')
        # Irregular apron follows the northern knoll. The two southern mouths
        # meet their own graded roads at the same physical elevation.
        outline=[(-6.7,-3.5),(-3.9,-4.34),(1.19,-4.34),(3.54,-4.65),(5.72,-4.15),(7.06,-2.72),(7.78,1.65),(6.94,5.30),(4.45,6.5),(-4.9,6.15),(-7.5,4.69),(-8.09,.28)]
        for i,(a,b) in enumerate(zip(outline,outline[1:]+outline[:1])):
            top=[(0,0,0),(*a,0),(*b,0)];poly('road/causeway',top,[((BELL[0]+x)/1.90,-(BELL[1]+y)/1.90) for x,y,z in top],True)
            def terrain(p,d,z):
                v=Vector(p);v.normalize()
                return(p[0]+v.x*d,p[1]+v.y*d,z)
            if i in (0,1,2,3,4):
                # Pack each mortared threshold against the hill. Top starts behind
                # its exposed masonry course; the toe is buried in the surveyed rock.
                for start,end,inner,outer in [(0,.62,-.17,-.31),(.62,1.55,-.31,-.68),(1.55,3.90,-.68,-2.95)]:
                    corners=[terrain(a,start,inner),terrain(b,start,inner),terrain(b,end,outer),terrain(a,end,outer)]
                    corners.reverse()
                    poly(EARTH,corners,[((x+BELL[0])/3.1,-(y+BELL[1])/3.1) for x,y,z in corners])
                continue
            v=[(*a,-.027),(*b,-.027),terrain(b,1.14,-.91),terrain(a,1.14,-.91)]
            poly(GNEISS,v,[(0,0),(2.2,0),(2.2,.68),(0,.68)])
            v=[terrain(a,1.14,-.91),terrain(b,1.14,-.91),terrain(b,4.65,-5.57),terrain(a,4.65,-5.57)]
            poly(EARTH,v,[(0,0),(2.2,0),(2.2,2.28),(0,2.28)])
        group('81 Bell close / Chipped ledger stones and memorial verge')
        for x,y in [(-5.75,.8),(-5.54,2.0),(5.23,2.44),(4.94,3.54)]:
            with frame(x,y,0,-.17+x*.035):
                block(0,0,.016,.68,1.19,.095,LIME)
                block(0,.38,.11,.53,.16,.55,'town/vault');barrier(0,0,.70,1.18)
        with frame(-.08,1.57,.42):porch()
        group('85 Fallen tenor bell / Flared bronze rim, inner throat and clapper')
        with frame(3.63,-1.11,.014,.30):
            # A tipped bell faces the visitor, revealing the hollow mouth.
            profile=[(0,.91),(.11,.94),(.21,.89),(.33,.73),(.63,.61),(1.03,.43),(1.27,.36),(1.34,.27),(1.23,.20),(.96,.34),(.58,.50),(.28,.66),(.12,.79),(0,.81)]
            for i in range(28):
                def point(z,r,k):
                    t=k*math.tau/28
                    return (r*math.cos(t),z*.91-r*math.sin(t)*.41,r*math.sin(t)*.91+z*.41+.88)
                for (z,r),(zz,rr) in zip(profile,profile[1:]+profile[:1]):
                    poly(BRONZE,[point(z,r,i),point(z,r,i+1),point(zz,rr,i+1),point(zz,rr,i)],[(i/7,z),((i+1)/7,z),((i+1)/7,zz+.018),(i/7,zz+.018)])
            beam((.01,.98,1.31),(-.10,.21,.78),.10,.10,'iron')
            cylinder(-.09,.20,.66,[(0,.10),(.10,.15),(.21,.08)],BRONZE,10)
            barrier(0,.46,1.88,1.66)
        group('86 Votive niche / Candle shelf, small canopy and wax')
        with frame(-4.04,-1.35,0):
            pier(0,0,0,.83,.55);block(0,.12,.68,1.15,.75,.17,LIME)
            for x in (-.47,.47):beam((x,.17,.84),(x,.17,1.88),.11,.12)
            beam((-.61,.17,1.78),(0,.17,2.25),.17,.35);beam((0,.17,2.25),(.61,.17,1.78),.17,.35)
            for i in range(5):
                x=(i-2)*.164;y=-.085+.057*(i%2);h=.17+.04*(i%3)
                cylinder(x,y,.85,[(0,.053),(h,.049)],'ivory',8)
                card('fire_strip',x,y-.008,.85+h,.078,.13)
            light(0,-.20,1.30,.65);barrier(0,0,1.04,.78)
        for x,y in [(-2.08,-1.64),(2.20,-1.77)]:brazier(x,y,0)
        group('87 North ridge / Fir groves and blue alpine silhouette')
        for i in range(24):
            gx=(-16.,-9.6,7.8,16.)[i%4];x=gx+R.uniform(-3.8,3.8);y=7.5+R.uniform(.2,7.2)
            h=R.uniform(4.1,6.8);card('nodes/post/fir_broad' if i%3==0 else 'nodes/post/fir_tall',x,y,-.9,h*.58,h)
def surroundings():
    group('90 Alpine catchment / Continuous horizon and distant earth')
    card('nodes/post/valley',0,79.,-3.9,184.,32.)
    for i in range(3):card('nodes/post/treeline',-62.+i*58.,71.5,-3.7,58.7,10.9)
    flat(EARTH,-91.,-39.,93.,80.,-6.18,5.8)

