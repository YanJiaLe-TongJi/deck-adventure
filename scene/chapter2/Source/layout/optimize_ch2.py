"""Compile the surveyed authoring scene into six independently drawable meshes."""
from collections import defaultdict
import json
import math
from pathlib import Path
import re
import shutil
import sys

import bpy
import numpy as np
from mathutils import Vector as V

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
sys.dont_write_bytecode=True
sys.path.insert(0,str(HERE))
from ch2_geometry import MATS,Mesh
from ch2_landscape_lod import (terrain_lod,ground_tree,card_materials,replacement_firs,
                               backdrop,simplify_rocks,simplify_beds,replace_mesh,trim_tubes,floe_shells)
from ch2_stream_mesh import (CHUNKS,OWNER,INDEX,Packet,assemble,capture_part,metadata)
from ch2_uv import values,paint_uvs

# Measured on the original delivery, including the 20 additional riparian trees.
BASELINE=dict(total_triangles=2070866,renderable_mesh_objects=353,all_mesh_objects=393,
              scene_objects=520,master_bytes=78678696,models_bytes=484528204,
              master_sha256='86f636b2f8e52091172c67359bfaf73495e328eca0feb529d5e670cf10c9aa5d',
              overview_sha256='269a9baa22d572b308d75ca058a99592d7f1e54cefeebd56e3bd5a67b68970a8',
              overview_rgb_sha256='f46a4af911c8b20cd822709ab2ce9c2762b3f0a93632a9f53586e9827c0d61a5')


def forged_link(m,c,u,v,ru,rv,thick,material,n):
    u,v=V(u).normalized(),V(v).normalized();rings=[]
    for j in range(n):
        a=math.tau*j/n;rad=u*math.cos(a)+v*math.sin(a)
        p=c+u*(ru*math.cos(a))+v*(rv*math.sin(a))
        rings.append((p+rad*thick,p-rad*thick))
    for a,b in zip(rings,rings[1:]+rings[:1]):
        m.face((a[0],b[0],b[1],a[1]),material)


def surface_dressing(ob,ground):
    """Cull buried polygons and collapse flush bolt skirts to their six-sided metal head."""
    mesh=ob.data;p=Packet.read(mesh);verts=p.co[p.loops]
    frame=np.asarray(ob.matrix_world)
    xyz=p.co@frame[:3,:3].T+frame[:3,3]
    keep=np.ones(len(p.sizes),bool)
    if ob.name.startswith('Road finish.'):
        names=np.array(p.slots)[p.mat]
        centers=p.centers()
        facez=values(mesh.polygons,'normal',3,'f')[:,2]
        keep&=~((names=='strap') & ((p.sizes==4)|(facez<-.9)) &
                (np.maximum.reduceat(verts[:,2],p.starts)-np.minimum.reduceat(verts[:,2],p.starts)<.029))
    # Sample vertices and centres before culling. Structural/collision surfaces never enter here.
    depth=np.empty(len(xyz),'f')
    for i,(x,y,z) in enumerate(xyz):
        hit=ground.ray_cast((x,y,130),(0,0,-1),260)[0]
        depth[i]=hit.z-z if hit else -100
    buried=np.minimum.reduceat(depth[p.loops],p.starts)>.15
    for i in np.flatnonzero(buried):
        poly=xyz[p.loops[p.starts[i]:p.starts[i]+p.sizes[i]]]
        samples=np.vstack([poly.mean(axis=0),(poly+np.roll(poly,1,axis=0))*.5])
        if all((hit:=ground.ray_cast((x,y,130),(0,0,-1),260)[0]) and hit.z>z+.14 for x,y,z in samples):keep[i]=False
    if keep.any() and not keep.all():replace_mesh(ob,p.select(keep),False)


