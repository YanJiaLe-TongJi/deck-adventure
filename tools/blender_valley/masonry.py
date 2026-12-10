"""Masonry courses with physical joints, terraced retaining faces, treads and street drains."""
import math
import random
from shapely.geometry import Point, Polygon, LineString
from shapely.ops import unary_union
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from meshwork import Mesh, KEYS
from plan import PLAZA, PLAZA_Z, MARKET_Z, TOWN, LINKS, STAIRS, STAIR_AREA, THRESHOLDS, PUBLIC_PAVING, xy
from earth import CIVIC,pieces


def surface_sampler():
    tree=BVHTree.FromObject(bpy.data.objects['Valley relief • solid cutaway'],bpy.context.evaluated_depsgraph_get())
    def sample(x,y):
        hit=tree.ray_cast(Vector((x,y,90)),Vector((0,0,-1)),150)[0]
        return hit.z if hit is not None else 0
    return sample


def frame(line,t):
    t=max(0,min(1,t));p=line.interpolate(t,normalized=True)
    a=line.interpolate(max(0,t-.003),normalized=True);b=line.interpolate(min(1,t+.003),normalized=True)
    dx=b.x-a.x;dy=b.y-a.y;le=math.hypot(dx,dy) or 1
    return p.x,p.y,-dy/le,dx/le


def offset(line,t,side):
    x,y,nx,ny=frame(line,t);return x+side*nx,y+side*ny


def stone(m,points,base,top,key,groups=None,grip=.028):
    pts=list(dict.fromkeys(points))
    if len(pts)<3:return
    area=sum(a[0]*b[1]-a[1]*b[0] for a,b in zip(pts,pts[1:]+pts[:1]))
    if abs(area)<.001:return
    if area<0:pts.reverse()
    n=len(pts);cx=sum(p[0] for p in pts)/n;cy=sum(p[1] for p in pts)/n
    def ring(inset,z):
        result=[]
        for x,y in pts:
            dx=cx-x;dy=cy-y;le=math.hypot(dx,dy) or 1
            result.append((x+dx/le*inset,y+dy/le*inset,top(x,y)+z if callable(top) else top+z))
        return result
    lower=[(x,y,base(x,y) if callable(base) else base) for x,y in pts]
    belt=ring(0,-grip*.72);cap=ring(grip,0)
    shade=KEYS.index(key)*6+m.rng.randrange(6)
    m.face(lower[::-1],shade)
    for j in range(n):
        k=(j+1)%n;m.face([lower[j],lower[k],belt[k],belt[j]],shade)
        m.face([belt[j],belt[k],cap[k],cap[j]],shade)
    first=len(m.f);m.face(cap,shade,(0,0,1))
    if groups is not None and len(m.f)>first:
        role=m.rng.choices(['flags','flags-warm','flags-grey'],weights=(5,2,2))[0]
        groups[role].append(first)


def plateau():
    cuts=unary_union([s.path.buffer(s.width/2+.16,cap_style='flat') for s in STAIRS])
    return PLAZA.buffer(-.028).difference(cuts).simplify(.004,preserve_topology=True)


