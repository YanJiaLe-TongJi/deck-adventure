"""Chapter landmarks: real arch barrels, sockets, joinery, ice caves and zip equipment."""
import math
import random
from mathutils import Vector as V
from ch2_geometry import (Mesh,Z,TAU,box,block,beam,tube,ring,arch,banner,lantern,
                          brazier,point_light,flame)
from ch2_landscape import rock
from ch2_routes import Path,suspension_heads


def roof(m,c,w,d,h):
    c=V(c); corners=[c+V((x*w*.5,y*d*.5,0)) for x,y in ((-1,-1),(1,-1),(1,1),(-1,1))]
    ridge=max(0,(w-d)*.46)
    l=c+V((-ridge,0,h));r=c+V((ridge,0,h))
    box(m,c-Z*.12,(w,d,.26),'cliff_timber')
    for i,face in enumerate(([corners[0],corners[1],r,l],[corners[1],corners[2],r],[corners[2],corners[3],l,r],[corners[3],corners[0],l])):
        # Powder breaks on the dark slate: ridge and eaves, with interrupted slope cover.
        if (face[-1]-face[-2]).length<.001 and len(face)==4:face=face[:3]
        m.face(face,'slate_roof');a,b=face[:2]
        beam(m,a+Z*.045,b+Z*.045,.14,.12,'windcrust')
        tip=r if i<2 else l
        for k in (0,2,3,6):
            f=(k+.15)/8;u=a.lerp(b,f);v=a.lerp(b,f+.095)
            m.face([u+Z*.065,v+Z*.065,v.lerp(tip,.18+(k%3)*.12)+Z*.07,u.lerp(tip,.12+(k%3)*.12)+Z*.07],'powder')
    if ridge>.02:beam(m,l+Z*.06,r+Z*.06,.18,.15,'powder')


def flag(m,c,h=4,w=1.2,dir=(1,0,0)):
    c=V(c);u=V(dir).normalized(); tube(m,c,c+Z*h,.105,'cliff_timber',8,.075)
    tube(m,c+Z*h,c+Z*(h+.3),.13,'bronze',6,.008)
    at=c+Z*(h-.18)+u*(w*.55);banner(m,at,w,w*1.75,u)


def curtain(m,c,w,d,h):
    c=V(c);block(m,c.x,c.y,c.z,w,d,h,cap=True)
    for k in range(max(3,round(w/1.5))):
        x=c.x-w*.5+(k+.5)*w/max(3,round(w/1.5))
        block(m,x,c.y-d*.45,c.z+h,.81,.62,.80,cap=True)


def window(m,c,w,h):
    c=V(c);x,y,z=c
    # Slit with stone head and mullion, placed on the south face.
    coords=[(-.5,0),(.5,0),(.5,.72),(0,1),(-.5,.72)]
    coords=[c+V((a*w,0,b*h)) for a,b in coords];m.face(coords,'window')
    for a,b in zip(coords,coords[1:]+coords[:1]):beam(m,a,b,.095,.12,'cutstone')
    beam(m,c+V((0,-.04,0)),c+V((0,-.04,h*.85)),.058,mat='strap')


def tower(m,c,w,h,peaked=True):
    c=V(c);x,y,z=c
    block(m,x,y,z,w*1.12,w*1.12,h*.14);block(m,x,y,z+h*.13,w,w,h*.72)
    for level in (.19,.68,.83):
        block(m,x,y,z+h*level,w*1.08,w*1.08,.19,'cutstone',True)
    block(m,x,y,z+h*.85,w*1.13,w*1.13,h*.15,'fortress_stone',True)
    for sign in (-1,1):
        for j in (-1,1):block(m,x+sign*w*.43,y+j*w*.43,z+h,.54,.54,.67,cap=True)
    for sign in (-1,1):window(m,(x+sign*w*.24,y-w*.505-.015,z+h*.49),w*.16,h*.21)
    if peaked:
        block(m,x,y,z+h+.1,w*.76,w*.76,.70,cap=False)
        roof(m,V((x,y,z+h+.68)),w*1.12,w*1.12,w*.94)
        tube(m,(x,y,z+h+.68+w*.94),(x,y,z+h+1.45+w*.94),.11,'bronze',6,.005)


def footing(m,c,w,d,ground,angle=0):
    c=V(c);u=V((math.cos(angle),math.sin(angle),0));v=Z.cross(u)
    corners=[c+u*w*i+v*d*j for i in (-.5,.5) for j in (-.5,.5)]
    base=min(ground(p.x,p.y) for p in corners+[c])-.43
    if base<c.z-.05:block(m,c.x,c.y,base,w,d,c.z-base,'fortress_stone',False,angle)


def icicle(m,top,h,r):
    p=V(top);rad=h*r.uniform(.072,.15)
    tube(m,p,p-Z*h*.20,rad,'glacier_ice',6,rad*.90)
    tube(m,p-Z*h*.20,p+V((h*.035,0,-h)),rad*.9,'ice_edge' if r.random()<.5 else 'frozen_falls',6,.009)


def waterfall(m,c,w,drop,r,sluice=False):
    c=V(c); strips=13 if sluice else max(7,int(w*5))
    for i in range(strips):
        x=(i/strips-.5)*w; dx=w/strips;jit=r.uniform(-.075,.075)
        pts=[(x,.35,.04),(x,-.18,-.12),(x,-.37,-drop*.30),(x+(.1 if i%2 else -.09),-.54,-drop*.78),(x,-.92,-drop)]
        left=[c+V(v)+V((0,jit,0)) for v in pts];right=[p+V((dx,0,0)) for p in left]
        for a in range(4):
            m.face([left[a],left[a+1],right[a+1],right[a]],'frozen_falls' if i%6 else 'ice_edge')
        if i%2==0:icicle(m,c+V((x,-.50,.0)),r.uniform(.3,.68)*(min(drop,3.0) if sluice else drop),r)
    for k in range(4 if sluice else max(3,int(w*1.5))):
        p=c+V((r.uniform(-w*.55,w*.55),r.uniform(-1.5,-.55),-drop));rock(m,p,(.48,.25,.18),r,'ice_edge','spindrift',True)


