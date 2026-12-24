"""Measured carriageway stations and local floor levels in metres, positive Y north."""
import math
from functools import lru_cache
import west_survey
G=(*west_survey.GATE_HUB,.74,1.44)
A=(-18.90,-27.15,.74,1.10);B=(-18.91,-24.93,.77,1.12)
WHEEL=(-16.38,-10.86,-1.97,1.56);HOMES=(-34.55,1.18,1.85,1.68)
BRIDGE=(-10.75,-2.65,.48,1.30);PLAZA=(-16.55,14.64,3.,1.55)
STAIRS={'wheel':(-20.74,-8.03,1.95,.46,-1.12,.16,7),
        'homes':(-34.23,3.24,2.18,.48,1.85,.16,7)}
MILL_DOOR=(-16.04,-9.35,-1.99)
def top(stair):
    x,y,w,run,z,rise,n=stair;return (x,y+run*n,z+rise*n)
ROADS={
 ('watergate','wheel'):[G,A,B,(-17.56,-24.02,.76,1.13),(-15.73,-22.70,.70,1.26),(-14.74,-20.55,.54,1.31),(-14.46,-18.74,.30,1.30),(-15.07,-17.02,-.08,1.26),(-15.64,-15.36,-.61,1.32),(-16.29,-13.20,-1.37,1.33),WHEEL],
 ('watergate','homes'):[G,A,B,(-20.52,-24.40,.74,1.25),(-24.48,-24.77,.79,1.28),(-26.67,-23.65,1.03,1.28),(-28.63,-21.68,1.62,1.38),(-30.27,-19.37,2.17,1.35),(-31.74,-16.81,2.60,1.44),(-33.73,-14.73,2.85,1.39),(-36.55,-12.17,2.76,1.36),(-38.44,-9.28,2.61,1.39),(-38.78,-6.32,2.30,1.35),(-38.75,-3.82,2.01,1.31),(-37.51,-1.34,1.85,1.40),HOMES],
 ('wheel','bridge'):[WHEEL,(-18.40,-10.46,-1.85,1.34),(-20.10,-9.22,-1.40,1.19),(-20.74,-8.03,-1.12,.97),(*top(STAIRS['wheel']),.97),(-20.42,-3.93,.28,1.20),(-19.55,-2.72,.48,1.31),(-18.90,-2.58,.48,1.34),(-17.87,-2.58,.48,1.16),BRIDGE],
 ('wheel','homes'):[WHEEL,(-18.40,-10.46,-1.85,1.34),(-20.86,-10.62,-1.53,1.36),(-23.22,-10.03,-.89,1.37),(-25.68,-9.44,-.22,1.35),(-28.21,-8.38,.44,1.34),(-30.47,-6.49,.96,1.33),(-32.35,-4.49,1.43,1.35),(-33.94,-2.14,1.72,1.45),HOMES],
 ('homes','boss'):[HOMES,(-34.23,3.24,1.85,1.09),(*top(STAIRS['homes']),1.09),(-34.19,8.47,2.97,1.34),(-32.61,10.60,3.03,1.52),(-30.86,12.42,3.04,1.41),(-28.55,14.11,3.02,1.39),(-26.97,14.91,3.00,1.45),(-26.02,15.30,3.00,1.44),(-24.97,15.71,3.,1.28),(-22.80,16.18,3.,1.22),(-20.02,15.22,3.,1.18),PLAZA]}
SPLITS={('watergate','wheel'):6,('watergate','homes'):8,('wheel','bridge'):7,('wheel','homes'):5,('homes','boss'):8}
# Independent geometry on the upper court, lower alley, mill loading yard and house apron.
PADS=[(-37.20,9.90,2.24,1.56,2.97),(-29.94,4.60,2.07,1.58,1.85),
      (-38.10,3.33,1.72,1.50,1.85),(-32.17,-1.96,1.23,1.09,1.64),
      (-16.14,-10.69,2.06,1.54,-1.97),(-20.74,-8.2,.96,.22,-1.12)]
BRANCHES=[[HOMES,(-32.68,1.57,1.85,1.32),(-30.03,2.41,1.85,1.22)],
          [HOMES,(-36.34,1.07,1.85,1.17),(-37.82,1.46,1.85,1.14)],
          [(-34.19,8.47,2.97,1.34),(-37.12,7.58,2.97,1.1)],
          [WHEEL,(-16.04,-9.34,-1.99,.80)]]
def ease(t):
    t=max(0.,min(1.,t));return t*t*(3-2*t)
def affect(x,y):
    return min(ease((x+46.)/2),ease((-12.14-x)/1.45),ease((y+25.)/.9),ease((20.8-y)/1.6))
# Don't change historic paving inside the circular plaza or the established bridge deck.
def in_disc(x,y):return math.hypot(x+16.65,y-19.)<10.10
def bridge_cap(x,y):return -18.9<x<-2.49 and -4.12<y<-1.04
segments=[]
for road in list(ROADS.values())+BRANCHES:
    for a,b in zip(road,road[1:]):
        dx=b[0]-a[0];dy=b[1]-a[1];ll=dx*dx+dy*dy
        segments.append((a,b,dx,dy,ll))
@lru_cache(maxsize=150000)
def influence(x,y):
    candidates=[]
    for a,b,dx,dy,ll in segments:
        t=max(0,min(1,((x-a[0])*dx+(y-a[1])*dy)/ll))
        d=math.hypot(x-a[0]-t*dx,y-a[1]-t*dy)
        width=a[3]+t*(b[3]-a[3]);offset=d-width
        if offset<2.8:candidates.append((offset,a[2]+t*(b[2]-a[2])))
    for a,b,rx,ry,z in PADS:
        d=max(abs(x-a)-rx,abs(y-b)-ry)
        if d<2.8:candidates.append((d,z))
    if not candidates:return (0.,0.)
    d,z=min(candidates,key=lambda v:v[0])
    # Weight comparable targets at bends but preserve the exact tread heights and landings.
    ww=[(max(0.,1-(off-d)/.60)**2,h) for off,h in candidates if off-d<.60]
    z=sum(weight*h for weight,h in ww)/sum(weight for weight,h in ww)
    return ease(1-max(0,d)/2.8)*affect(x,y),z
def deform(x,y,base):
    if in_disc(x,y) or (x>-14.15 and -9.50<y<1.5):return base
    if bridge_cap(x,y):return base
    strength,z=influence(round(x,5),round(y,5))
    out=base+strength*(z-base)
    for cx,foot,width,run,bottom,rise,count in STAIRS.values():
        margin=max(abs(x-cx)-width/2,foot-y,y-foot-count*run,0.)
        if margin<.42:
            h=bottom+rise*count*max(0,min(1,(y-foot)/(run*count)))
            out=h+(out-h)*ease(margin/.42)
    if -19.42<x<=-18.90 and abs(y+2.58)<1.5:out=.48
    return out

