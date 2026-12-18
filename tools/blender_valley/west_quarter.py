"""A continuous mountainside street and its upper service lane, surveyed in world space."""
import math
from functools import lru_cache
from shapely.geometry import LineString,Point,Polygon,box
from shapely import affinity
from shapely.ops import unary_union,substring
from plan import LINKS,EDGE,dry,street_grade,STAIRS,Stair,smooth

_edges={(a,b):p for a,b,w,p in LINKS}
_chain=['wood_bridge','river_street','grain_hall','west_climb','upper_lane','west_square']
_points=[]
for _a,_b in zip(_chain,_chain[1:]):
    pts=list(_edges[_a,_b].coords)
    _points.extend(pts if not _points else pts[1:])
STREET=LineString(_points)
def chainage(station):
    return station*STREET.length/51.20


# A shared street wall within each block, with cross-lanes between blocks.
# Widths include the cap of the party wall. Each block follows its own street tangent.
BLOCKS=[
 ('Bridgehead',4.5,2.48,4.50,-1,[('Quayside chandlery',5.70,5.25,'chandler')]),
 ('Malt row',13.4,2.85,4.35,1,[('Quayside malt house',5.25,6.05,'malt'),('Maltsters store',4.12,5.15,'grain'),('Granary loft',5.25,6.50,'hoist')]),
 ('Dyers row',33.5,2.14,4.45,1,[('Riverside dyer',5.20,6.35,'dye'),('Dyers apprentice',4.20,5.15,'cloth'),('Upper cooperage',5.50,6.58,'cooper')]),
 ('Weavers row',48.5,2.48,4.60,1,[('House of the weavers',5.20,6.72,'weaver'),('Cloth merchant',4.20,5.60,'cloth'),('Upper river inn',6.15,7.27,'inn')]),
 ('Ridge lane',16.0,2.00,3.90,1,[('Watch stair cottage',4.40,5.30,'chandler'),('Bakery above the river',5.30,6.32,'baker'),('Hill bookbinder',4.20,5.48,'books'),('Old town guildhall',5.00,7.15,'guild')])]
SHOPS={name for row,_,_,_,_,units in BLOCKS if row!='Ridge lane' for name,*_ in units}


def frame(path,station):
    d=max(0,min(path.length,station));p=path.interpolate(d)
    a=path.interpolate(max(0,d-.35));b=path.interpolate(min(path.length,d+.35))
    dx,dy=b.x-a.x,b.y-a.y;m=math.hypot(dx,dy) or 1.
    return p.x,p.y,-dy/m,dx/m


def at(path,station,offset=0):
    x,y,nx,ny=frame(path,station)
    return x+offset*nx,y+offset*ny


@lru_cache(maxsize=12000)
def street_z(station):
    x,y=at(STREET,station);z=dry(x,y);road,influence=street_grade(x,y)
    pt=Point(x,y)
    for flight in STAIRS:
        if flight.path.distance(pt)<.25:
            return flight.grade(flight.path.project(pt,normalized=True))
    return z+(road-z)*influence


def west_grade(path,station):
    if path is STREET:return street_z(round(station,2))
    return 10.50+1.46*max(0,min(1,station/path.length))


ALLEY=LineString([at(STREET,chainage(s),o) for s,o in [(30.7,8.92),(34,9.15),(38,9.20),(42,9.69),(46.2,9.46),(50.3,8.90)]])
UPPER_LINK=LineString([at(ALLEY,ALLEY.length),at(STREET,chainage(50),6.0),at(STREET,chainage(50.6),3.0),at(STREET,chainage(50.8),.45)])
# The upper alley returns to the public street by a separate flight behind the houses.
RETURN_STAIR=Stair('Back lane return',substring(UPPER_LINK,UPPER_LINK.length-1.38,.84),1.41,
                   street_z(chainage(50.8))+.04,west_grade(ALLEY,ALLEY.length),8,8)


