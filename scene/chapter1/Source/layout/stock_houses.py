"""Split-log store, packers' covered scale, and a separate cooper's red-roofed house."""
import math,random
from stone import *
from farmstead import shutters,roof_tile
from landing_sets import barrel,crate,rope
from granary import sack
from stock_land import surface
Z=1.12
SILL=Z+.435
XDOOR=44.08
APRON=(41.08,2.19,46.70,3.01)
STEP=(43.35,1.11,44.81,2.19)
def clipped_bed(x,y):
    return any(l<x<r and b<y<t for l,b,r,t in (APRON,STEP))
def steps():
    group('175 Packing hall / Three freight steps, loading apron and worn threshold')
    for j in range(3):
        y=1.11+.36*j;z=Z+.145*(j+1)
        cuts=[43.35,44.09+(.14 if j%2 else -.05),44.81]
        for l,r in zip(cuts,cuts[1:]):
            ps=[(l,y,z),(r,y,z),(r,y+.36,z),(l,y+.36,z)]
            poly(PAVE,ps,[(x/1.98,-y/1.98) for x,y,z in ps],True)
            vertical(BOND,[(l,y,z-.145),(r,y,z-.145),(r,y,z),(l,y,z)])
        for x in (43.35,44.81):
            vertical(BOND,[(x,y,Z-.10),(x,y+.36,Z-.10),(x,y+.36,z),(x,y,z)])
    l,b,r,t=APRON
    for y0,y1 in [(b,b+.27),(b+.27,b+.53),(b+.53,t)]:
        ps=[(l,y0,SILL),(r,y0,SILL),(r,y1,SILL),(l,y1,SILL)]
        poly('postwood',ps,[(x/2.23,-y/1.57) for x,y,z in ps],True)
    for x0,x1 in [(l,43.35),(44.81,r)]:
        vertical(BOND,[(x0,b,Z-.21),(x1,b,Z-.21),(x1,b,SILL),(x0,b,SILL)])
        for x in (x0+.12,x1-.12):beam((x,b-.018,Z-.075),(x,b-.018,SILL-.04),.12,.12,'beamwood')
    for x in (l,r):
        vertical(BOND,[(x,b,Z-.21),(x,t,Z-.21),(x,t,SILL),(x,b,SILL)])
    barrier((l+r)/2,t+.19,r-l,.32)
def roof(w,d,eave,rise,mat,holes):
    for side in (-1,1):
        for i in range(12):
            a=(i/12-.5)*w;b=a+w/12
            for j in range(4):
                if (side,i,j) in holes:continue
                u=j/4;v=(j+1)/4
                ps=[(a,side*u*d,eave+rise*(1-u)),(a,side*v*d,eave+rise*(1-v)),(b,side*v*d,eave+rise*(1-v)),(b,side*u*d,eave+rise*(1-u))]
                roof_tile(ps if side<0 else ps[::-1],mat)
    for xx in (-w*.465,w*.465):
        ps=[(xx,-d*.90,eave-.02),(xx,0,eave+rise-.06),(xx,d*.90,eave-.02)]
        poly('plaster',ps if xx<0 else ps[::-1],[(0,1),(.5,0),(1,1)])
        for side in (-1,1):beam((xx,0,eave+rise-.04),(xx,side*d,eave-.09),.141,.15)
        beam((xx,0,eave-.06),(xx,0,eave+rise-.03),.12,.13)
    beam((-w*.51,0,eave+rise),(w*.51,0,eave+rise),.135,.11,'soot')
def hall():
    group('176 Packed-grain warehouse / Scored joists, shuttered windows, ashlar ground storey and covered scale')
    with frame(43.90,4.59,Z,seed=1903):
        box(0,0,-.51,5.78,3.12,.97,BOND)
        box(0,0,.46,5.60,3.05,1.87,'timber')
        for xx in (-2.72,-1.42,-.4,.70,1.72,2.71):
            beam((xx,-1.56,.40),(xx,-1.56,2.37),.145,.148,OAK)
        for a,b in [(-2.78,-1.55),(.85,2.68)]:
            box((a+b)/2,-1.55,.56,b-a,.074,1.72,'plaster')
        for xx in (-2.02,1.64):
            shutters(xx,-1.63,.94);light(xx,-1.86,1.51,.76)
        xx=.16;box(xx,-1.59,.43,.98,.12,1.63,'door')
        for yy in (.67,1.70):box(xx,-1.666,yy,.96,.034,.075,'wheelrim')
        for i in range(3):box(xx-.36+i*.14,-1.69,1.38,.067,.07,.43,'postwood')
        for xx in (-2.60,-.95,.92,2.61):
            beam((xx,-1.52,2.08),(xx,-1.89,2.38),.12,.13)
        beam((-2.99,-1.79,2.37),(2.99,-1.79,2.37),.17,.19)
        for xx in [-2.63,-1.90,-1.16,-.42,.32,1.06,1.80,2.53]:
            beam((xx,0,3.48),(xx,-1.81,2.33),.105,.13,'soot')
        roof(6.14,1.91,2.37,1.29,'town/store_slate',{(-1,1,1),(-1,1,2),(-1,2,1),(-1,8,2),(-1,9,2),(-1,9,3),(1,4,0)})
        box(-2.48,.56,2.81,.44,.55,1.26,BOND);block(-2.48,.56,4.06,.60,.68,.14)
        # Hand-scale on a three-legged stand. Two different loads hang from the pivot.
        beam((-2.16,-1.95,.44),(-2.16,-1.95,1.62),.085,.10)
        beam((-2.45,-1.96,1.49),(-1.85,-1.96,1.53),.054,.063,'iron')
        for x,z in [(-2.45,1.49),(-1.86,1.54)]:
            for side in (-1,1):beam((x,-1.96,z),(x+side*.135,-1.96,z-.31),.017,.022,'iron')
            cylinder(x,-1.96,z-.35,[(0,.10),(.026,.17)],'wheelrim',10)
        barrier(-2.15,-1.95,.52,.40);barrier(0,0,5.70,3.12)