def cave(m,c,w,h,depth,r,large=False):
    c=V(c);n=15;ph=[math.pi*i/(n-1) for i in range(n)]
    inner=[c+V((math.cos(a)*w*.53,r.uniform(-.23,.20),h*(.07+.93*math.sin(a)))) for a in ph]
    inner[0].z=inner[-1].z=c.z-.25
    mid=[c+V((math.cos(a)*w*.69,r.uniform(-.48,-.05),h*(.08+1.12*math.sin(a)))) for a in ph]
    outer=[c+V((math.cos(a)*w*r.uniform(.94,1.14),r.uniform(1.1,2.9),h*(.05+r.uniform(1.30,1.55)*math.sin(a)))) for a in ph]
    back=[p+V((0,depth,0)) for p in outer]
    recess=[c+V((math.cos(a)*w*.34,depth*.77,h*.73*math.sin(a))) for a in ph]
    for i in range(n-1):
        j=i+1;m.face([inner[i],inner[j],mid[j],mid[i]],'glacier_ice' if i%4 else 'frozen_falls')
        m.face([mid[i],mid[j],outer[i]],'cliff_granite')
        m.face([outer[i],mid[j],outer[j]],'windcrust' if 2<i<n-4 and i%3 else 'cliff_granite')
        m.face([outer[i],outer[j],back[j],back[i]],'powder' if 2<i<n-4 else 'cliff_granite')
        m.face([inner[i],recess[i],recess[j],inner[j]],'basalt' if i%3 else 'darkrock')
    m.face(recess,'void')
    m.face([inner[0],inner[-1],recess[-1],recess[0]],'snow_cobble')
    for i in range(1,n-1):
        for k in range(2 if large else 1):
            q=inner[i].lerp(inner[i+1],k*.46);icicle(m,q,h*r.uniform(.12,.47),r)
    for sign in (-1,1):
        for j in range(4):
            p=c+V((sign*w*r.uniform(.65,.99),r.uniform(-.3,2.2),-.35))
            rock(m,p,(r.uniform(1.0,2.1),r.uniform(.9,1.8),h*r.uniform(.28,.82)),r)
    if large:
        threshold=c+V((0,depth*.70,.10));arch(m,threshold,w*.207,h*.18,.55,.75)
        for j in range(16):
            xx=(j-7.5)*.235
            hei=1.5+2.25*math.sqrt(max(0,1-(xx/2.0)**2))
            box(m,threshold+V((xx,.18,hei*.5)),(.202,.20,hei),'umber')
            if j%3==0:box(m,threshold+V((xx+.116,.28,hei*.32)),(.040,.06,hei*.62),'ember')
        for zz in (.8,2.05,3.20):
            beam(m,threshold+V((-1.65,-.05,zz)),threshold+V((1.65,-.05,zz)),.12,mat='bronze')
        for sign in (-1,1):
            p=c+V((sign*w*.59,-.45,.03));brazier(m,p,1.35)


def tent(m,c,w=3,d=3.4,fabric=None):
    c=V(c); h=w*.84
    a,b,c1,d1=[c+V((x*w/2,y*d/2,.1)) for x,y in ((-1,-1),(1,-1),(1,1),(-1,1))]
    lo=c+V((0,-d*.42,h));hi=c+V((0,d*.42,h))
    m.face([a,d1,hi,lo],fabric or 'clothshade');m.face([b,lo,hi,c1],fabric or 'cloth')
    m.face([d1,c1,hi],fabric or 'clothshade');m.face([a,a.lerp(b,.3),lo],fabric or 'cloth')
    m.face([b,lo,a.lerp(b,.72)],fabric or 'cloth')
    for p in (a,b,d1,c1):
        q=c+(p-c)*1.24;beam(m,p+Z*.45,q,.055,mat='rope')
    beam(m,lo,hi,.12,mat='cliff_timber')


def watchtower(m,c):
    c=V(c);h=5.4;w=2.9
    for a in (-1,1):
        for b in (-1,1):
            p=c+V((a*w*.48,b*w*.48,0));q=c+V((a*w*.39,b*w*.39,h))
            beam(m,p,q,.36);block(m,p.x,p.y,p.z-.55,.78,.78,.72,cap=True)
        for s in (-1,1):
            beam(m,c+V((a*w*.45,s*w*.44,.65)),c+V((a*w*.40,-s*w*.40,h-.20)),.18)
            beam(m,c+V((s*w*.45,a*w*.44,.65)),c+V((-s*w*.40,a*w*.40,h-.20)),.18)
    box(m,c+Z*h,(4.1,3.9,.40),'cliff_timber',top='powder')
    for a in (-1,1):
        for b in (-1,1):beam(m,c+V((a*1.49,b*1.36,h)),c+V((a*1.49,b*1.36,h+2.9)),.24)
        beam(m,c+V((-1.55,a*1.4,h+.90)),c+V((1.55,a*1.4,h+.90)),.16)
        beam(m,c+V((a*1.55,-1.4,h+.90)),c+V((a*1.55,1.4,h+.90)),.16)
    roof(m,c+Z*(h+2.8),4.55,4.25,2.45);lantern(m,c+V((0,-.8,h+1.70)),1.6)
    banner(m,c+V((1.40,-1.56,h+.62)),1.05,2.12)


def ship(m,c):
    c=V(c); stations=[(-3.4,.10,1.75),(-2.45,.92,1.32),(-.9,1.28,1.14),(1.35,1.20,1.16),(2.75,.65,1.48),(3.3,.10,1.83)]
    for sign in (-1,1):
        for (x0,w0,h0),(x1,w1,h1) in zip(stations,stations[1:]):
            for k in range(4):
                a=k/4;b=(k+1)/4
                def p(x,w,h,t):return c+V((x,sign*w*(.28+.72*t),.18+h*t))
                m.face([p(x0,w0,h0,a),p(x1,w1,h1,a),p(x1,w1,h1,b),p(x0,w0,h0,b)],'cliff_timber')
                beam(m,p(x0,w0,h0,b),p(x1,w1,h1,b),.075,mat='bronze' if k==3 else 'umber')
            beam(m,p(x0,w0,h0,.10),p(x0,w0,h0,1),.12)
    beam(m,c+Z*.25,c+V((-.76,.24,4.4)),.19);beam(m,c+V((-1.6,-.10,3.1)),c+V((.7,.12,3.6)),.12)


def millwheel(m,c,r,u):
    c=V(c);u=V(u).normalized();v=Z.cross(u)
    for offset in (-.18,.18):
        center=c+v*offset;ring(m,center,u,Z,r,r,.12,'cliff_timber',20)
        ring(m,center,u,Z,r+.06,r+.06,.055,'bronze',20)
        for j in range(10):
            d=u*math.cos(j*TAU/10)+Z*math.sin(j*TAU/10)
            beam(m,center+d*.16,center+d*(r-.06),.09,mat='bronze')
    tube(m,c-v*.54,c+v*.54,.23,'iron_chain',10)


def suspension(m,routes,nodes):
    left=routes[14,15]['path'];right=routes[15,11]['path']
    heads=suspension_heads(routes)
    span=Path([p for s,p in zip(left.s,left.p) if s>=heads[14,15]]+[nodes[15]]+
              [p for s,p in zip(right.s,right.p) if s<=heads[15,11]])
    A,B=span.at(0),span.at(span.length)
    for end,p in [(0,A),(span.length,B)]:
        v=span.side(end);u=v.cross(Z)
        for sg in (-1,1):
            q=p+v*sg*1.84;beam(m,q-Z*.58,q+Z*3.85,.42,.43)
            beam(m,q+u*1.22-Z*.70,q+Z*2.17,.22,.25)
            box(m,q+Z*2.82,(.53,.52,.17),'iron_chain')
            lantern(m,q+Z*4.06,1.06)
        beam(m,p-v*2.10+Z*3.60,p+v*2.10+Z*3.60,.38)
    for sg in (-1,1):
        prev=None
        for i in range(47):
            t=i/46;s=t*span.length;q=span.at(s);v=span.side(s)
            # The north chain clears the diverging footway. Its hangers pick up the
            # two ends of the rectangular bay, leaving the opening between them clear.
            sag=1.76 if sg==1 else 3.01
            h=A.z*(1-t)+B.z*t+3.69+sag*(math.cosh((2*t-1)*1.28)-math.cosh(1.28))/(math.cosh(1.28)-1)
            cable=q+v*sg*1.84;cable.z=h
            if prev is not None:
                tube(m,prev,cable,.103,'iron_chain',8);tube(m,prev+Z*.089,cable+Z*.089,.028,'cutstone',5)
            if i%2==0:
                ring(m,cable,v.cross(Z),Z,.155,.10,.045,'bronze',8)
                across_spur=sg==1 and -1.20<cable.x<3.85
                if cable.z>q.z+.25 and not across_spur:tube(m,cable-Z*.06,q+v*sg*1.62-Z*.14,.047,'iron_chain',6)
            prev=cable