def clear_empty_apron_faces(ob):
    mesh=ob.data;mesh.calc_loop_triangles();p=Packet.read(mesh)
    tri=values(mesh.loop_triangles,'loops',3,'i');parent=values(mesh.loop_triangles,'polygon_index',1,'i')
    co=p.co[p.loops[tri]].astype('d')
    zero=(np.cross(co[:,1]-co[:,0],co[:,2]-co[:,0])==0).all(axis=1)
    affected=set(parent[zero]);loops=[];owner=[]
    if not affected:return 0
    for i,start in enumerate(p.starts):
        if i in affected:
            for corners in tri[(parent==i)&~zero]:
                loops.append(corners);owner.append(i)
        else:loops.append(np.arange(start,start+p.sizes[i],dtype='i'));owner.append(i)
    indices=np.concatenate(loops);sizes=np.array([len(x) for x in loops],'i')
    cleaned=Packet(p.co,p.loops[indices],sizes,p.mat[owner],p.smooth[owner],p.uv[indices],p.slots)
    groups=[g.name for g in ob.vertex_groups]
    replace_mesh(ob,cleaned,False)
    for name in groups:
        group=ob.vertex_groups.get(name) or ob.vertex_groups.new(name=name)
        group.add(list(range(len(p.co))),1.,'REPLACE')
    return int(zero.sum())


