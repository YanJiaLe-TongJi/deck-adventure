"""Build the winter verges and fit real light sockets before the five world-space partitions."""
import math
import random

import bpy
import numpy as np
from mathutils import Vector as V

from ch2_geometry import Mesh, Z, beam, box, tube, brazier, lantern, point_light
from ch2_stream_mesh import Packet
from ch2_uv import paint_uvs, values


def card(mesh, foot, side, height, material):
    a,b=foot-side,foot+side
    mesh.face((a,b,b+Z*height,a+Z*height),material,[(0,0),(1,0),(1,1),(0,1)])


def cross(mesh,p,w,h,angle,material):
    side=V((math.cos(angle),math.sin(angle),0))*w*.5
    for v in (side,Z.cross(side)):
        card(mesh,p,v,h,material)


def ford_courses(scene,routes):
    from ch2_landscape_lod import replace_mesh
    from ch2_routes import width_at
    for key,at in [((2,5),(-39,-35.9)),((4,9),(-19.8,-25))]:
        road=routes[key];path=road['path'];rng=random.Random(507+key[0])
        distances=np.arange(0,path.length,.06)
        s0=min(distances,key=lambda s:math.hypot(path.at(s).x-at[0],path.at(s).y-at[1]))
        old=scene.objects['Glacial cobbles.%02d_%02d'%key];packet=Packet.read(old.data)
        near=np.linalg.norm(packet.centers()[:,:2]-at,axis=1)<3.25
        stations=packet.attrs['fitting_station']
        keep=~np.isin(stations,np.unique(stations[near]))
        if keep.any():replace_mesh(old,packet.select(keep),False)
        else:bpy.data.objects.remove(old,do_unlink=True)
        m=Mesh()
        for j in range(8):
            s=s0+(j-3.5)*.62
            if not .36<s<path.length-.36:continue
            u=path.side(s).cross(Z);v=path.side(s);half=width_at(road,s)*.5
            seam=rng.uniform(-.30,.30)
            for left,right in ((-half+.035,seam-.033),(seam+.033,half-.035)):
                p=path.at(s)+v*((left+right)*.5);w=(right-left)*.5;d=.296
                grade=(path.at(s+.1).z-path.at(s-.1).z)/.2
                shape=[(-d+.08,-w),(d-.07,-w),(d,-w+.09),(d,w-.08),
                       (d-.10,w),(-d+.09,w),(-d,w-.11),(-d,-w+.075)]
                top=[p+u*dx+v*dy+Z*(.073+grade*dx) for dx,dy in shape]
                m.face(top,'shore_ice')
                for a,b in zip(top,top[1:]+top[:1]):m.face([b,a,a-Z*.33,b-Z*.33],'glacier_ice')
        zone=key[1];col=bpy.data.collections[f'{zone:02} • finish']
        ob=m.object('Ford ice.%02d_%02d'%key,col,role='ford_treads',from_node=key[0],to_node=key[1])
        paint_uvs(ob)


