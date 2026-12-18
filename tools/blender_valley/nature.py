"""Species-specific vegetation, field crops, split rails and rock gardens."""
import math
import random
from shapely.geometry import Point
from shapely.ops import unary_union
from meshwork import Mesh,place,KEYS
from plan import xy,uv,TOWN,EDGE,ROADS,FIELD,WATER,PLAZA,LINKS,RIVER,river_width,curve
from earth import height,mountain
from architecture import TEMPLATES,EAST,FARM
from west_quarter import ALLEY,UPPER_LINK

WOODS='07 • Alpine planting, crops and rocks'


def tree(species,seed):
    m=Mesh(seed);r=m.rng
    if species=='pine':
        m.beam((0,0,-.13),(.05,.04,4.4),.23,'beam',.05)
        for i in range(5):
            z=1.00+i*.76;radius=(1-i*.154)*1.58;n=9;spin=r.random()*6
            ring=[]
            for j in range(n):
                a=spin+math.tau*j/n;wide=radius*r.uniform(.81,1.10)
                ring.append((wide*math.cos(a),wide*math.sin(a),z+r.uniform(-.20,.28)))
            upper=(.045*i,-.04*i,z+1.61-i*.06)
            m.face(ring[::-1],'pine',(0,0,-1))
            for j in range(n):m.face([ring[j],ring[(j+1)%n],upper],'pine')
            if i<3:
                for j in range(0,n,2):
                    xx,yy,zz=ring[j]
                    m.beam((0,0,zz+.29),(.87*xx,.87*yy,zz+.06),.075,'oak',.026,n=5)
                    m.rock(xx*.88,yy*.88,zz+.13,.26,.29,.21,'pine',6)
    elif species=='willow':
        m.beam((0,0,-.14),(.17,.07,2.35),.40,'beam',.24,n=9)
        for i in range(13):
            a=i*math.tau/13+r.uniform(-.24,.24);d=r.uniform(.69,2.36)
            x,y=d*math.cos(a),d*math.sin(a);h=r.uniform(3.80,5.25)
            m.beam((.17,.07,1.85),(x*.69,y*.69,h-.77),.18,'oak',.11)
            m.beam((x*.69,y*.69,h-.77),(x,y,h),.11,'oak',.045)
            m.rock(x,y,h,.94,1.07,.90,'willow',9)
            for j in range(8):
                ang=a+r.uniform(-1.5,1.5);lx=x+.52*math.cos(ang);ly=y+.52*math.sin(ang)
                hang=r.uniform(1.3,2.65);radius=r.uniform(.26,.47);dr=r.uniform(.35,1.1)
                m.lathe(lx,ly,[(h-hang,.065,.06),(h-hang*.71,radius*.48,radius*.51),
                               (h-hang*.28,radius,radius*.8),(h+.10,radius*.75,radius*.72),
                               (h+.57,.06,.08)],'willow',7,ang)
    elif species=='apple':
        m.beam((0,0,-.16),(.04,.03,1.82),.28,'beam',.18,n=8)
        for i in range(7):
            a=i*math.tau/7+r.uniform(-.3,.3);dist=.30 if i==6 else r.uniform(.86,1.59)
            x,y=dist*math.cos(a),dist*math.sin(a);h=r.uniform(2.60,3.22)+(.48 if i==6 else 0)
            m.beam((.03,.04,1.02),(x*.68,y*.68,h-.46),.16,'oak',.08)
            m.beam((x*.68,y*.68,h-.46),(x,y,h+.12),.078,'oak',.037)
            m.rock(x,y,h,1.06,1.02,.87,'leaf',9)
            for k in range(3):
                a2=a+r.uniform(-1.82,1.82);rr=r.uniform(.40,.85)
                m.rock(x+rr*math.cos(a2),y+rr*math.sin(a2),h+r.uniform(-.16,.40),
                       .63,.58,.54,'leaf',7)
            for k in range(9):
                a2=a+r.uniform(-1.65,1.65);rr=r.uniform(.92,1.16)
                fx,fy=x+rr*math.cos(a2),y+rr*math.sin(a2);fz=h+r.uniform(-.34,.21)
                m.rock(fx-.11*math.cos(a2),fy-.11*math.sin(a2),fz+.14,.22,.21,.17,'leaf',6)
                m.rock(fx,fy,fz,.151,.146,.154,'berry',7)
                if k%3==0:
                    m.beam((fx,fy,fz+.11),(fx+.044,fy,fz+.23),.021,'beam',.012,n=5)
    elif species=='bush':
        for j in range(7):
            a=r.random()*math.tau;d=r.uniform(0,.68)
            m.rock(d*math.cos(a),d*math.sin(a),r.uniform(.30,.59),r.uniform(.34,.67),
                   r.uniform(.39,.63),r.uniform(.37,.66),'leaf',7)
    elif species=='stone':
        for i in range(r.randint(3,6)):
            a=r.random()*math.tau;d=0 if i==0 else r.uniform(.65,1.35)
            sz=1 if i==0 else r.uniform(.29,.65)
            m.rock(d*math.cos(a),d*math.sin(a),sz*.27,r.uniform(.8,1.28)*sz,
                   r.uniform(.63,1.07)*sz,r.uniform(.61,1.05)*sz,'rock',r.randrange(6,10))
    elif species=='tuft':
        for i in range(15):
            a=r.uniform(0,math.tau);d=r.uniform(.04,.47);x,y=d*math.cos(a),d*math.sin(a)
            h=r.uniform(.22,.55);o=r.uniform(.08,.24)
            m.face([(x-.05,y-.033,-.015),(x+.063,y+.029,-.015),
                    (x+o*math.cos(a),y+o*math.sin(a),h)],'leaf')
            if i<4:
                m.rock(x+o*math.cos(a),y+o*math.sin(a),h,.091,.072,.063,'flowers',5)
    elif species=='wheat':
        for i in range(16):
            x,y=r.uniform(-.45,.45),r.uniform(-.45,.45);h=r.uniform(.62,.99)
            xx=x+r.uniform(.018,.16);yy=y+r.uniform(-.12,.12)
            m.beam((x,y,-.07),(xx,yy,h),.025,'straw',.016,n=3)
            m.lathe(xx,yy,[(h-.22,.024,.023),(h-.11,.071,.055),(h+.05,.046,.038),
                           (h+.15,.009,.008)],'straw',5)
            for s in (-1,1):
                m.face([(x,y,h*.39),(x+.035,y+.03,h*.39),(x+s*.22,y+.07,h*.80)],'straw')
    return m.object(species+' • nursery '+str(seed),TEMPLATES)