def paving(city):
    basin=Mesh(8862);rng=random.Random(12913)
    groups={role:[] for role in ('flags','flags-warm','flags-grey')}
    cx,cy=xy(1031,213);shape=PLAZA.buffer(-.028)
    outer=max(math.dist((cx,cy),(x,y)) for x,y in shape.exterior.coords)*1.23
    shape=plateau()
    # A modest central boss and concentric courses fan naturally into irregular boundaries.
    stone(basin,[(cx+.435*math.cos(a*math.tau/14),cy+.39*math.sin(a*math.tau/14)) for a in range(14)],
          PLAZA_Z-.08,PLAZA_Z+.095,'ashlar',groups,.025)
    row=.465;r0=.46;j=0
    while r0<outer:
        r1=r0+row;num=max(7,round(math.tau*(r0+row*.46)/rng.uniform(.73,.85)))
        cuts=[math.tau*(i+.48*(j%2)+rng.uniform(-.13,.13))/num for i in range(num)]
        cuts.append(cuts[0]+math.tau)
        for i in range(num):
            l,r=cuts[i],cuts[i+1];gap=.014/max(r0,.6)
            vs=[(cx+rr*math.cos(a),cy+.89*rr*math.sin(a)) for rr,a in
                [(r0+.012,l+gap),(r1-.012,l+gap),(r1-.012,r-gap),(r0+.012,r-gap)]]
            block=Polygon(vs)
            if not shape.covers(block):block=shape.intersection(block)
            if block.geom_type!='Polygon' or block.area<.022:continue
            stone(basin,list(block.exterior.coords)[:-1],PLAZA_Z-.12,PLAZA_Z+rng.uniform(.083,.094),
                  'pavers',groups,.027)
        r0=r1;j+=1
    basin.object('Upper terrace • individually chamfered ring-set flags',CIVIC,surfaces=groups)
    gutters(city);street_setts(city)


def street_setts(city):
    from plan import DOOR_LANDINGS
    surface=surface_sampler();m=Mesh(5014)
    groups={role:[] for role in ('flags','flags-warm','flags-grey')}
    # Paired transverse courses carry paving from one side of every gate to the other.
    for x,y,c,s,w,d,z in DOOR_LANDINGS:
        for along in (-d*.74,d*.74):
            count=max(5,round(w*2/.49))
            for i in range(count):
                a=-w+.07+2*(w-.07)*i/count;b=-w+.07+2*(w-.07)*(i+1)/count
                pts=[(x+c*u-s*v,y+s*u+c*v) for u,v in
                     [(a+.009,along-.125),(b-.009,along-.125),(b-.009,along+.125),(a+.009,along+.125)]]
                stone(m,pts,lambda x,y:surface(x,y)-.055,lambda x,y:surface(x,y)+.032,'ashlar',groups,.015)
    m.object('Cut-stone thresholds at the town gates',CIVIC,surfaces=groups)


def gutters(city):
    from shapely.geometry.polygon import orient
    surface=surface_sampler();m=Mesh(305)
    forbidden=unary_union([PLAZA.buffer(.30),STAIR_AREA.buffer(.16),THRESHOLDS.buffer(.08)]+
                          [lot['foot'].buffer(.22) for lot in city.lots])
    shape=orient(PUBLIC_PAVING,sign=1)
    # The curb follows the outside and inside rings of the union. No curb or grate
    # crosses a branch merely because an individual centreline ends there.
    for ring in (shape.exterior,*shape.interiors):
        n=math.ceil(ring.length/.72)
        for i in range(n):
            t=(i+.5)/n;x,y,nx,ny=frame(ring,t)
            if forbidden.covers(Point(x,y)) or not TOWN.buffer(1.5).covers(Point(x,y)):continue
            a=(i+.013)/n;b=(i+.987)/n
            pts=[offset(ring,v,d) for v,d in [(a,-.052),(b,-.052),(b,.185),(a,.185)]]
            if not Polygon(pts).is_valid:continue
            stone(m,pts,lambda x,y:surface(x,y)-.082,lambda x,y:surface(x,y)+.052,'ashlar',grip=.019)
            if i%13==4 and not forbidden.intersects(Point(x,y).buffer(.32)):
                qx,qy=x+.068*nx,y+.068*ny;z=surface(qx,qy)+.06;ang=math.atan2(-nx,ny)
                m.box(qx,qy,z,.43,.20,.024,'iron',ang,.012)
                for j in range(4):
                    k=(j-1.5)*.084
                    m.box(qx+k*ny,qy-k*nx,z+.019,.030,.18,.016,'ink',ang)
    m.object('Street edges • continuous curbs and recessed drains',CIVIC)


