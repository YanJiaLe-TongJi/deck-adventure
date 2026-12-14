"""The water crossings, working mill, fruit chapel and the upper town's ruined fountain."""
import math
import random
from meshwork import Mesh
from plan import xy, uv, NODES, dry, water_height, PLAZA_Z, STREET_LEVELS, EDGE_LINES
from earth import QUAYS,CIVIC
from architecture import EAST,FARM
from forts import arch, brick_foot, pennant


def bridges(city):
    for a,b,width,stone in [('bridge_foot','bridge_head',4.88,True),('lower_bridge','dock',2.65,False),
                             ('west_steps','wood_bridge',2.94,False)]:
        ax,ay=xy(*NODES[a]);bx,by=xy(*NODES[b]);ang=math.atan2(by-ay,bx-ax);length=math.dist((ax,ay),(bx,by))
        za,zb=city.level(ax,ay)+.09,city.level(bx,by)+.09
        if b=='wood_bridge':zb=STREET_LEVELS[b]+.09
        def deck(f):return za+(zb-za)*f+(.88 if stone else .42)*math.sin(math.pi*f)
        m=Mesh(876 if stone else 761)
        if stone:
            span=length*.78;half=width/2
            def inner(x):
                w=abs(x-length/2)/(span/2)
                return -1.75+(2.78*math.sqrt(max(0,1-w*w)) if w<1 else 0)
            samples=sorted(set([0,length]+[length/2+span/2*math.cos(i*math.pi/28) for i in range(29)]))
            for x0,x1 in zip(samples,samples[1:]):
                lo0,lo1=inner(x0),inner(x1);hi0=deck(x0/length)-.14;hi1=deck(x1/length)-.14
                m.solid([(x0,-half,lo0),(x1,-half,lo1),(x1,-half,hi1),(x0,-half,hi0)],
                        (0,width,0),'ashlar')
            # Voussoirs on both elevations and a continuous, clear barrel vault.
            for side in (-1,1):
                for i in range(20):
                    def pt(j,r,rz):
                        t=math.pi*j/20
                        return length/2+r*math.cos(t),width/2*side,-1.75+rz*math.sin(t)
                    pts=[pt(i+.012,span/2,2.78),pt(i+1-.012,span/2,2.78),
                         pt(i+1-.012,span/2+.36,3.13),pt(i+.012,span/2+.36,3.13)]
                    m.solid(pts,(0,side*.12,0),'ashlar')
            count=round(length/.65)
            for i in range(count):
                f=(i+.5)/count;x=length*f;h=deck(f)
                for j in range(5):
                    m.box(x,(j-2)*width/5,h-.15,length/count-.013,width/5-.014,.19,'pavers',bevel=.022)
                for s in (-1,1):
                    y=s*(width/2-.16)
                    m.box(x,y,h-.09,length/count+.013,.38,.72,'ashlar',bevel=.036)
                    m.box(x,y,h+.62,length/count+.009,.48,.115,'ashlar',bevel=.025)
                    if i in (0,count-1):m.box(x,y,h-.12,.61,.66,1.11,'ashlar',bevel=.045)
                    elif i%5==2:
                        m.box(x,s*(half+.06),h-.63,.32,.30,.42,'rock',bevel=.047)
                        m.box(x,s*(half+.11),h-.27,.48,.42,.18,'ashlar',bevel=.042)
        else:
            count=math.ceil(length/.34)
            for i in range(count):
                x=(i+.5)*length/count;z=deck(x/length)
                m.box(x,0,z-.17,length/count-.016,width,.21,'boards',bevel=.018)
                m.box(x,0,z-.25,length/count+.012,width-.12,.10,'beam')
            for side in (-1,1):
                y=side*(width/2-.13);n=max(2,round(length/2.2))
                for i in range(n+1):
                    t=i/n;x=t*length;z=deck(t);low=water_height(ax+(bx-ax)*t,ay+(by-ay)*t)-.52
                    m.box(x,y,low,.19,.21,z-low+1.04,'oak',bevel=.026)
                    if i<n:
                        zz=deck((i+1)/n)
                        m.beam((x,y,z+.78),(x+length/n,y,zz+.78),.09,'boards',n=4)
                        m.beam((x,y,z-.32),(x+length/n,y,zz-.32),.15,'beam',n=4)
        ob=m.object('Mill bridge • stone barrel vault' if stone else 'Timber crossing • '+a,QUAYS)
        ob.location=(ax,ay,0);ob.rotation_euler.z=ang
    m=Mesh(344)
    from masonry import offset
    shore=EDGE_LINES['wood_bridge','river_street']
    for i in range(8):
        a=i*.34/shore.length;b=(i+1)*.34/shore.length
        def end(t,side):
            xx,yy=offset(shore,t,side);h=STREET_LEVELS['wood_bridge']+.12
            blend=min(1,t*shore.length/2.0)
            return xx,yy,h+(city.level(xx,yy)+.028-h)*blend
        m.solid([end(a,-1.49),end(b,-1.49),end(b,1.49),end(a,1.49)],(0,0,-1.8),'pavers')
    for u,v,le,wi,deg in [(167,706,10.6,3.0,16),(266,669,10.0,2.5,17),(351,464,4.6,2.25,24)]:
        x,y=xy(u,v);z=city.level(x,y)+.15;a=math.radians(deg);local=Mesh(u)
        for i in range(round(le/.34)):
            n=round(le/.34);local.box((i+.5)*le/n-le/2,0,-.19,le/n-.015,wi,.21,'boards')
        for s in (-1,1):
            for i in range(6):local.box((i/5-.5)*le,s*(wi/2-.12),-3.7,.20,.21,4.05,'oak',bevel=.025)
        m.append(local,(x,y,z),a)
    # Quay hoist, hanging chain and bundled cargo.
    x,y=xy(155,703);z=dry(x,y)
    m.beam((x,y,z),(x,y,z+3.85),.18,'oak',n=6)
    m.beam((x,y,z+3.67),(x+2.72,y,z+3.94),.145,'beam',n=5)
    m.beam((x,y,z+2.0),(x+1.93,y,z+3.84),.12,'boards')
    m.beam((x+2.52,y,z+3.91),(x+2.52,y,z+.95),.035,'iron')
    m.object('Timber wharves, piles and quay hoist',QUAYS)