def fences(city):
    m=Mesh(4433)
    paths=[[(207,849),(213,822),(247,797),(318,779),(374,772),(430,786),(500,813),(530,835),
             (513,860),(473,880),(441,887),(347,877),(274,866),(223,853)],
           [(445,786),(479,778)],[(429,754),(458,746),(474,739)],
           [(502,784),(567,809),(628,821),(699,821),(754,810)],
           [(724,705),(779,725),(815,746)],[(848,769),(916,760),(1008,748)],
           [(819,873),(878,855),(954,833),(1010,819)],[(878,635),(918,658),(964,674),(1031,688)],
           [(1018,590),(1065,614),(1111,626),(1160,620)],[(1193,618),(1235,597),(1260,578)],
           [(1283,525),(1258,505),(1250,492)],[(1109,409),(1158,397),(1191,375)]]
    for pts in paths:
        path=curve(pts);n=max(1,round(path.length/1.93))
        for i in range(n+1):
            p=path.interpolate(i/n,normalized=True);z=height(city,p.x,p.y)
            if ROADS.contains(p):continue
            m.box(p.x,p.y,z-.21,.24,.24,1.49,'oak',bevel=.043)
            m.lathe(p.x,p.y,[(z+1.26,.145,.145),(z+1.38,.073,.064)],'boards',4,.785)
            if i==n:continue
            q=path.interpolate((i+1)/n,normalized=True)
            if ROADS.contains(q):continue
            zz=height(city,q.x,q.y)
            for k in (.48,.95):m.beam((p.x,p.y,z+k),(q.x,q.y,zz+k),.105,'boards' if k>.5 else 'oak',n=4)
    m.object('Split-rail orchard, paddock and wheat enclosures',FARM)