def ziplines(nodes,cols,rigcol):
    for name,hi,lo,off0,off1 in [
        ('zipline_lower',11,9,(1.25,-4.85,1.82),(-.75,-3.15,.66)),
        ('zipline_upper',16,18,(-2.1,5.35,1.82),(2.55,-3.35,.66))]:
        a=nodes[hi]+V(off0);b=nodes[lo]+V(off1);u=(b-a);u.z=0;u.normalize();v=Z.cross(u)
        cable=Mesh();tube(cable,a,b,.113,'iron_chain',12)
        for i in range(12):
            center=sum((cable.v[v] for v in cable.f[i]),V((0,0,0)))/4
            if center.z>(a.z+b.z)*.5+.078:
                cable.mi[i]=cable.slots.setdefault('cutstone',len(cable.slots))
        ob=cable.object(name,rigcol,role='zipline',from_node=hi,to_node=lo,radius_m=.113)
        for label,c in [('launch',a),('landing',b)]:
            group=ob.vertex_groups.new(name=label);idx=sorted(range(len(ob.data.vertices)),key=lambda i:(ob.data.vertices[i].co-c).length)[:12];group.add(idx,1,'REPLACE')
        for islaunch,node,tip in [(True,hi,a),(False,lo,b)]:
            p=V((tip.x,tip.y,nodes[node].z));m=Mesh()
            # Joined plank landing extends from the shared node apron into the cliff socket.
            near=nodes[node];d=p-near;d.z=0;ang=math.atan2(d.y,d.x)
            # A single run of boards on three buried sleepers, including the nose.
            axis=d.normalized();cross=Z.cross(axis)
            inner=near+axis*.62;outer=p+axis*1.38
            length=(outer-inner).length
            for t in (.08,.48,.88):
                at=inner.lerp(outer,t)
                beam(m,at-cross*1.72-Z*.20,at+cross*1.72-Z*.20,.31,.32)
            for j in range(12):
                mid=inner.lerp(outer,(j+.5)/12)
                box(m,mid-Z*.041,(length/12-.012,3.18,.294),
                    'cliff_timber',ang,top='snowy_boards' if j%4 in (0,1) else 'cliff_timber')
            box(m,inner-axis*.15+Z*.005,(.30,3.23,.095),'ancient_stone',ang,top='stone_step')
            p+=Z*.106
            for sg in (-1,1):
                lower=p+v*sg*.78-u*.75;upper=p+v*sg*.78-u*.42+Z*(3.50 if islaunch else 1.72)
                beam(m,lower,upper,.34,.37);beam(m,p+v*sg*.78-u*1.75,upper-Z*.40,.23,.26)
                for k in (.38,1.25):box(m,lower+Z*k,(.44,.43,.115),'iron_chain')
                beam(m,p+v*sg*1.33-Z*.27,near+v*sg*.76-Z*3.6,.28)
            wh=tip+Z*(1.18 if islaunch else .42)-u*.24
            beam(m,wh-v*1.05,wh+v*1.05,.36)
            millwheel(m,wh,1.18 if islaunch else .43,u)
            if islaunch:
                flagbase=p+u*.85-v*1.48 if hi==16 else p-u*1.6-v*1.52
                flag(m,flagbase,4.7,1.02,u)
                lantern(m,p-v*1.4+Z*1.70,1.15)
                for j in (-1,1):
                    q=p+u*j*.62+v*1.43 if hi==16 else p-u*1.15+v*j*1.22
                    box(m,q+Z*.42,(.85,.77,.78),'cliff_timber',top='powder')
                    beam(m,q+V((-.38,-.39,.08)),q+V((.38,-.39,.76)),.07,mat='bronze')
                for sg in (-1,1):
                    post=p+u*(.75 if hi==16 else -1.35)+v*sg*1.50
                    beam(m,post,post+Z,.18)
            else:
                beam(m,p-v*1.45-u*.8+Z*.49,p+v*1.45-u*.8+Z*.49,.30)
                shoe=p+v*1.70
                box(m,shoe-Z*.14,(.91,.91,.28),'ancient_stone')
                brazier(m,shoe, .64)
            m.object(('Launch gantry • ' if islaunch else 'Snow buffer • ')+name,cols[node],role='zip_station')
            point_light(cols[node],name+('.tower' if islaunch else '.dock'),p+Z*2.3,115)
        m=Mesh();c=a.lerp(b,.48 if hi==11 else .57)
        for sg in (-1,1):
            wh=c+u*sg*.54+Z*.18
            millwheel(m,wh,.22,u)
            beam(m,wh,c+u*sg*.74-Z*1.37,.13)
        beam(m,c-u*.92-Z*1.37,c+u*.92-Z*1.37,.21,.23)
        box(m,c-Z*1.52,(1.35,.69,.21),'cliff_timber',math.atan2(u.y,u.x))
        lantern(m,c+u*.86+v*.24-Z*1.28,1.10);lantern(m,c-u*.74-v*.24-Z*1.28,.93)
        point_light(rigcol,'Traveller lamp • '+name,c-Z*.82,70,.31,(1,.34,.075))
        m.object('Traveller • '+name,rigcol,role='trolley')


