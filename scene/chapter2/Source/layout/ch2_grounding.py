"""Fit load-bearing rock, drift shoulders and fixture contacts to the final LOD terrain."""
import math
import random

import bpy
import numpy as np
from mathutils import Vector as V
from ch2_geometry import Mesh,Z,beam,box,tube
from ch2_uv import paint_uvs
from ch2_routes import width_at,bridge_part,STAIR
from ch2_landscape import rock


def bed_shore_steps(scene,base,ground):
    from ch2_surface import excavate,excavation_floors
    from ch2_landscape_lod import ground_tree,seat_terrain_folds
    from ch2_uv import values
    floors=excavation_floors(scene)
    if not len(floors):return ground
    mesh=base.data;mesh.calc_loop_triangles()
    co=values(mesh.vertices,'co',3,'f');faces=values(mesh.loop_triangles,'vertices',3,'i')
    excavate(co,faces,floors)
    seat_terrain_folds(co,faces)
    mesh.vertices.foreach_set('co',co.ravel());mesh.update()
    soil=ground_tree(base)
    for ob in scene.objects:
        if ob.get('role')!='winter_plants' and not ob.get('tree_count'):continue
        m=ob.data;coords=values(m.vertices,'co',3,'f')
        for j in range(0,len(m.polygons),2):
            root=coords[list(m.polygons[j].vertices)[:2]].mean(0)
            at=(*root[:2],135);old=ground.ray_cast(at,-Z,400)[0];new=soil.ray_cast(at,-Z,400)[0]
            if old is None or new is None or abs(root[2]-old.z)>.09:continue
            ids=np.unique([i for f in m.polygons[j:j+2] for i in f.vertices])
            coords[ids,2]+=new.z-old.z
        m.vertices.foreach_set('co',coords.ravel());m.update()
    return soil


