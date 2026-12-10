"""Surveyed site perimeters. A four-item socket is (neighbour, east, north, outward degrees).

Ordered counter-clockwise in local world metres. Straight socket edges are shared with
the incoming carriageways. The intervening stakes trace the actual banks and buildings.
"""
import math
from mathutils import Vector as V
from mathutils.geometry import tessellate_polygon
from ch2_geometry import Mesh, Z, beam
from ch2_trifort_plan import WINGS, courtyard, dock_cavern_roads

SHAPES = {
    1:'valley-mouth moraine', 2:'braided shingle bar', 3:'switchback stair landing',
    4:'boulder-bank spit', 5:'waterfall cove', 6:'dogleg timber walk',
    7:'square watchtower plinth', 8:'masonry bridge with forked west abutment',
    9:'tapered chain checkpoint', 10:'crevassed ice shelf', 11:'quarried gallery forecourt',
    12:'suspended plank span', 13:'wreck camp strand', 14:'gorge toll wedge',
    15:'chain bridge and rectangular viewing bay', 16:'cranked upper trestle',
    17:'palisaded garrison yard', 18:'sluice forecourt', 19:'south gate passage',
    20:'wall walk and muster square', 21:'viaduct with abutment stairs',
    22:'stepped ruined altar', 23:'command keep passage', 24:'north gate passage',
    25:'splayed cavern threshold',
}
BANKS = {1,2,4,5,10,13}
SPAN = {8,12,15,21}
TRAILS = {(1,2),(1,8),(2,4),(2,5),(4,8),(4,9),(5,10),(9,10),(9,13),
          (9,14),(10,13),(13,14),(13,18),(14,18),(18,22)}
