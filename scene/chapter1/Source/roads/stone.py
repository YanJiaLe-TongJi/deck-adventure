"""Local metres, Z up. Shared physical sections keep their geometry and pixel UVs
when placed in two independent Blender scenes."""
import math,random
from contextlib import contextmanager
from mathutils import Vector
import primitives as mesh
ROAD='road/'; ASH=ROAD+'ashlars'; BOND=ROAD+'bond'; PAVE=ROAD+'causeway'; FLAG=ROAD+'flagstone'
OAK=ROAD+'axle_oak'; SLATE=ROAD+'slate'; GNEISS=ROAD+'gneiss'; WET=ROAD+'wet_lip'; EARTH=ROAD+'frost_verge'
R=random.Random(1807)
frames=[(0.,0.,0.,1.,0.)]
walk=[];walls=[];lights=[];moving={};markers={}
def pos(p):
    x,y,z=p
    for ox,oy,oz,c,s in reversed(frames):
        x,y,z=ox+c*x-s*y,oy+s*x+c*y,oz+z
    return (x,y,z)
@contextmanager
def frame(x=0.,y=0.,z=0.,angle=0.,seed=None):
    state=R.getstate()
    if seed is not None:R.seed(seed)
    frames.append((x,y,z,math.cos(angle),math.sin(angle)))
    try:yield
    finally:
        frames.pop()
        if seed is not None:R.setstate(state)
def group(n):mesh.group(n)
def poly(m,pts,uv,sole=False):
    pts=[pos(v) for v in pts];mesh.face(m,pts,uv)
    if sole:
        for i in range(1,len(pts)-1):walk.append([pts[0],pts[i],pts[i+1]])
def flat(m,x0,y0,x1,y1,z,density=2.3,sole=False):
    ps=[(x0,y0,z),(x1,y0,z),(x1,y1,z),(x0,y1,z)]
    poly(m,ps,[(x/density,-y/density) for x,y,_ in ps],sole)
def vertical(m,pts,scale=2.25):
    w=math.dist(pts[0],pts[1])/scale
    poly(m,pts,[(0,(pts[3][2]-pts[0][2])/scale),(w,(pts[2][2]-pts[1][2])/scale),(w,0),(0,0)])
def box(x,y,z,w,d,h,m):
    x0=x-w/2;x1=x+w/2;y0=y-d/2;y1=y+d/2;h=z+h
    ring=[(x0,y0),(x1,y0),(x1,y1),(x0,y1)]
    for i,(xx,yy) in enumerate(ring):
        u,v=ring[(i+1)%4];vertical(m,[(xx,yy,z),(u,v,z),(u,v,h),(xx,yy,h)])
    flat(m,x0,y0,x1,y1,h)
