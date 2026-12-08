"""Solid island, incised waterways, terraced street surfaces and individual paving stones."""
import math
import random
from functools import lru_cache

from shapely import constrained_delaunay_triangles, get_parts
from shapely.geometry import Polygon, Point

from meshwork import Mesh, KEYS
from plan import EDGE, TOWN, WATER, ROADS, YARD, FIELD, PLAZA, PLAZA_Z, RIVER, FORK, LINKS, PUBLIC_PAVING, STAIR_TRENCH, xy, uv, water_height, river_width, smooth

TERRAIN='01 • Land, water and streets'
QUAYS='02 • Quays and warehouses'
CIVIC='03 • Fortifications and plazas'


def pieces(shape):
    if shape.is_empty or shape.area<1.e-7:return
    if shape.geom_type=='Polygon':
        if len(shape.exterior.coords)==4 and not shape.interiors:yield list(shape.exterior.coords)[:3]
        else:
            for t in get_parts(constrained_delaunay_triangles(shape)):
                if t.area>1.e-7:yield list(t.exterior.coords)[:3]
    elif hasattr(shape,'geoms'):
        for g in shape.geoms:yield from pieces(g)


PEAKS=[(397,280,8.2,82,65),(509,241,8,105,70),(618,213,10,102,63),(724,175,9,80,61),
       (808,149,15,97,68),(874,158,11,84,55),(975,144,15.4,105,76),
       (1061,138,11.6,87,58),(1130,136,7.6,62,44),(1228,152,13.3,87,51),
       (1306,175,12,85,61),(1370,211,9.7,67,74),(1391,272,7.7,59,74)]


@lru_cache(maxsize=240000)
def mountain(x,y):
    u,v=uv(x,y);h=0
    if v>375:return 0.
    for i,(pu,pv,hh,rx,ry) in enumerate(PEAKS):
        dx,dy=(u-pu)/rx,(v-pv)/ry
        if abs(dx)>1.5 or abs(dy)>1.5:continue
        a=math.atan2(dy,dx)
        r=math.hypot(dx,dy)*(.97+.16*math.cos(3*a+i)+.105*math.sin(5*a-i))
        h=max(h,hh*max(0.,1-r)**.91)
    # Keep the actual snow pass and the plaza unobstructed.
    h*=smooth(PLAZA.distance(Point(x,y))/4.5)
    return h


@lru_cache(maxsize=300000)
def ridge(city,x,y):
    h=mountain(x,y)
    if not h:return 0.
    point=Point(x,y)
    return h*smooth(city.developed.distance(point)/5.2)*smooth(WATER.distance(point)/3.6)


def height(city,x,y):
    return city.level(x,y)+ridge(city,x,y)


