"""Gate sill, warehouse court, upper military lane and original ward deck, in Blender metres."""
import math
from functools import lru_cache
import orchard_plan as fruit
GATE=(53.80,-22.10);STORE=(43.85,-1.36);MARKET=(19.68,-.65);POST=(14.12,13.66)
# Upper road enters the existing guard terrace at x=38.20 and z=2.46.
STAIR=(51.72,2.98,2.28,.46,1.12,.1575,8)
DECK=(45.35,3.43,1.12);WARD=2.46
def point(x,y,r,z):return (x,y,r,z)
def bed(x,y):
    from east_bank import grade
    return grade(x,y)
def low(x,y):
    from orchard_land import XX,YY,bracket,at_vertex
    if not(fruit.X0<=x<=fruit.X1 and fruit.Y0<=y<=fruit.Y1):return bed(x,y)
    x0,x1=bracket(XX,x);y0,y1=bracket(YY,y)
    u=(x-x0)/(x1-x0);v=(y-y0)/(y1-y0);a=at_vertex(x0,y0);c=at_vertex(x1,y1)
    if u>=v:return (1-u)*a+(u-v)*at_vertex(x1,y0)+v*c
    return (1-v)*a+(v-u)*at_vertex(x0,y1)+u*c
def sat(t):return max(0,min(1,t))
def smooth(t):
    t=sat(t);return t*t*(3-2*t)
def span(x,a,b,w):return smooth((x-a)/w)*smooth((b-x)/w)
def west_plate(x,y):return x<=38.20 and 11.56<=y<=22.08
def patch(x,y):return (30.0<=x<=68. and -16.0<=y<=22.08) or (34.<=x<=68. and -26.<=y< -16.)
def cliff_x(y):return 59.24+.63*math.sin((y+22.)*.34)+.24*math.cos((y+18)*.79)
def code(x,y):return ((x-28)/42.,(24-y)/52.)
APPROACH=[(*p,fruit.lane(p[1])) for p in fruit.UPPER]+[(53.75,-24.48,1.37,2.948),(*GATE,1.55,2.95)]
INNER=[(*GATE,1.55,2.95),(54.23,-20.88,1.43,2.95),(54.10,-18.20,1.38,2.94),(54.72,-16.08,1.46,2.89),(54.54,-13.95,1.41,2.75),(52.68,-12.14,1.48,2.55),(50.36,-10.57,1.47,2.25),(48.68,-8.15,1.50,1.91),(47.85,-5.97,1.48,1.57),(46.63,-3.86,1.50,1.25),(*STORE,1.94,1.12)]
MKT=[(*MARKET,1.37,.48),(20.45,-2.20,1.36,.48),(21.90,-3.64,1.38,.48),(23.80,-4.17,1.32,.48),(26.80,-3.96,1.31,.48),(27.88,-7.62,1.30,.48),(30.37,-8.67,1.38,.48),(33.10,-9.05,1.50,.50),(35.81,-9.49,1.50,.59),(38.46,-8.57,1.47,.71),(40.11,-6.11,1.48,.86),(41.92,-3.62,1.57,1.03),(*STORE,1.94,1.12)]
WATCH=[(*STORE,1.94,1.12),(47.14,-1.12,1.57,1.12),(49.60,-.47,1.47,1.12),(51.26,1.10,1.42,1.12),(51.72,2.98,1.14,1.12),(51.72,6.66,1.14,2.38),(51.36,8.37,1.42,2.41),(49.91,9.50,1.49,2.45),(46.77,10.03,1.46,2.46),(43.45,10.04,1.47,2.46),(40.86,11.55,1.49,2.46),(38.20,13.65,1.46,2.46),(35.90,13.72,1.52,2.46),(30.28,13.72,1.56,2.46),(25.00,13.64,1.48,2.46),(19.05,13.66,1.46,2.46),(*POST,1.65,2.46)]
ROADS={('orchard','eastgate'):APPROACH,('eastgate','store'):INNER,('market','store'):MKT,('store','post'):WATCH}
CUT={('orchard','eastgate'):4,('eastgate','store'):6,('market','store'):8,('store','post'):11}
YARD=[(*STORE,1.94,1.12),(43.91,.02,1.45,1.12),(44.08,.98,1.00,1.12)]
COOPER=[(*STORE,1.94,1.12),(40.96,-1.04,1.50,1.12),(38.05,.01,1.27,1.12),(37.02,1.71,1.12,1.12)]
GATE_YARD=[(*GATE,1.55,2.95),(55.37,-22.08,1.02,2.95),(56.53,-21.94,.81,2.95)]
PAD=[(44.94,3.87,5.21,2.34,1.12),(37.15,3.72,2.07,1.85,1.12),(45.88,10.27,2.54,1.14,2.46),(57.33,-20.22,2.04,1.76,2.95),(54.36,-20.07,1.75,2.13,2.95)]
segments=[]
for road in [*ROADS.values(),YARD,COOPER,GATE_YARD]:
    for a,b in zip(road,road[1:]):
        dx=b[0]-a[0];dy=b[1]-a[1];segments.append((a,b,dx,dy,dx*dx+dy*dy))
