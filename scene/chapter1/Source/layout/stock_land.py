"""Draw surfaces for the receiving court, cliff road, bonded steps, and guard-ward threshold."""
import bisect,math
from functools import lru_cache
from stone import *
from field_edges import walk_strip
import stock_plan as s
from east_bank import grade
from orchard_land import bracket
CX,CY,WIDTH,RUN,Z,RISE,N=s.STAIR
X=sorted({*[i*.5 for i in range(60,137)],38.20,38.21,41.08,46.70,43.35,44.81,51.72,CX-WIDTH*.5,CX+WIDTH*.5})
Y=sorted({*[i*.5 for i in range(-52,45)],-24.48,-15.60,-4.12,-1.04,.16,.18,1.11,2.19,3.01,1.32,2.2,3.15,6.41,7.20,7.34,9.27,10.60,11.56,22.08,CY,CY+N*RUN})
def bay(x,y):return abs(x-CX)<WIDTH/2 and CY<y<CY+N*RUN
@lru_cache(None)
def vertex(x,y):
    # Use the old edge's actual linear interpolation at unmodified mesh boundaries.
    if y==-26. or (x==34. and y< -16.):return s.low(x,y)
    if (x==30. and y>=-16.) or x==68.:
        if x==68. and y<-16.:return s.low(x,y)
        grid=sorted({*range(-26,-11),*range(-26,25,2),-15.60,-4.12,-1.04,.16,.18,1.32,2.20,3.15,6.41,7.20,7.34,9.27,10.6,11.56,22.08})
        a,b=bracket(grid,y);t=(y-a)/(b-a);return grade(x,a)*(1-t)+grade(x,b)*t
    if 38.20<=x<=46.85 and y>=11.56:return s.height(x,y)
    if y==22.08 or (y==-16. and x<=34.):
        a,b=bracket(sorted({*range(30,69,2),38.21}),x);t=(x-a)/(b-a);return grade(a,y)*(1-t)+grade(b,y)*t
    return s.height(x,y)
def surface(x,y):
    if s.west_plate(x,y) and 11.56<=y<=22.08:return s.WARD
    if not s.patch(x,y):return s.low(x,y) if y< -16 else grade(x,y)
    x0,x1=bracket(X,x);y0,y1=bracket(Y,y);u=(x-x0)/(x1-x0);v=(y-y0)/(y1-y0)
    a=vertex(x0,y0);c=vertex(x1,y1)
    if u>=v:return (1-u)*a+(u-v)*vertex(x1,y0)+v*c
    return (1-v)*a+(v-u)*vertex(x0,y1)+u*c
def owner(x,y):
    if y<=-24.48:return 'orchard'
    if y<-10.57:return 'eastgate'
    if x<=35.81 and y<2:return 'market'
    return 'store'
GROUP='172 Eastern wards / Continuous loading court, cliff, upper street and receiving bank'
def ground(site):
    from stock_houses import clipped_bed
    group(GROUP)
    for x0,x1 in zip(X,X[1:]):
        for y0,y1 in zip(Y,Y[1:]):
            xx=(x0+x1)/2;yy=(y0+y1)/2
            if not s.patch(xx,yy) or s.west_plate(xx,yy) or bay(xx,yy) or clipped_bed(xx,yy) or owner(xx,yy)!=site:continue
            pts=[(x,y,vertex(x,y)) for x,y in ((x0,y0),(x1,y0),(x1,y1),(x0,y1))]
            for tri in ([pts[0],pts[1],pts[2]],[pts[0],pts[2],pts[3]]):
                poly('town/east_street',tri,[s.code(x,y) for x,y,z in tri])
def circle(station):
    x,y,r,z=station
    for i in range(16):
        pts=[(x,y)]+[(x+r*math.cos(j*math.tau/16),y+r*math.sin(j*math.tau/16)) for j in (i,i+1)]
        walk.append([(a,b,surface(a,b)) for a,b in pts])
def route(section):
    walk_strip([v[:3] for v in section],surface)
def paths(site):
    for edge,line in s.ROADS.items():
        if site not in edge:continue
        i=s.CUT[edge];part=line[:i+1] if site==edge[0] else line[i:]
        if site=='market':part=part[5:] # inside the occupied market use its own aisle and crowd collision
        route(part);circle(line[i])
    branches=[s.YARD,s.COOPER] if site=='store' else [s.GATE_YARD] if site=='eastgate' else []
    for section in branches:route(section);circle(section[-1])
def masonry_stair():
    group('174 Warehouse upper street / Eight slotted stair treads with retaining cheeks and apron')
    x0=CX-WIDTH/2;x1=CX+WIDTH/2
    for i in range(N):
        y=CY+i*RUN;z=Z+(i+1)*RISE
        widths=(.29,.42,.29) if i%2 else (.40,.34,.26);xx=x0
        for fraction in widths:
            nx=xx+WIDTH*fraction
            ps=[(xx,y,z),(nx,y,z),(nx,y+RUN,z),(xx,y+RUN,z)]
            poly('road/causeway',ps,[(x/2.20,-y/2.20) for x,y,_ in ps],True)
            vertical(BOND,[(xx,y,z-RISE),(nx,y,z-RISE),(nx,y,z),(xx,y,z)]);xx=nx
        for side in (-1,1):
            x=CX+side*(WIDTH/2+.17)
            with frame(x,y+RUN/2,z,seed=1920+i*2+side):
                block(0,0,-.42,.34,RUN-.008,.50,BOND)
                if i in (0,N-1):pier(0,0,.08,.43,.49)
    for side in (-1,1):
        with frame(CX+side*(WIDTH/2+.17),CY+N*RUN/2):barrier(0,0,.34,N*RUN)

