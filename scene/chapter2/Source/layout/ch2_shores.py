"""Snowbank grading, moraine toes, meltwater cobbles and wind-scoured trail shoulders."""
import math
import random
import numpy as np
from mathutils import Vector as V
from ch2_geometry import Mesh,Z
from ch2_sites import BANKS,FORD,TRAILS,SPAN


def polygon_distance(X,Y,poly):
    inside=np.zeros_like(X,dtype=bool)
    distance=np.full_like(X,1.e4)
    for p,q in zip(poly,poly[1:]+poly[:1]):
        dx,dy=q.x-p.x,q.y-p.y
        den=dx*dx+dy*dy
        if den<1e-10:continue
        u=np.clip(((X-p.x)*dx+(Y-p.y)*dy)/den,0,1)
        distance=np.minimum(distance,np.hypot(X-p.x-u*dx,Y-p.y-u*dy))
        if abs(dy)>1e-8:inside^=((p.y>Y)!=(q.y>Y)) & (X < p.x+(Y-p.y)*dx/dy)
    return np.where(inside,-distance,distance)


def canyon_floor(z,d):
    return z-3.4+1.7*np.maximum(d-.45,0)**2


def grade_sites(H,X,Y,noise,nodes,plans,routes):
    from ch2_landscape import blendstep,project
    # Drape an actual continuous alluvial surface through the west valley.
    # Compatible grades blend between nearby paths before the final gravel tread cuts.
    strength=np.zeros_like(H);weighted=np.zeros_like(H);cuts=np.full_like(H,1.e5)
    for key in TRAILS:
        route=routes[key];path=route['path']
        stations=np.linspace(0,path.length,max(3,math.ceil(path.length/1.35)+1))
        sample=[path.at(s) for s in stations]
        seed=key[0]*.57+key[1]*.43
        for i,(p,q) in enumerate(zip(sample,sample[1:])):
            d,z=project(X,Y,p,q)
            shoulder=4.9+1.15*math.sin(stations[i]*.18+seed)+.41*noise
            w=blendstep((shoulder+3.2-d)/4.2)
            weight=w*w
            grade=z-.14-.044*np.minimum(d,5)**1.55+.08*noise
            weighted+=weight*grade;strength+=weight
            cuts=np.minimum(cuts,z-.11+1.2*np.maximum(d-2.55,0)**2)
    bed=np.divide(weighted,strength,out=H.copy(),where=strength>1.e-8)
    influence=np.minimum(1,strength)
    H=H*(1-influence)+bed*influence
    H=np.minimum(H,cuts)
    for n,poly in plans.items():
        if n==21:
            d=polygon_distance(X,Y,poly)
            H=np.minimum(H,canyon_floor(nodes[n].z,d))
            continue
        if n in SPAN or n in (19,23,24):continue
        d=polygon_distance(X,Y,poly);c=nodes[n]
        if n in (6,11,16):
            # Leave air beneath timber knees and the projecting gallery lip.
            H=np.minimum(H,c.z-.62+1.95*np.maximum(d-.40,0)**2)
            continue
        if n in BANKS:
            extent=3.85+.66*noise
            fall=blendstep((extent-d)/3.15)
            bench=c.z-.10-.105*np.maximum(d,0)+.038*np.sin(.8*X+.57*Y)
        else:
            extent=2.45
            fall=blendstep((extent-d)/1.85)
            bench=c.z-(.24 if n in (9,14,17,22,25) else .40)-.22*np.maximum(d,0)
        if n==25:
            # The cave interior and the ice-pillar bases retain the accepted excavation.
            fall*=blendstep((c.y+1.75-Y)/1.65)
        H=H*(1-fall)+bench*fall
    return np.minimum(H,cuts)


