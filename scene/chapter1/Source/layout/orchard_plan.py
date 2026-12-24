"""Survey of the south-east chapel lane and the fruit terraces, world metres north/up."""
from math import floor, sin, cos
import lowfields

CHAPEL=(44.25,-48.75)
FACADE=(44.20,-45.45)
ORCHARD=(50.85,-32.35)
CHURCH_Z=-.42
# Straight rows follow contour lines. The high lane skirts the eastern end of every row.
APPROACH=lowfields.TO_CHAPEL+[(40.30,-49.04,1.64),(42.34,-48.92,1.71),(*CHAPEL,1.85)]
RISE=[(*CHAPEL,1.86),(46.36,-48.72,1.56),(48.14,-47.78,1.51),
      (49.67,-45.82,1.39),(51.23,-43.98,1.42),(52.45,-41.54,1.49),
      (52.66,-39.90,1.51),(52.50,-37.46,1.45),(51.54,-34.48,1.48),(*ORCHARD,1.57)]
UPPER=[(*ORCHARD,1.57),(51.88,-30.10,1.47),(53.31,-27.51,1.52),(53.74,-25.13,1.41)]
COURT=[(53.74,-25.13,1.39),(53.75,-24.48,1.39),(53.79,-22.42,1.53),(54.72,-20.94,1.60),(54.45,-19.46,1.46)]
PICK=[(*ORCHARD,1.39),(48.58,-33.19,1.23),(45.97,-33.65,.95),(43.67,-33.60,.99)]
INTERIOR=[(*CHAPEL,1.42),(44.20,-47.40,.96),(44.20,-45.44,.91),(44.16,-43.72,1.08)]
SHELTER=[(*CHAPEL,1.25),(42.97,-48.12,1.06),(41.68,-47.36,.96)]
ROADS={('start','chapel'):APPROACH,('chapel','orchard'):RISE}
CUT={('start','chapel'):5,('chapel','orchard'):6}
X0,X1,Y0,Y1=34.,68.,-60.,-16.
def clip(t):return max(0.,min(1.,t))
def smooth(t):
    t=clip(t);return t*t*(3.-2*t)
def between(v,a,b,edge):return smooth((v-a)/edge)*smooth((b-v)/edge)
def lane(y):
    yp=[(-49.,CHURCH_Z),(-44.,-.40),(-42.,-.21),(-40.,.18),(-37.,.78),(-34.,1.40),(-31.,2.09),(-28.,2.67),(-25.4,2.95),(-20.,2.95)]
    for (ay,az),(by,bz) in zip(yp,yp[1:]):
        if y<=by:return az+(bz-az)*clip((y-ay)/(by-ay))
    return yp[-1][1]
# Shelf fronts are hidden just inside the bonded stone retaining walls.
def garden(y):
    return CHURCH_Z+.59*smooth((y+42.04)/.54)+.89*smooth((y+37.49)/.58)+.90*smooth((y+31.55)/.60)+.90*smooth((y+26.22)/.65)
def organic(x,y):
    garden_part=between(x,36.0,51.03,2.32)
    h=lane(y)*(1-garden_part)+garden(y)*garden_part
    outside=smooth((x-55)/6)
    h+=outside*(.72+.69*sin(x*.43+y*.21)+.42*cos(y*.69-x*.17))
    return h
def level(x,y):
    from east_bank import grade
    base=grade(x,y)
    strength=between(x,X0,X1,4.0)*between(y,Y0,Y1,4.0)
    return base+(organic(x,y)-base)*strength
def owner(x,y):return 'orchard' if y>=RISE[CUT['chapel','orchard']][1] else 'chapel' if x>=40.3 else 'start'
def pos_uv(x,y):return ((x-32.)/40.,(-12.-y)/52.)