def block(x,y,z,w,d,h,mat=ASH,sole=False):
    # A chipped bed, broad face and narrow inward bevel. Pick an individual
    # sampled stone, never the surrounding mortar, for each piece of masonry.
    W=w/2;D=d/2;f=min(.085,w*.17,d*.19)
    c=[f*R.uniform(.42,1.18) for _ in range(4)];b=min(.051,w*.11,d*.12,h*.22)
    ring=[(-W+c[0],-D),(W-c[1],-D),(W,-D+c[1]),(W,D-c[2]),(W-c[2],D),(-W+c[3],D),(-W,D-c[3]),(-W,-D+c[0])]
    levels=[[(x+a*k,y+v*l,z+dz) for a,v in ring] for k,l,dz in [(1,1,0),(1,1,h-b),(1-b/W,1-b/D,h)]]
    idx=R.randrange(16);u=(idx%4+.03)/4;v=(idx//4+.04)/4
    uv=[(u,v+.22),(u+.225,v+.22),(u+.225,v),(u,v)] if mat==ASH else [(0,.9),(.95,.9),(.95,.05),(0,.05)]
    for lo,hi in zip(levels,levels[1:]):
        for i in range(8):
            k=(i+1)%8;poly(mat,[lo[i],lo[k],hi[k],hi[i]],uv)
    poly(mat,levels[-1],[(u+.11+.22*a/w,v+.11-.22*t/d) if mat==ASH else (.5+a/w*.90,.5-t/d*.90) for a,t in ring],sole)
def beam(a,b,w,h,m=OAK):
    a=Vector(a);b=Vector(b);t=(b-a).normalized()
    if (b-a).length<.00001:return
    side=t.cross(Vector((0,0,1)) if abs(t.z)<.94 else Vector((0,1,0))).normalized();up=t.cross(side).normalized()
    w*=.5;h*=.5;v=.23*min(w,h)
    oct=[(-w+v,-h),(w-v,-h),(w,-h+v),(w,h-v),(w-v,h),(-w+v,h),(-w,h-v),(-w,-h+v)]
    rings=[[p+side*i+up*j for i,j in oct] for p in (a,b)]
    u=R.uniform(0,.71);s=R.random();l=(b-a).length/2.14
    for i in range(8):
        k=(i+1)%8;dw=max(.035,(rings[0][i]-rings[0][k]).length/1.75)
        poly(m,[rings[0][i],rings[0][k],rings[1][k],rings[1][i]],[(u,s+l),(u+dw,s+l),(u+dw,s),(u,s)])
    for ring in (rings[0][::-1],rings[1]):poly(m,ring,[(.5+i/(w*2)*.8,.5+j/(h*2)*.8) for i,j in oct])
def cylinder(x,y,z,profile,m,n=10):
    rr=[[(x+r*math.cos(i*math.tau/n),y+r*math.sin(i*math.tau/n),z+t) for i in range(n)] for t,r in profile]
    for j,(a,b) in enumerate(zip(rr,rr[1:])):
        for i in range(n):
            k=(i+1)%n;poly(m,[a[i],a[k],b[k],b[i]],[(i/n,1-j/len(rr)),((i+1)/n,1-j/len(rr)),((i+1)/n,1-(j+1)/len(rr)),(i/n,1-(j+1)/len(rr))])
    ring=rr[-1];r=profile[-1][1];poly(m,ring,[(.5+(a-x)/max(.01,r)*.47,.5-(b-y)/max(.01,r)*.47) for a,b,_ in ring])
def card(m,x,y,z,w,h,angle=0,flip=False):
    dx=math.cos(angle)*w/2;dy=math.sin(angle)*w/2
    poly(m,[(x-dx,y-dy,z),(x+dx,y+dy,z),(x+dx,y+dy,z+h),(x-dx,y-dy,z+h)],[(float(flip),1),(float(not flip),1),(float(not flip),0),(float(flip),0)])
def wallpoly(points):
    walls.append([pos((x,y,0))[:2] for x,y in points])
def barrier(x,y,w,d):
    wallpoly([(x-w/2,y-d/2),(x+w/2,y-d/2),(x+w/2,y+d/2),(x-w/2,y+d/2)])
def tag(k,p):markers[k]=pos(p)
def light(x,y,z,power):lights.append((*pos((x,y,z)),power))
def courses(x0,x1,y,z,height,d,caps=True):
    if x1-x0<.08:return
    box((x0+x1)/2,y,z,x1-x0,max(.06,d-.086),height-.035,BOND)
    rows=max(1,round(height/.39));dz=height/rows
    for j in range(rows):
        x=x0;i=0
        while x<x1-.04:
            span=(.47 if j%2 and i==0 else R.uniform(.68,1.04))
            if x1-x-span<.32:span=x1-x
            span=min(span,x1-x)
            block(x+span/2,y,z+j*dz+.003,span-.012,d+R.uniform(-.015,.014),dz-.009)
            x+=span;i+=1
    if caps:
        n=max(1,round((x1-x0)/.86));wx=(x1-x0)/n
        for i in range(n):block(x0+(i+.5)*wx,y,z+height,wx-.013,d+.082,.12)
def pier(x,y,z,w,h):
    n=max(1,round(h/.38));dh=h/n
    for j in range(n):block(x,y,z+j*dh,w+(.055 if j==0 else 0),w,dh-.008)
    block(x,y,z+h,w+.15,w+.14,.155)
def lantern(x,y,z):
    cylinder(x,y,z,[(0,.175),(.065,.192),(.12,.15)],'wheelrim',6)
    cylinder(x,y,z+.12,[(0,.119),(.28,.144),(.35,.14)],'lampglass',6)
    for i in range(6):
        a=i*math.tau/6
        beam((x+.128*math.cos(a),y+.128*math.sin(a),z+.10),(x+.15*math.cos(a),y+.15*math.sin(a),z+.48),.032,.031,'iron')
    cylinder(x,y,z+.46,[(0,.218),(.055,.216),(.205,.045),(.25,.034)],'iron',6)
def brazier(x,y,z):
    pier(x,y,z,.57,.61)
    cylinder(x,y,z+.765,[(0,.245),(.075,.264),(.20,.14),(.30,.19),(.45,.356),(.51,.37)],'iron',12)
    cylinder(x,y,z+1.22,[(0,.36),(.06,.394),(.095,.38)],'wheelrim',12)
    cylinder(x,y,z+1.305,[(0,.32),(.021,.338)],'coals',11)
    for i in range(4):
        a=i*2.21;beam((x-.24*math.cos(a),y-.24*math.sin(a),z+1.33),(x+.24*math.cos(a),y+.24*math.sin(a),z+1.37),.051,.064,'wick')
    card('fire_strip',x,y-.04,z+1.328,.89,1.17,.09);barrier(x,y,.67,.67)
    light(x,y-.19,z+1.78,1.37)
def snow_cap(m,ring):
    poly(m,ring,[(x*.75,-y*.75) for x,y,z in ring])