def carve_channels(H,X,Y,rivers,noise,routes,plans):
    from ch2_landscape import blendstep,project
    from ch2_routes import width_at
    along=np.full_like(H,1e5);level=np.zeros_like(H)
    for river,width in rivers[:2]:
        for a,b in zip(river.p,river.p[1:]):
            d,z=project(X,Y,a,b)
            w=width*(1+.11*np.sin(.36*X+.31*Y))
            rel=d/w;near=rel<along
            level=np.where(near,z,level);along=np.minimum(along,rel)
    # The channel has a real bed, two raised gravel toes and an irregular wet line.
    # It remains supported even where its tail exits the old deep canyon height field.
    wet=blendstep((2.05-along)/.97)
    profile=level-.68+.74*np.minimum(along,2.15)**1.62+.035*noise
    original=H.copy()
    H=H*(1-wet)+profile*wet
    nearest=np.full_like(H,1e4);survey_z=np.zeros_like(H);outer=np.zeros_like(H)
    # Snow bridges at buried tributaries and gravel sills at the two exposed fords.
    for key in TRAILS:
        route=routes[key];path=route['path']
        stations=np.linspace(0,path.length,max(3,math.ceil(path.length/1.25)+1))
        for s,t in zip(stations,stations[1:]):
            p=path.at(s);q=path.at(t)
            if 8 in key and (p.x+q.x)*.5>-7.5:continue
            d,z=project(X,Y,p,q);half=width_at(route,(s+t)/2)*.5
            ford=key in FORD
            width=half+(.44 if ford else .86+.19*np.sin(.44*X-.21*Y))
            f=blendstep((width+1.65-d)/1.75)
            top=z-(.18 if ford else .115)-(.15 if ford else .08)*np.maximum(d-half,0)
            H=H*(1-f)+np.maximum(H,np.minimum(original,top))*f
            close=d<nearest
            survey_z=np.where(close,z,survey_z);outer=np.where(close,half,outer);nearest=np.minimum(nearest,d)
    for n in BANKS|{9,14,17,18,22}:
        d=polygon_distance(X,Y,plans[n])
        f=blendstep((1.75-d)/1.7)
        H=H*(1-f)+original*f
    # Bedrock underneath the walk follows its nearest surveyed cross section. Adjacent
    # approach segments must not each lower the other one's grade on an uphill stretch.
    weight=blendstep((outer+1.55-nearest)/1.42)
    seat=survey_z-.16-.048*np.maximum(nearest-.80,0)
    graded=H*(1-weight)+seat*weight
    bank=blendstep((nearest-outer-.08)/.70)*(1-blendstep((nearest-outer-1.35)/1.30))
    bank*=blendstep((1.78-along)/.5)*blendstep((level-survey_z+.17)/.26)
    return graded*(1-bank)+np.maximum(graded,level+.22+.035*noise)*bank


def flagstone(m,p,u,v,length,width,lift,rng,materials):
    # Chipped, flat stepping stones with one exposed mineral edge on the downstream side.
    shape=[(-.49,-.27),(-.31,-.50),(.20,-.48),(.51,-.22),(.46,.23),(.17,.50),(-.29,.44),(-.52,.19)]
    top=[p+u*(x*length*rng.uniform(.88,1.1))+v*(y*width*rng.uniform(.88,1.1))+Z*lift for x,y in shape]
    m.face(top,rng.choice(materials))
    for a,b in zip(top,top[1:]+top[:1]):
        m.face([b,a,a-Z*(lift+.085),b-Z*(lift+.085)],'rock_mid')


def dam_stair(routes):
    """West maintenance stair leaves the existing west road at its north kerb."""
    from ch2_routes import width_at
    road=routes[18,22];path=road['path'];s=4.65
    direction=path.side(s)
    if direction.y<0:direction=-direction
    foot=path.at(s)+direction*(width_at(road,s)*.5+1.08)
    direction=V((-.16,.987,0)).normalized()
    return foot,direction,18,.36,(18.36-foot.z)/18


