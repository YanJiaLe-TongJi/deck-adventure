"""Road sections authored once. Each chunk places them using a rigid translation."""
from stone import *
SITES={'forge':(7.77,8.46,1.38),'post':(-7.43,-4.62,0.)}
SPAN={'forge':(-10.4,-2.58,-2.52),'bridge':(0.,0.,0.)}
STAIR={'bridge':(-5.25,3.55,3.),'sTop':(0.,-4.52,.78)}
def lane_l(s):
    if s < -2.:return -.139*(s+2.)**2
    t=max(0.,min(1.,(s-1.05)/2.89))
    return -2.04*t*t*(3.-2.*t)
def lane_z(s,v,site):
    # The overlapping cut is level. The lower apron follows the existing rising bank.
    y=8.46+.6*s+.8*(lane_l(s)+v)
    return max(-.90,min(.0,.18*(y-7.20)))+.024
def lane(site):
    first,last=-6.6,4.10
    with frame(*SITES[site],math.atan2(.6,.8),seed=17012):
        group('20 Watch road / Fitted roadbed and battered river retaining face')
        # Use fixed metre stations for identical overlap on both sides of the scene cut.
        stations=sorted(set([first,last]+[i*.5 for i in range(-18,30) if first<i*.5<last]))
        half=1.54
        for a,b in zip(stations,stations[1:]):
            for v,vv in ((-half,-.52),(-.52,.51),(.51,half)):
                pts=[(a,lane_l(a)+v,lane_z(a,v,site)),(b,lane_l(b)+v,lane_z(b,v,site)),
                     (b,lane_l(b)+vv,lane_z(b,vv,site)),(a,lane_l(a)+vv,lane_z(a,vv,site))]
                poly(PAVE,pts,[(x/2.73,-y/2.73) for x,y,z in pts],True)
            for left in (-1,1):
                v=half*left;p0=(a,lane_l(a)+v,lane_z(a,v,site));p1=(b,lane_l(b)+v,lane_z(b,v,site))
                bot0=(p0[0],p0[1]+left*.26,-3.43);bot1=(p1[0],p1[1]+left*.26,-3.43)
                pts=[bot1,bot0,p0,p1] if left==1 else [bot0,bot1,p1,p0]
                poly(BOND,pts,[(x/2.1,-z/2.1) for x,y,z in pts])
        group('20 Watch road / River-side curb, snow catches and land-side edging')
        for i in range(-9,16):
            mid=i*.89
            if not first+.45<mid<last-.40:continue
            for side in (-1,1):
                u=mid;v=side*(half-.11);z=lane_z(u,v,site)
                ang=math.atan2(lane_l(u+.05)-lane_l(u-.05),.1)
                with frame(u,lane_l(u)+v,z,ang,seed=20260+3*i+side):
                    # The market road branches south here. Recess the stones
                    # in its carriageway so a traveller can cross this joint.
                    if side < 0 and mid > 1.35:
                        block(0,0,-.064,.88,.22,.078)
                        continue
                    if side==1:
                        block(0,0,0,.90,.34,.25);block(0,0,.25,.90,.39,.095)
                        if i in (-4,0,4,8,12):pier(0,0,0,.38,.60)
                    else:block(0,0,0,.88,.22,.10)
                    barrier(0,0,.88,.29 if side==1 else .20)
        # Opposite sides of the same suspended-lantern wicket. The tall marker
        # always stays on the inland side when looking uphill.
        group('21 Wicket / Ochre lantern, split cap and toll pennon')
        with frame(.74,0,.024,seed=703):
            for side in (-1,1):
                v=side*1.52
                pier(0,v,0,.55,.48 if side==1 else .70)
                barrier(0,v,.58,.60)
            beam((0,-1.52,.78),(0,-1.52,2.81),.165,.18)
            beam((0,-1.72,2.76),(0,-.46,2.76),.12,.15)
            beam((0,-1.51,2.11),(0,-.94,2.72),.087,.106)
            beam((0,-.60,2.41),(0,-.60,2.73),.030,.030,'iron')
            lantern(0,-.60,1.76);tag('wicket_lamp',(0,-.60,1.99))
            card(ROAD+'pennon',-.04,-1.60,1.06,.48,1.18,.18);light(0,-.52,1.99,.49)
            tag('split_cap',(0,1.52,.635));tag('wicket_base',(0,-1.52,0))
        # A lateral discharge culvert is visible in the outer masonry.
        group('20 Watch road / Rain spout and narrow stone scuppers')
        for u in (-1.7,2.4):
            zz=lane_z(u,1.52,site)
            box(u,lane_l(u)+1.64,zz-.30,.28,.43,.13,ASH)