def log(x,y,z,r,length,angle,seed):
    # Axes project along the depth of the shed. Exposed end grain and radial checks face the road.
    with frame(x,y,z,angle):
        rng=random.Random(seed);n=9;ring=[]
        for j in range(n):
            a=j*math.tau/n;rad=r*(.94+rng.random()*.10);ring.append((rad*math.cos(a),rad*math.sin(a)))
        for j in range(n):
            k=(j+1)%n;vx,vz=ring[j];wx,wz=ring[k]
            poly('beamwood',[(vx,-length/2,vz),(wx,-length/2,wz),(wx,length/2,wz),(vx,length/2,vz)],[(0,j/5),(0,(j+1)/5),(length/1.4,(j+1)/5),(length/1.4,j/5)])
        for side in (-1,1):
            ps=[(a,side*length/2,b) for a,b in ring];uv=[(.5+.46*a/r,.5-.46*b/r) for a,b in ring]
            poly('town/log_end',ps if side<0 else ps[::-1],uv if side<0 else uv[::-1])
def timber_bay():
    group('177 Open timber bay / Brace sockets, broken roof slats, and stacked split-log ends')
    with frame(48.21,4.40,Z,seed=1904):
        box(0,0,-.39,2.58,3.03,.49,BOND)
        for x in (-1.12,1.12):
            for y in (-1.32,1.31):
                block(x,y,-.11,.38,.37,.31)
                beam((x,y,.16),(x,y,2.17),.18,.18)
                beam((x,y,1.59),(x+(.47 if x<0 else -.47),y,2.15),.10,.12)
        for y in (-1.4,1.39):beam((-1.36,y,2.12),(1.36,y,2.12),.16,.19)
        for x in (-1.25,-.65,-.04,.64,1.25):
            beam((x,-1.49,2.14),(x,1.47,2.37),.11,.15)
        for j in range(4):
            y=.44+j*.26;roof_tile([(-1.36,y,2.31),(1.36,y,2.31),(1.36,y+.251,2.33),(-1.36,y+.251,2.33)],'postwood')
        for row,count in enumerate((6,5,3)):
            for i in range(count):
                x=-.93+i*.323+row*.159;y=-.62+.071*math.sin(i*1.7+row)
                log(x,y,.27+row*.27,.167,1.30+.12*((i+row)%3),.025*math.sin(i),40+i+9*row)
        crate(-.76,-1.65,.01,.47);barrier(0,0,2.48,2.90)
def cooper():
    group('178 Cooper yard / Splayed red-roofed workshop, missing shingles and unfinished casks')
    with frame(37.15,4.35,Z,-.04,seed=1905):
        box(0,0,-.48,2.88,2.61,.66,BOND);box(0,0,.18,2.72,2.43,1.88,'plaster')
        for xx in (-1.32,-.55,.47,1.32):beam((xx,-1.25,.12),(xx,-1.25,2.10),.13,.13,'beamwood')
        beam((-1.40,-1.26,2.01),(1.4,-1.26,2.01),.14,.16)
        shutters(-.83,-1.31,.72);box(.70,-1.27,.16,.78,.10,1.53,'door')
        for x in (-1.14,-.43,.28,.99):
            beam((x,-1.49,2.06),(x,0,3.22),.12,.13,'soot')
        roof(3.22,1.53,2.10,1.23,'shingles',{(-1,2,1),(-1,3,1),(-1,3,2),(-1,4,2),(-1,4,3),(1,6,0)})
        light(-.83,-1.56,1.36,.72);barrier(0,0,2.83,2.50)
        barrel(1.39,-1.38,.01,.29,.72)
        for j in range(9):
            a=j*math.tau/11
            beam((-1.48+.24*math.cos(a),-1.43+.24*math.sin(a),.02),(-1.48+.28*math.cos(a),-1.43+.28*math.sin(a),.53+.12*(j%2)),.087,.061,'staves')
def forecourt():
    group('179 Warehouse street / Iron chafing bowl, damaged fruit boxes and barrel skids')
    for i,(x,y,z) in enumerate([(41.09,1.97,1.12),(40.48,2.16,1.12),(39.98,2.53,1.12),(40.89,2.38,1.73)]):
        crate(x,y,z-.018,.62);barrier(x,y,.58,.57)
    x,y=46.14,1.65;z=surface(x,y)
    with frame(x,y,z,seed=1917):
        box(0,0,-.09,.78,.70,.64,BOND)
        cylinder(0,0,.55,[(0,.24),(.19,.38),(.26,.41)],'wheelrim',11)
        cylinder(0,0,.80,[(0,.34),(.035,.36)],'coals',11);card('fire_strip',0,-.011,.83,.96,1.12)
        light(0,-.18,1.24,1.35);barrier(0,0,.79,.74)
    for x,y in [(46.83,2.05),(47.25,2.20),(39.18,3.19)]:
        z=surface(x,y);barrel(x,y,z-.024,.225,.63);barrier(x,y,.44,.44)