def stair_cheeks(m,s,surface):
    # The end of a tread is narrower than its supporting wall. The outer face covers
    # the exposed cut all the way down to the lower side street.
    half=s.width/2
    cross_streets=unary_union([p.buffer(1.4) for a,b,w,p in LINKS if b=='upper_market' and a in ('guild_lane','cloth_market')])
    for sign in (-1,1):
        def line(levels):
            return [offset(s.path,t,sign*(half+d)) for t,d in levels]
        def depth(t):return min(surface(*p) for p in line([(t,1.05),(t,1.58),(t,2.18)]))-.45
        def mouth(t):return cross_streets.covers(Point(*offset(s.path,t,sign*(half+.63))))
        foot=min(depth(j/16) for j in range(17))-.43
        for a,b,h,_ in s.treads():
            if mouth((a+b)*.5):continue
            stone(m,line([(a,.18),(b,.18),(b,.85),(a,.85)]),foot,h+.066,'rock',grip=.014)
            stone(m,line([(a,.38),(b,.38),(b,.94),(a,.94)]),h+.049,h+.137,'ashlar',grip=.026)
        rows=math.ceil((s.high+.084-foot)/.405);cols=math.ceil(s.length/.85)
        for row in range(rows):
            bottom=s.high+.084-(row+1)*.405
            for j in range(-1,cols):
                a=max(0,(j+.49*(row%2))/cols);b=min(1,(j+1+.49*(row%2))/cols)
                if b-a<.07/cols:continue
                mid=(a+b)*.5;top=min(bottom+.39,s.grade(mid)+.066)
                if mouth(mid) or top<bottom+.045 or top<depth(mid):continue
                gap=.009/s.length
                stone(m,line([(a+gap,.72),(b-gap,.72),(b-gap,.91),(a+gap,.91)]),
                      bottom,top,'ashlar',grip=.030)
        for j in (0,1,2,3):
            t=.05+j*.295;x,y,nx,ny=frame(s.path,t);z=s.grade(t)-.08
            if mouth(t):continue
            low=depth(t);reach=max(.28,z-low);ang=math.atan2(-nx,ny);d=(half+.91)*sign
            for row in range(math.ceil(reach/.43)):
                step=reach/math.ceil(reach/.43)
                m.box(x+nx*d,y+ny*d,low+step*row,.51,.33,step-.013,'ashlar',ang,.032)
            m.box(x+nx*d,y+ny*d,z-.022,.64,.47,.135,'ashlar',ang,.032)


