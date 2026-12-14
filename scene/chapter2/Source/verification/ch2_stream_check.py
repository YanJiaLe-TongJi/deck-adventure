"""Audit on-disk Wavefront payloads against actual saved Blender loops and corners."""
import hashlib
import json
from pathlib import Path
import numpy as np
import bpy
from ch2_stream_mesh import CHUNKS,CARDS,SWITCH,INDEX
from ch2_uv import values
from export_ch2_chunks import mat_id,axes


def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()


def check_obj(obj,item,folder,materials,require):
    file=folder/item['mesh'];mtl=folder/item['mtl']
    require(file.is_file() and mtl.is_file(),f'Missing OBJ/MTL for {obj.name}')
    lines=file.read_text('ascii').splitlines()
    xyz=[];uv=[];normal=[];faces=[];slots=[];active=None;libs=[]
    for line in lines:
        prefix,_,s=line.partition(' ')
        if prefix=='v':xyz.append(s)
        elif prefix=='vt':uv.append(s)
        elif prefix=='vn':normal.append(s)
        elif prefix=='mtllib':libs.append(s)
        elif prefix=='usemtl':active=s
        elif prefix=='f':
            if len(s.split())!=3:raise ValueError(f'Non-triangle in {file.name}')
            faces.append(s.replace('/',' '));slots.append(active)
    def numbers(rows,n,dtype):return np.fromstring(' '.join(rows),sep=' ',dtype=dtype).reshape(-1,n)
    v=numbers(xyz,3,'f');t=numbers(uv,2,'f');n=numbers(normal,3,'f')
    f=numbers(faces,9,'i').reshape(-1,3,3)-1
    require(not (f<0).any() and len(f)==item['triangles'] and file.stat().st_size==item['bytes']
            and digest(file)==item['sha256'],f'OBJ indices, count, bytes or digest: {file.name}')
    mesh=obj.data;mesh.calc_loop_triangles()
    co=values(mesh.vertices,'co',3,'f')
    tri=values(mesh.loop_triangles,'vertices',3,'i');lc=values(mesh.loop_triangles,'loops',3,'i')
    owner=values(mesh.loop_triangles,'polygon_index',1,'i');mi=values(mesh.polygons,'material_index',1,'i')[owner]
    sort=np.argsort(mi,kind='stable')
    indices=f[:,:,0];original=tri[sort]
    require(np.array_equal(axes(co),v[:len(co)]) and np.array_equal(axes(co)[original],v[indices]) and
            np.array_equal(indices[indices<len(co)],original[indices<len(co)]) and
            int((indices>=len(co)).sum())==len(v)-len(co)==item['isolated_coincident_corners'],
            f'OBJ position/winding {file.name}')
    require(np.array_equal(t[f[:,:,1]],values(mesh.uv_layers.active.uv,'vector',2,'f')[lc[sort]]),f'OBJ corner UVs {file.name}')
    expected=axes(values(mesh.corner_normals,'vector',3,'f'))[lc[sort]]
    require(np.max(np.abs(n[f[:,:,2]]-expected))<.000002,f'OBJ corner normals {file.name}')
    tokens=np.array([mat_id(m) for m in mesh.materials])
    require((tokens[mi[sort]]==np.array(slots)).all() and libs==[mtl.name],f'OBJ material binding {file.name}')
    defined=set();mapped={};token=None
    for line in mtl.read_text('ascii').splitlines():
        kind,_,s=line.partition(' ')
        if kind=='newmtl':defined.add(s);token=s
        if kind.startswith('map_'):
            require(s.startswith('../textures/') and (folder/s).is_file(),f'Missing relative texture {s}')
            mapped[token,kind]=s
    require(set(slots)==defined==set(item['material_slots']),f'MTL membership {file.name}')
    for token in defined:
        spec=materials[token]
        if spec['texture']:require(mapped.get((token,'map_Kd'))==spec['texture'],f'Diffuse map {token}')
        if spec['alpha_mode']!='OPAQUE':require(mapped.get((token,'map_d'))==spec['texture'],f'Alpha map {token}')
    for coord,points in [('blender_m',co),('cocos_m',v)]:
        require(np.array_equal(points.min(axis=0),item['aabb_min'][coord]) and
                np.array_equal(points.max(axis=0),item['aabb_max'][coord]),f'AABB {file.name}/{coord}')
    return {'mesh':file.name,'triangles':len(f),'bytes':file.stat().st_size,'sha256':digest(file),
            'vertices':len(v),'uvs':len(t),'normals':len(n),'materials':len(defined),'aabb_verified':True}