def landscape(city):
    rng=random.Random(9812);fences(city)
    import bpy
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    relief=BVHTree.FromObject(bpy.data.objects['Valley relief • solid cutaway'],bpy.context.evaluated_depsgraph_get())
    west_street=unary_union([ALLEY.buffer(.86),UPPER_LINK.buffer(.75),city.west.pad_union])
    library={name:[tree(name,k+len(name)*21) for k in range(n)] for name,n in
             [('apple',4),('pine',4),('willow',3),('bush',5),('stone',5),('tuft',4),('wheat',4)]}
    def grow(s,x,y,k,group=WOODS):
        clearance={'stone':2.05,'bush':1.08,'tuft':.43,'pine':1.55,'willow':2.8}.get(s,0)*k
        if clearance and west_street.distance(Point(x,y))<clearance:return
        hit,normal,_,_=relief.ray_cast(Vector((x,y,80)),Vector((0,0,-1)),100)
        if hit is None or (normal.z<.68 and s in ('stone','pine','tuft','bush')):return
        h=hit.z-({'stone':.22,'bush':.12,'tuft':.028}.get(s,.035)*k)
        return place(rng.choice(library[s]),s.title(),group,(x,y,h),rng.randrange(360),k)
    for u,v,k in [(1066,572,1.03),(1111,538,.91),(1150,511,.81),
                   (1200,546,.98),(1145,593,1.03),(1071,520,.79)]:
        grow('apple',*xy(u,v),k*1.15,EAST)
    for u,v,k in [(408,682,1.27),(203,474,1.12),(262,391,1.20),(387,661,.89)]:
        grow('willow',*xy(u,v),k)
    occupied=unary_union([lot['foot'] for lot in city.lots]);no_trees=unary_union([ROADS.buffer(1.05),occupied.buffer(.9),WATER.buffer(.52),PLAZA])
    land=EDGE.buffer(-1.0);field=FIELD.buffer(-.58)
    # Spruces mass behind the stream; smaller shrubs descend to the rock shelves.
    for station in [1.1,3.7,7.2,10.1,15.9,20,24.8]:
        p=RIVER.interpolate(station);a=RIVER.interpolate(station-.17);b=RIVER.interpolate(station+.17)
        dx,dy=b.x-a.x,b.y-a.y;n=math.hypot(dx,dy)
        for j,(species,distance,size) in enumerate([('pine',2.32,.67),('bush',1.01,.79),('bush',1.57,.62)]):
            side=-(river_width(station)+distance);d=(j-1)*.64
            x=p.x+(d*dx-side*dy)/n;y=p.y+(d*dy+side*dx)/n;pt=Point(x,y)
            if land.covers(pt) and not no_trees.covers(pt):grow(species,x,y,size)
    # Irregular tree clusters follow the rim and the exposed ridge, with a clearing around the gates.
    for u,v,n in [(130,538,5),(171,450,7),(195,370,7),(270,312,6),(352,291,6),(398,279,4),
          (456,255,4),(552,221,7),(621,202,5),(708,178,5),(797,149,7),(879,150,4),
          (1360,278,9),(1372,351,7),(1404,448,6),(1368,521,5),(1377,621,5),(1348,696,5)]:
        for j in range(n):
            x,y=xy(u+rng.uniform(-34,34),v+rng.uniform(-19,19));p=Point(x,y)
            if land.contains(p) and not no_trees.contains(p) and mountain(x,y)<5.1:
                grow('pine',x,y,rng.uniform(.53,1.04))
    gardens=unary_union([ROADS.buffer(.75),occupied.buffer(.40),WATER.buffer(.85),field,PLAZA])
    clear=unary_union([Point(xy(u,v)).buffer(rad) for u,v,rad in [(535,746,4.4),(633,766,2.9),
                  (1253,707,3.1),(981,552,1.9),(1280,419,2.3),(1146,566,3.2)]])
    a,b,c,d=land.bounds
    for i in range(2650):
        x,y=rng.uniform(a,c),rng.uniform(b,d);p=Point(x,y)
        if not land.contains(p) or gardens.covers(p) or clear.covers(p):continue
        if TOWN.contains(p) and rng.random()<.89:continue
        q=rng.uniform(0,1);peak=mountain(x,y)
        s='stone' if peak>2.6 or q<.13 else ('tuft' if q<.67 else 'bush')
        if s=='stone' and peak>4.5:continue
        size=rng.uniform(.38,1.07) if s=='bush' else rng.uniform(.39,1.42)
        if ROADS.distance(p)<size*{'stone':2.15,'bush':1.10,'tuft':.45}[s]:continue
        grow(s,x,y,size)
        if s=='bush' and rng.random()<.48:
            xx,yy=x+rng.uniform(-.72,.72),y+rng.uniform(-.75,.75);np=Point(xx,yy)
            if land.covers(np) and not gardens.covers(np):grow('bush',xx,yy,.63*size)
    for chain in [[(1006,554),(1032,525),(1094,490),(1168,451)],[(1013,588),(1056,611),(1110,621)],
                  [(1214,601),(1252,565),(1260,548)],[(1185,708),(1206,686),(1230,674)],
                  [(1174,743),(1223,756),(1290,757)],[(663,571),(691,583),(716,578)],
                  [(466,747),(485,737)],[(576,805),(601,811)],[(304,773),(363,754),(394,746)]]:
        path=curve(chain)
        for j in range(math.floor(path.length/.60)):
            p=path.interpolate(j*.6);x=p.x+rng.uniform(-.51,.50);y=p.y+rng.uniform(-.47,.47);pt=Point(x,y)
            if land.covers(pt) and ROADS.distance(pt)>.80 and not clear.covers(pt):
                grow('bush',x,y,rng.uniform(.58,1.15))
    a,b,c,d=field.bounds;y=b
    while y<d:
        x=a
        while x<c:
            xx=x+rng.uniform(-.16,.16);yy=y+rng.uniform(-.16,.16)
            if field.covers(Point(xx,yy)):grow('wheat',xx,yy,rng.uniform(.91,1.11),FARM)
            x+=.81
        y+=.78
    # Narrow, softly broken cart tracks follow the curve of the entire lane.
    dust=Mesh(24)
    for n0,n1,w,line in LINKS:
        if n0 in ('bridge_foot','lower_bridge','west_steps') or n1 in ('tower_gate','small_arch'):continue
        for i in range(int(line.length/.48)):
            t=i*.48;p=line.interpolate(t)
            if TOWN.covers(p) or WATER.distance(p)<.95 or rng.random()<.09:continue
            q=line.interpolate(min(line.length,t+.49));dx,dy=q.x-p.x,q.y-p.y;le=math.hypot(dx,dy)
            if le<.1:continue
            for s in (-1,1):
                k=w*.23*s
                points=[]
                for pt,wd in [(p,-.045),(q,-.042),(q,.042),(p,.045)]:
                    xx=pt.x-(k+wd)*dy/le;yy=pt.y+(k+wd)*dx/le
                    points.append((xx,yy,height(city,xx,yy)+.042))
                dust.face(points,KEYS.index('soil')*6+5,(0,0,1))
    dust.object('Wagon ruts in the farm lanes',FARM)