def main_landmarks(nodes,routes,cols,land):
    r=random.Random(6194)
    for n,c in nodes.items():
        m=Mesh(); x,y,z=c
        if n==1:
            p=c+V((-1.1,2.25,0));block(m,p.x,p.y,z-.20,2.45,1.62,.60,cap=True)
            block(m,p.x,p.y,z+.40,1.48,.81,2.75,'cutstone',True)
            ring(m,p+V((0,-.43,2.39)),(1,0,0),Z,.43,.50,.10,'bronze',12)
            for side in (-1,1):flag(m,p+V((side*2.24,.27,0)),3.8,1.1)
            brazier(m,c+V((-2.35,-1.45,0)),.80)
        elif n in (2,4,10,14):
            offset={2:(-.15,3.0),4:(2.2,2.0),10:(-2.5,.1),14:(-1.7,-2.2)}[n]
            p=c+V((*offset,0))
            for j in range(4):
                q=p+V((r.uniform(-1.5,1.5),r.uniform(-.8,.8),-.20))
                rock(m,q,(r.uniform(.5,1.2),r.uniform(.41,1),r.uniform(.4,1.35)),r,'glacier_ice' if n in (2,10) else 'cliff_granite')
            beam(m,p+V((0,.4,0)),p+V((.10,.4,2.1)),.17);lantern(m,p+V((.10,.4,2.30)),.8)
        elif n==3:
            for off in ((1.55,-2.88,0),(1.68,1.80,0)):brazier(m,c+V(off),.61)
        elif n==5:
            p=V((-54.0,-22.1,2.2))
            for j in range(8):
                rock(m,p+V(((j-3.5)*1.04,1.15,r.uniform(-.7,.12))),(1.25,1.6,r.uniform(4.0,5.5)),r)
            waterfall(m,p+V((0,-.34,4.75)),5.75,5.80,r)
        elif n in (6,16):
            # Carpenters' knee-braced platform set beside the hub, looking into the canyon.
            p=c+V((-.55,-1.9,-.35))
            for xx in (-2.2,0,2.2):
                beam(m,p+V((xx,-.65,0)),p+V((xx+1.6,1.3,-3.8)),.29,.36)
            lantern(m,p+V((2.6,-.7,1.7)),.9)
        elif n==7:
            p=c+V((1.9,-1.9,0));watchtower(m,p);flag(m,p+V((1.65,-.4,0)),4.2,1.12)
            footing(m,p-Z*.31,4.1,3.9,land.ground)
            for j in range(8):
                q=p+V((r.uniform(-2,2),r.uniform(-1.1,1.1),-4))
                rock(m,q,(1.4,1.3,r.uniform(2.5,4.1)),r)
        elif n==8:
            arch(m,(x,y-.58,z-6.05),3.30,1.65,.77,3.98,axis=(.999,-.04,0))
            for sg in (-1,1):
                block(m,x+sg*4.4,y,z-5.50,1.55,3.30,5.05)
                footing(m,(x+sg*4.4,y,z-5.50),1.58,3.35,land.ground)
        elif n==11:
            front=V((35.6,-.25,20.91))
            block(m,front.x-.95,front.y-.07,front.z-2.55,13.45,3.05,2.45,'cliff_granite',True)
            box(m,front+V((-.94,-.10,-.13)),(13.5,3.0,.24),'fortress_stone',top='snow_cobble')
            for i in range(3):
                p=front+V(((i-1)*3.69,0,0));arch(m,p,1.40,1.55,.45,1.39)
                box(m,p+V((0,.74,1.57)),(2.73,.15,3.21),'basalt')
                brazier(m,p+V((0,.05,.05)),.67)
                point_light(cols[n],f'Gallery hearth {i+1}',p+V((0,-.08,1.55)),265,.36,(1,.28,.069))
            for i in range(11):
                p=front+V(((i-5)*1.18,1.55,3.58));rock(m,p,(1.0,1.5,r.uniform(.8,2.1)),r)
        elif n==12:
            # Two side stringers run continuously through the hanging joint.
            for sign in (-1,1):beam(m,c+V((-3.08,sign*1.43,-.35)),c+V((3.08,sign*1.43,-.35)),.26)
            west,east=routes[6,12]['path'],routes[12,7]['path']
            run=Path(west.p+[c]+east.p)
            for t in (0,run.length):
                q=run.at(t);side=run.side(t)
                for sign in (-1,1):
                    at=q+side*sign*1.67;beam(m,at-Z*.37,at+Z*2.03,.27,.31)
                    ring(m,at+Z*1.75,side.cross(Z),Z,.16,.13,.04,'iron_chain',9)
            for sign in (-1,1):
                previous=None
                for j in range(36):
                    u=j/35;q=run.at(run.length*u);v=run.side(run.length*u)
                    at=q+v*sign*1.67;at.z=run.p[0].z*(1-u)+run.p[-1].z*u+1.83-.95*(1-(2*u-1)**2)
                    if previous is not None:tube(m,previous,at,.068,'rope')
                    if j%3==0:tube(m,at,q+v*sign*1.54,.039,'rope',6)
                    previous=at
        elif n==13:
            p=c+V((-6.20,3.55,-.05));cave(m,p,5.0,4.8,3.3,r)
            ship(m,c+V((-4.55,-2.65,.0)));tent(m,c+V((-4.2,.95,0)),2.4,2.6)
            brazier(m,c+V((-1.3,1.28,0)),.68)
        elif n==15:
            # Port and starboard side trusses span the three-way suspended saddle.
            for sg in (-1,1):beam(m,c+V((-3.05,sg*1.46,-.4)),c+V((3.02,sg*1.47,-.4)),.26,.38)
            suspension(m,routes,nodes)
            banner(m,c+V((-.95,-1.86,.61)),1.2,2.8)
        elif n==17:
            p=c+V((2.3,3.15,0))
            for i in range(16):
                q=p+V(((i-7.5)*.48,3.60,0));tube(m,q,q+Z*1.64,.23,'cliff_timber',6)
                tube(m,q+Z*1.64,q+Z*r.uniform(1.96,2.33),.23,'cliff_timber',6,.005)
        elif n==18:
            base=z-1.1;yy=y+5.7
            for i in range(3):
                p=V((x+(i-1)*4.37,yy,base));arch(m,p,1.64,4.28,.55,2.12,relief=.105)
                # The outlet drops behind the grille. Its ice is wholly inside
                # the opening and the spray stays clear of the western stair.
                waterfall(m,p+V((0,.56,3.55)),2.14,8.12,r,sluice=True)
                for j in (-1,0,1):
                    block(m,p.x+j*1.31,yy-.96,base+6.85,.71,.70,.73,cap=True)
            for sg in (-1,1):
                p=V((x+sg*6.75,yy,base-3.1));block(m,p.x,p.y,p.z,1.55,3.25,10.0,cap=True)
                footing(m,p,1.61,3.25,land.ground)
                block(m,p.x,p.y,base+6.85,1.75,2.8,.52,cap=True);brazier(m,V((p.x,p.y,base+7.49)),.65)
            box(m,(x,yy,base+6.63),(13.9,2.58,.38),'fortress_stone',top='powder')
        elif n==20:
            for key in ((18,20),(20,19)):
                path=routes[key]['path'];s=7.526628 if key==(20,19) else path.length*.50;v=path.side(s)
                if v.y>0:v=-v
                if key==(18,20):v=-v
                p=path.at(s)+v*2.64-Z*2.8;tower(m,p,2.0,3.45,False);footing(m,p,2.26,2.26,land.ground)
            flag(m,c+V((.25,2.35,0)),3.72,1.0)
        elif n==21:
            path=routes[22,21]['path']
            for s in (.36,.73):
                p=path.at(path.length*s);u=path.side(path.length*s).cross(Z)
                arch(m,p-Z*5.80,2.60,1.87,.70,3.06,u)
                for sg in (-1,1):footing(m,p-Z*5.80+u*sg*2.96,.80,3.1,land.ground,math.atan2(u.y,u.x))
        elif n==22:
            p=c+V((-1.85,2.65,0));arch(m,p,1.96,2.55,.72,1.42,surround=False,ruin=3)
            for sg in (-1,1):
                for k in range(3 if sg==-1 else 1):
                    block(m,p.x+sg*3.48,p.y-.65,z+k*.67,.95,.95,.62,cap=k==2)
            brazier(m,p+V((-2.95,-1.08,0)),.64)
            for dx,dy,ht in ((-4.0,.20,2.4),(3.95,.20,2.8),(-3.45,2.5,1.5),(2.95,2.65,1.0)):
                block(m,p.x+dx,p.y+dy,z-.6,1.02,1.12,ht,'fortress_stone',True)
        elif n==25:
            p=c+V((.30,1.88,0));cave(m,p,10.2,8.8,7.1,r,True)
            point_light(cols[n],'Embers beyond the seal',p+V((0,4.05,2.75)),690,.92,(1,.24,.055))
            for sg in (-1,1):point_light(cols[n],'Portal brazier',p+V((sg*6.0,-.65,2.2)),265)
        m.object(f'{n:02} • landmark fabric',cols[n],role='landmark',bridge15=n==15)
        if n in (1,3,7,9,13,14,15,17,18,20,22):
            point_light(cols[n],f'{n:02} • hearth bounce',c+V((-.8,-.9,2.25)),140)