def landings(city):
    m=Mesh(12943);groups={role:[] for role in ('flags','flags-warm','flags-grey')};surface=surface_sampler()
    for s in STAIRS:
        if s.name=='Great market stair':stair_cheeks(m,s,surface)
        steps=list(s.treads())
        for end,direction,level in [(0,-1,s.low),(1,1,s.high)]:
            x,y,nx,ny=frame(s.path,end);dx=ny*direction;dy=-nx*direction
            from plan import street_grade
            half=s.width/2;reach=.74
            pts=[(x+side*nx+t*dx,y+side*ny+t*dy) for t,side in [(0,-half),(reach,-half),(reach,half),(0,half)]]
            far,_=street_grade(x+dx*reach,y+dy*reach)
            far=max(level-.09,min(level+.09,far))+.041
            def apron_z(xx,yy):
                blend=max(0,min(1,((xx-x)*dx+(yy-y)*dy)/reach))
                return (level+.091)*(1-blend)+far*blend
            stone(m,pts,level-.52,apron_z,'pavers',groups,grip=.008)
        for i,(a,b,top,landing) in enumerate(steps):
            z=top+.099;cross=s.width;count=max(3,round(cross/.94))+(i%2)
            verts=[(*offset(s.path,t,side),z-.022) for t,side in
                   [(a,-cross/2),(b,-cross/2),(b,cross/2),(a,cross/2)]]
            m.solid(verts,(0,0,-.50),'ashlar')
            for row in range(3 if landing else 1):
                cuts=3 if landing else 1;n=count+(row%2)
                for j in range(n):
                    l=(j/n-.5)*cross+.009;r=((j+1)/n-.5)*cross-.009
                    a1=a+(b-a)*row/cuts+.004/s.length;b1=a+(b-a)*(row+1)/cuts-.004/s.length
                    pts=[offset(s.path,u,k) for u,k in [(a1,l),(b1,l),(b1,r),(a1,r)]]
                    stone(m,pts,z-.40,z,'pavers',groups,.027 if not landing else .022)
                    if not landing:
                        p=offset(s.path,a,l+.019);q=offset(s.path,a,r-.019)
                        m.beam((*p,z-.030),(*q,z-.030),.043,'ashlar',n=8)
                    if s.name=='Great market stair' and not landing:
                        lip=min(b1,a1+.089/s.length)
                        nose=[(*offset(s.path,t,d),z+.006) for t,d in [(a1,l),(lip,l),(lip,r),(a1,r)]]
                        m.solid(nose,(0,0,-.061),KEYS.index('ashlar')*6+4)
                        p=offset(s.path,a,l+.012);q=offset(s.path,a,r-.012)
                        m.face([(*p,z-.157),(*q,z-.157),(*q,z-.069),(*p,z-.069)],KEYS.index('rock')*6+2)
            if s.name=='Quayside stone stair' or s.street_flight:continue
            for sign in (-1,1):
                mx,my=offset(s.path,(a+b)/2,sign*(cross/2+.28));q=Point(mx,my)
                if any(l.distance(q)<.98 for start,end,w,l in LINKS if (start,end) in
                       (('guild_lane','upper_market'),('cloth_market','upper_market'),('upper_lane','west_square'))):continue
                pts=[offset(s.path,u,sign*k) for u,k in
                     [(a,cross/2+.035),(b,cross/2+.035),(b,cross/2+.515),(a,cross/2+.515)]]
                outer=offset(s.path,(a+b)/2,sign*(cross/2+.68))
                outer_z=PLAZA_Z+.086 if PLAZA.covers(Point(*outer)) else surface(*outer)
                coping=max(z+.40,outer_z)
                # Line the entire excavation up to the flagstone bed on the neighbouring terrace.
                tall=max(1,math.ceil((coping-z+.40)/.39))
                for layer in range(tall):
                    low=z-.40+(coping-z+.40)*layer/tall
                    high=z-.40+(coping-z+.40)*(layer+1)/tall
                    stone(m,pts,low-.018,high-.012,'ashlar',grip=.016)
                cap=[offset(s.path,u,sign*k) for u,k in
                     [(a,cross/2+.012),(b,cross/2+.012),(b,cross/2+.58),(a,cross/2+.58)]]
                stone(m,cap,coping-.038,coping+.085,'ashlar',grip=.030)
                if i%3==0 or landing or i==len(steps)-1:
                    x,y,nx,ny=frame(s.path,(a+b)/2);dist=(cross/2+.282)*sign;xx=x+dist*nx;yy=y+dist*ny
                    ang=math.atan2(-nx,ny)
                    m.box(xx,yy,coping+.025,.44,.49,.54,'ashlar',ang,.043)
                    m.box(xx,yy,coping+.535,.56,.61,.135,'ashlar',ang,.043)
        # The tread material continues across each intermediate landing without a texture reset.
    m.object('Town ascent • flights, landings, nosings and parapet piers',CIVIC,surfaces=groups)
    # The west cross-street leaves the side of a landing. Its paved apron runs
    # from just under the landing to the earthen subgrade of that side street.
    from plan import EDGE_LINES
    branch=EDGE_LINES['grain_hall','west_wicket'];quay=next(s for s in STAIRS if s.name=='Quayside stone stair')
    deck=Mesh(441);tops=[];reach=2.46;rows=28
    for i in range(rows):
        for j in range(10):
            pts=[]
            for step,col in ((i,j),(i+1,j),(i+1,j+1),(i,j+1)):
                d=reach*step/rows;x,y=offset(branch,d/branch.length,-1.10+2.20*col/10)
                p=Point(x,y);t=quay.path.project(p,normalized=True);cross=quay.path.distance(p)
                # Join the actual tread underneath each end of this diagonal junction.
                # The apron only rises to landing height beyond the running width of the flight.
                near=quay.grade(t)+.055
                across=max(0,min(1,(cross-.73)/.93));across=across*across*(3-2*across)
                k=max(0,min(1,(d-1.70)/(reach-1.70)));k=k*k*(3-2*k)
                outer=(quay.mid+.079)*(1-k)+(surface(x,y)-.008)*k
                pts.append((x,y,near+(outer-near)*across))
            tops.append(len(deck.f));deck.solid(pts,(0,0,-.37),'ashlar')
    deck.object('Quay cross street • level side landing',CIVIC,surfaces={'lane':tops})
    retaining(city);house_terraces(city);west_works(city)


