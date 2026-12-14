"""Navigable foundations, in metres. Each interface has one physical paved surface."""
from stone import *
from surface import clip
from layout import ORIGINS,LINES
CENTER=(-16.65,19.0);RADIUS=10.10;RIM_Z=3.0;CUT_Y=9.59
BELL=(-16.8,37.0);BELL_Z=3.90
def pavement(name,points,half,material=PAVE,kerbs=True):
    group(name);pairs=[];sections=[]
    # Miter short joins at bends; cross sections stay perpendicular to the lane.
    for i,(x,y,z) in enumerate(points):
        a=points[max(0,i-1)];b=points[min(len(points)-1,i+1)]
        n=Vector((a[1]-b[1],b[0]-a[0])).normalized()
        pairs.append([(x+sgn*half*n.x,y+sgn*half*n.y,z) for sgn in (-1,1)])
    for i,(a,b) in enumerate(zip(pairs,pairs[1:])):
        ps=[a[0],b[0],b[1],a[1]]
        poly(material,ps,[(x/2.86,-y/2.86) for x,y,z in ps],True)
        for j in (0,1):
            u,v=a[j],b[j];pts=[(u[0],u[1],u[2]-1.10),(v[0],v[1],v[2]-1.1),v,u]
            vertical(BOND,pts)
            if not kerbs:continue
            length=math.dist(u[:2],v[:2]);n=max(1,round(length/.80))
            for k in range(n):
                t=(k+.5)/n
                with frame(*(u[m]+(v[m]-u[m])*t for m in range(3)),math.atan2(v[1]-u[1],v[0]-u[0])):
                    block(0,0,-.032,length/n-.023,.19,.137)
def market_roads():
    pts=[(7.52,.51,.50),(8.26,.30,.515),(9.12,-1.08,.52),(10.64,-3.37,.52),
         (12.36,-4.38,.52),(13.65,-4.42,.51),(15.02,-4.42,.502)]
    def navigable_lane(pts,width):
        # This route defines collision on already constructed earth, with no second deck.
        import east_bank
        ribs=[]
        for i,(x,y,z) in enumerate(pts):
            a=pts[max(i-1,0)];b=pts[min(i+1,len(pts)-1)];n=Vector((a[1]-b[1],b[0]-a[0])).normalized()
            ribs.append([(x+t*n.x,y+t*n.y,east_bank.grade(x+t*n.x,y+t*n.y)) for t in (-width,width)])
        for (a,b),(c,d) in zip(ribs,ribs[1:]):walk.extend([[a,c,d],[a,d,b]])
    navigable_lane(pts,1.06)
    group('61 River street / Dented way lantern and storm gullies')
    with frame(10.13,-.94,.48):
        pier(0,0,0,.40,.49);beam((0,0,.61),(0,0,2.19),.14,.14)
        beam((-.37,0,2.14),(.12,0,2.14),.10,.10);lantern(-.32,0,1.38);light(-.32,0,1.58,.53)
    pts=[(19.52,3.17,1.006),(19.53,5.09,1.012),(19.13,5.92,1.06),
         (18.53,6.57,1.14),(16.7,6.77,1.24),(14.45,6.74,1.32),(12.82,6.95,1.38),(12.16,7.85,1.403)]
    navigable_lane(pts,1.02)

def disc_point(r,t):return (CENTER[0]+r*math.cos(t),CENTER[1]+r*math.sin(t),RIM_Z)
def plaza_base():
    group('70 Circular civic terrace / Radial setts and twelve inlaid compass petals')
    radii=[0,.48,1.94,2.46,2.65,3.40,4.20,4.99,5.09,5.86,6.65,7.46,7.59,8.39,9.23,9.47,RADIUS]
    for row,(inner,outer) in enumerate(zip(radii,radii[1:])):
        for k in range(96):
            a=k*math.tau/96;b=(k+1)*math.tau/96
            p=[disc_point(inner,a),disc_point(outer,a),disc_point(outer,b),disc_point(inner,b)] if inner else [disc_point(0,a),disc_point(outer,a),disc_point(outer,b)]
            p=clip(p,lambda v:v[1]-CUT_Y)
            if len(p)<3:continue
            m='road/brass_stone' if row in (3,7,11,14) else 'setts'
            if row in (4,5,6) and (k%12 in ((5,6) if row<6 else (5,))):m='road/deep_slate'
            if row==0:m='road/deep_slate'
            # Radial mortar follows the curve throughout the full diameter.
            us=[(math.hypot(v[0]-CENTER[0],v[1]-CENTER[1])/2.30,
                 (a if math.hypot(v[0]-CENTER[0],v[1]-CENTER[1])<1.e-6 else a+((math.atan2(v[1]-CENTER[1],v[0]-CENTER[0])-a+math.pi)%math.tau-math.pi))*(inner+outer)*.5/2.30) for v in p]
            poly(m,p,us,True)
    group('71 Round enceinte / Battered stone drum, coping and breached entrances')
    for k in range(96):
        a=k*math.tau/96;b=(k+1)*math.tau/96
        u,v=disc_point(RADIUS,a),disc_point(RADIUS,b)
        p=clip([u,v,(v[0],v[1],-3.1),(u[0],u[1],-3.1)],lambda w:w[1]-CUT_Y)
        if len(p)>=3:poly(BOND,p,[(math.atan2(y-CENTER[1],x-CENTER[0])*RADIUS/2.7,-z/2.7) for x,y,z in p])
        x,y,z=disc_point(RADIUS-.19,(a+b)*.5)
        if y<CUT_Y+.46 or (24<=k<29) or (51<=k<56) or (5<=k<10):continue
        length=RADIUS*(b-a)
        with frame(x,y,z,(a+b)*.5+math.pi/2,seed=717+k):
            block(0,0,-.024,length+.006,.43,.33)
            if k%13 not in (2,3):block(0,0,.31,length-.009,.49,.135)
            if k%7==0:pier(0,0,.34,.50,.32)
            barrier(0,0,length+.01,.42)
def pilgrim_road():
    import pilgrim
    pilgrim.build()
    group('64 Pilgrim walk / Wall lantern and mileposts')
    for x,y,z in [(-4.29,19.4,3.32),(-9.28,30.9,3.78),(-19.42,30.27,3.29)]:
        pier(x,y,z,.44,.69);lantern(x,y,z+.845);light(x,y,z+1.10,.63)

