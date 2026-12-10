"""One continuous sloped mesh from the grain road to the head of the orchard."""
import bisect,math
from functools import lru_cache
from stone import group,poly
from field_edges import walk_strip
import orchard_plan as p
from east_bank import grade
XX=sorted({*[i*.5 for i in range(68,137)],38.21,40.30})
YY=sorted({*[i*.5 for i in range(-120,-31)],p.RISE[p.CUT['chapel','orchard']][1],-42.04,-41.50,-37.49,-36.91,-31.55,-30.95,-26.22,-25.57})
OLD_X=sorted({*range(34,69,2),38.21})
OLD_Y=sorted({*range(-60,-15),-45.5,-30.5})
def bracket(points,value):
    i=max(0,min(len(points)-2,bisect.bisect_right(points,value)-1))
    return points[i],points[i+1]
def interp(t,a,b,lo,hi):return lo+(hi-lo)*(t-a)/(b-a)
@lru_cache(None)
def at_vertex(x,y):
    if x in (p.X0,p.X1):
        a,b=bracket(OLD_Y,y);return interp(y,a,b,grade(x,a),grade(x,b))
    if y in (p.Y0,p.Y1):
        a,b=bracket(OLD_X,x);return interp(x,a,b,grade(a,y),grade(b,y))
    return p.level(x,y)
def surface(x,y):
    if x>=34. and -26.<=y<=22.08:
        from stock_land import surface as street_surface
        return street_surface(x,y)
    if not (p.X0<=x<=p.X1 and p.Y0<=y<=p.Y1):return grade(x,y)
    x0,x1=bracket(XX,x);y0,y1=bracket(YY,y)
    u=(x-x0)/(x1-x0);v=(y-y0)/(y1-y0)
    a=at_vertex(x0,y0);c=at_vertex(x1,y1)
    if u>=v:return (1-u)*a+(u-v)*at_vertex(x1,y0)+v*c
    return (1-v)*a+(v-u)*at_vertex(x0,y1)+u*c
def ground(site):
    group('159 Southeast foundation / Surveyed stone lane and stepped fruit terraces')
    for x0,x1 in zip(XX,XX[1:]):
        for y0,y1 in zip(YY,YY[1:]):
            if y0>=-26.:continue
            if p.owner((x0+x1)/2,(y0+y1)/2)!=site:continue
            pts=[(x,y,at_vertex(x,y)) for x,y in ((x0,y0),(x1,y0),(x1,y1),(x0,y1))]
            for tri in ([pts[0],pts[1],pts[2]],[pts[0],pts[2],pts[3]]):
                poly('town/orchard_lane',tri,[p.pos_uv(x,y) for x,y,z in tri])
def turning_area(station,sector=16):
    from stone import walk
    x,y,r=station
    rr=[(x+r*math.cos(k*math.tau/sector),y+r*math.sin(k*math.tau/sector)) for k in range(sector)]
    for a,b in zip(rr,rr[1:]+rr[:1]):
        walk.append([(xx,yy,surface(xx,yy)) for xx,yy in [(x,y),a,b]])
def routes(site):
    for edge,line in p.ROADS.items():
        if site not in edge:continue
        i=p.CUT[edge]
        walk_strip(line[:i+1] if site==edge[0] else line[i:],surface)
        turning_area(line[i])
    if site=='chapel':
        for line in [p.INTERIOR,p.SHELTER]:
            walk_strip(line,surface);turning_area(line[-1])
    if site=='orchard':
        for line in [p.PICK]:
            walk_strip(line,surface);turning_area(line[-1])