def house_terraces(city):
    m=Mesh(19834);surface=surface_sampler()
    through=unary_union([l.buffer(.89) for _,_,w,l in LINKS]+[STAIR_AREA.buffer(.16)])
    for lot in city.lots:
        if lot.get('west'):continue
        if not TOWN.covers(Point(lot['x'],lot['y'])):continue
        plot=lot['foot'].buffer(.26,join_style='mitre');ring=plot.exterior;sign=-1 if ring.is_ccw else 1
        count=max(4,round(ring.length/.70));top=lot['z']+.105
        for i in range(count):
            t=(i+.5)/count;x,y,nx,ny=frame(ring,t);nx*=sign;ny*=sign
            if through.covers(Point(x,y)):continue
            bottom=min(surface(x+nx*1.50,y+ny*1.50),surface(x+nx*.72,y+ny*.72))-.18
            reach=top-bottom
            if reach<.38:continue
            rows=max(1,math.ceil(reach/.43));ang=math.atan2(-nx,ny);stride=ring.length/count
            m.box(x,y,bottom,stride+.035,.43,reach,'rock',ang)
            for j in range(rows):
                tt=((i+.5+(j%2)*.43)/count)%1
                qx,qy,qnx,qny=frame(ring,tt);qnx*=sign;qny*=sign
                if through.covers(Point(qx,qy)):continue
                m.box(qx+qnx*.16,qy+qny*.16,bottom+j*reach/rows,stride-.015,.36,
                      reach/rows-.012,'ashlar',math.atan2(-qnx,qny),.035)
            m.box(x,y,top-.076,stride+.012,.58,.105,'pavers',ang,.025)
    m.object('Street frontages • bonded retaining plinths and capstones',CIVIC)