def refine_deck(ob):
    """Divide broad top faces in their actual plane; UVs interpolate on the original face."""
    groups=[g.name for g in ob.vertex_groups]
    p=Packet.read(ob.data);m=Mesh()
    for i,start in enumerate(p.starts):
        corners=np.arange(start,start+p.sizes[i])
        co=p.co[p.loops[corners]];uv=p.uv[corners];material=p.slots[p.mat[i]]
        if ob.data.polygons[i].normal.z<.26 or len(co)<3:
            m.face(co,material,uv);continue
        if len(co)==4 and ob.get('role')=='road':
            # Both sides of each board or stone course share the same cross-section.
            pairs=((0,1),(3,2)) if np.linalg.norm(co[0]-co[1])<np.linalg.norm(co[0]-co[3]) else ((0,3),(1,2))
            a,b=pairs[0];d,c=pairs[1]
            count=max(1,math.ceil(max(np.linalg.norm(co[a]-co[d]),np.linalg.norm(co[b]-co[c]))/.92))
            if count%2==0:count+=1
            for j in range(count):
                lo,hi=j/count,(j+1)/count
                def strip(q):
                    return [q[a]+(q[d]-q[a])*lo,q[b]+(q[c]-q[b])*lo,
                            q[b]+(q[c]-q[b])*hi,q[a]+(q[d]-q[a])*hi]
                points=strip(co);tex=strip(uv)
                if a==0 and b==3:points.reverse();tex.reverse()
                m.face(points,material,tex)
            continue
        # The aprons include sub-micron splay faces. Keep their original endpoints.
        if ob.get('role')!='junction' or ob.data.polygons[i].area<.008:
            m.face(co,material,uv);continue
        polygons=[(co[[0,k,k+1]],uv[[0,k,k+1]]) for k in range(1,len(co)-1)]
        while polygons:
            q,v=polygons.pop()
            lengths=np.linalg.norm(q-np.roll(q,-1,axis=0),axis=1)
            a=int(np.argmax(lengths));b=(a+1)%3;c=(a+2)%3
            if lengths[a]<=1.85:
                m.face(q,material,v);continue
            mid=(q[a]+q[b])*.5;mt=(v[a]+v[b])*.5
            polygons.extend([(np.array((q[a],mid,q[c])),np.array((v[a],mt,v[c]))),
                             (np.array((mid,q[b],q[c])),np.array((mt,v[b],v[c])))])
    new=m.object('Fine courses',ob.users_collection[0])
    old=ob.data;ob.data=new.data;bpy.data.objects.remove(new,do_unlink=True);bpy.data.meshes.remove(old)
    if ob.get('role')=='road':
        # At the inside of a level switchback the offset edge can reverse
        # its winding. Those triangles form the top of the turning landing.
        from ch2_coplanar import triangles,rewrite
        q=triangles(ob.data);normal=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0])
        flipped=np.flatnonzero(normal[:,2]<-.18*np.linalg.norm(normal,axis=1))
        if len(flipped):
            reverse=np.array([[0.,0.],[0.,1.],[1.,0.]])
            rewrite(ob,{int(i):[reverse] for i in flipped})
    for name in groups:
        group=ob.vertex_groups.get(name) or ob.vertex_groups.new(name=name)
        group.add(list(range(len(ob.data.vertices))),1.,'REPLACE')