def terrace_lots():
    lots=[]
    for row,station,setback,depth,side,units in BLOCKS:
        path=ALLEY if row=='Ridge lane' else STREET
        span=sum(w for _,w,_,_ in units)+.07*(len(units)-1)
        start=path.interpolate(max(0,station-span*.47));end=path.interpolate(min(path.length,station+span*.47))
        angle=math.atan2(end.y-start.y,end.x-start.x)+(math.pi if side<0 else 0)
        c,s=math.cos(angle),math.sin(angle);p=path.interpolate(station);along=-span*.5
        for idx,(name,w,h,trade) in enumerate(units):
            u=along+w*.5;dx=p.x+u*c-setback*s;dy=p.y+u*s+setback*c
            x=dx-s*depth*.5;y=dy+c*depth*.5;pos=path.project(Point(dx,dy))
            z=west_grade(path,pos)+(.16 if path is ALLEY else .19)
            foot=affinity.rotate(box(x-w/2+.02,y-depth/2+.02,x+w/2-.02,y+depth/2-.02),math.degrees(angle),origin=(x,y))
            lots.append(dict(name=name,w=w,d=depth,h=h,x=x,y=y,angle=math.degrees(angle),foot=foot,west=True,
                             upper=path is ALLEY,side=side,station=pos,z=z,door=(dx,dy),block=row,
                             unit=idx,end_wall=(-1 if idx==0 else 1 if idx==len(units)-1 else 0),trade=trade,asset=None))
            along+=w+.07
    return lots


class WestBank:
    def __init__(self,lots):
        self.lots=[lot for lot in lots if lot.get('west')]
        self.pads=[(l['foot'].buffer(.14,join_style='mitre'),l['z']) for l in self.lots]
        self.pad_union=unary_union([p for p,_ in self.pads])
        self.pad_bounds=[(p,z,p.buffer(.75).bounds) for p,z in self.pads]
        front=[at(STREET,i*STREET.length/50,-2.08-3.75*(1-smooth((i-9)/6))) for i in range(51)]
        rear=[at(STREET,i*STREET.length/50,7.90+1.38*smooth((i-23)/8)) for i in range(51)]
        self.ribbon=Polygon(front+rear[::-1]).buffer(0).intersection(EDGE)
        self.clearance=unary_union([self.ribbon,self.pad_union.buffer(1.35),ALLEY.buffer(1.45),UPPER_LINK.buffer(.86)])
        self.bounds=self.clearance.buffer(2.4).bounds

    @lru_cache(maxsize=160000)
    def grade(self,x,y,z):
        a,b,c,d=self.bounds
        if not (a<x<c and b<y<d):return z
        pt=Point(x,y);station=STREET.project(pt);sx,sy,nx,ny=frame(STREET,station)
        transverse=(x-sx)*nx+(y-sy)*ny
        dist=self.ribbon.distance(pt)
        k=1-smooth(dist/(.68 if transverse < -1.65 else 2.15))
        if k:z+=(street_z(round(station,2))+.04+.018*min(8,abs(transverse))-z)*k
        dist=ALLEY.distance(pt)
        if dist<2.93:
            level=west_grade(ALLEY,ALLEY.project(pt))
            z+=(level-z)*(1-smooth((dist-.89)/2.04))
        dist=UPPER_LINK.distance(pt)
        if dist<1.76:
            t=RETURN_STAIR.path.project(pt,normalized=True);level=RETURN_STAIR.grade(t)-.08
            z+=(level-z)*(1-smooth((dist-.68)/1.08))
        weighted=weights=falloff=0.
        for pad,h,(a,b,c,d) in self.pad_bounds:
            if a<=x<=c and b<=y<=d:
                dist=pad.distance(pt)
                if dist<.00001:return h
                mix=1-smooth(dist/.72);weight=mix/(dist*dist+.00001)
                weighted+=h*weight;weights+=weight;falloff=max(falloff,mix)
        if weights:z+=(weighted/weights-z)*falloff
        return z
