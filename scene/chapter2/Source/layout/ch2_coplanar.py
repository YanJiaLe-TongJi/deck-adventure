"""Audit near-parallel physical draw triangles and trim only their overlapping interiors."""
import math
from collections import defaultdict
import numpy as np
from ch2_surface import bounds_tree,candidate_pairs,xy_overlap
from ch2_uv import values
from ch2_stream_mesh import Packet,ATTRS

PLANE=.015
EDGE_EPS=.000015
AREA_EPS=1.e-8


def triangles(mesh,frame=None):
    mesh.calc_loop_triangles()
    co=values(mesh.vertices,'co',3,'f')
    if frame is not None:
        m=np.asarray(frame);co=np.asarray(co@m[:3,:3].T+m[:3,3],'f')
    return co[values(mesh.loop_triangles,'vertices',3,'i')]


def exact_duplicates(q):
    # The OBJ may contain independent source vertices at precisely the same position.
    _,v=np.unique(q.reshape(-1,3),axis=0,return_inverse=True)
    key=np.sort(v.reshape(-1,3),axis=1)
    _,first=np.unique(key,axis=0,return_index=True)
    return len(q)-len(first)


def scan(q):
    q=np.asarray(q,'d');c=q.mean(1)
    n=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]);area=np.linalg.norm(n,axis=1)
    n/=np.maximum(area[:,None],1.e-30)
    pairs=[];broad=0
    for a,b in candidate_pairs(bounds_tree(q.min(1),q.max(1)),pad=PLANE):
        dot=np.einsum('ij,ij->i',n[a],n[b])
        da=np.einsum('ivj,ij->iv',q[b]-c[a,None],n[a])
        db=np.einsum('ivj,ij->iv',q[a]-c[b,None],n[b])
        near=(abs(dot)>.98)&(da.min(1)<PLANE)&(da.max(1)>-PLANE)&(db.min(1)<PLANE)&(db.max(1)>-PLANE)
        a,b=a[near],b[near]
        if not len(a):continue
        axis=np.argmax(abs(n[a])+abs(n[b]),axis=1)
        for d in np.unique(axis):
            pick=axis==d;u,v=a[pick],b[pick]
            cols=[i for i in range(3) if i!=d]
            left=q[u][:,:,cols];right=q[v][:,:,cols]
            boxes=((left.max(1)>=right.min(1))&(right.max(1)>=left.min(1))).all(1)
            broad+=int(boxes.sum())
            inside=xy_overlap(left,right,-EDGE_EPS)
            if inside.any():pairs.append(np.column_stack((u[inside],v[inside])))
    return (np.concatenate(pairs) if pairs else np.empty((0,2),'i')),area,broad


def clip(poly,dist,inside=True):
    if not poly:return []
    out=[];p=poly[-1];a=dist[0]*p[0]+dist[1]*p[1]+dist[2]
    for q in poly:
        b=dist[0]*q[0]+dist[1]*q[1]+dist[2]
        if (a>=0)!=(b>=0):
            t=a/(a-b);out.append((p[0]+t*(q[0]-p[0]),p[1]+t*(q[1]-p[1])))
        if (b>=0)==inside:out.append(q)
        p=q;a=b
    return out


def polygon_area(poly):
    return abs(sum(x*v-y*u for (x,y),(u,v) in zip(poly,poly[1:]+poly[:1])))


def cutter(subject,winner,margin=0.):
    # Express all clipping planes in the subject's barycentric coordinates.
    # The last two bound true plane separation over the common polygon.
    n=np.cross(winner[1]-winner[0],winner[2]-winner[0]);n/=max(1.e-30,np.linalg.norm(n))
    other=np.cross(subject[1]-subject[0],subject[2]-subject[0]);other/=max(1.e-30,np.linalg.norm(other))
    d=int(np.argmax(abs(n)+abs(other)));cols=[i for i in range(3) if i!=d]
    a=subject[:,cols];b=winner[:,cols]
    lines=[]
    for i in range(3):
        e=b[(i+1)%3]-b[i];axis=np.array([-e[1],e[0]])
        if (b[(i+2)%3]-b[i])@axis<0:axis=-axis
        lines.append((a-b[i])@axis+margin*np.linalg.norm(e))
    plane=(subject-winner[0])@n
    # The same pair must pass the same test in either draw order. Its
    # two plane-normal distances differ by this projection factor.
    slab=PLANE*max(1.,abs(n[d])/max(1.e-10,abs(other[d])))+margin
    lines.extend((slab-plane,slab+plane))
    return [(float(v[1]-v[0]),float(v[2]-v[0]),float(v[0])) for v in lines]


UNIT=[(0.,0.),(1.,0.),(0.,1.)]


def operations(q,priority,detail=False):
    pairs,area,broad=scan(q)
    projected=abs(np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]))
    normals=projected/np.maximum(area[:,None],1.e-30)
    winners=defaultdict(list);real=[]
    for a,b in pairs:
        if (priority[a],-area[a],a)>(priority[b],-area[b],b):a,b=b,a
        limits=cutter(q[b],q[a]);poly=UNIT
        for line in limits:
            poly=clip(poly,line)
            if not poly:break
        axis=np.argmax(normals[a]+normals[b])
        if poly and polygon_area(poly)*projected[b,axis]>.5*AREA_EPS:
            real.append((a,b))
            if detail:winners[b].append(a)
    return winners,real,area,broad


