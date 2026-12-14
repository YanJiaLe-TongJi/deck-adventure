"""Terraced wheat strips and the physical return of the river at the granary."""
from stone import *
import lowfields as field
from farmstead import split_rail
from ferry_survey import eastlip as shore,protected

def stack(x,y,z,r,seed):
    with frame(x,y,z,seed=seed):
        profile=[(-.04,r*.80),(.04,r),(r*.62,r*.83),(r*1.20,r*.46),(r*1.48,r*.22),(r*1.77,r*.31)]
        cylinder(0,0,0,profile,'town/cut_straw',13)
        cylinder(0,0,r*1.44,[(0,r*.244),(.047,r*.25)],'postwood',11)
        for k in range(15):
            a=k*math.tau/15+.07*R.random()
            beam((r*.93*math.cos(a),r*.93*math.sin(a),.04),(r*.25*math.cos(a),r*.25*math.sin(a),r*1.37),.045,.048,'town/cut_straw')
def verge_plot(cx,cy,w,d,angle,seed):
    # Each bed ends in a low broken furrow above the same earthwork as its lane.
    rng=random.Random(seed);cs=math.cos(angle);sn=math.sin(angle)
    def world(x,y):return (cx+cs*x-sn*y,cy+sn*x+cs*y)
    cols=max(2,round(w/.58));rows=max(2,round(d/.71))
    for row in range(rows):
        y=-d/2+(row+.5)*d/rows
        for col in range(cols):
            if rng.random()<.09 or (col+2*row+seed)%37==2:continue
            x=-w/2+(col+.5)*w/cols
            px,py=world(x+rng.uniform(-.10,.10),y+rng.uniform(-.10,.10))
            if protected(px,py):continue
            height=rng.uniform(.48,.79)
            card('town/south_wheat'+str(rng.randrange(2)),px,py,field.elevation(px,py)-.025,height*1.10,height,rng.uniform(-.22,.22),col%2==1)
def east_fields():
    group('109 Farm strips / Furrow-end fences, cropped grain and tied stooks')
    for p in [(28.5,-48.4,7.4,6.2,.03,901),(27.7,-59.3,4.5,2.5,.29,943),
              (12.52,-47.97,6.0,4.5,-.13,911),(14.2,-60.0,5.85,4.15,-.17,921),
              (34.70,-46.1,4.74,5.57,.10,931)]:
        verge_plot(*p)
    for x,y,r in [(27.8,-46.6,.87),(30.38,-49.6,.77),(12.38,-47.7,.74),(13.8,-60.5,.63)]:
        stack(x,y,field.elevation(x,y),r,int(x*71))
def west_fields():
    group('110 Threshing yard / Crossing rails, cow track and stone footing of the fold')
    split_rail([(-3.33,-47.50),(-2.58,-47.08),(-1.84,-46.6)])
    split_rail([(8.65,-49.6),(10.77,-49.9),(12.87,-50.19)])
    split_rail([(-1.72,-55.4),(1.70,-55.64),(5.35,-56.08),(8.76,-56.74)])
    for p in [(3.88,-43.68,6.03,2.69,-.04,213),(5.83,-58.64,6.14,3.38,-.19,274)]:
        verge_plot(*p)
    for x,y,r in [(5.5,-43.62,.96),(-.02,-44.39,.68),(4.3,-59.02,.75)]:
        stack(x,y,field.elevation(x,y),r,int(y*-33))
def walk_strip(points,height_at):
    for i,(a,b) in enumerate(zip(points,points[1:])):
        dx=b[0]-a[0];dy=b[1]-a[1];length=math.hypot(dx,dy);n=max(1,math.ceil(length/.53))
        prev=None
        for j in range(n+1):
            t=j/n;x=a[0]+t*dx;y=a[1]+t*dy;half=a[2]+(b[2]-a[2])*t
            rib=[(x+s*dy*half/length,y-s*dx*half/length) for s in (-1,1)]
            rib=[(a,b,height_at(a,b)) for a,b in rib]
            if prev:walk.extend([[prev[0],rib[0],rib[1]],[prev[0],rib[1],prev[1]]])
            prev=rib
        # A round connection fills the outside corner of consecutive curved strips.
        if i:
            mid=(*a[:2],height_at(*a[:2]))
            for k in range(12):
                vs=[]
                for angle in [k*math.tau/12,(k+1)*math.tau/12]:
                    px=a[0]+a[2]*math.cos(angle);py=a[1]+a[2]*math.sin(angle)
                    vs.append((px,py,height_at(px,py)))
                walk.append([mid,*vs])
def routes():
    def strip(points):walk_strip(points,field.elevation)
    for road in field.ROADS:strip(road)
    strip([(2.45,-52.28,1.29),(2.45,-50.74,1.38)])
    strip([(1.5,-52.08,1.1),(5.53,-51.52,.95),(7.42,-51.20,1.04)])