FORD = {(2,5),(4,9)}
# Road ports are deliberately off-centre at the abutments, gatehouses and timber bends.
STATIONS = {
 1:[(2,3.4,2.1,34),(.9,4.65),(-2.6,4.9),(-5.7,3.15),(-7.8,1.35),(-9.2,-.65),
    (-6.2,-2.45),(-4.7,-2.62),(-2.25,-4.05),(1.0,-3.8),(8,3.95,-1.60,338)],
 2:[(4,3.4,1.80,29),(1.65,3.62),(-.45,4.50),(-2.6,4.15),(5,-3.95,1.55,163),
    (-5.7,-.15),(-4.7,-1.2),(1,-3.05,-2.42,212),(-.62,-3.06),(1.80,-2.47),(4.85,-1.08),(5.2,-.35)],
 3:[(6,-1.60,2.85,122),(-4.0,1.62),(-4.60,-1.20),(8,-1.55,-3.15,249),
    (1.43,-4.07),(2.30,-3.74),(2.30,2.05),(.25,2.85)],
 4:[(9,-.5,3.60,100),(-2.15,4.4),(-5.10,2.25),(-4.1,.60),(2,-3.3,-1.87,210),
    (-1.87,-3.85),(1.0,-3.8),(3.70,-2.15),(8,4.15,-.15,357),(5.35,2.5),(3.20,3.65),(1.64,3.81)],
 5:[(10,-.53,3.60,98),(-3.5,4.05),(-5.05,2.92),(-7.20,2.30),(-7.85,.15),
    (-6.15,-1.42),(-5.78,-2.2),(-2.05,-3.85),(2,2.03,-2.82,306),(3.05,-.20),(2.02,1.93)],
 6:[(12,4.55,0,0),(1.55,1.46),(1.55,4.08),(11,-.38,4.08,90),(-2.63,4.08),(-2.63,-3.7),
    (3,-.91,-3.7,270),(1.04,-3.7),(1.04,-1.46)],
 7:[(17,2.40,3.2,90),(-3.70,3.2),(12,-3.70,.55,180),(-3.70,-4.91),(4.87,-4.91),(4.87,3.2)],
 8:[(3,3.55,0,0),(-2.9,1.55),(-4.75,2.62),(4,-5.65,1.50,158),
    (1,-5.65,-1.58,201),(-3.65,-1.55)],
 9:[(14,3.80,3.04,55),(2.65,4.36),(13,-1.68,4.36,90),(-5.74,4.36),
    (10,-5.74,1.40,180),(-5.74,-3.90),(1.60,-3.90),(4,2.65,-2.82,312),(4.96,-1.78),(4.96,2.34)],
 10:[(13,-.72,3.86,102),(-2.2,4.24),(-4.48,5.1),(-5.02,4.55),(-4.50,1.8),
     (-5.18,-.60),(-3.95,-2.72),(5,-1.93,-3.28,240),(.10,-3.05),(2.45,-3.73),
     (9,3.66,-.61,350),(2.47,1.66),(2.18,2.84)],
 11:[(16,1.905,2.382,51.34),(.42,3.48),(-1.68,3.48),(15,-2.774,1.268,155.43),
     (6,-1.905,-2.382,231.34),(.19,-4.13),(.19,-5.16),(2.80,-5.16),(2.80,-3.25),
     (13.62,-3.25),(13.62,-.73),(4.13,-.73),(3.32,1.32)],
 12:[(7,3.08,0,0),(6,-3.08,0,180)],
 13:[(14,4.15,.68,10),(18,1.48,4.05,71),(-1.10,5.25),(-4.5,6.82),(-8.65,6.58),
     (-9.25,3.2),(-8.10,1.70),(-9.1,-.3),(-7.58,-3.95),(-4.36,-4.58),
     (10,-1.26,-3.95,254),(9,2.95,-2.65,319)],
 14:[(15,1.891,3.004,57.8),(18,-1.32,3.72,109),(-5.96,4.62),(-5.96,2.50),
     (13,-5.96,-.28,180),(-5.96,-3.66),(-2.05,-3.66),(.49,-4.32),(9,2.28,-3.20,304),(3.41,.82)],
 16:[(17,4.82,.22,0),(2.54,1.68),(2.54,3.75),(19,.615,3.496,80.02),(-.95,4.2),
     (-.95,5.40),(-3.62,5.40),(-3.62,1.40),(15,-3.514,-.508,188.22),
     (-.72,-1.61),(-.72,-3.68),(11,2.18,-3.68,270),(3.93,-3.68),(3.93,-1.24)],
 17:[(8.16,-3.10),(8.16,10.96),(-3.48,10.96),(19,-3.48,3.42,180),(16,-3.48,-.58,180),
     (-3.48,-3.10),(7,2.12,-3.10,270)],
 18:[(20,4.82,-.80,0),(21,4.82,2.60,0),(4.82,4.26),(-4.85,4.26),
     (22,-4.85,2.05,180),(13,-4.85,-1.48,180),(-4.85,-3.43),(14,-.56,-3.66,260),(2.45,-3.84),(4.82,-3.84)],
 20:[(19,4.45,-.27,0),(4.45,2.09),(23,2.18,3.45,62),(.42,4.20),(-2.98,4.20),
     (21,-3.78,2.38,146),(-5.30,1.74),(18,-5.30,-1.06,180),(-5.30,-2.85),
     (1.45,-2.85),(1.45,-1.99),(4.45,-1.99)],
 21:[(23,4.9,.95,12),(1.50,1.95),(-5.20,1.63),(22,-5.20,0,180),(-3.65,-1.63),
     (18,-1.70,-2.28,265),(.40,-2.77),(20,2.92,-2.19,315)],
 22:[(21,3.83,.10,3),(3.83,4.55),(2.05,4.55),(2.05,5.8),(-6.00,5.8),
     (-6.00,-1.12),(-4.88,-1.12),(-4.88,-2.52),(-1.15,-2.52),
     (18,1.66,-3.24,300),(3.83,-1.61)],
 25:[(-8.25,2.14),(-5.25,-1.18),(-2.72,-3.54),(.72,-3.96),(3.65,-3.08),
     (6.82,-.40),(8.25,2.14),(5.75,3.05),(-5.55,3.05)],
}


def station_plans(nodes,routes):
    incident={n:{} for n in nodes}
    for a,b in routes:
        incident[a][b]=routes[a,b]
        incident[b][a]=routes[a,b]
    plans={}
    for n,c in nodes.items():
        if n in WINGS:
            plans[n]=courtyard(n,c,routes)
            continue
        if n==15:
            along=V((1,-.092,0)).normalized()
            across=Z.cross(along)
            half=routes[15,11]['w']/2
            def corner(x,y):return c+along*x+across*y
            for edge,x,y,u in (((14,15),-3.5,0,-along),((15,11),3.5,0,along),((15,16),1.30,2.62,across)):
                routes[edge][n]=(corner(x,y),u)
            plans[n]=[corner(x,y) for x,y in ((-3.5,-1.79),(3.5,-1.79),(3.5,-half),(3.5,half),
                (3.5,2.62),(1.30+half,2.62),(1.30-half,2.62),(-3.5,2.62),(-3.5,half),(-3.5,-half))]
            continue
        ring=[]
        for record in STATIONS[n]:
            if len(record)==2:
                ring.append(c+V((*record,0)))
                continue
            other,x,y,degrees=record
            r=incident[n][other];p=c+V((x,y,0));t=math.radians(degrees)
            outward=V((math.cos(t),math.sin(t),0))
            r[n]=p,outward
            side=Z.cross(outward)*(r['w']/2)
            ring.extend((p-side,p+side))
        plans[n]=ring
    interior={
        (1,8):{8:[(-2.8,0),(-4.10,-.28)]}, (4,8):{8:[(-2.8,0),(-4.10,.28)]},
        (18,21):{21:[(-1.20,-.55)]}, (21,23):{21:[(2.55,.22)]},
        (11,16):{16:[(1.08,-1.3)]}, (17,19):{17:[(-1.7,2.95)]},
    }
    for key,stations in interior.items():
        for n,xy in stations.items():routes[key].setdefault('inside_apron',{})[n]=[nodes[n]+V((*p,0)) for p in xy]
    dock_cavern_roads(nodes[25],plans[25],routes)
    return plans