def trim_subject(q,index,winners,margin=EDGE_EPS*8):
    polygons=[UNIT]
    for a in winners:
        lines=cutter(q[index],q[a],margin)
        saved=[]
        for p in polygons:
            cut=p
            for line in lines:
                cut=clip(cut,line)
                if not cut:break
            if len(cut)<3 or polygon_area(cut)<1.e-13:
                saved.append(p);continue
            inside=p
            for line in lines:
                outside=clip(inside,line,False)
                if len(outside)>=3 and polygon_area(outside)>1.e-12:saved.append(outside)
                inside=clip(inside,line)
                if not inside:break
        polygons=saved
        if not polygons:break
    return [np.array([p[0],p[j],p[j+1]]) for p in polygons for j in range(1,len(p)-1)]


def rewrite(ob,replacements):
    import bpy
    from ch2_landscape_lod import replace_mesh
    mesh=ob.data;mesh.calc_loop_triangles();p=Packet.read(mesh)
    loops=values(mesh.loop_triangles,'loops',3,'i');parent=values(mesh.loop_triangles,'polygon_index',1,'i')
    changed=np.zeros(len(p.sizes),bool);changed[parent[list(replacements)]]=True
    groups={g.name:[v.index for v in mesh.vertices if any(a.group==g.index for a in v.groups)] for g in ob.vertex_groups}
    dst=[];uv=[];norm=[];sizes=[];source=[];extra=[]
    for f in range(len(p.sizes)):
        if not changed[f]:
            corners=slice(p.starts[f],p.starts[f]+p.sizes[f])
            dst.extend(p.loops[corners]);uv.extend(p.uv[corners])
            if p.normals is not None:norm.extend(p.normals[corners])
            sizes.append(p.sizes[f]);source.append(f);continue
        left,right=np.searchsorted(parent,[f,f+1])
        for i in range(left,right):
            corners=loops[i];ids=p.loops[corners]
            pieces=replacements.get(i)
            if pieces is None:
                dst.extend(ids);uv.extend(p.uv[corners]);sizes.append(3);source.append(f)
                if p.normals is not None:norm.extend(p.normals[corners])
                continue
            for bc in pieces:
                weights=np.column_stack((1-bc.sum(1),bc))
                xyz=np.asarray(weights@p.co[ids],'f')
                if np.linalg.norm(np.cross(xyz[1]-xyz[0],xyz[2]-xyz[0]))<1.e-9:continue
                start=len(p.co)+len(extra);extra.extend(xyz);dst.extend(range(start,start+3))
                uv.extend(weights@p.uv[corners])
                if p.normals is not None:norm.extend(weights@p.normals[corners])
                sizes.append(3);source.append(f)
    if not sizes:
        bpy.data.objects.remove(ob,do_unlink=True);return
    co=np.concatenate((p.co,np.asarray(extra,'f').reshape(-1,3)));src=np.asarray(source,'i')
    attrs={}
    for key,a in p.attrs.items():
        if ATTRS[key][0]=='POINT':
            attrs[key]=np.pad(a,(0,len(extra)),mode='edge')
        else:attrs[key]=a[src]
    result=Packet(co,np.asarray(dst,'i'),np.asarray(sizes,'i'),p.mat[src],p.smooth[src],np.asarray(uv,'f'),p.slots,
                  attrs,np.asarray(norm,'f') if p.normals is not None else None)
    replace_mesh(ob,result,False)
    for name,verts in groups.items():
        group=ob.vertex_groups.get(name) or ob.vertex_groups.new(name=name)
        group.add(list(range(len(co))) if ob.get('role')=='junction' else verts,1.,'REPLACE')