def freight(m,p,size=1):
    p=V(p);w,d,h=size,size*.73,size*.72
    box(m,p+Z*h*.50,(w,d,h),'cliff_timber')
    for sx in (-1,1):
        for sy in (-1,1):
            q=p+V((sx*w*.46,sy*d*.49,0))
            beam(m,q,q+Z*h,.10*size,mat='cliff_timber')
        q=p+V((sx*w*.33,0,h+.023))
        box(m,q,(.064*size,d*1.06,.050*size),'iron_chain')
    for sy in (-1,1):
        y=sy*(d*.5+.025)
        beam(m,p+V((-.43*w,y,.1*h)),p+V((.43*w,y,.92*h)),.092*size,.075*size,'cliff_timber')


def rune(m,p,size,variant=0):
    p=V(p)
    shapes=(((0,-.49),(0,.49),(.34,.19),(0,-.05),(-.28,.22)),
            ((-.32,.25),(0,.48),(.31,.22),(0,-.09),(-.32,.25),(0,-.09),(0,-.49)),
            ((-.26,.47),(.27,.17),(-.26,-.13),(.27,-.42)))
    pts=[p+V((a*size,0,z*size)) for a,z in shapes[variant%3]]
    for a,b in zip(pts,pts[1:]):beam(m,a,b,.048*size,.07*size,'ice_edge' if variant%3==1 else 'bronze')


def trail_socket(land,c,offset,radius,height):
    nominal=c+V((*offset,0))
    for reach in (0,1.35,2.5,3.8,5.1,6.8):
        for k in range(1 if reach==0 else 16):
            p=nominal+V((reach*math.cos(k*TAU/16),reach*math.sin(k*TAU/16),0))
            p.z=land.ground(p.x,p.y)
            if abs(p.z-c.z)>3.4 or not land.room_for(p,radius,p.z-.1,p.z+height):continue
            if max(abs(land.ground(p.x+i*radius*.6,p.y+j*radius*.6)-p.z) for i,j in ((1,0),(-1,0),(0,1),(0,-1)))<1.3:
                return p
    raise ValueError(f'No grounded dressing socket near {tuple(nominal)}')


def ship_fittings(m,c):
    xs=(-3.35,-2.86,-2.30,-1.65,-.94,-.22,.50,.94)
    def breadth(x):return max(.13,1.26*max(0,1-(abs(x)/3.5)**2)**.72)
    for x in xs:
        width=breadth(x);h=1.1+.49*(abs(x)/3.45)**2
        for s in (-1,1):
            keel=c+V((x,0,.24));bilge=c+V((x,s*width*.62,.66))
            rail=c+V((x,s*width,h+.33+(x>1.5)*.18))
            beam(m,keel,bilge,.14,.16);beam(m,bilge,rail,.135,.15)
            tube(m,rail,rail+Z*.043,.063,'bronze',7)
        if -2.7<x<2.7:
            beam(m,c+V((x,-width*.84,h-.04)),c+V((x,width*.84,h-.04)),.095,.11,'cliff_timber')
    for a,b in zip(xs,xs[1:]):beam(m,c+V((a,0,.22)),c+V((b,0,.22)),.22,.20,'cliff_timber')
    for j in range(5):
        x=-2.65+j*.30;y=-breadth(x)*.96
        rock(m,c+V((x,y,.37)),(.35,.19,.32),random.Random(621+j),'glacier_ice','icicle_crystal',True)
    # Torn canvas has actual holes, frayed tails and a slack leech between broken spars.
    grid=[]
    for j in range(5):
        row=[]
        for i in range(11):
            t=i/10;v=j/4
            row.append(c+V((-1.58+2.28*t+.18*v,-.15-.37*math.sin(t*math.pi)*math.sin(v*2.5),
                            3.11+.49*t-1.17*v-(.12 if j==4 and i%3==0 else 0))))
        grid.append(row)
    for j in range(4):
        for i in range(10):
            if (j,i) in ((1,3),(2,3),(3,3),(3,4),(3,8),(2,7)):continue
            m.face([grid[j][i],grid[j][i+1],grid[j+1][i+1],grid[j+1][i]],'cloth' if i%4 else 'clothshade')
    for a,b in ((grid[0][0],c+V((-2.7,.21,1.40))),(grid[0][-1],c+V((.99,.48,1.40))),
                (c+V((-.76,.24,4.4)),c+V((-3.13,0,1.70)))):
        mid=a.lerp(b,.52)-Z*.18
        tube(m,a,mid,.038,'rope',6);tube(m,mid,b,.038,'rope',6)
    for j in range(4):
        q=c+V((-.76+j*.045,.24,4.33))
        tube(m,q,q+V((j*.032,0,.16+j*.091)),.041,'cliff_timber',5,.006)


