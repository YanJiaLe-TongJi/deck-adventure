"""Measure saved runtime geometry under all node streaming states; render the four player views."""
import hashlib
import json
import math
from pathlib import Path
import sys
import bpy
import numpy as np
from mathutils import Vector as V
ROOT=Path(__file__).resolve().parents[2]
sys.dont_write_bytecode=True
sys.path.insert(0,str(ROOT/'Source/layout'))
from ch2_stream_mesh import CHUNKS,INDEX
from ch2_residency import node_visibility,tile_homes,TILE
from ch2_coplanar import operations,triangles,exact_duplicates
from ch2_uv import values
from bake_ch2_nav import tree,Chapter
from build_ch2_blockout import camera

SHOTS=((17,'17_cliff_camp',22),(3,'03_cliff_stairs',22),(18,'18_ice_dam_stairs',-33),(11,'11_zipline_deck',-8))
SHOT_OFFSETS={18:(-3.30,1.75,0),11:(.45,-1.25,0)}
MASTER=ROOT/'Review/Chapter02_GlacierCanyon.blend'
REPORT=ROOT/'Review/scene_fix_check.json'
FRAMES=ROOT/'Review/scene_fix_frames.json'


def pose(pos,yaw):
    theta=math.radians(yaw);pitch=math.radians(24.5)
    right=V((math.cos(theta),math.sin(theta),0))
    rear=V((math.sin(theta)*math.cos(pitch),-math.cos(theta)*math.cos(pitch),math.sin(pitch)))
    at=V(pos)+V((0,0,1.35))
    return at+rear*24.5,at,right,rear.cross(right).normalized()


def load():
    if not bpy.data.filepath:bpy.ops.wm.open_mainfile(filepath=str(MASTER))
    layout=json.loads((ROOT/'Source/layout/chapter-two.json').read_text('utf8'))
    return bpy.context.scene,layout,node_visibility(layout)


def render():
    scene,layout,live=load()
    frames={}
    scene.render.engine='CYCLES';scene.cycles.samples=24;scene.cycles.adaptive_min_samples=6
    scene.cycles.adaptive_threshold=.05;scene.render.resolution_x=1280;scene.render.resolution_y=720
    scene.render.resolution_percentage=100;scene.view_settings.exposure=.36
    for n,stem,yaw in SHOTS:
        for k,(name,_,_) in enumerate(CHUNKS):scene.objects[name].hide_render=k not in live[n]
        for ob in scene.objects:
            if ob.type=='LIGHT' and ob.get('fixture_kind'):
                region=ob['region']
                home=next(k for k,(_,_,ns) in enumerate(CHUNKS) if region in ns)
                ob.hide_render=home not in live[n]
        feet=V(layout['nodes'][n-1]['world_xyz_m'])+V(SHOT_OFFSETS.get(n,(0,0,0)))
        eye,at,_,_=pose(feet,yaw)
        scene.camera=camera(bpy.data.collections['Review cameras'],'Streaming review',eye,at,24)
        scene.frame_set(7)
        scene.render.filepath=str(ROOT/'Preview'/('fix_verify_'+stem+'.png'))
        bpy.ops.render.render(write_still=True)
        frame=Path(scene.render.filepath)
        frames[frame.name]=dict(node=n,visible_chunks=[k+1 for k in sorted(live[n])],
            eye_m=list(eye),target_m=list(at),yaw_deg=yaw,vertical_fov_deg=24,
            size=[1280,720],sha256=hashlib.sha256(frame.read_bytes()).hexdigest())
    FRAMES.write_text(json.dumps(dict(master_sha256=hashlib.sha256(MASTER.read_bytes()).hexdigest(),
        frames=frames),indent=2),'utf8')