def arch_section(cx,cy,z,rx,rz,thick,width,depthmat=ASH,n=19):
    """A true open segmental vault. Ring and soffit are wedge meshes."""
    for i in range(n):
        a=math.pi*i/n+.002;b=math.pi*(i+1)/n-.002
        extra=.08 if i==n//2 else 0.
        xy=[(cx+rx*math.cos(a),z+rz*math.sin(a)),(cx+(rx+thick+extra)*math.cos(a),z+(rz+thick+extra)*math.sin(a)),(cx+(rx+thick+extra)*math.cos(b),z+(rz+thick+extra)*math.sin(b)),(cx+rx*math.cos(b),z+rz*math.sin(b))]
        cell=(i*7+3)%16;u=(cell%4+.03)/4;v=(cell//4+.04)/4
        uv=[(u,v+.22),(u+.21,v+.22),(u+.21,v),(u,v)]
        for side in (-1,1):
            pts=[(x,cy+side*(width/2+extra*.34),zz) for x,zz in xy]
            poly(depthmat,pts if side<0 else pts[::-1],uv)
        for k in range(4):
            x0,h0=xy[k];x1,h1=xy[(k+1)%4]
            poly(depthmat,[(x0,cy-width/2,h0),(x0,cy+width/2,h0),(x1,cy+width/2,h1),(x1,cy-width/2,h1)],uv)
def bridge_span(site):
    cx=1.62;z=3.;spring=.57;rx=2.56;rz=1.89;th=.37;width=3.08
    with frame(*SPAN[site],seed=707):
        group('30 Bridge / Nineteen arch stones, key and cut-stone soffit')
        arch_section(cx,0,spring,rx,rz,th,width)
        for side in (-1,1):
            row=0
            for i in range(20):
                a=math.pi*i/20;b=math.pi*(i+1)/20
                points=[(cx+(rx+th)*math.cos(t),spring+(rz+th)*math.sin(t)) for t in (a,b)]
                (x0,z0),(x1,z1)=points;yy=side*(width/2-.075)
                pts=[(x1,yy,z1),(x0,yy,z0),(x0,yy,z-.037),(x1,yy,z-.037)]
                poly(BOND,pts if side==-1 else pts[::-1],[(u/2.22,-h/2.22) for u,_,h in (pts if side==-1 else pts[::-1])])
        group('30 Bridge / Wing walls, real piers and carrying deck')
        for x0,x1 in [(-8.5,cx-rx-th),(cx+rx+th,7.9)]:
            box((x0+x1)/2,0,-1.24,x1-x0,width-.08,z+1.20,BOND)
        for x in (cx-rx-.23,cx+rx+.23):
            for side in (-1,1):
                yy=side*(width*.5+.09)
                with frame(x,yy,0,0,seed=22):
                    for j in range(6):block(0,0,.16+j*.444,.83 if j<3 else .68,.57-j*.026,.442)
        flat(PAVE,-8.5,-width/2,7.9,width/2,z,2.76,True)
        for side in (-1,1):
            # North edge opens into the stair landing on the western abutment.
            spans=[(-8.5,7.9)] if side<0 else [(-8.5,-7.85),(-2.73,7.9)]
            group('31 Bridge / Low parapets and battered coping')
            for x0,x1 in spans:
                courses(x0,x1,side*width/2,z,.326,.31,True)
                barrier((x0+x1)/2,side*width/2,x1-x0,.30)
                for x in [-7.73,-3.44,-1.42,3.04,5.85]:
                    if x0+.22<x<x1-.22:
                        pier(x,side*width/2,z,.43,.65)
                        if abs(x-3.04)<.1 and side<0:tag('bridge_pier',(x,side*width/2,z+.805))
        tag('bridge_key',(cx,-width/2,2.96))
        tag('arch_soffit',(cx,0,spring+rz))
def stair_flight(site,last=15):
    # The cut lies on the flagstone apron below the twin foot beacons. The
    # gallery itself is a real 15-riser flight. Every landing is load-bearing.
    with frame(*STAIR[site],seed=1807):
        base=0.;lo=1.44;d=.39;w=4.62;dz=.168;top=lo+15*d
        group('40 Upper town / Axial approach and paired fire plinths')
        flat(FLAG,-2.86,-2.02,2.86,lo,base,3.8,True)
        for side in (-1,1):
            with frame(side*2.70,1.30,0,0,seed=180+side):
                brazier(0,0,0);tag('stair_flame_'+str(side),(0,0,1.81))
        tag('stair_threshold',(0,0,0))
        for i in range(last):
            a=lo+i*d;z=(i+1)*dz
            group('41 Monument stair / Recessed tread %02d'%(i+1))
            box(0,a+d/2,z-.25,w,d+.01,.225,BOND)
            flat(FLAG,-w/2,a,w/2,a+d,z-.005,3.33)
            cuts=[-w/2,-1.39,-.09,1.25,w/2] if i%2 else [-w/2,-1.09,.26,1.50,w/2]
            for j,(l,r) in enumerate(zip(cuts,cuts[1:])):
                block((l+r)*.5,a+d/2,z-.115,r-l-.009,d+.006,.115)
            # Collision covers the fine joints and bevels at step-top height.
            walk.extend([[pos(p) for p in pts] for pts in [
                [(-w/2,a,z),(w/2,a,z),(w/2,a+d,z)],[(-w/2,a,z),(w/2,a+d,z),(-w/2,a+d,z)]]])
            group('42 Monument stair / Stepped side cheeks')
            for side in (-1,1):
                xx=side*(w/2+.165)
                box(xx,a+d*.5,-.11,.32,d+.008,z+.38,BOND)
                block(xx,a+d*.51,z+.247,.47,d+.038,.13)
                barrier(xx,a+d*.5,.40,d+.02)
        if last==15:
            group('42 Monument stair / Broad summit and beacon pair')
            flat(FLAG,-4.04,top,4.04,top+2.63,15*dz,3.40,True)
            for side in (-1,1):brazier(side*2.71,top+.47,15*dz)
            tag('summit',(0,top+.65,15*dz))