def optimize_scenery(scene,layout):
    from ch2_landmarks import bridge_ironwork
    from ch2_routes import survey
    MATS.update({m.name:m for m in bpy.data.materials})
    if 'shore_ice' not in bpy.data.materials:
        mat=MATS['stone_step'].copy();mat.name='shore_ice';mat['pixel_tile']='shore_ice'
        tile=mat.node_tree.nodes.get('Image Texture')
        tile.image=bpy.data.images.load(str(ROOT/'Assets/textures/shore_ice.png'));tile.image.pack()
        tile.image.filepath='//../Assets/textures/shore_ice.png';MATS['shore_ice']=mat
    card_materials(ROOT/'Assets/textures')
    base=next(o for o in scene.objects if o.get('role')=='terrain')
    print('Fitting constrained terrain patches',flush=True)
    terrain=terrain_lod(scene,base);ground=ground_tree(base)
    from mathutils.kdtree import KDTree
    path=np.concatenate([values(o.data.vertices,'co',3,'f') for o in scene.objects if o.get('role')=='survey'])
    walk=KDTree(len(path))
    for j,p in enumerate(path):walk.insert(p,j)
    walk.balance()
    lanes=[]
    for ob in scene.objects:
        if ob.get('role')=='survey':
            pts=values(ob.data.vertices,'co',3,'f')
            widths=values(ob.data.attributes['paved_width_m'].data,'value',1,'f')*.5
            lanes.extend(zip(pts[:-1],pts[1:],np.maximum(widths[:-1],widths[1:])))
    lanes=tuple(np.asarray(col) for col in zip(*lanes))
    print('Terrain',terrain,flush=True)
    original_firs=trees=rocks=discarded=0
    for ob in list(scene.objects):
        if ob.get('role')=='junction':
            discarded+=clear_empty_apron_faces(ob)
        elif ob.name.startswith(('Silver fir grove','Alluvial banks • small fir')):
            ob.data.calc_loop_triangles();original_firs+=len(ob.data.loop_triangles)
            trees+=replacement_firs(ob,ground,trees+1,lanes)
        elif ob.name.startswith(('Alpine skyline','Low canyon • frost mist')):
            bpy.data.objects.remove(ob,do_unlink=True)
        elif ob.name.startswith(('Bearing sockets','Foundations • talus','Alluvial shingle')):
            rocks+=simplify_rocks(ob,walk=walk)
        elif ob.name.startswith('Escarpment • horizontal'):
            simplify_beds(ob,ground,walk)
        elif ob.name.startswith('Frost-shattered'):
            simplify_rocks(ob,erratics=True,walk=walk)
        elif ob.name.startswith('Broken pack ice'):
            floe_shells(ob)
    if trees<591:raise ValueError(f'Only {trees} trees found')
    col=bpy.data.collections.new('Runtime • five spatial chunks');scene.collection.children.link(col)
    backdrop(col)
    nodes,pads,routes=survey(layout);mesh=Mesh()
    bridge_ironwork(mesh,routes,nodes,ring_fn=forged_link,add_lights=False)
    original=scene.objects['15 • carved landmark details'];temp=mesh.object('Forged suspension links',col)
    old=original.data;original.data=temp.data;bpy.data.objects.remove(temp,do_unlink=True)
    bpy.data.meshes.remove(old);paint_uvs(original)
    from ch2_nearfield import verges,light_fixtures,refine_deck
    from ch2_grounding import road_edges,fixture_supports,bed_shore_steps
    print('Fitting winter verges, treads and light sockets',flush=True)
    verges(scene,nodes,pads,routes,ground)
    for ob in list(scene.objects):
        if ob.get('role') in ('road','junction'):refine_deck(ob)
    ground=bed_shore_steps(scene,base,ground)
    road_edges(scene,nodes,pads,routes,ground)
    fixtures=light_fixtures(scene,nodes)
    for ob in list(scene.objects):
        if ob.get('role') in ('verge_furniture','winter_steps'):paint_uvs(ob)
        elif ob.get('role') in ('trail_verge','bank_transition'):
            for k,m in enumerate(ob.data.materials):
                if m.name=='snow_trail':ob.data.materials[k]=MATS['snow_drift']
            paint_uvs(ob)
    for ob in list(scene.objects):
        if ob.type!='MESH' or not ob.data.polygons:continue
        if ob.get('trifort_part') or ob.get('gate_hardware') or ob.name.startswith('25 •'):
            if ob.get('trifort_part')!='abutment':trim_tubes(ob)
            continue
        if (
                ob.get('role') in ('winter_plants','verge_furniture','winter_steps','icicle_cards','flame_cards') or
                ob.get('role') in ('road','bearing','junction','terrain','zip_station','zipline','trolley') or
                ob.name=='Backdrop_Cards' or ob.get('tree_count') or ob.get('rock_count') or ob.get('mist_layer')):continue
        trim_tubes(ob);surface_dressing(ob,ground)
    from ch2_ground_patches import map_scene
    from ch2_uv import fit_warped_charts
    from ch2_landscape_lod import simplify_draw_detail
    for ob in scene.objects:
        if ob.get('trifort_part')=='vault':
            # The inlaid courses stand just proud of the paving. Carry the
            # bottom through the apron so their exposed tips cannot float.
            mesh=ob.data;p=Packet.read(mesh);z=p.co[p.loops,2]
            inset=(np.minimum.reduceat(z,p.starts)>-.022)&(np.maximum.reduceat(z,p.starts)<.033)
            inset&=np.array(p.slots)[p.mat]=='cutstone'
            ids=np.unique(p.loops[np.repeat(inset,p.sizes)])
            p.co[ids,2]=.067+np.minimum(0,p.co[ids,2]-.016)*9.2
            mesh.vertices.foreach_set('co',p.co.ravel());mesh.update()
        if ob.type=='MESH' and ob.data.polygons:simplify_draw_detail(ob)
    from ch2_dressing import prepare_dressing
    dressing=prepare_dressing(scene,ground)
    from ch2_route_clearance import trim_roadside
    trim_roadside(scene,routes)
    bpy.context.view_layer.update()
    fixture_supports(scene,ground)
    map_scene(scene,nodes,pads)
    for ob in scene.objects:
        if ob.get('role') in ('road','junction','terrain','bank_transition','trail_verge'):fit_warped_charts(ob)
    from ch2_coplanar import clean_scene
    planar=clean_scene(scene)
    for _ in range(5):
        follow=clean_scene(scene)
        if not follow['trimmed_triangles']:break
    from ch2_routes import fit_shoulders
    sys.path.insert(0,str(ROOT/'Source/verification'))
    fit_shoulders(scene)
    return col,dict(terrain=terrain,dressing=dressing,coplanar_cleanup=planar,physical_light_fixtures=fixtures,fir_count=trees,fir_triangles_before=original_firs,
                    fir_triangles_after=trees*4,low_poly_rocks=rocks,triangles_per_rock=12,
                    inherited_zero_area_triangles_removed=discarded)