def retaining(city):
    from shapely.geometry.polygon import orient
    surface=surface_sampler();body=Mesh(773);facing=Mesh(1821);bed=[];top=PLAZA_Z+.033;foot=MARKET_Z-2.25
    shape=plateau();skip_cladding=STAIR_AREA.buffer(.14)
    walks=unary_union([line.buffer(w/2+.48) for _,_,w,line in LINKS]+[STAIR_AREA])
    sections=[shape] if shape.geom_type=='Polygon' else list(shape.geoms)
    for section in sections:
        part=orient(section,sign=1)
        for tri in pieces(part):
            body.face([(x,y,foot) for x,y in tri],'rock',(0,0,-1))
            idx=len(body.f);body.face([(x,y,top) for x,y in tri],'ashlar',(0,0,1))
            if len(body.f)>idx:bed.append(idx)
        for rim in [part.exterior,*part.interiors]:
            pts=list(rim.coords)
            for a,b in zip(pts,pts[1:]):
                dx,dy=b[0]-a[0],b[1]-a[1];length=math.hypot(dx,dy)
                if length<.00001:continue
                tx,ty=dx/length,dy/length;nx,ny=ty,-tx
                body.face([(*a,foot),(*b,foot),(*b,top),(*a,top)],KEYS.index('rock')*6+5,(nx,ny,0))
                if length<.24:continue
                ang=math.atan2(ty,tx);n=max(1,round(length/.86));unit=length/n
                def point(d,off):return a[0]+tx*d+nx*off,a[1]+ty*d+ny*off
                # Cladding follows every exposed face all the way below the lower terrace.
                # At an entrance only the above-grade parapet breaks. Its foundation remains continuous.
                for i in range(n):
                    mid=(i+.5)*unit;x,y=point(mid,.06);p=Point(x,y)
                    if skip_cladding.covers(p):continue
                    lower=min(surface(*point(mid,.56)),surface(*point(mid,1.16)),
                              surface(*point(mid,1.68)))-.36
                    rows=max(1,math.ceil((top-lower)/.48));rows=min(22,rows)
                    for j in range(rows):
                        ll=i*unit+(.42*unit if j%2 and i else 0)
                        rr=(i+1)*unit+(.42*unit if j%2 and i<n-1 else 0)
                        h=top-(j+1)*.48;off=.091+(.075 if j>4 else 0)
                        qx,qy=point((ll+rr)/2,off)
                        facing.box(qx,qy,h,rr-ll-.014,.33,.467,'ashlar',ang,.042)
                        if j==4:facing.box(qx+nx*.045,qy+ny*.045,h+.31,rr-ll-.012,.39,.13,'ashlar',ang,.029)
                    if walks.covers(p):continue
                    facing.box(x,y,top-.095,unit-.013,.68,.20,'ashlar',ang,.040)
                    if top-lower>1.05:
                        facing.box(x-nx*.05,y-ny*.05,top+.09,unit-.018,.49,.42,'ashlar',ang,.046)
                        facing.box(x-nx*.05,y-ny*.05,top+.48,unit-.01,.59,.13,'ashlar',ang,.036)
                        if i%4==2 and length>3:
                            facing.box(x+nx*.13,y+ny*.13,lower,.61,.53,top-lower+.53,'ashlar',ang,.065)
                            facing.box(x+nx*.13,y+ny*.13,top+.48,.73,.72,.20,'ashlar',ang,.046)
    ob=body.object('Upper plaza • continuous solid foundation',CIVIC,surfaces={'flags-bed':bed})
    ob['structural_core']=True;ob['upper_finish_m']=top;ob['foundation_base_m']=foot
    facing.object('Upper plaza • bonded wall courses, piers and coping',CIVIC)