def build_ground(city):
    from west_quarter import ALLEY,UPPER_LINK
    m=Mesh(103);wet=Mesh(129);rng=random.Random(10482);surface_faces={'lane':[],'court':[],'flags-bed':[],'revet':[]}
    # Actual edges enter the triangulation. Water, banks, all paths and crossings
    # thus share a boundary even on the angled harbour and orchard slopes.
    states=[];remaining=EDGE
    for role,mask in [('westpad',city.west.pad_union),('water',WATER),
                      ('stair',STAIR_TRENCH),('plaza',PLAZA),
                      ('public',PUBLIC_PAVING),('shore',WATER.buffer(.55)),('bank',WATER.buffer(1.48)),('westlane',ALLEY.buffer(.89).union(UPPER_LINK.buffer(.73))),('road',ROADS),('margin',ROADS.buffer(.43)),
                      ('westbank',city.west.ribbon),
                      ('town',TOWN),('field',FIELD)]:
        states.append((role,remaining.intersection(mask)));remaining=remaining.difference(mask)
    states.append(('heath',remaining))
    from shapely import prepare
    prepare(EDGE)
    for _,mask in states:prepare(mask)
    a,b,c,d=EDGE.bounds;spacing=.57
    nx=math.ceil((c-a)/spacing)+5;ny=math.ceil((d-b)/spacing)+5
    points={(i,j):(a-2*spacing+i*spacing+rng.uniform(-.39,.39),b-2*spacing+j*spacing+rng.uniform(-.39,.39))
            for i in range(nx) for j in range(ny)}
    bound=set(EDGE.exterior.coords)
    for i in range(nx-1):
        for j in range(ny-1):
            p,q,r,s=[points[k] for k in [(i,j),(i+1,j),(i+1,j+1),(i,j+1)]]
            for verts in ((p,q,r),(p,r,s)):
                cell=Polygon(verts)
                if not EDGE.intersects(cell):continue
                for role,mask in states:
                    if not mask.intersects(cell):continue
                    for tri in pieces(cell if mask.covers(cell) else cell.intersection(mask)):
                        x=sum(p[0] for p in tri)/3;y=sum(p[1] for p in tri)/3
                        pt=Point(x,y);u,v=uv(x,y);peak=ridge(city,x,y)
                        ps=[(xx,yy,height(city,xx,yy)) for xx,yy in tri]
                        if role=='water':
                            m.face(ps,'rock',(0,0,1))
                            water_mat='shallows' if WATER.boundary.distance(pt)<.43 else 'water'
                            wet.face([(xx,yy,water_height(xx,yy)) for xx,yy in tri],KEYS.index(water_mat)*6+2,(0,0,1))
                        else:
                            if peak>6.1+1.45*math.sin(.69*x+.31*y):mat='snow'
                            elif peak>1.75+.52*math.cos(x*.7):mat='slate'
                            elif role=='road' and v<155:mat='snow'
                            elif role=='road':mat='soil'
                            else:mat={'shore':'rock','bank':'verge','stair':'ashlar','plaza':'pavers','westpad':'ashlar',
                                      'public':'pavers','westlane':'earth','westbank':'earth','margin':'verge' if v>555 else 'earth',
                                      'town':'earth','field':'fallow','heath':'grass'}[role]
                            if mat in ('grass','soil','earth','verge'):
                                grad=math.sin(x*.14+y*.06)+.75*math.cos(y*.21-x*.05)
                                mat=KEYS.index(mat)*6+max(0,min(5,round(2.5+grad*1.3)))
                            role_material=None
                            if role in ('public','stair'):
                                role_material='lane'
                            elif role=='town' or (role=='margin' and TOWN.covers(pt)):
                                role_material='court'
                            elif role=='plaza':role_material='flags-bed'
                            elif role=='westlane':role_material='flags-bed'
                            elif role=='westbank':role_material='court'
                            if peak>.24 and role in ('town','westbank','margin'):
                                # The town boundary overlaps the natural ridge silhouette.
                                # The surveyed house pads and streets already cut the ridge to zero.
                                role_material=None
                                if peak<1.75+.52*math.cos(x*.7):
                                    mat='verge' if peak<.75 else 'rock'
                            if role_material=='court':
                                ax,ay,az=(ps[1][i]-ps[0][i] for i in range(3))
                                bx,by,bz=(ps[2][i]-ps[0][i] for i in range(3))
                                if math.hypot(ay*bz-az*by,az*bx-ax*bz)>1.22*abs(ax*by-ay*bx):
                                    role_material='revet'
                            before=len(m.f);m.face(ps,mat,(0,0,1))
                            if len(m.f)>before:
                                if role_material:surface_faces[role_material].append(before)
                        for xx,yy in tri:
                            if EDGE.exterior.distance(Point(xx,yy))<1e-7:bound.add((xx,yy))
    # Close the cutaway with staggered strata on a continuous contour.
    outline=[]
    for p in sorted(bound,key=lambda p:EDGE.exterior.project(Point(p))):
        if not outline or math.dist(p,outline[-1])>.0001:outline.append(p)
    cliff_skin(m,city,outline)
    m.object('Valley relief • solid cutaway',TERRAIN,surfaces=surface_faces)
    stream=wet.object('Glacial stream and harbour channel',TERRAIN,True)
    mesh=stream.data;colors=mesh.color_attributes.new(name='Stream colour',type='FLOAT_COLOR',domain='POINT')
    for vertex in mesh.vertices:
        x,y,_=vertex.co;bank=WATER.boundary.distance(Point(x,y));deep=smooth(bank/1.25)
        ripple=1+.032*math.cos(x*1.6+y*.78)+.022*math.sin(y*2.2-x*.26)
        rgb=[((light+(dark-light)*deep)*ripple/255+.055)/1.055 for light,dark in [(115,47),(167,125),(155,140)]]
        colors.data[vertex.index].color=(*[c**2.4 for c in rgb],1)
    for poly in mesh.polygons:poly.use_smooth=True
    nodes=stream.active_material.node_tree;bs=nodes.nodes.get('Principled BSDF')
    tint=nodes.nodes.new('ShaderNodeVertexColor');tint.layer_name=colors.name
    nodes.links.new(tint.outputs['Color'],bs.inputs['Base Color']);bs.inputs['Roughness'].default_value=.37
    bs.inputs['Metallic'].default_value=.03