def verges(scene,nodes,pads,routes,ground):
    """Interrupted roadside furnishings stop before the measured mouths of every junction."""
    from ch2_landmarks import freight
    from ch2_routes import width_at
    from ch2_sites import BANKS
    ford_courses(scene,routes)
    lane_samples=[]
    for o in scene.objects:
        if o.get('role')=='survey':
            co=values(o.data.vertices,'co',3,'f');w=values(o.data.attributes['paved_width_m'].data,'value',1,'f')
            for a,b,half in zip(co,co[1:],np.maximum(w[:-1],w[1:])*.5):
                for t in np.linspace(0,1,math.ceil(np.linalg.norm(b-a)/.36)+1):
                    lane_samples.append((*tuple(a+t*(b-a)),half))
    lanes=np.asarray(lane_samples)
    def clear(p,r,h=1.4):
        hood=(abs(lanes[:,0]-p.x)<r+2.4)&(abs(lanes[:,1]-p.y)<r+2.4)&(lanes[:,2]+2.30>p.z)&(lanes[:,2]-.14<p.z+h)
        s=lanes[hood]
        return not np.any(np.hypot(s[:,0]-p.x,s[:,1]-p.y)<s[:,3]*.91+r)
    def bed(p):
        hit=ground.ray_cast((p.x,p.y,120),(0,0,-1),260)[0]
        return hit.z if hit is not None else -100
    for n,c in nodes.items():
        col=bpy.data.collections[f'{n:02} • finish']
        rng=random.Random(3104+n);green=Mesh();wood=Mesh();ice=Mesh();supply=Mesh();fringe=Mesh()
        clumps=random.Random(8159+n)
        portals=[r[n][0] for k,r in routes.items() if n in k]
        edges=[]
        for a,b in zip(pads[n],pads[n][1:]+pads[n][:1]):
            d=b-a;L=d.length
            if L<.58 or any(((a+b)*.5-p).length<.08 for p in portals):continue
            u=d.normalized();v=u.cross(Z)
            edges.append((a,b,u,v,L))
        if not edges:raise ValueError(f'No verge at station {n}')
        shoulders=[]
        for a,b,u,v,L in edges:shoulders.append((a,b,u,v,L,True))
        for key,r in routes.items():
            if n not in key:continue
            path=r['path'];sgn=1 if key[0]==n else -1
            for sign in (-1,1):
                for start in (1.1,3.8,6.5):
                    if path.length<start+3:continue
                    s=start if sgn==1 else path.length-start
                    t=s+sgn*2.5;side=path.side(s)*sign
                    a=path.at(s)+side*width_at(r,s)*.5
                    b=path.at(t)+path.side(t)*sign*width_at(r,t)*.5
                    shoulders.append((a,b,(b-a).normalized(),side,(b-a).length,False))
        # A physical access stair on low banks descends into the shore, with contiguous top treads.
        stair_center=None
        if n in BANKS|{8,18,21}:
            choices=[]
            for a,b,u,v,L in edges:
                if L<1.28:continue
                for t in (.35,.5,.65):
                    if min(t,1-t)*L<.62:continue
                    p=a.lerp(b,t);end=p+v*1.8;dz=bed(end)-p.z
                    if not -2.4<dz<.32 or not clear(end,.67,.6):continue
                    rise=-.10 if dz<-.42 else .10
                    good=True
                    for j in range(5):
                        for lateral in (-.41,0,.41):
                            q=p+v*(j*.47-.08)+u*lateral;q.z+=max(0,j-1)*rise
                            if bed(q)>q.z+.018 or scene.ray_cast(bpy.context.evaluated_depsgraph_get(),q+Z*.16,Z,distance=1.67)[0]:
                                good=False;break
                        if not good:break
                    if good:choices.append((abs(dz+.48),p,u,v,rise))
            if choices:
                _,p,u,v,rise=min(choices,key=lambda q:q[0]);stair_center=p
                # Excavate loose shingle and its buried sides from the new stair footprint.
                shingle=scene.objects.get(f'{n:02} • river gravel, coursing and site dress') if n in BANKS else None
                if shingle:
                    from ch2_landscape_lod import replace_mesh
                    packet=Packet.read(shingle.data);xyz=packet.co-np.asarray(p)
                    mask=(abs(xyz@np.asarray(u))<1.0)&(xyz@np.asarray(v)>-.35)&(xyz@np.asarray(v)<2.34)
                    if mask.any():
                        # Grow through vertex-connected faces to remove complete pebbles.
                        while True:
                            faces=np.logical_or.reduceat(mask[packet.loops],packet.starts)
                            extended=mask.copy();extended[packet.loops[np.repeat(faces,packet.sizes)]]=True
                            if np.array_equal(mask,extended):break
                            mask=extended
                        if faces.any() and not faces.all():replace_mesh(shingle,packet.select(~faces),False)
                for j in range(4):
                    inn=p+v*(j*.48);out=inn+v*.48
                    z=p.z+rise*j
                    corners=[inn-u*.65,out-u*.65,out+u*.65,inn+u*.65]
                    for q in corners:q.z=z
                    if (corners[1]-corners[0]).cross(corners[2]-corners[0]).z<0:corners.reverse()
                    ice.face(corners,'shore_ice')
                    for q,s in zip(corners,corners[1:]+corners[:1]):
                        ice.face((s,q,V((q.x,q.y,min(z-.28,bed(q)-.05))),V((s.x,s.y,min(z-.28,bed(s)-.05)))),'glacier_ice')
        runs=0;stands=[]
        for ix,(a,b,u,v,L,parcel) in enumerate(shoulders):
            upright=V((u.x,u.y,0)).normalized();angle=math.atan2(u.y,u.x)
            midpoint=(a+b)*.5
            if stair_center is not None and (midpoint-stair_center).length<1.3:continue
            if parcel or (ix+n)%3!=0:
                count=max(1,round(L/.71))
                for j in range(count):
                    at=a.lerp(b,(j+.5)/count)+v*.17
                    if not clear(at,.16,.23):continue
                    # Deck-edge coping is socketed directly into its fascia. Soil takes the lower bed.
                    at.z=max(at.z-.14,min(at.z+.06,bed(at)))
                    box(wood,at+Z*.07,(L/count*.94,.30,.19),'ancient_stone',angle,top='snow_cobble')
            if L>=1.45 and (parcel or ix%3==1):
                ends=[a.lerp(b,t)+v*.68 for t in (.13,.87)]
                for q in ends:q.z=bed(q)
                if all(abs(q.z-midpoint.z)<.95 and clear(q,.17) for q in ends):
                    for q in ends:beam(wood,q-Z*.09,q+Z*.83,.135,.14)
                    for h in (.30,.69):beam(wood,ends[0]+Z*h,ends[1]+Z*(h+.035),.09,.11)
                    runs+=1
            for j in range(max(2,round(L*(2.4 if n in (1,5) else 1.30)))):
                at=a.lerp(b,rng.random())+v*rng.uniform(.44,3.55)
                at.z=bed(at)
                if abs(at.z-midpoint.z)>1.85 or not clear(at,.27,.6):continue
                shrub=rng.random()<.17;h=rng.uniform(.53,.89) if shrub else rng.uniform(.34,.66)
                cross(green,at-Z*.015,h*(1.42 if shrub else 1.18),h,rng.random()*math.pi,'snow_shrub' if shrub else 'frost_grass')
                if clumps.random()<(.67 if n in (1,5) else .29):
                    for _ in range(clumps.randint(2,4)):
                        root=at+upright*clumps.uniform(-.54,.54)+v*clumps.uniform(-.27,.46);root.z=bed(root)
                        if abs(root.z-at.z)>.32 or not clear(root,.20,.5):continue
                        blade=clumps.uniform(.24,.49)
                        cross(green,root-Z*.014,blade*1.25,blade,clumps.random()*math.pi,'frost_grass')
            if not parcel:continue
            at=midpoint+v*1.22;at.z=bed(at)
            if abs(at.z-c.z)<1.16 and clear(at,.65,2.5):
                stands.append((at,u,v))
        # Every station has a physical light. A narrow hanging bracket replaces a ground footing
        # on the suspended bridges and high timber galleries.
        if stands:
            # Prefer a foreground flank, clear of a stair and outside the walking envelope.
            p,u,v=min(stands,key=lambda q:q[0].y+.12*abs(q[0].x-c.x))
            brazier(supply,p-Z*.04,.72 if n in (1,5) else .58)
            for q,u,v in stands:
                if (q-p).length<1.66:continue
                yaw=math.atan2(u.y,u.x)
                if n%3==0:
                    for j in range(4):
                        mid=q+v*((j%3-1)*.23)+Z*(.13+.195*(j==3))
                        tube(supply,mid-u*.55,mid+u*.55,.135,'cliff_timber',6)
                elif n%3==1:freight(supply,q,.64)
                else:
                    for sign in (-1,1):
                        foot=q+v*.37*sign;beam(supply,foot-u*.84+Z*.09,foot+u*.66+Z*.09,.10,.16)
                        beam(supply,foot+u*.64+Z*.09,foot+u*.90+Z*.34,.10,.13)
                    box(supply,q+Z*.26,(1.38,.86,.15),'cliff_timber',yaw,top='windcrust')
                    box(supply,q-u*.12+Z*.49,(.73,.57,.34),'cliff_timber',yaw)
                break
        else:
            a,b,u,v,L=max(edges,key=lambda e:(clear((e[0]+e[1])*.5+e[3]*.42,.10),e[4]))
            p=(a+b)*.5+v*.12
            beam(supply,p-Z*.25,p+Z*2.05,.13,.15)
            beam(supply,p+Z*1.98,p+v*.59+Z*1.90,.10,.12)
            lantern(supply,p+v*.47+Z*1.63,.81)
            # Tufts in snow pockets at the foot of the bridge rail.
            for t in (.19,.39,.62,.83):
                at=a.lerp(b,t)-v*.13
                if clear(at,.13,.38):cross(green,at,.42,.33,rng.random()*math.pi,'frost_grass')
        if not runs:
            choices=[e for e in edges if clear((e[0]+e[1])*.5+e[3]*.43,.18) and
                     (stair_center is None or ((e[0]+e[1])*.5-stair_center).length>1.5)]
            if choices:
                a,b,u,v,L=max(choices,key=lambda e:e[4]);mid=(a+b)*.5+v*.20
                ends=[mid+u*s*min(1.15,L*.36) for s in (-1,1)]
                for q in ends:beam(wood,q-Z*.32,q+Z*.75,.14,.16)
                for h in (.31,.66):beam(wood,ends[0]+Z*h,ends[1]+Z*h,.11,.10)
                runs=1
        for key,r in routes.items():
            if key[0]!=n or r['kind'] not in ('viaduct','suspension','trestle'):continue
            path=r['path']
            for s in np.arange(1.3,path.length-1,2.75):
                p=path.at(s);v=path.side(s);u=v.cross(Z)
                if bed(p)>p.z-1.6:continue
                for sign in (-1,1):
                    top=p+v*sign*(width_at(r,s)*.5+.025)-Z*.26
                    card(fringe,top-Z*.56,u*.54,.56,'icicle_fringe')
        if n==5:
            road=routes[2,5];path=road['path'];choices=[]
            for s in np.arange(0,path.length,.25):
                p=path.at(s)
                if not -34.95<p.y<-32.8:continue
                for sg in (-1,1):
                    q=p+path.side(s)*sg*(width_at(road,s)*.5+.91);q.z=bed(q)
                    if abs(q.z-p.z)<.66 and clear(q,.54):
                        choices.append(((q.x+38.65)**2+(q.y+33.3)**2,q,path.side(s)*sg))
            if choices:
                _,q,v=min(choices,key=lambda item:item[0]);brazier(supply,q-Z*.05,.63)
                for k in range(8):
                    root=q+v*rng.uniform(.54,1.43)+Z.cross(v)*rng.uniform(-1.1,1.1);root.z=bed(root)
                    if abs(root.z-q.z)<.5:cross(green,root,.62,.53,k*.56,'frost_grass')
        green.object(f'{n:02} • winter grass and snowberry',col,role='winter_plants',station=n)
        wood.object(f'{n:02} • snow coping and timber rails',col,role='verge_furniture',station=n,rail_runs=runs)
        supply.object(f'{n:02} • winter supply cache',col,role='verge_furniture',station=n)
        ice.object(f'{n:02} • blue ice shore stair',col,role='winter_steps',node_number=n)
        fringe.object(f'{n:02} • ice below bridge fascia',col,role='icicle_cards')
    # Ice fringes hang from actual roof and cave mesh edges with overhead clearance.
    for n in (5,7,11,13,17,19,23,24,25):
        col=bpy.data.collections[f'{n:02} • finish'];m=Mesh();anchors=[]
        for ob in list(scene.objects):
            if ob.type!='MESH' or not ob.name.startswith(f'{n:02} '):continue
            if not (ob.get('trifort_part')=='roof' or ob.name.endswith('landmark fabric') or 'tent' in ob.name):continue
            frame=ob.matrix_world
            for f in ob.data.polygons:
                if len(anchors)>=16:break
                for i,j in f.edge_keys:
                    p,q=[frame@ob.data.vertices[k].co for k in (i,j)];mid=(p+q)*.5
                    L=(q-p).length
                    if not .85<L<6 or abs(p.z-q.z)>.10 or mid.z<nodes[n].z+2.8:continue
                    if any((old-mid).length<.94 for old in anchors):continue
                    anchors.append(mid);card(m,mid-Z*.41,(q-p).normalized()*min(.71,L*.46),.41,'icicle_fringe')
                    break
        m.object(f'{n:02} • eaves and cave ice',col,role='icicle_cards')