def grade_clearance(primary,sources):
    """Bound the entire surface over each slab, nosing and 35 cm collar."""
    from ch2_surface import bounds_tree,candidate_pairs,within_collar
    roles={r['name']:r['props'].get('role') for r in sources}
    ch=Chapter()
    take={'road','junction','winter_access','winter_steps','zip_station','ford_treads'}
    sets=[(n,q) for n,q,_,_ in ch.soles if roles[n] in take or n.startswith(
        ('18 • river gravel','22 • river gravel','11 • landmark fabric'))]
    isim=np.repeat(np.arange(len(sets)),[len(q) for _,q in sets]);floor=np.concatenate([q for _,q in sets])
    left=primary[:,:,:2];right=floor[:,:,:2];floor_min=floor[:,:,2].min(1);soil_max=primary[:,:,2].max(1)
    from ch2_coplanar import clip,UNIT
    angles=np.linspace(0,math.tau,64,endpoint=False)
    compass=np.column_stack((np.cos(angles),np.sin(angles)))
    minimum=np.full(len(sets),np.inf);count=np.zeros(len(sets),'i')
    for a,b in candidate_pairs(bounds_tree(left.min(1),left.max(1)),bounds_tree(right.min(1),right.max(1)),.35001):
        use=within_collar(left[a],right[b],.35);a,b=a[use],b[use]
        gap=floor_min[b]-soil_max[a]
        # A high rock vertex may lie outside the buffered footprint. For these
        # pairs, clip the rock triangle to a circumscribed polygon around the
        # rounded footprint. An affine height peaks at a vertex of that cut.
        for j in np.flatnonzero(gap<.20):
            rock=primary[a[j]].astype('d');slab=floor[b[j]].astype('d')
            edges=np.roll(slab[:,:2],-1,axis=0)-slab[:,:2]
            normal=edges[:,::-1]*[-1,1];normal/=np.maximum(np.linalg.norm(normal,axis=1)[:,None],1.e-15)
            axes=np.vstack([compass,normal,-normal])
            values=(slab[:,:2]@axes.T).max(0)+.35-rock[:,:2]@axes.T
            polygon=UNIT
            for x,y,z in values.T:
                polygon=clip(polygon,(y-x,z-x,x))
                if not polygon:break
            if polygon:
                h=rock[0,2]+np.asarray(polygon)@(rock[1:,2]-rock[0,2])
                gap[j]=floor_min[b[j]]-h.max()
        np.minimum.at(minimum,isim[b],gap);np.add.at(count,isim[b],1)
    return dict(buffer_m=.35,minimum_clearance_m=float(minimum.min()),triangle_pairs=int(count.sum()),
                surfaces={name:float(val) for (name,_),val in zip(sets,minimum)},
                below_minimum=[name for (name,_),val in zip(sets,minimum) if val<.17999])