def cliff_skin(m,city,outline):
    rim=EDGE.exterior;length=rim.length;total=math.ceil(length/1.67)
    d0=[rim.project(Point(x,y)) for x,y in outline]
    along=sorted(set(round(i*length/total,5) for i in range(total))|
                 set(round(rim.project(Point(p)),5) for p in list(rim.coords)[:-1]))
    ds=[d for i,d in enumerate(along) if not i or d-along[i-1]>.17]
    if length-ds[-1]<.17:ds.pop()
    def xyz(d,t):
        p=rim.interpolate(d);x,y=p.x,p.y;z=height(city,x,y)-.29
        phase=d*.47
        shrink=.005*t+.051*t*t
        rock=(math.sin(phase+t*17)+.55*math.cos(d*.31-t*11))*.72*math.sin(math.pi*t)
        nx=x/(math.hypot(x,y) or 1);ny=y/(math.hypot(x,y) or 1)
        return (x*(1-shrink)+nx*rock,y*(1-shrink)+ny*rock,
                z+(-5.5-z)*t+.27*math.sin(phase*1.38+9*t)*math.sin(math.pi*t))
    fine=[(x,y,height(city,x,y)) for x,y in outline];bold=[xyz(d,0) for d in ds]
    # Zip the detailed watertight rim to wider rock facets without stretching individual shoreline vertices down the island.
    i=j=0
    while i<len(fine) or j<len(bold):
        s=d0[i+1] if i+1<len(d0) else length
        t=ds[j+1] if j+1<len(ds) else length
        a=fine[i%len(fine)];b=bold[j%len(bold)]
        if i<len(fine) and (s<=t or j==len(bold)):
            tri=[a,fine[(i+1)%len(fine)],b];i+=1
        else:tri=[a,b,bold[(j+1)%len(bold)]];j+=1
        m.face(tri,KEYS.index('cliff')*6+1,(a[0],a[1],0))
    layers=12;last=bold
    for k in range(1,layers+1):
        t=k/layers;ring=[xyz(d,t) for d in ds]
        for i,d in enumerate(ds):
            j=(i+1)%len(ds);a,b,c,e=last[i],last[j],ring[j],ring[i]
            key='rock' if .35<k/layers+.10*math.sin(d*.16)<.69 else 'cliff'
            tone=round(2.45+1.33*math.sin(.24*d+.68*k)+.69*math.cos(.93*d-.82*k))
            paint=KEYS.index(key)*6+max(0,min(5,tone))
            for tri in ((a,b,c),(a,c,e)) if i%2 else ((a,b,e),(b,c,e)):
                m.face(tri,paint,(a[0],a[1],0))
        last=ring
    for tri in pieces(Polygon([p[:2] for p in last])):m.face([(x,y,-5.5) for x,y in tri],'cliff',(0,0,-1))