def mill(city):
    cx,cy=xy(535,746);z=city.level(cx,cy);m=Mesh(1547)
    m.lathe(0,0,[(-.40,4.06,4.06),(.20,4.09,4.09),(2.56,3.64,3.64)],'rock',24)
    for row in range(5):
        n=23
        for i in range(n):
            a=(i+.50*(row%2))*math.tau/n;b=a+math.tau/n-.008
            r=4.34-.087*row;zr=.01+.51*row
            m.solid([(r*math.cos(a),r*math.sin(a),zr),(r*math.cos(b),r*math.sin(b),zr),
                      ((r-.083)*math.cos(b),(r-.083)*math.sin(b),zr+.48),
                      ((r-.083)*math.cos(a),(r-.083)*math.sin(a),zr+.48)],(-.18*math.cos((a+b)/2),-.18*math.sin((a+b)/2),0),'ashlar')
    m.lathe(0,0,[(2.47,3.94,3.94),(3.05,3.71,3.71),(7.47,2.63,2.63),(9.62,2.42,2.42)],
            'chalk',20)
    for row in range(5):
        h=9.46+row*.52;r=2.95-row*.51
        m.lathe(0,0,[(h,r,r),(h+.59,max(.15,r-.59),max(.15,r-.59))],'roof',16,alternate=True)
    m.beam((0,0,11.7),(0,0,12.35),.13,'oak',.044)
    # The frame is slightly proud of the taper. Local -Y faces the overview lens.
    for h,yy,w,hh in [(.1,-4.05,1.24,2.12),(4.05,-3.43,.56,.92),(7.0,-2.72,.48,.82)]:
        m.box(.45,yy,h,w+.18,.17,hh+.13,'ashlar',bevel=.065)
        m.box(.45,yy-.10,h+.04,w,.15,hh,'beam' if h<1 else 'glazing',bevel=.053)
    for a in range(11):
        def vous(t,r):
            return .45+r*math.cos(t),-4.18,1.68+r*math.sin(t)
        t0=(a+.018)*math.pi/11;t1=(a+.98)*math.pi/11
        m.solid([vous(t0,.60),vous(t1,.60),vous(t1,.87),vous(t0,.87)],(0,.28,0),'ashlar')
    for s in (-1,1):brick_foot(m,.45+s*.73,.05,.28,.24,1.62,-4.18)
    hub=8.96;front=-3.0
    m.beam((0,front+.95,hub),(0,front-1.05,hub),.53,'beam',.48,n=12)
    m.beam((0,front-1.03,hub),(0,front-1.24,hub),.40,'gold',.33,n=10)
    for j in range(8):
        t=math.tau*j/8;xx=.31*math.cos(t);zz=hub+.31*math.sin(t)
        m.beam((xx,front-1.20,zz),(xx,front-1.28,zz),.055,'iron',n=6)
    for i in range(4):
        a=math.radians(40)+i*math.pi/2;c,s=math.cos(a),math.sin(a)
        def p(t,w,f=0):return(c*t-s*w,front-.61-f,hub+s*t+c*w)
        m.beam(p(.3,0),p(7.44,0),.19,'beam',.095)
        m.beam(p(2.20,1.51),p(7.17,1.51),.09,'oak',.075)
        for j in range(7):
            t=2.17+j*.83;m.beam(p(t,-.16),p(t,1.71),.072,'boards',n=5)
        for j in range(6):
            t=2.25+j*.82
            m.solid([p(t,.12,.05),p(t+.79,.12,.05),p(t+.79,1.46,.13),p(t,1.46,.13)],(0,.057,0),'sail')
    m.lathe(0,0,[(2.46,3.95,3.95),(2.64,3.96,3.96)],'ashlar',24)
    ob=m.object('Harvest mill • four framed linen sails',FARM);ob.location=(cx,cy,z)
    # A spoked harvest cart carries tied bales. Axles join each wheel pair.
    cx,cy=xy(633,766);z=city.level(cx,cy);hay=Mesh(222)
    for x in (-1.25,1.25):
        hay.beam((x,-1.25,.80),(x,1.25,.80),.12,'iron',n=8)
        for side in (-1,1):
            y=side*1.07
            for i in range(16):
                a=i*math.tau/16;b=(i+1)*math.tau/16
                def pp(t,r):return (x+r*math.cos(t),y-.09,.80+r*math.sin(t))
                hay.solid([pp(a,.69),pp(a,.82),pp(b,.82),pp(b,.69)],(0,.18,0),'oak')
                hay.solid([pp(a,.81),pp(a,.855),pp(b,.855),pp(b,.81)],(0,.18,0),'iron')
                if i%2==0:hay.beam((x,y,.80),(x+.72*math.cos(a),y,.80+.72*math.sin(a)),.051,'boards',n=5)
            hay.beam((x,y-.19,.80),(x,y+.19,.80),.155,'oak',n=10)
    for j in range(6):hay.box(0,(j-2.5)*.30,.95,3.79,.29,.16,'boards',bevel=.025)
    for s in (-1,1):
        for i in range(2):hay.box(0,s*.91,1.11+i*.25,3.85,.090,.22,'oak',bevel=.024)
        for i in (-1,1):hay.box(i*1.78,s*.91,1.03,.13,.14,.73,'beam')
        hay.beam((1.73,s*.65,1.03),(3.18,s*.55,.80),.065,'oak')
    for i in range(3):
        for j in range(2):
            x=(i-1)*1.02;y=(j-.5)*.78;h=1.42+(i==1)*.12
            hay.box(x,y,h,.99,.79,.72,'straw',bevel=.14)
            for off in (-.30,.30):hay.box(x+off,y,h-.02,.038,.82,.76,'boards',bevel=.012)
    hay.box(.17,0,2.18,1.42,.89,.64,'straw',bevel=.16)
    ob=hay.object('Harvest wagon • tied sheaves',FARM);ob.location=(cx,cy,z);ob.rotation_euler.z=math.radians(-17)