def cave_seal(m,c,r,col):
    from ch2_trifort import ice_tooth
    p=c+V((.3,1.88,0))
    # Steps run inside the mouth, beyond the three survey seams.
    for j in range(5):
        box(m,p+V((0,.95+j*.49,.042+j*.068)),(6.3-j*.25,.53,.12+j*.10),'ancient_stone',top='stone_step')
    for sg in (-1,1):
        x=sg*3.62;y=1.44
        for level in range(8):
            block(m,p.x+x,p.y+y,p.z+.10+level*.66,1.17 if level%2 else 1.36,1.25,.63,'ancient_stone',level in (0,4,7))
            if level in (2,3,5,6):rune(m,p+V((x,y-.66,.42+level*.66)),.42,level)
        block(m,p.x+x,p.y+y,p.z+5.35,1.72,1.54,.46,'ancient_stone',True)
        for j in range(3):
            off=(j-1)*.20
            box(m,p+V((x+off,y-.70,2.88)),(.062,.07,3.25),'cutstone')
        basin=p+V((sg*6.02,-.45,.03))
        for j in range(3):
            angle=j*TAU/3;out=V((math.cos(angle),math.sin(angle),0))
            a=basin+out*.69+Z*2.05;b=basin+out*1.02+Z*3.17
            beam(m,b-Z*.40,b+Z*.11,.078,mat='iron_chain')
            for k in range(7):
                center=a.lerp(b,k/6)
                ring(m,center,(1,0,0) if k%2 else (.40,.92,0),Z,.083,.119,.026,'iron_chain',8)
    for j in range(7):
        x=(j-3)*1.17
        block(m,p.x+x,p.y+1.44,p.z+5.68,1.14,1.42,.85,'ancient_stone',True)
        rune(m,p+V((x,.72,6.08)),.55,j)
    for depth,count in ((.24,28),(1.94,23),(3.30,16)):
        for j in range(count):
            x=-4.6+(j+.34)*9.2/count
            height=8.4*math.sqrt(max(.03,1-(x/5.49)**2))-.18-depth*.18
            ice_tooth(m,p+V((x,depth+r.uniform(-.13,.13),height)),r.uniform(.48,1.83),r.uniform(.064,.18),r)
    # The original gate stands well inside the portal. Pools of reflected ember light sit
    # between the slats and in a split basalt seam on either side of the gate.
    for sg in (-1,1):
        base=p+V((sg*2.17,4.75,.52))
        for j in range(7):
            a=base+V((sg*.12*math.sin(j),-.07*j,j*.43))
            b=a+V((sg*.23*math.sin(j+1.1),.025,.48))
            m.face([a,a+V((.071,0,.03)),b+V((.046,0,0)),b],'cavern_ember')
    point_light(col,'25 • banked coals behind the rune lintel',p+V((0,3.64,1.74)),215,.96,(1,.20,.045))