def trail_dressing(key,route,col,ground):
    from ch2_routes import width_at
    from ch2_landscape import rock
    path=route['path'];m=Mesh();shore=Mesh();rng=random.Random(30791+key[0]*71+key[1])
    last=None;starts=[]
    for s in np.linspace(0,path.length,math.ceil(path.length/.48)+1):
        starts.append(len(m.f))
        p=path.at(s);v=path.side(s);u=v.cross(Z)
        half=width_at(route,s)*.5
        if 8 in key and p.x>-7.65:last=None;continue
        t=s/path.length
        row=[]
        for sg in (-1,1):
            spread=(.65+.37*math.sin(.51*s+sg*2+key[1])+.32*rng.random())*min(1,s*.64,(path.length-s)*.64)
            inner=p+v*sg*half;outer=p+v*sg*(half+spread)
            outer.z=ground(outer.x,outer.y)+.016
            if outer.z>p.z+.09:outer.z=p.z+.09
            inner.z-=.012
            row.append((inner,outer))
        if last:
            for j in (0,1):
                a,b=last[j];c,d=row[j]
                if (a-b).length+(c-d).length>.03:shore.face([a,c,d,b],'snow_trail')
        last=row
        if s<.45 or path.length-s<.45:continue
        if key in ((13,18),(18,22)):continue
        ford=(-39,-35.90) if key==(2,5) else (-19.80,-25)
        crossing=key in FORD and math.hypot(p.x-ford[0],p.y-ford[1])<2.6
        if crossing:
            q=p-v*(.60+.10*math.sin(s))+Z*.005
            flagstone(m,q,u,v,rng.uniform(.48,.67),rng.uniform(.80,1.05),.055,rng,('stone_step','ancient_stone','glacier_ice'))
        if not crossing and .6<math.sin(.23*s+key[0]) and int(2*s)%3:
            # Paired toe scuffs disappear under the next drift rather than outlining both verges.
            foot=p+v*(.33*math.sin(.61*s)+(.14 if int(2*s)%2 else -.14))+Z*.016
            m.face([foot-u*.13-v*.055,foot-u*.16+v*.044,foot+u*.085+v*.073,
                    foot+u*.16+v*.021,foot+u*.13-v*.061],'glacial_scree')
        if crossing:
            sg=rng.choice((-1,1))
            q=p+v*sg*rng.uniform(.12,half*.87)
            materials=('ancient_stone','stone_step','glacier_ice') if crossing else ('windcrust','glacial_scree','stone_step')
            flagstone(m,q,u,v,rng.uniform(.43,.88) if crossing else rng.uniform(.21,.61),
                      rng.uniform(.64,1.40) if crossing else rng.uniform(.20,.57),rng.uniform(.025,.071),rng,materials)
        for sg in (-1,1):
            if rng.random()<.59:continue
            q=p+v*sg*(half+rng.uniform(.65,1.63));rad=rng.uniform(.10,.34)
            q.z=ground(q.x,q.y)-.095
            rock(m,q,(rad*1.36,rad,rad*rng.uniform(.44,.88)),rng,'cliff_granite','snow_drift')
    suffix='%02d_%02d'%key
    shore.object('Drift shoulders.'+suffix,col,role='trail_verge')
    ob=m.object('Glacial cobbles.'+suffix,col,polish_obstacle=True)
    if ob:
        stations=np.repeat(np.arange(len(starts),dtype='i'),np.diff(starts+[len(m.f)]))
        ob.data.attributes.new('fitting_station','INT','FACE').data.foreach_set('value',stations)


def dress_shoals(land,col):
    from ch2_landscape import rock
    rng=random.Random(49673)
    for i,(river,width) in enumerate(land.rivers[:2]):
        m=Mesh()
        for j in range(math.ceil(river.length*7)):
            s=rng.uniform(.15,river.length-.15);p=river.at(s);v=river.side(s)
            q=p+v*rng.choice((-1,1))*rng.uniform(.70,2.05)*width
            z=land.ground(q.x,q.y);radius=rng.uniform(.13,.68)*(1.4 if j%12==0 else 1)
            if not p.z-.55<z<p.z+1.5:continue
            q.z=z-radius*.24
            if not land.room_for(q,radius*1.24,q.z-.1,q.z+radius):continue
            rock(m,q,(radius*1.25,radius,radius*rng.uniform(.37,.75)),rng,
                 'cliff_granite','snow_drift' if j%4 else 'glacier_ice')
        m.object('Alluvial shingle • '+('falls to the bridge' if i==0 else 'sluice to the ford'),col,polish_obstacle=True)