def split_streams(scene,col,layout):
    from ch2_residency import node_visibility,smooth_territories,terrain_backing,seat_exposed_footings,TILE
    from ch2_dressing import islands,ids_for,stone_source
    keys={n['number']:f"{n['number']:02}_{n['id']}" for n in layout['nodes']}
    positions=np.array([n['world_xyz_m'][:2] for n in sorted(layout['nodes'],key=lambda n:n['number'])])
    live=node_visibility(layout)
    parcels=[[] for _ in CHUNKS];owners=[[] for _ in CHUNKS];counts=np.zeros(len(CHUNKS),int)
    sources=[];surveys=[];tiles=defaultdict(list);routes=[];remove=[];fixture_mounts=[]
    terrain=next(o for o in scene.objects if o.get('role')=='terrain')
    ground=ground_tree(terrain);terrain_packet=Packet.read(terrain.data)
    terrain_keys=np.floor(terrain_packet.centers()[:,:2]/TILE).astype('i')
    def add(i,rec,p,node=None):
        parcels[i].append(p);owners[i].append((rec,node));counts[i]+=int((p.sizes-2).sum())
    for ob in sorted(scene.objects,key=lambda o:o.name):
        if ob.type!='MESH' or ob.name=='Backdrop_Cards':continue
        remove.append(ob)
        if ob.get('role')=='survey':
            d=metadata(ob);d['co']=values(ob.data.vertices,'co',3,'f').tolist()
            d['widths']=values(ob.data.attributes['paved_width_m'].data,'value',1,'f').tolist()
            surveys.append(d);continue
        p=Packet.read(ob.data);rec=capture_part(ob,p);sources.append(rec)
        name=ob.name;collection=rec['col'];role=ob.get('role')
        match=re.search(r'\.(\d\d)_(\d\d)$',name)
        node=int(collection[:2]) if collection[:2].isdigit() else None
        if role=='fixture_bearing':
            fixture_mounts.append((rec,p,ob['host_draw']));continue
        if match:
            a,b=map(int,match.groups())
            routes.append((rec,p,live[a]&live[b],(OWNER[a],OWNER[b])))
        elif node and role!='winter_plants':
            add(OWNER[node],rec,p,node)
        elif role in ('zipline','trolley'):
            add(OWNER[11 if 'lower' in name else 16],rec,p)
        else:
            points=p.centers()[:,:2];grid=np.floor(points/TILE).astype('i')
            if stone_source(name,role) and role!='terrain':
                # Keep an erratic or a loose stone whole at a draw boundary. A body
                # riding a slope belongs to the same triangle as its geological foot.
                for faces in islands(p):
                    ids=ids_for(p,faces)
                    toe=p.co[ids[np.argmin(p.co[ids,2])]]
                    hit,_,face,_=ground.ray_cast((toe[0],toe[1],150),(0,0,-1),500)
                    if hit is not None:grid[faces]=terrain_keys[face]
            # The two cutouts in each plant remain on the same drawable as
            # the exact soil triangle at their root. Rail tufts live on the apron.
            if role=='winter_plants' or 'fir_id' in p.attrs:
                for i in range(0,len(points),2):
                    foot=p.co[p.loops[p.starts[i]:p.starts[i]+2]].mean(0)
                    hit,_,face,_=ground.ray_cast((foot[0],foot[1],135),(0,0,-1),300)
                    if hit is not None and abs(hit.z-foot[2])<.09:grid[i:i+2]=terrain_keys[face]
                    elif node:grid[i:i+2]=(-1000-node,-1000)
            tokens,labels=np.unique(grid,axis=0,return_inverse=True);labels=labels.ravel()
            sort=np.argsort(labels,kind='stable')
            for token,idx in zip(tokens,np.split(sort,np.flatnonzero(np.diff(labels[sort]))+1)):
                tiles[tuple(token)].append((rec,p,idx,int((p.sizes[idx]-2).sum())))
    weights={t:sum(piece[3] for piece in parts) for t,parts in tiles.items()}
    fixed=counts.copy()
    synthetic={t:OWNER[-1000-t[0]] for t in tiles if t[1]==-1000}
    for t,k in synthetic.items():fixed[k]+=weights[t]
    for _,p,host in fixture_mounts:
        for k,rows in enumerate(owners):
            if any(r['name']==host for r,_ in rows):fixed[k]+=int((p.sizes-2).sum());break
    xy=terrain_packet.co[:,:2]
    homes,road_homes=smooth_territories((xy.min(0),xy.max(0)),positions,weights,fixed,routes)
    scene['terrain_territories']=json.dumps([[int(x),int(y),int(k)] for (x,y),k in sorted(homes.items())])
    homes.update(synthetic)
    for j,(rec,p,_,_) in enumerate(routes):add(road_homes[j],rec,p)
    # Fog ribbons can extend beyond the study rectangle. Clamp only their
    # lookup to the nearest border parcel, never the geometry itself.
    lo,hi=np.floor(np.array((xy.min(0),xy.max(0)))/TILE).astype(int)
    for t in tiles:
        if t not in homes:homes[t]=homes[tuple(np.clip(t,lo,hi))]
    masks={}
    for t,entries in tiles.items():
        for rec,p,ids,_ in entries:
            key=(rec['name'],homes[t])
            if key not in masks:masks[key]=(rec,p,np.zeros(len(p.sizes),bool))
            masks[key][2][ids]=True
    for (_,k),(rec,p,mask) in masks.items():
        parcels[k].append(p if mask.all() else p.select(mask));owners[k].append((rec,None))
    for rec,p,host in fixture_mounts:
        chunks=[k for k,rows in enumerate(owners) if any(r['name']==host for r,_ in rows)]
        if len(chunks)!=1:raise ValueError('Fixture host needs one resident chunk: '+host)
        add(chunks[0],rec,p)
    fine_homes=np.array([homes[tuple(token)] for token in terrain_keys])
    backing,extra=terrain_backing(terrain,fine_homes,live,col)
    footings=seat_exposed_footings(terrain,fine_homes,backing,live,positions,col)
    from ch2_coplanar import clean_scene
    for k,ob in backing:
        clean_scene(scene,[ob])
    extra=sum(len(ob.data.loop_triangles) for _,ob in backing)
    if extra>12000:raise ValueError(f'Secondary terrain has {extra} triangles')
    for k,ob in backing+footings:
        p=Packet.read(ob.data);rec=capture_part(ob,p);sources.append(rec);add(k,rec,p);remove.append(ob)
    from ch2_coplanar import finish_draw_packets
    finish_draw_packets(parcels,owners)
    counts=np.array([sum(int((p.sizes-2).sum()) for p in rows) for rows in parcels])
    extra=sum(int((p.sizes-2).sum()) for rows,info in zip(parcels,owners)
              for p,(r,_) in zip(rows,info) if r['props'].get('role')=='terrain_backing')
    if extra>12000:raise ValueError(f'Secondary terrain has {extra} triangles')
    for i,(name,_,nodes) in enumerate(CHUNKS):
        joined,ranges=assemble(parcels[i]);ob=bpy.data.objects.new(name,joined.mesh(name));col.objects.link(ob)
        ob['chunk_id']=i+1;ob['nodes']=list(nodes)
        groups={n:ob.vertex_groups.new(name=keys[n]) for n in nodes}
        for (rec,n),span in zip(owners[i],ranges):
            rec['parts'].append((name,span))
            if n:groups[n].add(list(range(span[0],span[0]+span[1])),1.,'REPLACE')
    doc=bpy.data.texts.new(INDEX);doc.use_fake_user=True
    doc.write(json.dumps(dict(sources=[r for r in sources if r['parts']],surveys=surveys),ensure_ascii=False,separators=(',',':')))
    scene['boundary_terrain_triangles']=extra
    for ob in scene.objects:
        if ob.type!='MESH' and ob.parent and ob.parent.type=='MESH':
            matrix=ob.matrix_world.copy();ob.parent=None;ob.matrix_world=matrix
    bpy.data.batch_remove(ids=remove)
    print('Spatial triangle totals:',counts.tolist(),'including',extra,'secondary terrain triangles',flush=True)
    return counts