def clean_scene(scene,only=None):
    from ch2_uv import fit_warped_charts
    obs=[];parts=[];ranks=[]
    # Structural walking faces and continuous soil survive flush ornamental overlays.
    for ob in sorted(scene.objects if only is None else only,key=lambda o:o.name):
        if ob.type!='MESH' or not ob.data.polygons or ob.name=='Backdrop_Cards':continue
        mesh=ob.data;q=triangles(mesh,ob.matrix_world);role=ob.get('role')
        material=values(mesh.loop_triangles,'material_index',1,'i')
        card=np.array([bool(m.get('card_texture')) for m in mesh.materials])[material]
        rank=(0 if role in ('zipline','terrain') else 1 if role in ('road','junction','winter_access','winter_steps','ford_treads')
              else 2 if role in ('bearing','zip_station','cliff_foundation') else 3 if role=='landmark' else 4)
        if ob.get('trifort_part')=='vault':rank=2
        if role=='terrain':rank=-20
        if role=='terrain_backing':rank=0
        scores=np.where(card,8,rank)
        if role=='road':
            guide=scene.objects['Survey.'+ob.name.split('.')[-1]]
            points=values(guide.data.vertices,'co',3,'f')
            for attr,step in (('start_seam_index',1),('end_seam_index',-1)):
                i=guide[attr];axis=points[i+step,:2]-points[i,:2];axis/=np.linalg.norm(axis)
                along=(q[:,:,:2]-points[i,:2])@axis
                scores[(abs(along).min(1)<.0001)&(np.linalg.norm(q.mean(1)-points[i],axis=1)<3)]=-3
        obs.append(ob);parts.append(q);ranks.append(scores)
    q=np.concatenate(parts).astype('d');base=np.r_[0,np.cumsum([len(p) for p in parts])]
    rank=np.concatenate(ranks)
    # Alpha-tested cutouts have no opaque support over their transparent texels.
    # Preserve their cards/UVs and measure them separately from solid cladding.
    solid=np.flatnonzero(rank!=8);s=q[solid]
    winners,pairs,area,broad=operations(s,rank[solid],True)
    edits=defaultdict(dict)
    for idx in np.flatnonzero(np.linalg.norm(np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]),axis=1)<1.e-10):
        owner=int(np.searchsorted(base,idx,side='right')-1)
        edits[owner][idx-base[owner]]=[]
    for b,ws in winners.items():
        k=solid[b];owner=int(np.searchsorted(base,k,side='right')-1)
        margin=.000020 if obs[owner].get('role') in ('road','junction') else EDGE_EPS*8
        edits[owner][k-base[owner]]=trim_subject(s,b,ws,margin)
    for owner,change in edits.items():
        ob=obs[owner];name=ob.name;rewrite(ob,change)
        if name in scene.objects:fit_warped_charts(ob)
    print('Trimmed',len(winners),'triangles with overlapping interiors;',len(pairs),'near-coplanar pairs',flush=True)
    return dict(overlap_pairs_before=len(pairs),trimmed_triangles=len(winners),box_candidates_before=broad)


def finish_draw_packets(parcels,owners):
    """Audit Blender's actual world-space triangulation including the boundary strata.

    A transformed nonplanar quad can change diagonals when it joins the single
    world mesh. Keep source spans, corner UVs and groups while trimming its
    final triangles using their exported coordinates.
    """
    import bpy
    from ch2_stream_mesh import assemble
    from ch2_uv import fit_warped_charts
    for iteration in range(8):
        entries=[(k,i,r,p) for k,(rows,info) in enumerate(zip(parcels,owners))
                 for i,(p,(r,_)) in enumerate(zip(rows,info))]
        joined,spans=assemble([p for _,_,_,p in entries])
        mesh=joined.mesh('Final tessellation audit')
        q=triangles(mesh).astype('d');parent=values(mesh.loop_triangles,'polygon_index',1,'i')
        ends=np.searchsorted(parent,[f+nf for _,_,f,nf,_,_ in spans])
        starts=np.r_[0,ends[:-1]]
        owner=np.repeat(np.arange(len(entries)),ends-starts)
        mats=values(mesh.loop_triangles,'material_index',1,'i')
        solid=np.flatnonzero(~np.array([bool(m.get('card_texture')) for m in mesh.materials])[mats])
        ranks=[]
        for _,_,r,_ in entries:
            role=r['props'].get('role')
            ranks.append(-20 if role=='terrain' else 2 if r['props'].get('trifort_part')=='vault' else 0 if role in
                ('zipline','terrain','terrain_backing') else 1 if role in
                ('road','junction','winter_access','winter_steps') else 2 if role in
                ('bearing','zip_station','cliff_foundation') else 4 if role=='bearing_shoe' else 3)
        s=q[solid];win,_,_,_=operations(s,np.array(ranks)[owner[solid]],True)
        edits=defaultdict(dict)
        zero=np.flatnonzero(np.linalg.norm(np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]),axis=1)<1.e-10)
        for f in zero:edits[owner[f]][f-starts[owner[f]]]=[]
        for b,winners in win.items():
            f=solid[b];e=owner[f];role=entries[e][2]['props'].get('role')
            edits[e][f-starts[e]]=trim_subject(s,b,winners,.000020 if role in ('road','junction') else EDGE_EPS*8)
        bpy.data.meshes.remove(mesh)
        if not edits:return
        for e,changes in edits.items():
            k,i,r,p=entries[e]
            ob=bpy.data.objects.new('Draw audit part',p.mesh('World-space part'));name=ob.name
            rewrite(ob,changes)
            if name not in bpy.data.objects:
                raise ValueError('Entire drawable source disappeared: '+r['name'])
            fit_warped_charts(ob);p=Packet.read(ob.data);parcels[k][i]=p
            if 'local_roundoff' in r:r.pop('local_roundoff')
            if 'alias_faces' in r:
                r['alias_faces']={v:np.flatnonzero(p.mat==int(v)).tolist() for v in r['alias_faces']}
            data=ob.data;bpy.data.objects.remove(ob);bpy.data.meshes.remove(data)
        print('World-space cleanup:',len(win),'overlapping triangles and',len(zero),'zero-area triangles',flush=True)
    raise ValueError('Final draw meshes still contain near-coplanar overlaps')