def furnish_parcels(nodes,plans,routes,cols,land):
    from ch2_geometry import box,block,beam
    from ch2_landscape import rock,fir_boughs
    for n in sorted(BANKS|{3,9,14,17,18,20,22,25}):
        c=nodes[n];col=cols[n];m=Mesh();edge_mesh=Mesh();rng=random.Random(85412+n)
        poly=plans[n]
        portals=[r[n][0] for key,r in routes.items() if n in key]
        if n in BANKS or n==25:
            for a,b in zip(poly,poly[1:]+poly[:1]):
                if any(((a+b)*.5-p).length<.02 for p in portals):continue
                u=b-a;L=u.length
                if L<.04:continue
                u.normalize();out=u.cross(Z);last=None
                for i in range(max(2,math.ceil(L/.57))+1):
                    t=i/max(2,math.ceil(L/.57));p=a.lerp(b,t)
                    spread=(1.15+.57*math.sin(.53*p.x+.73*p.y)+rng.uniform(-.18,.26))
                    q=p+out*spread
                    q.z=min(p.z-.035,land.ground(q.x,q.y)+.012)
                    mid=p.lerp(q,.49);mid.z=min(p.z-.012,land.ground(mid.x,mid.y)+.048)
                    row=(p-Z*.012,mid,q)
                    if last:
                        for j in (0,1):
                            edge_mesh.face([last[j],row[j],row[j+1],last[j+1]],
                                           'glacial_scree' if n==25 and j==0 else 'snow_trail' if j==0 else 'windcrust')
                    last=row
                    if i%2:continue
                    rad=rng.uniform(.13,.56);base=q+out*rng.uniform(.1,.65)
                    base.z=land.ground(base.x,base.y)-rad*.22
                    if land.room_for(base,rad*1.34,base.z-.12,base.z+rad):
                        rock(m,base,(rad*1.32,rad,rad*.57),rng,'glacier_ice' if n in (2,10) else 'cliff_granite','snow_drift')
            # Flat, overlapping alluvial bars feather into the adjoining paths.
            if n in BANKS:
                for j in range(23):
                    a=rng.uniform(-3.8,3.5);b=rng.uniform(-2.9,2.6);p=c+V((a,b,.003))
                    if polygon_distance(np.array(p.x),np.array(p.y),poly)>-.14:continue
                    angle=.51+.15*math.sin(b+n);u=V((math.cos(angle),math.sin(angle),0))
                    if n==10 and j%3==0:
                        q=p+u*rng.uniform(.41,.96);v=Z.cross(u)
                        m.face([p,q+v*.04,q+u*.53+v*.15,q-v*.06],'ice_deep')
                    else:
                        flagstone(m,p,u,Z.cross(u),rng.uniform(.24,.58),rng.uniform(.12,.35),.019,rng,
                                  ('glacier_ice','windcrust') if n in (2,10) else ('windcrust','glacial_scree'))
        if n==22:
            # Limestone plinth and a three-riser stair underneath the ruined northern arcade.
            for j in range(3):
                p=c+V((-2.0,3.58+j*.24,.13+j*.24))
                box(m,p,(7.45-j*.42,3.88-j*.43,.26),'ancient_stone',top='stone_step')
                for x in (-4.52,-3.01,-1.50,.01):
                    q=c+V((x,1.68+j*.46,.26+j*.24))
                    box(m,q,(.94,.22,.055),'windcrust')
        elif n==18:
            foot,u,count,depth,rise=dam_stair(routes);cross=Z.cross(u);yaw=math.atan2(u.y,u.x)
            from ch2_routes import width_at
            import bpy
            apron=Mesh();road=routes[18,22];path=road['path'];deck=bpy.data.objects['Road.18_22']
            last=None
            for off in np.linspace(-1.26,1.26,17):
                s=4.65+off;side=path.side(s)
                if side.y<0:side=-side
                inner=path.at(s)+side*(width_at(road,s)*.5)
                hit=deck.ray_cast(inner+Z*1.0,-Z,distance=2.)
                if not hit[0]:
                    hit=deck.ray_cast(inner-side*.012+Z,-Z,distance=2.)
                if hit[0]:inner.z=hit[1].z
                outer=foot+cross*off
                if last:
                    pts=[last[0],inner,outer,last[1]]
                    if (pts[1]-pts[0]).cross(pts[2]-pts[0]).z<0:pts.reverse()
                    apron.face(pts,'stone_step')
                last=(inner,outer)
            apron.object('18 • west stair landing',col,role='winter_access',node_number=18)
            for j in range(count):
                tread_depth=depth+(.48 if j==count-1 else 0.)
                p=foot+u*(j*depth+tread_depth*.5);top=foot.z+(j+1)*rise
                low=min(top-.24,land.ground(p.x,p.y)-.12)
                box(m,V((p.x,p.y,(top+low)/2)),(tread_depth,2.52,top-low),'fortress_stone',yaw,top='stone_step')
            for sg in (-1,1):
                a=foot+cross*(sg*1.38)+Z*.75
                beam(m,a,a+u*(count*depth)+Z*(count*rise),.13,.14,'cliff_timber')
                end=a+u*(count*depth)+Z*(count*rise)
                beam(m,end,end+u*.48,.13,.14,'cliff_timber')
        elif n in (3,9,14,20):
            # Interrupted curb/coping on closed sides, always outside the walking envelopes.
            for a,b in zip(poly,poly[1:]+poly[:1]):
                length=(b-a).length
                if length<1.05 or any(((a+b)*.5-p).length<.06 for p in portals):continue
                u=(b-a).normalized();v=u.cross(Z);count=max(1,round(length/.82))
                for j in range(count):
                    at=a.lerp(b,(j+.5)/count)+v*.24;h=.40 if n in (9,14,20) else .22
                    if not land.room_for(at,.56,at.z-.09,at.z+h):continue
                    box(m,at+Z*h*.4,(length/count*.91,.49,h),'ancient_stone' if n==3 else 'fortress_stone',
                        math.atan2(u.y,u.x),top='windcrust')
            if n==20:
                for x in (-2.85,2.85):
                    for j in range(8):
                        p=c+V((x,-1.70+j*.57,.012))
                        box(m,p,(.135,.49,.02),'lightstone')
        elif n==17:
            for j in range(34):
                p=c+V((rng.uniform(-2.9,7.35),rng.uniform(-2.45,10.0),.012))
                flagstone(m,p,V((1,0,0)),V((0,1,0)),rng.uniform(.33,.76),rng.uniform(.12,.33),.014,rng,
                          ('glacial_scree','ancient_stone','windcrust'))
        edge_mesh.object(f'{n:02} • snow lips and sloping shingle margins',col,role='bank_transition')
        m.object(f'{n:02} • river gravel, coursing and site dress',col,polish_obstacle=True)
    groves=Mesh();rng=random.Random(17287)
    for key in sorted(TRAILS):
        route=routes[key];path=route['path']
        for s in np.arange(3.2,path.length-2,5.8):
            v=path.side(s)*rng.choice((-1,1));pos=path.at(s)+v*rng.uniform(3.13,4.6)
            z=land.ground(pos.x,pos.y);pos.z=z-.10;h=rng.uniform(1.5,3.65)
            if not path.at(s).z-1.35<z<path.at(s).z+.9 or land.wet_bank(pos.x,pos.y,z):continue
            if land.room_for(pos,h*.29,pos.z,pos.z+h):fir_boughs(groves,pos,h,rng)
    groves.object('Alluvial banks • small fir stands beside the snow tracks',land.terrain_collection,polish_obstacle=True)