def road_edges(scene,nodes,pads,routes,ground):
    def bed(p):
        return ground.ray_cast((p.x,p.y,130),(0,0,-1),290)[0].z
    # Replace the original pre-LOD strips. The rest of the shingle and the
    # individually modelled kerbstones stay in place.
    bpy.data.batch_remove(ids=[o for o in scene.objects if o.get('role')=='trail_verge'])
    for key,route in routes.items():
        path=route['path'];deck=scene.objects['Road.%02d_%02d'%key]
        col=deck.users_collection[0];snow=Mesh();stone=Mesh()
        rng=random.Random(1729+key[0]*101+key[1])
        wood=route['kind'] in ('trestle','suspension')
        if route['kind']=='wall':continue
        grade=max(abs(q.z-p.z)/max(.001,t-s) for p,q,s,t in zip(path.p,path.p[1:],path.s,path.s[1:]))
        count=math.ceil(path.length/min(.40 if wood else .53,.195/max(grade,.01)))
        pitch=path.length/count
        for i in range(count):
            s,t=i*pitch,(i+1)*pitch;mid=path.at((s+t)*.5)
            free=bridge_part(key,mid)
            for side in (-1,1):
                edge=mid+path.side((s+t)*.5)*side*(width_at(route,(s+t)*.5)*.5+.9)
                if free or bed(edge)<mid.z-(1.8 if wood else 2.1):continue
                if wood and bed(edge)<bed(mid*2-edge)-.15:continue
                rows=[]
                for dist in (s,t):
                    p=path.at(dist);v=path.side(dist)*side
                    half=width_at(route,dist)*.5
                    # Match the actual constant tread height at both ends of each stair course.
                    stair=key in STAIR and not free and (key!=(8,3) or mid.x>3)
                    z=mid.z if stair else p.z
                    phase=dist*.87+side*2.3+key[0]*.61
                    inc=.295+.105*math.sin(phase)+.044*math.cos(2.7*phase)
                    width=.95+.26*math.sin(dist*.58+side)+.12*math.cos(phase*1.37)
                    a=p+v*(half-inc);b=p+v*(half+.10+.06*math.sin(phase));c=p+v*(half+width)
                    a.z=z+.028;b.z=z+.054+.005*math.sin(phase);c.z=bed(c)-.046
                    rows.append((a,b,c))
                for j in (0,1):
                    a,b=rows[0][j:j+2];c,d=rows[1][j:j+2]
                    q=[a,c,d,b]
                    if side<0:q.reverse()
                    snow.face(q,'snow_drift')
                if stair and i:
                    a,b,_=rows[0];prev=path.at(s-pitch*.5).z
                    if abs(mid.z-prev)>.014:
                        snow.face((a,b,b+Z*(prev-mid.z),a+Z*(prev-mid.z)),'windcrust')
                if i%5==2 and not wood:
                    q=edge+path.side((s+t)*.5)*side*rng.uniform(.10,.48)
                    q.z=bed(q)-.055
                    rock(stone,q,(rng.uniform(.13,.29),rng.uniform(.10,.21),rng.uniform(.08,.17)),rng,'ancient_stone','snow_drift')
        for mesh,title,role in ((snow,'Drift shoulders','trail_verge'),(stone,'Verge shingle','shoulder_gravel')):
            ob=mesh.object(title+'.%02d_%02d'%key,col,role=role)
            if ob:paint_uvs(ob)
    # Bond the outer halves of cliff platforms to the massif. The suspension
    # saddle keeps an open span with diagonal timber anchors to the two banks.
    for n in (3,6,7,11,12,16,17,19):
        c=nodes[n];poly=pads[n];m=Mesh();col=bpy.data.collections[f'{n:02} • finish']
        rect=[];sockets=[]
        if n==12:
            for side,route in ((-1,routes[6,12]),(1,routes[12,7])):
                path=route['path']
                bank=path.at(0 if side==-1 else path.length)
                v=path.side(0 if side==-1 else path.length)
                for k in (-1,1):
                    head=c+V((side*2.92,k*1.30,-.45));toe=bank+v*(k*1.63);toe.z=bed(toe)-.30
                    beam(m,head,head.lerp(toe,.47)-Z*.50,.22,.27)
                    beam(m,head.lerp(toe,.47)-Z*.50,toe,.25,.28)
                    sockets.append(list(toe))
        else:
            for a,b in zip(poly,poly[1:]+poly[:1]):
                length=(b-a).length
                if length<.18:continue
                outer=(b-a).normalized().cross(Z)
                count=max(1,math.ceil(length/2.3))
                for j in range(count):
                    p=a.lerp(b,j/count);q=a.lerp(b,(j+1)/count)
                    # Inside the standing edge. The sloping toe continues into the real rock.
                    top=[t-outer*.14-Z*.27 for t in (p,q)]
                    toe=[t+outer*(.23+.10*math.sin(t.x*.83+t.y)) for t in top]
                    for t,h in zip(toe,top):t.z=min(h.z-.26,bed(t)-.43)
                    m.face((top[0],toe[0],toe[1],top[1]),'cliff_granite')
                    if n in (6,16) and j%2==0:
                        head=top[0]+outer*.13;tail=toe[0]-outer*.48;tail.z=min(head.z-.58,bed(tail)-.32)
                        beam(m,head,tail,.26,.30);beam(m,tail,top[1],.19,.22)
                    sockets.extend(list(t) for t in toe)
        ob=m.object(f'{n:02} • keyed rock and timber footings',col,role='cliff_foundation',station=n,
                    rock_sockets=[v for p in sockets for v in p])
        if ob:paint_uvs(ob)