def west_works(city):
    from west_quarter import STREET,ALLEY,UPPER_LINK,RETURN_STAIR,at,west_grade,chainage
    group='West • Mountain street and shared terraces';m=Mesh(2125);surf=surface_sampler()
    mats={role:[] for role in ('flags','flags-warm','flags-grey')}
    for path,side,width,splits,end in [(STREET,2.06,.91,2,1),(STREET,-2.06,.91,2,.25),
                                      (ALLEY,0,1.68,3,1),(UPPER_LINK,0,1.45,3,1)]:
        rows=math.ceil(path.length/.53)
        for i in range(rows):
            if (i+.5)/rows>end:break
            for j in range(splits):
                l=side-width/2+j*width/splits+.008;r=side-width/2+(j+1)*width/splits-.008
                a=(i+.015)/rows;b=(i+.982)/rows
                pts=[offset(path,t,d) for t,d in [(a,l),(b,l),(b,r),(a,r)]]
                xx,yy=offset(path,(a+b)/2,(l+r)/2)
                if STAIR_AREA.covers(Point(xx,yy)):continue
                if path is UPPER_LINK and .82<path.project(Point(xx,yy))<path.length-1.35:continue
                stone(m,pts,lambda x,y:surf(x,y)-.13,lambda x,y:surf(x,y)+.060,'pavers',mats,.024)
    stair=RETURN_STAIR
    for a,b,level,landing in stair.treads():
        for j in range(3):
            left=stair.width*(j/3-.5);right=left+stair.width/3
            pts=[offset(stair.path,t,d) for t,d in [(a,left),(a,right),(b,right),(b,left)]]
            stone(m,pts,level-.50,level+.105,'pavers',mats,.022)
    for lot in city.west.lots:
        path=ALLEY if lot['upper'] else STREET;station=lot['station'];to=lot['door']
        near=lot['side']*(.78 if lot['upper'] else 1.60)
        start=at(path,station,near)
        dx,dy=to[0]-start[0],to[1]-start[1];length=math.hypot(dx,dy)
        if length<.11:continue
        nx,ny=-dy/length,dx/length;base=surf(*start)+.058;top=lot['z']+.117
        steps=max(1,math.ceil(max(0,top-base)/.17));width=1.26
        for j in range(steps):
            def p(t,w):return start[0]+dx*t+nx*w,start[1]+dy*t+ny*w
            a=j/steps;b=(j+1)/steps;z=base+(top-base)*b
            pts=[p(a,-width/2),p(b,-width/2),p(b,width/2),p(a,width/2)]
            stone(m,pts,min(z-.33,base-.15),z,'pavers',mats,.027)
    m.object('West street • continuous sidewalks, upper lane and house stoops',group,surfaces=mats)
    street_revets(city,surf,group)
    # Surveyed rear boundaries follow the terraces. Wall caps follow the inhabited
    # bench, while each footing reaches the actual ground on both sides.
    from plan import WATER,EDGE
    wall=Mesh(4503)
    boundaries=[(LineString([at(STREET,chainage(s),o) for s,o in [(5,6.8),(11,8.0),(16,9.2),(20,9.0),(24,9.2),(27,8.3)]]),STREET),
                (LineString([at(STREET,chainage(s),o) for s,o in [(32.5,16.8),(36,17.2),(40,17.0),(44,17.1),(48,16.6),(50.4,15.9)]]),ALLEY)]
    for rear,street in boundaries:
        n=math.ceil(rear.length/.80)
        for j in range(n):
            t=(j+.5)/n;x,y,nx,ny=frame(rear,t);p=Point(x,y)
            if not EDGE.buffer(-.22).covers(p) or WATER.distance(p)<.29 or city.west.pad_union.distance(p)<.15:continue
            inside=surf(x-nx*.37,y-ny*.37);outside=surf(x+nx*.56,y+ny*.56)
            desired=west_grade(street,street.project(p))
            cap=min(desired+1.32,max(desired+.44,inside+.51));low=min(inside,outside,cap-.40)-.27
            if cap<inside-.22:continue
            ang=math.atan2(-nx,ny);width=rear.length/n;rows=math.ceil((cap-low)/.41)
            wall.box(x,y,low,width+.026,.36,cap-low,'rock',ang)
            for k in range(rows):
                height=(cap-low)/rows
                wall.box(x-nx*.095,y-ny*.095,low+k*height,width-.016,.36,height-.012,'ashlar',ang,.036)
            wall.box(x,y,cap-.032,width+.006,.49,.12,'ashlar',ang,.033)
    wall.object('West street • uphill retaining wall and stone drainage edge',group)