def compile_scene(scene,layout):
    bpy.context.preferences.filepaths.save_version=0
    if scene.get('polish_wave')!=2:raise ValueError('Input must be the accepted wave-two scene')
    col,stats=optimize_scenery(scene,layout)
    return finish_scene(scene,layout,col,stats)


def finish_scene(scene,layout,col,stats):
    for ob in scene.objects:
        if ob.type=='MESH' and ob.data.polygons:ob.data.calc_loop_triangles()
    print('Before spatial partition:',sum(len(o.data.loop_triangles) for o in scene.objects if o.type=='MESH'),flush=True)
    split_streams(scene,col,layout)
    return finish_draws(scene,stats)


def finish_draws(scene,stats):
    from ch2_cutout_clearance import settle_cutouts
    for _ in range(4):
        if not settle_cutouts(scene):break
    from ch2_dress_audit import clean_draws
    clean_draws(scene)
    counts=[]
    for name,_,_ in CHUNKS:
        mesh=scene.objects[name].data;mesh.calc_loop_triangles()
        counts.append(len(mesh.loop_triangles))
    counts=np.asarray(counts)
    from ch2_massif_paint import paint_massif
    paint_massif(scene)
    from ch2_seam_audit import require_survey
    require_survey(scene,json.loads((HERE/'chapter-two.json').read_text('utf8')))
    if counts.sum()+168>520000 or max(counts)>125000 or min(counts)<60000:
        raise ValueError(f'Spatial budget exceeded: {counts.tolist()}')
    scene['polish_wave']=3;scene['lod_measurements']=json.dumps(stats)
    scene['nearfield_revision']=2
    sys.path.insert(0,str(ROOT/'Source/verification'))
    from ch2_near_views import cameras
    cameras(scene)
    # Long sightlines pass through dozens of alpha-cut quads before reaching the sky.
    scene.cycles.transparent_max_bounces=96
    # Preserve the original needle study in the packed authoring paint box.
    if 'pine_foliage' in bpy.data.materials:bpy.data.materials['pine_foliage'].use_fake_user=True
    for area in [a for screen in bpy.data.screens for a in screen.areas if a.type=='VIEW_3D']:
        area.spaces.active.shading.type='MATERIAL'
        area.spaces.active.shading.use_scene_lights=False
    bpy.data.orphans_purge(do_recursive=True)
    return counts


def save(scene):
    name=ROOT/'Review/Chapter02_GlacierCanyon.blend'
    bpy.ops.wm.save_as_mainfile(filepath=str(name),compress=True,relative_remap=False)
    shutil.copyfile(name,name.with_name('Chapter02_Blockout.blend'))


if __name__=='__main__':
    sc=bpy.context.scene;compile_scene(sc,json.loads((HERE/'chapter-two.json').read_text('utf8')))
    if '--stage' in sys.argv:
        bpy.ops.wm.save_as_mainfile(filepath=str(Path(sys.argv[sys.argv.index('--stage')+1])),compress=True,relative_remap=False)
    else:save(sc)