def light_fixtures(scene,nodes):
    """Read the glass boxes and flame sockets from the authored solids, including the linked vaults."""
    from ch2_landscape_lod import replace_mesh
    fixtures=[]
    for ob in list(scene.objects):
        if ob.type!='MESH' or not ob.data.polygons:continue
        slots=[m.name for m in ob.data.materials]
        if not ({'window','ember'}&set(slots)):continue
        packet=Packet.read(ob.data);names=np.asarray(slots)[packet.mat];keep=np.ones(len(names),bool)
        framed=Mesh();world=ob.matrix_world;collection=ob.users_collection[0]
        number=int(collection.name[:2]) if collection.name[:2].isdigit() else None
        def site(p):
            return number or min(nodes,key=lambda n:(nodes[n]-p).length)
        def verts(i):
            start=packet.starts[i];return packet.co[packet.loops[start:start+packet.sizes[i]]]
        # One original flame is four pairs of capped, six-sided tapered tubes.
        for i in np.flatnonzero((names=='ember') & np.r_[True,names[1:]!=names[:-1]]):
            if i+64>len(names) or not all(np.all(names[i+k:i+k+16]==mat) for k,mat in ((0,'ember'),(16,'fire'),(32,'fire'),(48,'heart'))):continue
            base=V(verts(i+6).mean(axis=0));base=world@base
            top=world@V(verts(i+15).mean(axis=0));h=top.z-base.z
            cross(framed,base-Z*.015,h*.95,h*1.08,.21,'fire_strip')
            zone=site(base);kind=('gallery_hearth' if zone==11 and 'landmark fabric' in ob.name else
                'wall_torch' if ob.get('trifort_part') and h<.65 else 'campfire' if 'campfire' in ob.name else 'brazier')
            fixtures.append((base+Z*h*.43,zone,kind,ob.name))
            keep[i:i+64]=False
        for i in np.flatnonzero((names=='window') & (packet.sizes==4)):
            if i+5>=len(names) or not np.all(names[i:i+6]=='window') or packet.sizes[i+1]!=4:continue
            hi,lo=verts(i),verts(i+1);size=np.ptp(hi,axis=0);h=hi[0,2]-lo[0,2]
            if size[2]>.001 or not .23<h<1.15 or abs(size[0]/h-.38/.55)>.025 or abs(size[1]/h-.33/.55)>.025:continue
            center=world@V((hi.mean(axis=0)+lo.mean(axis=0))/2)
            fixtures.append((center,site(center),'lantern',ob.name))
        if not keep.all():
            replace_mesh(ob,packet.select(keep),False)
            framed.object('Flames • '+ob.name,collection,role='flame_cards')
    points=[o for o in scene.objects if o.type=='LIGHT' and o.data.type=='POINT']
    for o in points:
        if o.name in ('Embers beyond the seal','25 • banked coals behind the rune lintel'):
            fixtures.append((o.location.copy(),25,'cavern_ember',o.name))
    used=set();locations=set()
    for p,zone,kind,source in fixtures:
        key=tuple(round(v,3) for v in p)
        if key in locations:continue
        locations.add(key)
        if kind=='cavern_ember':light=scene.objects[source]
        else:
            candidates=[o for o in points if o not in used and (o.location-p).length<.95 and not 'embers' in o.name.lower()]
            if candidates:light=min(candidates,key=lambda o:(o.location-p).length)
            else:
                col=bpy.data.collections[f'{zone:02} • finish']
                light=point_light(col,f'{zone:02} · {kind}',p,52 if kind=='lantern' else 144,.28,(1,.39,.12))
        light.location=p;used.add(light)
        if kind in ('brazier','wall_torch','gallery_hearth'):
            light.data.energy=max(light.data.energy,205 if kind=='brazier' else 135)
            light.data.color=(1.,.267,.071)
        light['fixture_kind']=kind;light['region']=zone;light['fixture_mesh']=source
        light['intensity']=round(min(1.6,max(.6,(light.data.energy/145)**.42)),3)
    return len(locations)