def chapel(city):
    cx,cy=xy(1253,707);z=city.level(cx,cy);m=Mesh(729)
    m.box(0,2.10,-.22,3.71,5.24,.28,'earth',bevel=.08)
    for row in range(8):
        for col in range(5):
            if row>1 and m.rng.random()<.19:continue
            m.box((col-2)*.68,-.18+row*.59,.049,.65,.565,m.rng.uniform(.052,.081),'pavers',bevel=.025)
    arch(m,.94,1.55,1.03,.32,top=3.22,jamb=.39,gothic=True)
    # Bell opening above the pointed entrance. One voussoir is weathered away on the flank.
    top=Mesh(29);arch(top,.62,.91,.78,.24,top=1.87,jamb=.23,gothic=True)
    m.append(top,(.19,0,3.18))
    m.beam((-.44,.03,4.33),(.81,.03,4.33),.085,'oak',n=6)
    m.lathe(.19,.03,[(3.64,.28,.28),(3.69,.30,.30),(3.74,.247,.247),(3.89,.18,.18),
                     (4.12,.127,.127),(4.19,.065,.065)],'gold',14)
    m.beam((.19,.03,4.15),(.19,.03,4.36),.045,'iron')
    m.beam((.19,.03,3.61),(.19,.03,3.77),.042,'iron');m.rock(.19,.03,3.60,.070,.070,.080,'iron')
    for s in (-1,1):
        brick_foot(m,s*1.47,-.22,.58,1.51,2.3)
        for j in range(7):
            y=.72+j*.60;h=(2.7 if s<0 else 1.6)+.83*math.sin(j*.81+s)-.15*j
            brick_foot(m,s*1.72,-.18,.57,.64,max(.55,h),y)
        for j in range(3):
            m.box(s*2.08,j*1.82+.55,-.17,.56,.69,1.1+(j%2)*.66,'ashlar',bevel=.078)
    for i in range(3):
        y=2.15+i*.94
        m.beam((-1.7,y,2.0),(-.35,y,3.24),.14,'beam',.10,n=5)
        if i<2:m.beam((-.35,y,3.24),(1.62,y,1.47),.13,'beam',.10,n=5)
    for j in range(12):
        x=m.rng.uniform(-2.9,3.9);y=m.rng.uniform(-2.2,4.7)
        if abs(x)<1.1 and y<1.2:continue
        m.box(x,y,-.17,.58,.44,.39,'ashlar',m.rng.uniform(-1,1),.04)
    for i in range(3):m.box(0,-.8-i*.49,-.19-i*.07,2.80,.57,.30,'ashlar',bevel=.06)
    # The broken roof exposes the nave behind the high bell wall from the orchard camera.
    for y in (1.8,3.5,4.7):
        m.beam((-1.66,y,1.48),(-.45,y,3.40),.16,'beam',.14,n=5)
        m.beam((-.45,y,3.40),(1.71,y,1.52),.16,'oak',.14,n=5)
    for j in range(5):brick_foot(m,-1.53+j*.71,-.13,.69,.66,1.73+.33*math.sin(j),4.68)
    for i in range(22):
        s=1 if i<14 else -1;t=i/(14 if s>0 else 8)
        xx=s*(1.63+.18*math.sin(t*18));yy=-.56
        m.rock(xx,yy,max(.25,3.15-.18*(i if s>0 else i-14)),.18,.13,.24,'leaf',6)
    ob=m.object('Ruined wayside chapel • nave and open bell gable',EAST)
    ob.location=(cx,cy,z);ob.rotation_euler.z=math.radians(-27);ob.scale=(1.45,1.66,1.94)