def check():
    scene,layout,live=load()
    positions=np.array([n['world_xyz_m'] for n in layout['nodes']])
    sources=json.loads(bpy.data.texts[INDEX].as_string())['sources']
    chunks=[];soil=[];opaque=[];fixtures=json.loads(scene['fixture_contacts']);rootmap=[];sockets=[];items=[];shoes=[];mounts=[]
    coord_errors=[];cables={}
    for n in layout['nodes']:
        ob=scene.objects[f"Origin.{n['number']:02}_{n['id']}"];coord_errors.append(float(np.linalg.norm(np.array(ob.matrix_world.translation)-n['world_xyz_m'])))
    for k,(name,_,_) in enumerate(CHUNKS):
        mesh=scene.objects[name].data;q=triangles(mesh)
        parent=values(mesh.loop_triangles,'polygon_index',1,'i')
        mats=values(mesh.loop_triangles,'material_index',1,'i');slots=[m.name for m in mesh.materials]
        card=np.array([bool(m.get('card_texture')) for m in mesh.materials])[mats]
        normal=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]);up=normal[:,2]
        opaque.append(q[(~card)&(up>1.e-9)])
        sf=[];fine=[];plants=[];fs=set();anchors=[];shoe=[];mount=[]
        # A lamp eye can sit directly against a beam or lintel. Include
        # solid framing in this test, keeping the lantern's glass and ring out.
        framing=np.isin(mats,[i for i,mat in enumerate(slots) if mat in ('cliff_timber','snowy_boards',
            'cutstone','fortress_stone','ancient_stone','slate_roof','stone_step','umber')])
        if framing.any():mount.append(q[framing])
        for r in sources:
            for home,span in r['parts']:
                if home!=name:continue
                a,b=np.searchsorted(parent,[span[2],span[2]+span[3]])
                t=q[a:b];role=r['props'].get('role')
                fs.add(r['name'])
                if role in ('terrain','terrain_backing'):
                    sf.append(t)
                    if role=='terrain':fine.append(t)
                if role=='winter_plants' or r['props'].get('tree_count'):
                    verts=values(mesh.vertices,'co',3,'f')
                    for i in range(span[2],span[2]+span[3],2):
                        p=mesh.polygons[i]
                        plants.append(verts[list(p.vertices)[:2]].mean(0))
                if role=='cliff_foundation':anchors.extend(np.array(r['props']['rock_sockets']).reshape(-1,3).tolist())
                if role=='bearing_shoe':shoe.append(t)
                if role=='fixture_bearing':mount.append(t)
                if role=='zipline':
                    coords=values(mesh.vertices,'co',3,'f')[span[0]:span[0]+span[1]]
                    ends=[coords[r['groups'][group]].mean(0) for group in ('launch','landing')]
                    start,end,da,db=((11,9,(1.25,-4.85,1.82),(-.75,-3.15,.66)) if r['name']=='zipline_lower'
                                      else (16,18,(-2.10,5.35,1.82),(2.55,-3.35,.66)))
                    cables[r['name']]=max(float(np.linalg.norm(ends[i]-p)) for i,p in enumerate((positions[start-1]+da,positions[end-1]+db)))
        s=np.concatenate(sf);f=np.concatenate(fine)
        chunks.append(q);soil.append((s,f));rootmap.append(plants);sockets.append(anchors)
        items.append(fs);shoes.append(shoe);mounts.append(mount)
    issues=[]
    def require(x,s):
        if not x:issues.append(s)
    require(max(coord_errors)<=.025 and len(cables)==2 and max(cables.values())<.0001,'Station or directed cable coordinates')
    backing=int(scene['boundary_terrain_triangles'])
    counts=[len(q) for q in chunks]
    back=triangles(scene.objects['Backdrop_Cards'].data);bg=tree(back)
    require(60000<=min(counts) and max(counts)<=125000 and sum(counts)+len(back)<=520000 and backing<=12000,'Triangle budget')
    primary=np.concatenate([s[1] for s in soil])
    clearance=grade_clearance(primary,sources)
    require(not clearance['below_minimum'],'Bare terrain clearance under '+str(clearance['below_minimum']))
    center=primary.mean(1);owners=np.repeat(np.arange(5),[len(s[1]) for s in soil])
    keys=np.floor(center[:,:2]/TILE).astype('i')
    tilekeys,label=np.unique(keys,axis=0,return_inverse=True);label=label.ravel()
    if 'terrain_territories' in scene:
        from ch2_residency import tile_components
        homes={(x,y):k for x,y,k in json.loads(scene['terrain_territories'])}
        components=tile_components(homes)
        require(sorted(k for k,_ in components)==list(range(5)),'Non-contiguous primary terrain districts')
        illegal=int(sum(homes.get(tuple(tilekeys[idx]))!=k for k,idx in zip(owners,label)))
    else:
        # Recheck archived revisions on the four-metre grid they were compiled with.
        old=np.floor(center[:,:2]/4.).astype('i')
        tilekeys,label=np.unique(old,axis=0,return_inverse=True)
        allowed=[tile_homes((q+.5)*4.,positions[:,:2],live) for q in tilekeys]
        illegal=sum(k not in allowed[idx] for k,idx in zip(owners,label.ravel()))
    require(illegal==0,f'{illegal} fine terrain faces outside eligible chunks')
    # Check film samples for the full Q/E orbit, including intermediate spring poses.
    width,height=128,72
    u=((np.arange(width)+.5)/width*2-1)*math.tan(math.radians(12))*16/9
    v=((np.arange(height)+.5)/height*2-1)*math.tan(math.radians(12))
    uv=np.stack(np.meshgrid(u,v),axis=-1).reshape(-1,2)
    down=V((0,0,-1));by_node={};fail_detail=[]
    audit=[];focus={stem:0 for _,stem,_ in SHOTS}
    for k,q in enumerate(chunks):
        m=scene.objects[CHUNKS[k][0]].data;sel=np.array([not mat.get('card_texture') for mat in m.materials])[values(m.loop_triangles,'material_index',1,'i')]
        s=q.astype('d');_,pairs,_,broad=operations(s,np.zeros(len(s),'i'))
        dups=exact_duplicates(q)
        audit.append(dict(triangles=len(q),isolated_coincident_corners=dups,box_candidates=broad,
                          opaque_overlap_pairs=sum(bool(sel[a] and sel[b]) for a,b in pairs),
                          all_material_overlap_pairs=len(pairs)))
        hits=np.array([(s[a].mean(0)+s[b].mean(0))*.5 for a,b in pairs]).reshape(-1,3)
        for n,stem,_ in SHOTS:
            if k in live[n]:focus[stem]+=int((np.linalg.norm(hits-positions[n-1],axis=1)<11).sum())
        require(dups==0,f'Duplicate geometry in {CHUNKS[k][0]}')
        require(len(pairs)==0,f'Near-coplanar overlaps in {CHUNKS[k][0]}')
    for n,p in enumerate(positions,1):
        loaded=sorted(live[n]);ground=tree(np.concatenate([soil[k][0] for k in loaded]));surface=tree(np.concatenate([opaque[k] for k in loaded]))
        foundations=tree(np.concatenate([soil[k][0] for k in loaded]+[s for k in loaded for s in shoes[k]]))
        brackets=tree(np.concatenate([q for k in loaded for q in mounts[k]]))
        near=(np.linalg.norm(center[:,:2]-p[:2],axis=1)<=42)
        missing=near&~np.isin(owners,loaded);miss=0
        for x,y,z in center[missing]:
            if ground.ray_cast((x,y,135),down,600)[0] is None:miss+=1
        view_misses=0;tent=0
        for yaw in np.arange(-38,22.01,5):
            eye,at,right,up=pose(p,yaw);forward=np.asarray((at-eye).normalized())
            ds=forward+uv[:,0,None]*np.array(right)+uv[:,1,None]*np.array(up)
            for direction in ds:
                ray=V(direction).normalized()
                dist=ground.ray_cast(eye,ray,620)[3]
                curtain=bg.ray_cast(eye,ray,620)[3]
                if dist is None or (curtain is not None and curtain<dist-.01):
                    view_misses+=1
                    if len(fail_detail)<12:fail_detail.append([n,float(yaw),list(ray),dist,curtain])
            tent+=len(ds)
        plant_count=plant_float=fire_count=fire_float=0;stone_count=unseated=0;lamp_count=lamp_float=0
        for k in loaded:
            for r in rootmap[k]:
                # Inset roots may sit just inside their soil or the edge of a board.
                if np.linalg.norm(r[:2]-p[:2])>45:continue
                plant_count+=1
                if surface.ray_cast((r[0],r[1],r[2]+.08),down,.12)[0] is None:
                    plant_float+=1
                    if len(fail_detail)<22:fail_detail.append(['root',n,list(map(float,r))])
            for point in sockets[k]:
                if np.linalg.norm(np.array(point[:2])-p[:2])>45:continue
                stone_count+=1;q=foundations.ray_cast((point[0],point[1],135),down,600)[0]
                if q is None or q.z<point[2]-.04:unseated+=1
        resident=set.union(*(items[k] for k in loaded))
        for name,kind,pos,scale in fixtures:
            if name not in resident or np.linalg.norm(np.array(pos[:2])-p[:2])>45:continue
            if kind=='lantern':
                lamp_count+=1;nearby=brackets.find_nearest(pos,.085)[0]
                if nearby is None:
                    lamp_float+=1
                    if len(fail_detail)<35:fail_detail.append(['lantern',n,name,pos])
                continue
            fire_count+=1
            if surface.ray_cast((pos[0],pos[1],pos[2]+.10),down,.16)[0] is None:
                fire_float+=1
                if len(fail_detail)<35:fail_detail.append(['brazier',n,name,pos])
        by_node[n]=dict(visible_chunks=[k+1 for k in loaded],fine_terrain_probes=int(near.sum()),
            backup_probes=int(missing.sum()),ground_misses=miss,view_rays=tent,backdrop_leaks=view_misses,
            plant_roots=plant_count,floating_roots=plant_float,brazier_bases=fire_count,floating_braziers=fire_float,
            bearing_toes=stone_count,unseated_toes=unseated,lanterns=lamp_count,floating_lanterns=lamp_float)
        require(not (miss or view_misses or plant_float or fire_float or unseated or lamp_float),f'Ground contact or sightline failed at {n}: {by_node[n]}')
    require(sum(focus.values())==0,f'Coplanar opaque interiors in player feedback areas: {focus}')
    report=dict(status='FAIL' if issues else 'PASS',master_sha256=hashlib.sha256(Path(bpy.data.filepath).read_bytes()).hexdigest(),
        triangles=sum(counts)+len(back),backdrop_triangles=len(back),boundary_terrain_triangles=backing,
        max_node_error_m=max(coord_errors),cable_endpoint_errors_m=cables,illegal_primary_triangles=illegal,
        camera=dict(fov_y_deg=24,distance_m=24.5,pitch_deg=24.5,yaw_deg=[-38,22],yaw_step_deg=5,
                    frame_samples=[width,height],aspect='16:9',target_above_feet_m=1.35),
        opaque_coplanar_audit=audit,focus_overlap_pairs=focus,pavement_excavation=clearance,nodes=by_node,failures=issues,examples=fail_detail)
    if FRAMES.exists():
        evidence=json.loads(FRAMES.read_text('utf8'))
        if evidence['master_sha256']==report['master_sha256']:
            report['review_frames']={key:row for key,row in evidence['frames'].items() if
                hashlib.sha256((ROOT/'Preview'/key).read_bytes()).hexdigest()==row['sha256']}
    REPORT.write_text(json.dumps(report,ensure_ascii=False,indent=2),'utf8')
    print(report['status'],'by chunk',audit,'focus',focus,'issues',issues[:3],flush=True)
    if issues:raise ValueError(f'{len(issues)} scene acceptance failures; see {REPORT.name}')


if __name__=='__main__':
    if '--render' in sys.argv:render()
    else:check()