def add_landmark_polish(nodes,routes,cols,land):
    from ch2_trifort import ice_tooth
    for n,c in nodes.items():
        if n in (19,23,24):continue
        m=Mesh();r=random.Random(12270+n)
        if n==1:
            p=c+V((-1.1,2.25,0))
            for j in range(3):rune(m,p+V(((j-1)*.36,-.44,1.44)),.42,j)
            block(m,p.x,p.y,p.z+.62,1.64,.89,.23,'ancient_stone')
            q=trail_socket(land,c,(-3.65,1.18),1.45,1.9)
            freight(m,q,1.32);freight(m,q+V((.90,.45,0)),.87);freight(m,q+Z*.96,.72)
        elif n in (2,4,10):
            q=trail_socket(land,c,{2:(-1.4,3.5),4:(3.1,2.6),10:(-2.9,-1.1)}[n],1.55,1.75)
            for j in range(8 if n!=4 else 5):
                a=j*TAU/8;p=q+V((1.05*math.cos(a),.94*math.sin(a),-.09))
                rock(m,p,(r.uniform(.36,.74),r.uniform(.25,.55),r.uniform(.27,1.04)),r,
                     'cliff_granite' if n==4 else 'glacier_ice','snow_drift' if n==4 else 'icicle_crystal',n!=4)
            if n==10:
                for j in range(3):
                    a=q+V((-.72+j*.55,-.32,.08));tube(m,a,a+V((-.18,.06,.94+j*.16)),.17,'icicle_crystal',6,.015)
        elif n==3:
            q=trail_socket(land,c,(-2.8,-1.98),.78,2.4)
            for j in range(3):block(m,q.x,q.y,q.z+j*.34,1.19-j*.15,.85-j*.11,.33,'stone_step',True)
            beam(m,q+Z*.85,q+Z*2,.15);lantern(m,q+Z*2.23,.86)
        elif n==5:
            p=V((-54,-22.1,2.2))
            for j in range(3):
                top=p+V(((-1+j)*1.65,-.64-j*.16,4.47-j*.52))
                waterfall(m,top,1.94,3.72+j*.53,r)
                for k in range(6):
                    ice_tooth(m,top+V(((k-2.5)*.25,-.20,.12)),r.uniform(.8,2.7),r.uniform(.09,.21),r)
            for j in range(16):
                q=p+V((r.uniform(-3.2,3.2),r.uniform(-3.3,-1.43),-1.04))
                rock(m,q,(r.uniform(.21,.59),.30,.19),r,'glacier_ice','icicle_crystal',True)
        elif n in (6,16):
            q=trail_socket(land,c,(2.85,-2.55),.92,2.55)
            for s in (-1,1):
                p=q+V((s*.42,0,0));beam(m,p-Z*.15,p+Z*1.52,.16)
                tube(m,p+Z*1.36,p+Z*1.48,.125,'iron_chain',8)
            beam(m,q+V((-.59,0,1.19)),q+V((.59,0,1.19)),.18)
            for j in range(6):ring(m,q+V((0,-.045*j,.73)),(1,0,0),Z,.29,.38,.049,'rope',12)
        elif n==7:
            q=c+V((1.9,-1.9,5.44))
            for j in range(8):beam(m,q+V((-1.22,-1.31,j*.29-2.20)),q+V((-.62,-1.31,j*.29-2.20)),.083)
            for x in (-1.25,-.61):beam(m,q+V((x,-1.31,-2.42)),q+V((x,-1.31,.21)),.095)
            lantern(m,q+V((.95,-1.50,.77)),1.12)
        elif n==8:
            for sg in (-1,1):
                p=c+V((sg*4.34,-2.32,-2.10))
                block(m,p.x,p.y,p.z,1.09,.46,1.17,'ancient_stone',True)
                for k in range(4):ice_tooth(m,p+V(((k-1.5)*.22,-.20,1.19)),r.uniform(.31,1.04),.085,r)
            arch_center=c+V((0,-.58,-6.05))
            axis=V((.999,-.04,0)).normalized();front=-Z.cross(axis)
            for sg in (-1,1):
                for k in range(9):
                    xx=sg*(1.03+k*.21)
                    lip=arch_center+axis*xx+front*2.11+Z*(1.65+math.sqrt(3.30**2-xx**2))
                    ice_tooth(m,lip,r.uniform(.19,.68),r.uniform(.048,.102),r)
            xx=-1.34;hook=arch_center+axis*xx+front*2.14+Z*(1.65+math.sqrt(3.30**2-xx**2))
            beam(m,hook-front*.20,hook+front*.19,.085,mat='iron_chain')
            for j in range(13):
                ring(m,hook+front*.18-Z*(.045+j*.09),axis if j%2 else front,Z,.051,.081,.019,'iron_chain',8)
            lamp=hook+front*.18-Z*1.50;lantern(m,lamp,.91)
            point_light(cols[n],'08 • river watch lamp under the voussoirs',lamp+front*.06,86,.24,(1,.43,.125))
        elif n==9:
            q=trail_socket(land,c,(3.21,.72),1.05,2.45)
            for sx in (-1,1):
                for sy in (-1,1):
                    p=q+V((sx*.58,sy*.47,0));beam(m,p-Z*.10,p+Z*1.69,.15)
            roof(m,q+Z*1.71,1.92,1.62,.60);freight(m,q,.77)
            lantern(m,q+V((.62,-.54,1.15)),.66)
        elif n==11:
            for j in range(3):
                p=V((35.6+(j-1)*3.69,-.23,20.91))
                for s in (-1,1):
                    x=p.x+s*1.34
                    tube(m,(x,p.y+.37,p.z+.11),(x,p.y+.37,p.z+1.53),.16,'ancient_stone',10)
                    block(m,x,p.y+.37,p.z+1.45,.47,.49,.18,'cutstone')
        elif n==12:
            for path in (routes[6,12]['path'],routes[12,7]['path']):
                s=path.length*.42;q=path.at(s);v=path.side(s)
                for sg in (-1,1):
                    p=q+v*sg*1.67
                    for j in range(4):ring(m,p+Z*(.87+j*.06),v,v.cross(Z),.11,.12,.027,'rope',9)
                    tube(m,p-Z*.59,p-Z*.32,.128,'iron_chain',8)
        elif n==13:
            ship_fittings(m,c+V((-4.55,-2.65,0)))
            q=trail_socket(land,c,(-7.35,.08),1.44,2.3)
            tent(m,q,2.25,2.71,'tent_canvas');lantern(m,q+V((0,-.77,.92)),.72)
            point_light(cols[n],'13 • expedition tent lamp',q+V((0,-.94,.97)),86,.30)
            fire=trail_socket(land,c,(-5.44,1.63),.74,1.52)+Z*.08
            for a in range(6):
                u=V((math.cos(a*TAU/6),math.sin(a*TAU/6),0));beam(m,fire+u*.47,fire-u*.34+Z*.13,.14)
            flame(m,fire+Z*.18,.64)
            point_light(cols[n],'13 • driftwood fire',fire+Z*.79,167,.42)
            for j in range(13):
                x=(j-6)*.32;ice_tooth(m,c+V((-6.2+x,3.49,4.66*math.sqrt(max(.1,1-(x/2.8)**2)))),r.uniform(.38,1.09),.093,r)
        elif n==14:
            q=trail_socket(land,c,(-2.72,-2.94),.92,2.62)
            block(m,q.x,q.y,q.z,1.38,.93,.65,'fortress_stone',True)
            beam(m,q+Z*.61,q+Z*2.18,.17);banner(m,q+V((.26,0,2.18)),.68,1.15)
            freight(m,q+V((-.62,0,0)),.68)
        elif n==15:
            bridge_ironwork(m,routes,nodes)
        elif n==17:
            from ch2_fortifications import dark_pavilion
            q=c+V((2.1,8.23,0))
            local=Mesh();dark_pavilion(local,0,0,3.4,3.60)
            copy_model(m,local,q,{'ash':'tent_canvas','red':'tent_canvas'})
            for j in range(5):
                pt=q+V(((-1)**j*1.45,-1.49+.65*j,.80))
                peg=pt+V(((-1)**j*.45,0,-.86));tube(m,pt,peg,.036,'rope',6)
            light=q+V((0,-1.35,1.08));lantern(m,light,.82)
            point_light(cols[n],'17 • command tent lamp',light,118,.35)
            for x,y in ((2.15,2.46),(5.34,3.01)):
                lamp=c+V((x,y,1.08));lantern(m,lamp,.64)
                point_light(cols[n],'17 • canvas doorway lamp',lamp,71,.28)
            p=c+V((6.19,1.03,1.83));box(m,p,(1.83,1.53,.12),'cliff_timber')
            for sx in (-1,1):beam(m,p+V((sx*.84,-.77,0)),p+V((sx*.84,-.77,.77)),.11)
            beam(m,p+V((-.84,-.77,.74)),p+V((.84,-.77,.74)),.10)
        elif n==18:
            p=c+V((0,5.70,-1.1))
            for j in range(3):
                ctr=p+V(((j-1)*4.37,.09,0))
                for k in range(9):
                    x=(k-4)*.34
                    beam(m,ctr+V((x,-.77,.17)),ctr+V((x,-.77,4.32+math.sqrt(max(.03,1.64**2-x*x)))),.10,.14,'iron_chain')
                for z in (1.01,2.61,4.12):
                    box(m,ctr+V((0,-.82,z)),(3.04,.17,.105),'strap')
                for sg in (-1,1):
                    for k in range(3):
                        q=ctr+V((sg*1.62,-.62,k*1.25+.15))
                        block(m,q.x,q.y,q.z,.34,.58,1.18,'fortress_stone')
            roof(m,p+V((0,.05,8.71)),4.47,2.90,1.14)
            for sx in (-1,1):
                for sy in (-1,1):
                    q=p+V((sx*1.69,sy*.86,6.89));beam(m,q,q+Z*1.86,.22,mat='cliff_timber')
            lantern(m,p+V((.94,-.93,7.90)),.87)
        elif n==20:
            q=trail_socket(land,c,(-1.62,6.57),1.36,2.4)
            for s in (-1,1):beam(m,q+V((s*.87,0,0)),q+V((s*.87,0,1.23)),.12)
            beam(m,q+V((-.99,0,.98)),q+V((.99,0,.98)),.145)
            for j in range(6):
                a=q+V((-.65+j*.27,-.24,.05));b=a+V((0,.36,1.75+.12*(j%3)))
                tube(m,a,b,.044,'cliff_timber',6);tube(m,b,b+V((0,.047,.29)),.10,'iron_chain',4,.005)
        elif n==21:
            path=routes[22,21]['path']
            for s in (.36,.73):
                p=path.at(path.length*s);u=path.side(path.length*s).cross(Z);normal=Z.cross(u)
                for sg in (-1,1):
                    q=p+u*sg*2.98+normal*1.57-Z*3.55
                    block(m,q.x,q.y,q.z,.81,.48,.45,'ancient_stone',True)
                    ice_tooth(m,q+Z*.45,r.uniform(.81,1.37),.14,r)
        elif n==22:
            p=c+V((-1.85,2.65,0))
            q=trail_socket(land,c,(-4.86,5.19),2.00,4.2)
            arch(m,q,1.32,1.63,.43,.82,surround=False,ruin=5)
            for j in range(4):
                at=p+V(((-1)**j*2.31,-.74,.69+.61*j));rune(m,at,.43,j)
            brazier(m,q+V((-1.47,.12,0)),.58)
        elif n==25:cave_seal(m,c,r,cols[n])
        ob=m.object(f'{n:02} • carved landmark details',cols[n],polish_obstacle=True,polish_station=n,bridge15=n==15)
        if not ob:raise ValueError(f'No finish at landmark {n}')


def copy_model(dest,model,origin,overrides):
    materials=list(model.slots)
    for face,mi in zip(model.f,model.mi):
        dest.face([origin+model.v[i] for i in face],overrides.get(materials[mi],materials[mi]),[model.uv[i] for i in face])