def check_streams(scene,layout,root,require):
    folder=root/'Assets/chunks';manifest=folder/'chunks_manifest.json'
    require(manifest.is_file(),'Missing streaming manifest');doc=json.loads(manifest.read_text('utf8'))
    all_meshes=[o for o in scene.objects if o.type=='MESH']
    require(len(all_meshes)==6 and {o.name for o in all_meshes}=={c[0] for c in CHUNKS}|{'Backdrop_Cards'},
            'Expected exactly five chunk meshes and a backdrop')
    deps=bpy.context.evaluated_depsgraph_get();counts={};vertices=polygons=zero_area=0
    for ob in all_meshes:
        ev=ob.evaluated_get(deps);m=ev.to_mesh();m.calc_loop_triangles()
        require(not ob.hide_render and len(m.loop_triangles)>0,f'Hidden or empty chunk {ob.name}')
        points=values(m.vertices,'co',3,'f').astype('d')[values(m.loop_triangles,'vertices',3,'i')]
        zero_area+=int((np.cross(points[:,1]-points[:,0],points[:,2]-points[:,0])==0).all(axis=1).sum())
        counts[ob.name]=len(m.loop_triangles);vertices+=len(m.vertices);polygons+=len(m.polygons);ev.to_mesh_clear()
    total=sum(counts.values());require(total<=520000 and len(all_meshes)==6,'Whole chapter performance budget')
    require(zero_area==0,'Degenerate triangles on the saved render meshes')
    nodes={n['id']:n['number'] for n in layout['nodes']};ownership={};files=[];uids=[]
    require(len(doc['chunks'])==5 and doc['source_master_sha256']==digest(Path(bpy.data.filepath)),'Master digest or chunk count')
    parts=json.loads(bpy.data.texts[INDEX].as_string())
    for i,(rec,(name,stem,ids)) in enumerate(zip(doc['chunks'],CHUNKS),1):
        ob=scene.objects[name];actual=[(q['number'],q['key']) for q in rec['nodes']]
        check_nodes=sorted((k,n) for n,k in nodes.items() if k in ids)
        require(rec['id']==i and rec['name']==name and rec['mesh']==stem+'.obj' and actual==check_nodes,'Chunk identity '+name)
        require(rec['triangles']==counts[name]<=125000,'Chunk triangle budget '+name)
        for n,key in actual:
            group=ob.vertex_groups.get(f'{n:02}_{key}')
            require(group is not None,f'{name} vertex group {key}')
            pad=next(r for r in parts['sources'] if r['name']==f'Junction.{n:02}')
            for parent,span in pad['parts']:
                require(parent==name and all(any(g.group==group.index for g in ob.data.vertices[j].groups)
                    for j in range(span[0],span[0]+span[1])),f'Junction group or owner {key}')
            ownership[key]=i;uids.append(n)
        files.append(check_obj(ob,rec,folder,doc['materials'],require))
    require(sorted(uids)==list(range(1,26)),'Streaming coverage must be exactly 25 unique stations')
    for rec in doc['chunks']:
        adjacent=set()
        for edge in layout['edges']:
            a,b=ownership[edge['from']],ownership[edge['to']]
            if a!=b and rec['id'] in (a,b):adjacent.add(b if rec['id']==a else a)
        require(sorted(adjacent)==rec['adjacent_chunks'],f"One-hop graph {rec['id']}")
    back=scene.objects['Backdrop_Cards'];rec=doc['backdrop_cards']
    require(rec['mesh']=='backdrop_cards.obj' and rec['triangles']==counts[back.name]==168,'Backdrop triangle count')
    files.append(check_obj(back,rec,folder,doc['materials'],require))
    back_points=values(back.data.vertices,'co',3,'f')[:,:2]
    stations=np.array([n['world_xyz_m'][:2] for n in layout['nodes']])
    backdrop_distance=float('inf')
    for face in back.data.polygons:
        a,b=back_points[list(face.vertices)[:2]]
        edge=b-a;t=np.clip((stations-a)@edge/(edge@edge),0.,1.)
        backdrop_distance=min(backdrop_distance,float(np.linalg.norm(stations-a-t[:,None]*edge,axis=1).min()))
    require(backdrop_distance>100,'Backdrop enters the walkable periphery')
    mod=back.modifiers[SWITCH];switch=getattr(mod.properties.inputs,back['fold_socket'])
    require(not switch.value,'Backdrop default must be deployed')
    switch.value=True;back.update_tag();bpy.context.view_layer.update()
    ev=back.evaluated_get(deps);m=ev.to_mesh();folded=len(m.polygons);ev.to_mesh_clear()
    switch.value=False;back.update_tag();bpy.context.view_layer.update()
    require(folded==0,'Backdrop switch did not fold the mesh')
    # Verify individual billboards, full cutout UVs and planted roots on the saved terrain.
    from mathutils.bvhtree import BVHTree
    surfaces={};fir={}
    terrain=next(r for r in parts['sources'] if r['props'].get('role')=='terrain')
    for parent,span in terrain['parts']:
        mesh=scene.objects[parent].data;v,nv,p,nf,l,nl=span
        co=values(mesh.vertices,'co',3,'f')[v:v+nv];corners=values(mesh.loops,'vertex_index',1,'i')[l:l+nl]-v
        surfaces[scene.objects[parent]['chunk_id']]=BVHTree.FromPolygons(co,corners.reshape(-1,3),all_triangles=True)
    for ob in all_meshes:
        mesh=ob.data;attr=mesh.attributes.get('fir_id')
        if not attr:continue
        ids=values(attr.data,'value',1,'i');scaled=mesh.uv_layers.active.uv
        for i in np.flatnonzero(ids):
            poly=mesh.polygons[int(i)];name=mesh.materials[poly.material_index].name
            require(name in ('pine_card0','pine_card1','pine_card2') and poly.loop_total==4,'Unexpected fir material or shape')
            require([tuple(scaled[j].vector) for j in poly.loop_indices]==[(0,0),(1,0),(1,1),(0,1)],'Fir cutout UV')
            fir.setdefault(int(ids[i]),[]).append([mesh.vertices[k].co.copy() for k in poly.vertices])
    root_errors=[];plane_errors=[]
    for tree_id,cards in fir.items():
        require(len(cards)==2,f'Expected two crossed cards on tree {tree_id}')
        a,b=cards;base=(a[0]+a[1])*.5
        plane_errors.append(abs((a[1]-a[0]).normalized().dot((b[1]-b[0]).normalized())))
        heights=[pt.z for surf in surfaces.values() if (pt:=surf.ray_cast((base.x,base.y,130),(0,0,-1),260)[0]) is not None]
        root_errors.append(abs(base.z+.021-max(heights)) if heights else float('inf'))
    require(len(fir)==611 and 4*len(fir)==2444 and max(root_errors)<.002 and max(plane_errors)<.001,'Fir counts, root contact or cross angle')
    for name in ('pine_card0','pine_card1','pine_card2','frost_grass','snow_shrub','fire_strip','icicle_fringe'):
        shader=bpy.data.materials[name].node_tree.nodes.get('Principled BSDF')
        cut=shader.inputs['Alpha'].links[0].from_node
        require(cut.operation=='GREATER_THAN' and cut.inputs[1].default_value==.5 and
                cut.inputs[0].links[0].from_socket.name=='Alpha',f'Actual alpha clip graph {name}')
    plants={};rails={};flames=0
    for rec in parts['sources']:
        props=rec['props'];role=props.get('role')
        if role=='winter_plants':plants[props['station']]=sum(span[3] for _,span in rec['parts'])//2
        if 'rail_runs' in props:rails[props['station']]=props['rail_runs']
        if role=='flame_cards':flames+=sum(span[3] for _,span in rec['parts'])//2
    districts=set(range(1,26))
    require(set(plants)==set(rails)==districts and min(plants.values())>0 and min(rails.values())>0,
            'Missing ground cover or timber rail in a district')
    mat=bpy.data.materials['fire_strip'];image=bpy.data.images['fire_strip.png'];w,h=image.size
    pixels=np.empty(w*h*4,'f');image.pixels.foreach_get(pixels);frames=np.split(pixels.reshape(h,w,4),6,axis=1)
    drivers=mat.node_tree.animation_data.drivers
    require(len({q.tobytes() for q in frames})==6 and all(q[:,:,3].min()==0 and q[:,:,3].max()==1 for q in frames)
            and mat['fps']==8 and len(drivers)==1 and mat['frames']==6 and flames>40,'Animated six-frame flame cutout')
    from ch2_residency import node_visibility
    loaded={n:{k+1 for k in ks} for n,ks in node_visibility(layout).items()}
    require({str(n):sorted(ks) for n,ks in loaded.items()}==doc.get('node_visible_chunks'),'Runtime node-level residency')
    owners={v['number']:r['id'] for r in doc['chunks'] for v in r['nodes']}
    source={r['name']:r for r in parts['sources']}
    secondary={}
    for r in parts['sources']:
        if r['props'].get('role')!='terrain_backing':continue
        for name,span in r['parts']:
            mesh=scene.objects[name].data;mesh.calc_loop_triangles()
            pa=values(mesh.loop_triangles,'polygon_index',1,'i');a,b=np.searchsorted(pa,[span[2],span[2]+span[3]])
            faces=values(mesh.loop_triangles,'vertices',3,'i')[a:b]
            secondary[scene.objects[name]['chunk_id']]=BVHTree.FromPolygons(values(mesh.vertices,'co',3,'f'),faces,all_triangles=True)
    probes=0;missing=[]
    for guide in parts['surveys']:
        key=guide['name'].split('.')[-1];a,b=map(int,key.split('_'))
        for prefix in ('Road.','Roadbed.'):
            require(all(scene.objects[k]['chunk_id'] in loaded[a]&loaded[b]
                        for k,_ in source[prefix+key]['parts']),f'Nonresident walking surface {key}')
        path=np.asarray(guide['co']);arc=np.r_[0,np.cumsum(np.linalg.norm(np.diff(path,axis=0),axis=1))]
        for i,(x,y,z) in enumerate(path):
            tangent=path[min(i+1,len(path)-1),:2]-path[max(0,i-1),:2]
            if np.linalg.norm(tangent)<1.e-8:continue
            side=np.array((-tangent[1],tangent[0]))/np.linalg.norm(tangent)*guide['widths'][i]*.45
            resident=loaded[a if arc[i]<arc[-1]/2 else b]
            for sign in (-1,0,1):
                xx,yy=np.array((x,y))+sign*side
                hits={j:point.z for j,tree in surfaces.items() if (point:=tree.ray_cast((xx,yy,130),(0,0,-1),260)[0]) is not None}
                if hits and abs(max(hits.values())-z)<=8:
                    probes+=1
                    if not any(j in resident and abs(v-max(hits.values()))<.00004 for j,v in hits.items()) and not any(
                            j in resident and t.ray_cast((xx,yy,130),(0,0,-1),500)[0] is not None for j,t in secondary.items()):
                        missing.append([key,i,sign])
    require(not missing,f'One-hop streamed terrain missing near road: {missing[:6]}')
    after=doc['budget_summary']['after']
    local=sum((root/'Models'/n['blend']).stat().st_size for n in layout['nodes'])
    require(after['total_triangles']==total and after['renderable_mesh_objects']==len(all_meshes)
            and after['master_bytes']==Path(bpy.data.filepath).stat().st_size and after['models_bytes']==local,'Manifest budget summary')
    return dict(total_triangles=total,renderable_mesh_objects=len(all_meshes),vertices=vertices,polygons=polygons,
                total_scene_objects=len(scene.objects),node_coverage=len(uids),chunk_files=files,zero_area_triangles=zero_area,
                backdrop_folded_polygons=folded,backdrop_nearest_station_horizontal_m=round(backdrop_distance,4),
                trees={'count':len(fir),'triangles':4*len(fir),'cards_per_tree':2,
                'root_inset_m':.021,'max_root_contact_error_m':max(root_errors)},
                winter_verges={'planted_districts':len(plants),'crossed_plant_clumps':sum(plants.values()),
                    'fenced_districts':len(rails),'rail_runs':sum(rails.values()),'animated_fire_sockets':flames},
                residency={'roads_checked':len(parts['surveys']),'near_ground_probes':probes,'missing':missing},
                lod=json.loads(scene['lod_measurements']),budget_summary=doc['budget_summary'])