def banks(city):
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    import bpy
    relief=BVHTree.FromObject(bpy.data.objects['Valley relief • solid cutaway'],bpy.context.evaluated_depsgraph_get())
    water=BVHTree.FromObject(bpy.data.objects['Glacial stream and harbour channel'],bpy.context.evaluated_depsgraph_get())
    stone=Mesh(985);foam=Mesh(71);rng=random.Random(4201)
    land=EDGE.buffer(-.75)
    for river,w in ((RIVER,2.55),(FORK,2.05)):
        for sign in (-1,1):
            for i in range(int(river.length*1.45)):
                t=min(river.length-.018,.02+i/1.45+rng.uniform(-.20,.20))
                if t<=0:continue
                p=river.interpolate(t);a=river.interpolate(max(0,t-.12));b=river.interpolate(min(river.length,t+.12))
                dx,dy=b.x-a.x,b.y-a.y;n=math.hypot(dx,dy) or 1;dx/=n;dy/=n
                width=river_width(t) if river is RIVER else w
                off=(width+rng.uniform(-.25,1.1))*sign
                x,y=p.x-dy*off,p.y+dx*off
                if not land.contains(Point(x,y)) or ROADS.distance(Point(x,y))<1.8:continue
                rad=rng.uniform(.34,1.30)
                pnt,normal,_,_=relief.ray_cast(Vector((x,y,80)),Vector((0,0,-1)),120)
                if pnt is None:continue
                if normal.z>.48 and city.west.pad_union.distance(Point(x,y))>rad+.30:
                    stone.rock(x,y,pnt.z-.17*rad,rad,rad*rng.uniform(.61,1),rad*.76,'rock',rng.randint(6,9))
                if i%3==0 and (river is not RIVER or t>28):
                    u=(width-.42)*sign;x,y=p.x-dy*u,p.y+dx*u;z=water_height(x,y)+.027
                    foam.face([(x-dx*.71,y-dy*.71,z),(x-dy*.064,y+dx*.064,z+.008),
                               (x+dx*.78,y+dy*.78,z),(x+dy*.055,y-dx*.055,z)],'foam',(0,0,1))
    def wet_level(x,y):
        hit=water.ray_cast(Vector((x,y,80)),Vector((0,0,-1)),120)[0]
        return hit.z if hit is not None else water_height(x,y)
    # Bedrock flanks the emerging spring and splits the current at the shelves.
    for station in (0,1.0,3.7,7.2,12.8,18.5,24,29.2):
        p=RIVER.interpolate(station);a=RIVER.interpolate(max(0,station-.1));b=RIVER.interpolate(station+.1)
        dx,dy=b.x-a.x,b.y-a.y;length=math.hypot(dx,dy);dx/=length;dy/=length
        for side in (-1,1):
            for j in range(3 if station==0 else 2):
                shift=(j-.6)*.73;off=side*(river_width(station)-rng.uniform(.04,.38))
                x=p.x+dx*shift-dy*off;y=p.y+dy*shift+dx*off;large=rng.uniform(.54,1.08)
                stone.rock(x,y,wet_level(x,y)-large*.21,large*1.14,large*.83,large*.78,'slate' if j==1 else 'rock',8)
        if station==0:
            stone.rock(p.x-dx*.81,p.y-dy*.81,wet_level(p.x,p.y)+.03,1.61,1.32,.91,'slate',9)
    for u,v in [(428,294),(385,329),(357,360),(304,443),(275,514)]:
        centre=RIVER.project(Point(xy(u,v)))
        for j in range(15):
            t=centre+rng.uniform(-.73,.27);length=rng.uniform(.69,1.67)
            channel=(j-7)*river_width(centre)/10+rng.uniform(-.07,.07);width=rng.uniform(.025,.105)
            last=None
            for k in range(8):
                f=k/7;station=t+f*length;p=RIVER.interpolate(station)
                a=RIVER.interpolate(station-.11);b=RIVER.interpolate(station+.11)
                dx,dy=b.x-a.x,b.y-a.y;n=math.hypot(dx,dy) or 1;nx,ny=-dy/n,dx/n
                off=channel+.08*math.sin(f*4.8+j*.76);pair=[]
                for s in (-1,1):
                    d=off+s*width*(.13+math.sin(f*math.pi));x,y=p.x+nx*d,p.y+ny*d
                    pair.append((x,y,wet_level(x,y)+.018))
                if last:foam.face([last[0],pair[0],pair[1],last[1]],'foam' if j%3==1 else 'shallows',(0,0,1))
                last=pair
    stone.object('Rounded river boulders and gravel banks',TERRAIN);foam.object('Foam at the shallows',TERRAIN)