def fountain_and_banners(city):
    m=Mesh(2122);cx,cy=xy(901,198);z=PLAZA_Z+.05
    for i in range(22):
        a=i*math.tau/22;b=(i+1)*math.tau/22
        for row in range(2):
            h=.12+row*.37;ang=row*.09
            pts=[(cx+r*math.cos(t+ang),cy+r*math.sin(t+ang),z+h) for r,t in
                 [(3.40,a+.005),(4.04,a+.005),(4.04,b-.005),(3.40,b-.005)]]
            if row==0 or i not in (12,13,14,16):m.solid(pts,(0,0,.37),'ashlar')
    m.lathe(cx,cy,[(z,4.24,4.24),(z+.16,4.22,4.22)],'ashlar',22)
    m.lathe(cx,cy,[(z+.17,3.54,3.54),(z+.37,3.53,3.53)],'water',24)
    ax,ay=cx-.82,cy+.48
    m.lathe(ax,ay,[(z+.20,1.26,1.26),(z+.55,1.44,1.44),(z+.81,.85,.85),(z+2.45,.68,.68)],'ashlar',8)
    for hh,rad in [(1.04,.91),(1.78,.83),(2.28,.80)]:
        m.lathe(ax,ay,[(z+hh-.07,rad-.07,rad-.07),(z+hh,rad,rad),(z+hh+.10,rad,rad),
                       (z+hh+.15,rad-.11,rad-.11)],'pavers',12)
    for a in (.1,2.15,4.2):
        c,s=math.cos(a),math.sin(a)
        m.beam((ax+.55*c,ay+.55*s,z+1.73),(ax+1.03*c,ay+1.03*s,z+1.76),.124,'gold',.092,n=8)
        for k in range(6):
            def drop(t):return ax+(1.01+1.08*t)*c,ay+(1.01+1.08*t)*s,z+1.76-1.37*t*t
            m.beam(drop(k/6),drop((k+1)/6),.035-.011*k/6,'shallows',n=6)
    for i in range(5):m.box(ax,ay,z+2.1+i*.47,.98,.98,.46,'ashlar',.13,.055)
    m.box(ax,ay,z+4.37,1.26,1.22,.38,'ashlar',.18,.07)
    for i in range(9):
        a=i*.45+2.5;r=3.39+(i%3)*.55
        m.rock(cx+r*math.cos(a),cy+r*math.sin(a),z+.30,.45,.41,.38,'ashlar')
    for u,v,h in [(945,166,6.1),(1054,162,6.4),(645,940,4.5),(734,940,4.6)]:
        x,y=xy(u,v);base=city.level(x,y);s=1 if v<200 else .65
        for sg in (-1,1):
            m.beam((x+sg*1.32*s,y,base),(x+sg*1.32*s,y,base+h),.13*s,'oak',.10*s,n=7)
            m.lathe(x+sg*1.32*s,y,[(base+h,.21*s,.21*s),(base+h+.38*s,.04,.04)],'gold',7)
        pennant(m,x,y,base+h-.19,2.27*s,h*.70)
    # Ember baskets, burned cart frames and stockpiles stay at the edge of the boss floor.
    for u,v in [(998,169),(1097,178)]:
        x,y=xy(u,v);h=PLAZA_Z
        for i in range(7):
            a=i*math.tau/7;dx,dy=math.cos(a),math.sin(a)
            m.beam((x+.46*dx,y+.46*dy,h+.13),(x+.75*dx,y+.75*dy,h+1.25),.07,'iron')
            m.rock(x+.34*dx,y+.34*dy,h+.94,.30,.29,.35,'ember',6)
        m.lathe(x,y,[(h+.54,.42,.42),(h+.77,.61,.61)],'iron',10)
    m.object('Broken fountain, war banners and braziers',CIVIC)