def street_revets(city,surf,group):
    from west_quarter import STREET,SHOPS,ALLEY,UPPER_LINK,at,west_grade
    from plan import WATER
    wall=Mesh(982);near_roads=unary_union([p.buffer(1.14) for _,_,_,p in LINKS])
    def facing(x,y,nx,ny,width,top,low):
        reach=top-low
        if reach<.56:return
        ang=math.atan2(-nx,ny);rows=math.ceil(reach/.4);step=reach/rows
        wall.box(x,y,low,width+.032,.35,reach,'rock',ang)
        for k in range(rows):
            wall.box(x+.12*nx,y+.12*ny,low+k*step,width-.013,.34,step-.012,'ashlar',ang,.033)
        wall.box(x,y,top-.062,width+.012,.54,.13,'pavers',ang,.028)
    for lot in city.west.lots:
        if lot['name'] not in SHOPS:continue
        ring=lot['foot'].buffer(.46,join_style='mitre').exterior;sign=-1 if ring.is_ccw else 1
        n=math.ceil(ring.length/.69);z=lot['z']+.032
        for j in range(n):
            t=(j+.5)/n;x,y,nx,ny=frame(ring,t);nx*=sign;ny*=sign;p=Point(x,y)
            if near_roads.covers(p) or WATER.covers(p) or city.west.pad_union.distance(p)<.16:continue
            base=min(surf(x+nx*off,y+ny*off) for off in (.20,.70,1.19))-.23
            if base<z-.62:facing(x,y,nx,ny,ring.length/n,z,base)
    cross=unary_union([p.buffer(w*.5+.12) for a,b,w,p in LINKS if p.difference(STREET.buffer(.025)).length>.20])
    n=math.ceil(STREET.length/.74)
    for j in range(n):
        t=(j+.5)/n;_,_,nx,ny=frame(STREET,t);nx,ny=-nx,-ny;x,y=at(STREET,t*STREET.length,-2.08);p=Point(x,y)
        if cross.covers(p) or city.west.pad_union.distance(p)<.25 or WATER.covers(p):continue
        z=min(west_grade(STREET,t*STREET.length)+.06,surf(x-nx*.32,y-ny*.32)+.075)
        base=min(surf(x+nx*o,y+ny*o) for o in (.55,1.05,1.62))-.22
        if base<z-.71:facing(x,y,nx,ny,STREET.length/n,z,base)
    # A bonded, stepped breastwall outlines the downhill face of each inhabited shelf.
    # Parcel entries, cross streets and the stair mouths have full-width breaks.
    def ledge(path,start,end,offset,exclusions):
        n=math.ceil((end-start)/.88)
        def section(s,d):
            x,y=at(path,s,d)
            return x,y
        for j in range(n):
            a=start+(end-start)*j/n;b=start+(end-start)*(j+1)/n;mid=(a+b)/2
            x,y=section(mid,offset);p=Point(x,y)
            if exclusions.distance(p)<.34:continue
            top=west_grade(path,mid)+.092
            if path is STREET:
                low=min(surf(*section(mid,offset-k)) for k in (.48,1.15,1.75))-.23
            else:low=min(surf(*section(mid,offset-1.35))-.35,top-1.22)
            if top-low<.40:continue
            def course(l,r,near,far,bottom,cap,paint):
                pts=[section(t,d) for t,d in [(l,near),(r,near),(r,far),(l,far)]]
                stone(wall,pts,bottom,cap,paint,grip=.018)
            height=top-low
            course(a,b,offset+.145,offset-.13,low-.14,top+.16,'rock')
            count=max(2,math.ceil((height+.17)/.39))
            for k in range(count):
                z0=low+k*(height+.16)/count;z1=low+(k+1)*(height+.16)/count-.012
                cuts=(a,(a+b)*.5,b) if (k+j)%3==1 else (a,b)
                for l,r in zip(cuts,cuts[1:]):course(l+.008,r-.008,offset-.095,offset-.22,z0,z1,'ashlar')
            course(a+.009,b-.009,offset+.24,offset-.29,top+.145,top+.265,'pavers')
            if j%4==0:
                course(mid-.19,mid+.19,offset+.18,offset-.31,top+.22,top+.64,'ashlar')
                course(mid-.225,mid+.225,offset+.22,offset-.35,top+.62,top+.72,'pavers')
    empty=unary_union([cross,city.west.pad_union,WATER,UPPER_LINK.buffer(.78)])
    ledge(STREET,STREET.length*.23,STREET.length*.965,-2.20,empty)
    ledge(ALLEY,1.1,ALLEY.length-1.48,-.96,empty)
    wall.object('West street • bonded terrace walls, coping and downhill footings',group)