def meltwater(land,water,ice):
    """Shoreline is the intersection of the water table and the finished terrain.
    Clip in world XY so short bends never fold the current over its own banks.
    """
    from ch2_landscape import project,ice_raft
    step=.38
    xs=np.arange(-61,32,step);ys=np.arange(-84,34,step)
    X,Y=np.meshgrid(xs,ys)
    dist=np.full_like(X,1.e5);level=np.zeros_like(X)
    for path,width in land.rivers[:2]:
        for a,b in zip(path.p,path.p[1:]):
            d,z=project(X,Y,a,b)
            rel=d/(width*(1+.11*np.sin(.36*X+.31*Y)))
            mask=rel<dist;level=np.where(mask,z,level);dist=np.minimum(dist,rel)
    fx=(X-land.x[0])/land.dx;fy=(Y-land.y[0])/land.dx
    i=fx.astype('i');j=fy.astype('i');a=fx-i;b=fy-j;h=land.h
    ground=np.where(b<=a,h[j,i]*(1-a)+h[j,i+1]*(a-b)+h[j+1,i+1]*b,
                    h[j,i]*(1-b)+h[j+1,i+1]*a+h[j+1,i]*(b-a))
    ripple=.012*np.sin(.98*X+.66*Y)+.008*np.sin(2.13*Y-.88*X)
    z=level+ripple
    depth=np.minimum(z-ground,(1.45-dist)*1.8)
    # A low strand behind its moraine can sit below river level. The wet side stops at
    # the moraine crest, including at transitions between two surveyed path samples.
    from ch2_routes import width_at
    for key in TRAILS:
        route=land.routes[key];path=route['path']
        stations=np.linspace(0,path.length,max(3,math.ceil(path.length/.9)+1))
        for start,end in zip(stations,stations[1:]):
            d,deck=project(X,Y,path.at(start),path.at(end))
            forbidden=np.maximum(d-width_at(route,(start+end)/2)*.5-.60,(deck-z-.07)*4)
            depth=np.minimum(depth,forbidden)
    # The upstream water table ends before the masonry. Separate outlets below
    # the arches carry the downstream water and ice.
    dam=land.nodes[18]
    depth=np.minimum(depth,np.maximum(abs(X-dam.x)-7.14,abs(Y-dam.y-5.70)-1.50))
    for n in BANKS|{9,14}:
        dry=polygon_distance(X,Y,land.parcel_plans[n])
        depth=np.minimum(depth,np.maximum(dry-.42,(land.nodes[n].z-z-.075)*4))
    active=(depth[:-1,:-1]>0)|(depth[1:,:-1]>0)|(depth[:-1,1:]>0)|(depth[1:,1:]>0)
    for j,i in zip(*np.where(active)):
        cell=[(j,i),(j,i+1),(j+1,i+1),(j+1,i)]
        for corners in ((0,1,2),(0,2,3)):
            tri=[cell[k] for k in corners]
            previous=tri[-1];out=[]
            def point(k):return V((X[k],Y[k],z[k]))
            for k in tri:
                left=depth[previous];right=depth[k]
                if (left>0)!=(right>0):out.append(point(previous).lerp(point(k),float(left/(left-right))))
                if right>0:out.append(point(k))
                previous=k
            if len(out)>2:water.face(out,'glacier_water')
    def wet(p,clearance):
        i=round((p.x-xs[0])/step);j=round((p.y-ys[0])/step)
        return 0<=j<len(ys) and 0<=i<len(xs) and depth[j,i]>clearance
    def water_skin(p):
        xx=(p.x-xs[0])/step;yy=(p.y-ys[0])/step;i=int(xx);j=int(yy);a=xx-i;b=yy-j
        if b<=a:p.z=z[j,i]*(1-a)+z[j,i+1]*(a-b)+z[j+1,i+1]*b
        else:p.z=z[j,i]*(1-b)+z[j+1,i+1]*a+z[j+1,i]*(b-a)
        p.z+=.042
        return p
    r=random.Random(60914)
    for path,width in land.rivers[:2]:
        for _ in range(round(path.length*1.15)):
            s=r.uniform(.18,path.length-.18);v=path.side(s);u=v.cross(Z)
            q=path.at(s)+v*r.uniform(-width*.86,width*.86)
            length=r.uniform(.24,1.10);w=r.uniform(.16,.49)
            if not all(wet(q+d,.08) for d in (u*length,-u*length,v*w,-v*w)):continue
            if r.random()<.43 and land.road_distance(q.x,q.y)>6:
                ice_raft(ice,q+Z*.015,length,w,r.uniform(.075,.27),r)
            else:
                wake=u*min(.52,length)
                water.face([water_skin(p) for p in (q-wake-v*.011,q-wake*.78+v*.018,
                    q+wake+v*.006,q+wake*.72-v*.018)],'foam')