def market(city):
    from plan import MARKET_COURT
    from shapely.ops import nearest_points
    from shopfronts import merchandise,vessel
    shops={l['name']:l for l in city.lots}
    for index,(owner,w,canvas,goods,pitch) in enumerate([
            ('Turners hall',4.48,'sail','baker',(814,433,-11)),
            ('Drapers exchange',4.26,'wine','cloth',(940,398,-13)),
            ('House of measures',3.36,'linen','scales',(888,478,-16)),
            ('Cross street bakehouse',3.35,'sail','baker',None)]):
        if pitch:
            u,v,angle=pitch;xx,yy=xy(u,v)
        else:
            shop=shops[owner];center=MARKET_COURT.centroid;p=nearest_points(shop['foot'],center)[0]
            dx,dy=center.x-p.x,center.y-p.y;dist=math.hypot(dx,dy);dx/=dist;dy/=dist
            angle=math.degrees(math.atan2(dx,-dy));xx=p.x+dx*1.76;yy=p.y+dy*1.76
        lot=city.slot(xx,yy,w,2.44,angle)
        if not lot:continue
        x,y=lot;z=city.level(x,y);s=Mesh(1990+index)
        for xx in (-w/2,w/2):
            for yy in (-1.12,1.12):
                s.beam((xx,yy,-.06),(xx,yy,3.44 if yy>0 else 2.90),.082,'oak',.059,n=6)
        for j in range(8):
            a=w*(j/8-.5);b=w*((j+1)/8-.5)
            for row in range(5):
                def roof(t,xx):return (xx,1.15-2.37*t,3.38-.49*t-.30*math.sin(math.pi*t))
                mat=canvas if j%2 else ('linen' if canvas!='linen' else 'sail')
                s.solid([roof(row/5,a),roof(row/5,b),roof((row+1)/5,b),roof((row+1)/5,a)],(0,0,-.027),mat)
            top=roof(1,a)[2]
            s.solid([(a,-1.22,top),(b,-1.22,top),(b,-1.23,top-.19),((a+b)/2,-1.23,top-.25),
                     (a,-1.23,top-.19)],(0,.035,0),mat)
        merchandise(s,goods,-w*.09,-.49,w*.66)
        for xx in (-w*.48,w*.48):
            s.beam((xx,-1.10,2.53),(xx,-.64,2.93),.048,'oak',n=5)
        s.beam((-w*.48,1.1,2.26),(w*.48,1.1,2.26),.055,'oak',n=6)
        if goods=='cloth':
            for j,color in enumerate(('wine','linen','glazing')):
                x0=(j-1)*w*.235
                s.solid([(x0-.29,1.08,2.27),(x0+.29,1.08,2.27),
                         (x0+.28,.96,1.38+.17*j),(x0-.30,.98,1.35+.17*j)],(0,.036,0),color)
        else:
            for j in range(3):
                xx=(j-1)*w*.205
                vessel(s,xx,.66,.025,.24,.55+.09*(j%2),'oak' if goods=='cooper' else 'linen')
        ob=s.object(owner+' • '+goods+' market pitch',CIVIC)
        ob.location=(x,y,z);ob.rotation_euler.z=math.radians(angle);ob['market_pitch']=goods


