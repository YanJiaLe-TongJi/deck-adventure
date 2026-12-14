"""Shared, world-metre survey of the wooden crossing and its two banks."""
import math
EAST=-6.62
WEST=-21.62
SEAM=(EAST+WEST)/2
WIDTH=2.54
LOW=-1.26
QUAY=.18
BERTH=(-20.86,-45.05,-16.06,-41.69)
STAIR=(-24.10,-44.14,-20.86,-42.62)
HUT=(-3.34,-36.80)
OFFICE=(-25.64,-35.98)
WOOD_HUB=(-4.48,-41.73)
DOCK_HUB=(-24.11,-39.68)
TOWPATH=[(-5.02,-48.8,1.31),(-5.45,-47.52,1.25),(-5.51,-45.75,1.25),
         (-4.88,-43.80,1.42),(*WOOD_HUB,1.57),(-5.44,-40.29,1.50),(EAST,-40.20,1.44)]
def axis(x):return -40.20-.075*(x-EAST)
def deck(x):return -.21+(QUAY+.21)*(x-EAST)/(WEST-EAST)
def water(y):return -2.69-.010*(-20-y)
def eastlip(y):
    t=max(0,min(1,(-20-y)/14))
    return -6.9+t*(-.7+.48*math.sin(y*.22))
def westlip(y):
    e=eastlip(y);t=max(0.,min(1.,(-20-y)/13))
    old=e-3.50-t*(2.25+.53*math.cos(y*.19))
    f=max(0.,min(1.,(y+55.6)/8.6,(-26.-y)/7.4))
    f*=f*(3.-2.*f)
    return old+(-20.70-old)*f
def platform(y):
    f=max(0.,min(1.,(y+51.5)/4.7,(-28.-y)/5.9))
    return f*f*(3.-2*f)
def protected(x,y):
    if -7.8<x<.1 and -43.1<y<-33.3:return True
    return any((x-a)**2+(y-b)**2<(r+.62)**2 for a,b,r in TOWPATH)
def bridge_polygon():
    return [(WEST,axis(WEST)-WIDTH/2),(EAST,axis(EAST)-WIDTH/2),(EAST,axis(EAST)+WIDTH/2),(WEST,axis(WEST)+WIDTH/2)]
def rect(bounds):
    x,y,u,v=bounds
    return [(x,y),(u,y),(u,v),(x,v)]