def geomorphic_details(nodes,cols,land):
    from ch2_landscape import rock,ice_raft
    r=random.Random(52291)
    # A frost-split erratic and two buried companion blocks give the boulder bar its mass.
    m=Mesh();c=nodes[4]
    for x,y,a,b,h in ((3.77,4.48,1.83,1.24,2.48),(5.83,3.28,1.33,1.05,1.49),
                      (2.04,4.94,.89,1.22,1.08),(3.94,6.44,.74,.78,.65)):
        p=c+V((x,y,0));p.z=land.ground(p.x,p.y)-.25
        rock(m,p,(a,b,h),r,'cliff_granite','snow_drift')
        for k in range(3):
            q=p+V((a*(.42-.33*k),-b*.73,h*(.30+k*.13)))
            m.face([q,q+V((.29,-.015,.08)),q+V((.73,.012,.17)),q+V((.30,-.013,.04))],'rock_light')
    m.object('04 • glacial erratics with split faces and perched snow',cols[4],polish_obstacle=True)
    for n in (2,10):
        c=nodes[n];m=Mesh()
        # Fallen plates are grounded on the beach. Flat exposed ice between them is traversable.
        for j in range(23 if n==2 else 15):
            t=j/22
            x,y=((-4.1+7.6*t,2.42+.94*math.sin(5*t)+r.uniform(-.57,.57)) if n==2 else
                 (-3.7+6.1*t,-1.85+.66*math.sin(6*t)+r.uniform(-.4,.4)))
            q=c+V((x,y,.015));base=land.ground(q.x,q.y)
            support=c.z if polygon_distance(np.array(q.x),np.array(q.y),land.parcel_plans[n])<=0 else base
            q.z=support+.013;span=r.uniform(.35,.84);w=r.uniform(.24,.57)
            raised=land.room_for(q,span,q.z,q.z+.45)
            ice_raft(m,q,span,w,r.uniform(.14,.40) if raised else .052,r)
        if n==10:
            for width,pts in ((.145,[(-3.82,.24),(-2.86,-.14),(-2.20,.24),(-1.51,.18),(-.71,.72),(.15,.62),(1.77,1.42),(2.82,1.52)]),
                              (.086,[(-1.51,.18),(-1.11,-.36),(-.49,-.70),(-.36,-1.34),(.32,-1.72)]),
                              (.072,[(.15,.62),(.27,1.34),(.61,1.77),(.79,2.14)])):
                for (x,y),(xx,yy) in zip(pts,pts[1:]):
                    p=c+V((x,y,.032));q=c+V((xx,yy,.032));v=Z.cross((q-p).normalized())
                    m.face([p-v*width,q-v*width*.61,q+v*width*.53,p+v*width*.79],'ice_deep')
                    m.face([p+v*width*.79,q+v*width*.53,q+v*width*1.03,p+v*width*1.18],'icicle_crystal')
        m.object(f'{n:02} • stranded ice sheets and frost fractures',cols[n],polish_obstacle=True)