def fixture_supports(scene,ground):
    # Work in world space, including fixtures authored in rotated gatehouse frames.
    # Start rays below a brazier's own bottom or outside a lantern's own ring.
    from ch2_coplanar import triangles
    from ch2_uv import values
    from bake_ch2_nav import tree
    ropes=tree(np.concatenate([triangles(o.data,o.matrix_world) for o in scene.objects if o.get('role')=='zipline']))
    beds=[]
    for ob in scene.objects:
        if ob.type!='MESH' or not ob.data.polygons:continue
        role=ob.get('role')
        if role not in FIXTURE_FLOORS:continue
        q=triangles(ob.data,ob.matrix_world)
        material=np.array([m.name for m in ob.data.materials])[values(ob.data.loop_triangles,'material_index',1,'i')]
        feet=[(np.asarray(ob.matrix_world@V(row[:3])),row[3]) for row in np.asarray(ob.get('brazier_feet',[])).reshape(-1,4)]
        beds.append(fixture_floors(q,material,role,feet))
    supports=tree(np.concatenate(beds))
    def clear_rope(a,b):
        return all(ropes.find_nearest(a.lerp(b,float(t)),.052)[0] is None
                   for t in np.linspace(0,1,max(2,math.ceil((b-a).length/.065)+1)))
    deps=bpy.context.evaluated_depsgraph_get();records=[]
    for ob in list(scene.objects):
        if ob.type!='MESH':continue
        col=ob.users_collection[0];m=Mesh()
        for x,y,z,s in np.asarray(ob.get('brazier_feet',[])).reshape(-1,4):
            foot=ob.matrix_world@V((x,y,z))
            half=max(.31,s*.62);levels=[]
            for dx,dy in ((0,0),(.65,.65),(-.65,.65),(.65,-.65),(-.65,-.65)):
                xx,yy=foot.x+dx*half,foot.y+dy*half
                rock=ground.ray_cast((xx,yy,150),-Z,500)[0]
                slab=supports.ray_cast((xx,yy,foot.z+.11),-Z,400)[0]
                levels.append(max(p.z for p in (rock,slab) if p is not None))
            base=min(foot.z-.25,float(np.median(levels))-.42);top=foot.z+.049
            box(m,V((foot.x,foot.y,(top+base)*.5)),(half*2,half*2,top-base),'ancient_stone')
            # The spigot mechanically joins the bowl to its seated plinth even
            # where traffic clearance has cut the outer cast-iron skirt.
            tube(m,foot+Z*.018,foot+Z*(1.47*s),.078*s,'iron_chain',7,.056*s)
            records.append((ob.name,'brazier',list(foot),s))
        eyes=np.asarray(ob.get('lamp_eyes',[])).reshape(-1,4);host=None
        if len(eyes):
            q=triangles(ob.data,ob.matrix_world);mi=values(ob.data.loop_triangles,'material_index',1,'i')
            structural=np.array([m.name in ('cliff_timber','snowy_boards','cutstone','fortress_stone',
                'ancient_stone','slate_roof','stone_step','umber') for m in ob.data.materials])[mi]
            if structural.any():host=tree(q[structural])
        for x,y,z,s in eyes:
            c=ob.matrix_world@V((x,y,z));eye=c+Z*(.71*s)
            # Hang from the first nearby lintel or hook. A free-standing waylamp
            # gets a wooden standard with a cross-arm clear of the glass.
            hits=[]
            if host:
                point=host.find_nearest(eye,1.6)[0]
                if point is not None and clear_rope(eye,point):hits.append(((point-eye).length,point))
            start=eye+Z*.085
            for direction in (Z,V((1,0,.18)).normalized(),V((-1,0,.18)).normalized(),
                    V((0,1,.18)).normalized(),V((0,-1,.18)).normalized()):
                ok,p,_,_,hit_ob,_=scene.ray_cast(deps,start,direction,distance=1.60)
                if ok and hit_ob.get('role')!='zipline' and clear_rope(eye,p):hits.append(((p-eye).length,p))
            if hits:
                length,p=min(hits,key=lambda pair:pair[0])
                beam(m,eye-Z*.026,p,.062,.068,'iron_chain')
            else:
                for xoff,yoff in ((.34,.22),(-.34,.22),(.34,-.22),(-.34,-.22)):
                    post=eye+V((xoff,yoff,.16))
                    ok,p,_,_,hit_ob,_=scene.ray_cast(deps,post-Z*.08,-Z,distance=200)
                    if not ok or hit_ob.get('role')=='zipline':p=ground.ray_cast((post.x,post.y,135),-Z,400)[0]
                    if clear_rope(post,eye) and clear_rope(post,p):
                        beam(m,p-Z*.12,post,.10,.12);beam(m,post,eye-Z*.026,.065,.075,'iron_chain')
                        break
                else:raise ValueError('No lantern bearing clear of the cable: '+ob.name)
            records.append((ob.name,'lantern',list(eye),s))
        obj=m.object('Fixture supports • '+ob.name,col,role='fixture_bearing',host_draw=ob.name)
        if obj:paint_uvs(obj)
    import json
    scene['fixture_contacts']=json.dumps(records)


FIXTURE_FLOORS={'road','junction','bearing','zip_station','winter_access','winter_steps','ford_treads',
                'bank_transition','trail_verge','landmark','cliff_foundation','verge_furniture','terrain'}


def fixture_floors(q,material,role,feet):
    normal=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0])
    use=normal[:,2]>.12*np.linalg.norm(normal,axis=1)
    if role in ('landmark','verge_furniture'):
        use &= np.isin(material,('cliff_timber','snowy_boards','fortress_stone','cliff_granite','ancient_stone',
                                 'stone_step','slate_roof','snow_cobble','cutstone','powder','windcrust','lightstone'))
        # Exclude the brazier's own plinth. Preserve the larger floor or parapet carrying it.
        for foot,scale in feet:
            inside=(abs(q[:,:,:2]-foot[:2]).max((1,2))<.86*scale+.06)&(q[:,:,2].min(1)>=foot[2]-.008)
            use &= ~inside
    return q[use]