def sheltered_gardens(city):
    from shapely.geometry import Point
    from shapely.ops import unary_union,polylabel
    from plan import PUBLIC_PAVING,TOWN,PLAZA,THRESHOLDS,WATER
    from masonry import surface_sampler
    from meshwork import KEYS
    # Enclosed leftover yards between blocks become planted terraces. Select
    # from actual free parcels, after stalls, barrels and street widths are known.
    open_land=TOWN.difference(unary_union([PUBLIC_PAVING.buffer(.40),PLAZA.buffer(.60),
                                 THRESHOLDS,WATER.buffer(.68),city.furnished.buffer(.18)]))
    m=Mesh(70031);surface=surface_sampler()
    parcels=list(open_land.geoms) if hasattr(open_land,'geoms') else [open_land]
    for plot in parcels:
        if plot.geom_type!='Polygon' or plot.area<6:continue
        p=polylabel(plot,tolerance=.14);u,v=uv(p.x,p.y)
        if not (540<u<1250 and 260<v<545):continue
        radius=min(2.00,plot.boundary.distance(p)-.08)
        if radius<.75:continue
        n=10;rim=[(p.x+radius*math.cos(t*math.tau/n),p.y+radius*.82*math.sin(t*math.tau/n)) for t in range(n)]
        top=max(surface(x,y) for x,y in [*rim,(p.x,p.y)])+.20
        stonework=KEYS.index('ashlar')*6+2
        m.face([(x,y,top) for x,y in rim],KEYS.index('grass')*6+1,(0,0,1))
        for j,((x,y),(xx,yy)) in enumerate(zip(rim,rim[1:]+rim[:1])):
            z=min(surface(x,y),surface(xx,yy))-.18;rows=max(1,math.ceil((top-z)/.36))
            nx=(x+xx)/2-p.x;ny=(y+yy)/2-p.y;length=math.hypot(nx,ny);nx/=length;ny/=length
            for row in range(rows):
                low=top-(row+1)*.36;hi=top-row*.36
                m.solid([(x,y,low),(xx,yy,low),(xx,yy,hi-.013),(x,y,hi-.013)],(-nx*.14,-ny*.14,0),stonework)
            m.beam((x,y,top+.02),(xx,yy,top+.02),.095,'ashlar',n=6)
        for j in range(max(6,round(radius*8))):
            t=j*2.40;r=radius*.75*math.sqrt((j+1)/(round(radius*8)+1))
            x=p.x+r*math.cos(t);y=p.y+.82*r*math.sin(t);sz=.20+.09*(j%3)
            m.rock(x,y,top+sz*.53,sz,sz*.84,sz*.74,'leaf' if j%3 else 'pine',7)
            if j%4==0:
                for k in range(3):m.rock(x+.07*math.cos(k*2),y+.07*math.sin(k*2),top+sz*1.15,.049,.046,.055,'flowers',5)
    m.object('Walled herb gardens in the market and eastern yards',CIVIC)


def landmarks(city):
    bridges(city);mill(city);chapel(city);fountain_and_banners(city);sheltered_gardens(city)