def bridge_ironwork(m,routes,nodes,ring_fn=ring,add_lights=True):
    west,east=routes[14,15]['path'],routes[15,11]['path'];heads=suspension_heads(routes)
    span=Path([p for s,p in zip(west.s,west.p) if s>=heads[14,15]]+[nodes[15]]+
              [p for s,p in zip(east.s,east.p) if s<=heads[15,11]])
    start,stop=span.at(0),span.at(span.length)
    for sg in (-1,1):
        for j in range(145):
            t=j/144;s=t*span.length;v=span.side(s);u=v.cross(Z)
            q=span.at(s)+v*sg*1.84
            q.z=start.z*(1-t)+stop.z*t+3.69-(1.76 if sg==1 else 3.01)*(math.cosh(1.28)-math.cosh((2*t-1)*1.28))/(math.cosh(1.28)-1)
            # Links and the second carrying chain follow the accepted catenary, inboard at the high anchorage.
            q+=v*sg*.038+Z*.12
            ring_fn(m,q,u,Z if j%2 else (Z*.38+v*.92),.154,.079,.024,'iron_chain',8)
            if j%8==0 and not (sg==1 and -1.25<q.x<4.1):
                deck=span.at(s)+v*sg*1.69
                if q.z>deck.z+.63:tube(m,q,deck-Z*.11,.032,'rope',6)
    for end in (0,span.length):
        q=span.at(end);v=span.side(end);u=v.cross(Z)
        for sg in (-1,1):
            p=q+v*sg*1.86+Z*3.42
            tube(m,p-u*.52,p+u*.52,.086,'iron_chain',8)
            for j in range(4):ring_fn(m,p-u*.44-Z*(.095+j*.115),u if j%2 else v,Z,.065,.087,.021,'iron_chain',8)
            light=p-u*.44-Z*.71
            lantern(m,light,1.09)
            if sg==-1 and add_lights:point_light(bpy_bridge_col(), '15 • hanging watch lantern',light,89,.28,(1,.48,.15))


def bpy_bridge_col():
    import bpy
    return bpy.data.collections['15_canyon_bridge']

def rig_finish(nodes,cols,land):
    for key,hi,lo,start,end in (
        ('lower',11,9,(1.25,-4.85,1.82),(-.75,-3.15,.66)),
        ('upper',16,18,(-2.1,5.35,1.82),(2.55,-3.35,.66))):
        a=nodes[hi]+V(start);b=nodes[lo]+V(end)
        u=b-a;u.z=0;u.normalize();v=Z.cross(u)
        for launch,node,tip in ((True,hi,a),(False,lo,b)):
            p=V((tip.x,tip.y,nodes[node].z));m=Mesh()
            if launch:
                # Auxiliary winding drum, helically laid fibre, cast end spiders and counterweight cage.
                drum=tip-u*.71+v*1.02+Z*.47
                tube(m,drum-v*.42,drum+v*.42,.32,'cliff_timber',14)
                for sg in (-1,1):
                    endcap=drum+v*(sg*.43)
                    tube(m,endcap,endcap+v*(sg*.12),.43,'iron_chain',14)
                    for j in range(6):
                        rad=u*math.cos(j*TAU/6)+Z*math.sin(j*TAU/6)
                        beam(m,endcap+v*sg*.14,endcap+v*sg*.14+rad*.35,.06,mat='bronze')
                prev=None
                for j in range(89):
                    t=j/88;q=drum+v*(t*.73-.36)+(u*math.cos(t*TAU*8)+Z*math.sin(t*TAU*8))*.337
                    if prev is not None:tube(m,prev,q,.035,'rope',5)
                    prev=q
                q=trail_socket(land,nodes[node],(start[0]+1.68,start[1]-.4),.86,2.78)
                block(m,q.x,q.y,q.z,.91,.84,.55,'ancient_stone')
                for j in range(3):block(m,q.x,q.y,q.z+.59+.27*j,.78,.71,.24,'cliff_granite')
                for sg in (-1,1):
                    beam(m,q+v*sg*.44,q+v*sg*.44+Z*2.3,.13,mat='cliff_timber')
                    tube(m,q+v*sg*.31+Z*1.34,q+v*sg*.15+Z*2.06,.043,'iron_chain',7)
                beam(m,q-v*.52+Z*2.28,q+v*.52+Z*2.28,.18)
                ring(m,q+Z*2.08,u,Z,.13,.16,.042,'bronze',9)
                q=trail_socket(land,nodes[node],(start[0]-1.30,start[1]-1.42),.73,1.61)
                brazier(m,q,.58);point_light(cols[node],'Winch warning fire • '+key,q+Z*1.09,115,.3)
                foot=trail_socket(land,nodes[node],(start[0]+2.45,start[1]+1.04),.67,1.18)
                block(m,foot.x,foot.y,foot.z,.95,.80,.25,'ancient_stone')
                ring(m,foot+Z*.41,u,Z,.20,.19,.063,'iron_chain',10)
                for k in range(2):
                    pos=foot+v*(k-.5)*.45
                    tube(m,pos+Z*.19,pos+Z*.32,.08,'strap',7)
            else:
                # The short arresting ramp sits beside the existing landing, on its own grounded sleepers.
                candidates=[p+v*sg*1.74+u*off for sg in (-1,1) for off in (-.80,0,.80)]
                q=max(candidates,key=lambda at:land.road_distance(at.x,at.y))
                for j in (-1,1):
                    socket=p.lerp(q,.40)+u*j*.81-Z*.22
                    beam(m,socket-Z*.65,q+u*j*.81-Z*.07,.19,.21)
                for j in range(7):
                    t=j/6;pt=q+u*((t-.5)*2.15)+Z*(.12+.53*t)
                    box(m,pt,(.30,1.26,.15),'cliff_timber',math.atan2(u.y,u.x),top='snowy_boards' if j%3==0 else None)
                for sg in (-1,1):
                    beam(m,q-u*1.22+v*sg*.47+Z*.03,q+u*1.21+v*sg*.47+Z*.53,.19,.21)
                    at=q+u*.92+v*sg*.57
                    beam(m,at,at+Z*1.42,.12)
                for j in range(7):
                    for slope in (-1,1):
                        x0=-.56+j*.19;x1=x0+slope*.49
                        if -.59<x1<.59:
                            tube(m,q+u*.91+v*x0+Z*.72,q+u*1.0+v*x1+Z*1.30,.026,'rope',5)
                for sg in (-1,1):
                    bale=q+u*1.14+v*sg*.34+Z*.67
                    tube(m,bale-v*.25,bale+v*.25,.31,'cloth',10)
                    for k in (-1,1):ring(m,bale+v*k*.15,u,Z,.32,.32,.031,'rope',10)
                post=q-u*.94+v*.70
                beam(m,post,post+Z*1.83,.13);lantern(m,post+Z*1.99,.78)
                point_light(cols[node],'Arresting bed marker • '+key,post+Z*1.9,73,.28)
            ob=m.object(f'{node:02} • {key} '+('winding drum and ground iron' if launch else 'arresting ramp and net'),
                        cols[node],polish_obstacle=True)
        m=Mesh();p=a.lerp(b,.48 if hi==11 else .57)
        for sg in (-1,1):
            hub=p+u*sg*.54+Z*.18
            for side in (-1,1):
                q=hub+v*.27*side
                tube(m,q,q+v*.045*side,.158,'iron_chain',12,.139)
                tube(m,q+v*.045*side,q+v*.096*side,.073,'bronze',8)
                tube(m,q-Z*.07,p+u*sg*.71+v*side*.19-Z*1.31,.037,'rope',6)
        m.object('Travelling block • '+key,cols[hi],polish_obstacle=True)
