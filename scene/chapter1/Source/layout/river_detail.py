"""Shared water levels for the rocky drop below the bridge, the race and planted banks."""
from stone import *
from catchment import banks
import hydraulics as h
from layout import ORIGINS
UPSTREAM=-4.58
DOWNSTREAM=-6.43
def riffle():
    group('36 Rock sill / Unbroken sloping water over the riverbed')
    rng=random.Random(762);cols=20;rows=13;grid=[]
    for j in range(rows+1):
        v=j/rows;y=UPSTREAM*(1-v)+DOWNSTREAM*v;east,west=banks(y)
        row=[]
        for i in range(cols+1):
            u=i/cols;x=west+(east-west)*u
            shape=math.sin(math.pi*v)
            t=max(0.,min(1.,v+.085*math.sin(u*6.9+.8)*shape+.035*math.sin(u*21.5)*shape))
            z=-1.65-1.04*t*t*(3-2*t)+.027*math.sin(t*15.4+u*16)*shape
            row.append((x,y,z))
        grid.append(row)
    for j in range(rows):
        for i in range(cols):
            ps=[grid[j+1][i],grid[j+1][i+1],grid[j][i+1],grid[j][i]]
            for which in ((0,1,2),(0,2,3)):
                tri=[ps[k] for k in which];poly('town/rapids',tri,[(x/3.9,(-y-4.58)/1.86) for x,y,z in tri])
    group('37 Rock sill / Submerged ledges, chutes and tailpool eddies')
    for x,y,rad in [(-10.90,-5.57,.34),(-10.62,-5.96,.27),(-7.89,-5.03,.23),(-6.78,-5.56,.37),(-10.52,-6.48,.27),(-7.23,-6.63,.20)]:
        t=max(0,min(1,(UPSTREAM-y)/(UPSTREAM-DOWNSTREAM)))
        z=-1.65-1.04*t*t*(3-2*t)
        outline=[(x+rad*(1.02+.16*math.sin(a*3))*math.cos(a),y+rad*.73*math.sin(a),z-.11) for a in [i*math.tau/8 for i in range(8)]]
        apex=(x-.09*rad,y+.18*rad,z+.27*rad)
        for i,(a,b) in enumerate(zip(outline,outline[1:]+outline[:1])):poly(WET,[a,b,apex],[(.17,.11),(.80,.14),(.42,.81)])
    for x,y,w in [(-10.37,-6.58,.60),(-8.95,-6.61,1.16),(-7.74,-6.73,.69),(-10.14,-7.13,.44),(-8.03,-7.22,.47)]:
        ps=[(x-w/2,y-.31,-2.669),(x+w/2,y-.31,-2.669),(x+w/2,y+.12,-2.669),(x-w/2,y+.12,-2.669)]
        poly('town/foamline',ps,[(0,1),(1,1),(1,0),(0,0)])
def shoreline():
    with frame(*ORIGINS['bridge'],seed=2734):
        group('38 Mill foundation / Jointed stone plinth and drive socket')
        # Mill faces the leat. Its east wall takes the axle in a stone socket.
        courses(-6.41,-3.43,-6.06,-.53,1.07,.29)
        with frame(-3.44,-4.86,-.53,math.pi/2):courses(-1.2,1.12,0,0,1.04,.30)
        with frame(*h.WHEEL,h.ANGLE):
            beam((0,-1.78,0),(0,-.70,0),.236,.236,OAK)
            beam((0,-1.48,-.17),(0,-1.48,.17),.29,.24,'wheelrim')
        group('39 Gravel bars / Shale islands, damp sand, reed clumps and willow roots')
        rng=random.Random(791)
        for xc,yc,n in [(-1.35,-3.8,12),(-2.5,-5.83,9),(-4.14,-6.55,15),(-7.5,-6.55,21),(-8.12,-4.8,17),(-1.15,-6.73,10)]:
            for i in range(n):
                x=xc+rng.uniform(-.83,.83);y=yc+rng.uniform(-.52,.52);z=h.grade(x,y)
                dist,wl,width=h.race_section(x,y)
                if dist<width+.03 or (-6.55<x<-3.3 and -6.18<y<-3.6):continue
                if i%5==0 and z>wl-.065:
                    card('town/sedge',x,y,z-.011,.48+rng.uniform(0,.24),.32+rng.uniform(0,.19),rng.uniform(-.29,.24));continue
                r=rng.uniform(.055,.21);ang=rng.random()*2
                ps=[(x+r*math.cos(t)*1.27,y+r*math.sin(t)*.73,z-.014) for t in [ang+j*math.tau/7 for j in range(7)]]
                tip=(x-.10*r,y+.085*r,z+r*rng.uniform(.28,.60))
                for j,(a,b) in enumerate(zip(ps,ps[1:]+ps[:1])):
                    poly('town/shingle', [a,b,tip],[(.2,.1),(.82,.15),(.42,.72)])
        group('39 Gravel bars / Foam leaving the working paddles')
        for i in range(7,11):
            x,y,z,wide=h.RACE[i];xx,yy,zz,w=h.RACE[i+1]
            dx=xx-x;dy=yy-y;l=math.hypot(dx,dy);n=(-dy/l,dx/l)
            width=.43 if i==7 else .34
            ps=[(x+width*n[0],y+width*n[1],z+.014),(x-width*n[0],y-width*n[1],z+.014),(xx-width*n[0],yy-width*n[1],zz+.014),(xx+width*n[0],yy+width*n[1],zz+.014)]
            poly('town/foamline',ps,[(0,0),(1,0),(1,1),(0,1)])