def timber_floor(m,poly,c,n):
    """Clip full deck boards to the shore, the rectangular bay and the inside of each elbow."""
    u=V((1,-.092 if n==15 else 0,0)).normalized()
    v=Z.cross(u)
    xy=[((p-c).dot(u),(p-c).dot(v)) for p in poly]
    pitch=.318 if n==15 else .34
    lo=math.floor(min(x for x,y in xy)/pitch)-1
    hi=math.ceil(max(x for x,y in xy)/pitch)+1
    cuts=sorted({x for x,y in xy}|{i*pitch+o for i in range(lo,hi+1) for o in (0,.023)})
    for a,b in zip(cuts,cuts[1:]):
        if b-a<.00012:continue
        mid=(a+b)/2
        edges=[]
        for (x,y),(xx,yy) in zip(xy,xy[1:]+xy[:1]):
            if min(x,xx)<mid<max(x,xx):
                def hit(t):return y+(yy-y)*(t-x)/(xx-x)
                edges.append((hit(mid),hit(a),hit(b)))
        edges.sort()
        board=math.floor(mid/pitch)
        mat='umber' if mid-board*pitch<.023 else ('snowy_boards' if board%9 in (0,2,3) else 'cliff_timber')
        for low,high in zip(edges[::2],edges[1::2]):
            corners=[(a,low[1]),(b,low[2]),(b,high[2]),(a,high[1])]
            pts=[c+u*x+v*y for x,y in corners]
            m.face(pts,mat,[(y*.22,x*.22) for x,y in corners])


def build_sites(nodes,plans,cols,ground):
    for n,poly in plans.items():
        c=nodes[n];m=Mesh();trim=Mesh()
        wood=n in (6,12,15,16)
        nature=n in BANKS
        material=('snow_cobble' if n in (1,5) else 'snow_trail' if nature else 'yard_gravel' if n==17 else 'glacial_scree' if n==25
                  else 'gate_pavers' if n in WINGS or n in (9,14,20) else 'ancient_stone' if n==22
                  else 'stone_step' if n in (3,11,18,21) else 'snow_cobble')
        if wood:timber_floor(m,poly,c,n)
        else:
            for tri in tessellate_polygon([poly]):
                m.face([poly[i] for i in tri],material)
        for p,q in zip(poly,poly[1:]+poly[:1]):
            if (p-q).length<.0001:continue
            floating=n in SPAN or n in (6,11,16)
            depth=.36 if floating else .17 if nature else .49
            def toe(s):
                return s-Z*depth if floating else V((s.x,s.y,min(s.z-depth,ground(s.x,s.y)-.17)))
            m.face([q,p,toe(p),toe(q)],'cliff_timber' if wood else 'glacial_scree' if nature else 'fortress_stone')
            if n in (6,16):
                beam(trim,p-Z*.23,q-Z*.23,.25,.36)
        for tri in tessellate_polygon([poly]):
            m.face([poly[i]-Z*(.36 if wood else .50) for i in reversed(tri)],'cliff_timber' if wood else 'cliff_granite')
        ob=m.object(f'Junction.{n:02}',cols[n],role='junction',node_number=n,site_form=SHAPES[n])
        if n in (6,16):
            for x,y in ((-2.30,2.47),(-1.95,-1.95),(2.92,.12)):
                top=c+V((x,y,-.31))
                foot=top+V((2.45,.94,-3.15))
                beam(trim,top,foot,.31,.37)
                beam(trim,foot,top+V((1.55,0,0)),.21,.26)
            trim.object(f'{n:02} • timber fascia, corbels and cliff knees',cols[n])
        ob['site_boundary_xy']=[val for p in poly for val in (p.x,p.y)]