def cut_strength(x,y):
    if y< -16:return span(x,34.,68.,2.45)*smooth((y+26.)/1.48)
    return span(x,30.,68.,2.45)*smooth((22.08-y)/2.72)
@lru_cache(75000)
def height(x,y):
    base=low(x,y) if y< -16 else bed(x,y)
    factor=cut_strength(x,y)
    choices=[]
    for a,b,dx,dy,ll in segments:
        t=sat(((x-a[0])*dx+(y-a[1])*dy)/ll);d=math.hypot(x-a[0]-t*dx,y-a[1]-t*dy)-(a[2]+t*(b[2]-a[2]))
        if d<4.1:choices.append((d,a[3]+t*(b[3]-a[3])))
    for px,py,rx,ry,z in PAD:
        d=max(abs(x-px)-rx,abs(y-py)-ry)
        if d<4.1:choices.append((d,z))
    h=base
    if choices:
        d=min(k for k,z in choices)
        close=[(max(0,1-(k-d)/.61)**2,z) for k,z in choices if k<d+.61]
        target=sum(f*z for f,z in close)/sum(f for f,z in close)
        h+=(target-h)*smooth(1-max(0,d)/4.1)
    # Abut the high street with a battered retaining face behind the shed.
    raised=span(x,35.95,51.20,1.57)*span(y,7.41,14.68,1.12)
    h+=raised*(2.46-h)
    # A real ravine drops away from the outside of the east gate.
    reach=span(y,-26.,-7.,4.00);lip=cliff_x(y)
    gap=span(x,lip,66.92,2.25)
    h+=reach*gap*(-4.65+.48*math.sin(y*.49+x*.21)-h)
    edge=span(x,lip-1.12,lip+1.08,.49);h+=reach*edge*(2.86-h)
    h=base+(h-base)*factor
    cx,cy,ww,run,z,rise,n=STAIR
    margin=max(abs(x-cx)-ww/2,cy-y,y-cy-n*run,0)
    if margin<.61:
        grade=z+n*rise*sat((y-cy)/(n*run));h=grade+(h-grade)*smooth(margin/.61)
    if 38.20<=x<40.0 and 12.40<y<15.20:h=2.46+(h-2.46)*smooth((x-38.2)/1.8)
    if 38.20<x<44.2 and y>11.0:
        import north_plan
        line=north_plan.store[9:14]
        best=(99.,h)
        for a,b in zip(line,line[1:]):
            dx=b[0]-a[0];dy=b[1]-a[1];t=sat(((x-a[0])*dx+(y-a[1])*dy)/(dx*dx+dy*dy))
            dist=math.hypot(x-a[0]-t*dx,y-a[1]-t*dy)
            best=min(best,(dist,a[2]+t*(b[2]-a[2])))
        alpha=smooth((x-38.20)/.77)*smooth((44.2-x)/1.28)*smooth((y-11.0)/1.40)*smooth((3.48-best[0])/2.35)
        h+=alpha*(best[1]-h)
    if x>=38.20 and y>=11.56:
        shoulder=smooth((46.85-x)/3.0)*smooth((y-11.56)/2.4)
        h+=shoulder*(WARD-h)
    return h

