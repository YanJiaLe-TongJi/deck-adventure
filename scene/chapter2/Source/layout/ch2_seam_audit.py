"""Survey the saved primary triangulation, physical prop feet and every road camera corridor."""
from collections import Counter
import json
import math

import bpy
import numpy as np
from mathutils import Vector

from bake_ch2_nav import tree
from ch2_residency import TILE, tile_components
from ch2_stream_mesh import CHUNKS, INDEX
from ch2_uv import values

WALK = {'road','junction','winter_access','winter_steps','ford_treads','zip_station'}


def geometry(scene):
    from ch2_grounding import FIXTURE_FLOORS,fixture_floors
    doc=json.loads(bpy.data.texts[INDEX].as_string())
    chunks=[];roots=[];anchors={};fixtures={}
    sockets=json.loads(scene['fixture_contacts'])
    hearth_names={r['name'].removeprefix('Flames • ') for r in doc['sources'] if r['props'].get('role')=='flame_cards'}
    for k,(home,_,_) in enumerate(CHUNKS):
        ob=scene.objects[home];mesh=ob.data;mesh.calc_loop_triangles()
        co=values(mesh.vertices,'co',3,'f')
        q=co[values(mesh.loop_triangles,'vertices',3,'i')]
        parents=values(mesh.loop_triangles,'polygon_index',1,'i')
        normal=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0])
        upward=normal[:,2]>.10*np.linalg.norm(normal,axis=1)
        material=np.array([m.name for m in mesh.materials])[values(mesh.loop_triangles,'material_index',1,'i')]
        soil=[];paving=[];framing=[];beds=[];columns={};hearths={};flames=[]
        for r in doc['sources']:
            for h,span in r['parts']:
                if h!=home:continue
                v,n,f,nf,_,_=span
                a,b=np.searchsorted(parents,(f,f+nf))
                t=q[a:b];props=r['props'];role=props.get('role')
                if role=='terrain':soil.append(t)
                if role in WALK:paving.append(t[upward[a:b]])
                if role=='fixture_bearing':
                    columns[props['host_draw']]=t
                    framing.append(t)
                if role in FIXTURE_FLOORS:
                    feet=[(np.asarray(p),scale) for name,kind,p,scale in sockets if name==r['name'] and kind=='brazier']
                    beds.append(fixture_floors(t,material[a:b],role,feet))
                framing.append(t[np.isin(material[a:b],('cliff_timber','snowy_boards','cutstone','fortress_stone',
                                  'ancient_stone','slate_roof','stone_step','umber'))])
                if r['name'] in hearth_names:hearths[r['name']]=t
                if role=='flame_cards':
                    for j in range(f,f+nf,2):
                        bottom=co[list(mesh.polygons[j].vertices)[:2]].mean(0)
                        flames.append((r['name'].removeprefix('Flames • '),bottom))
                if role=='winter_plants' or props.get('tree_count'):
                    # Check each card; grouping by geometric centre masks warped or displaced feet.
                    for poly in mesh.polygons[f:f+nf]:
                        foot=co[list(poly.vertices)[:2]]
                        roots.append((k, bool(props.get('tree_count')), foot))
                if role=='zipline':
                    anchors[r['name']]=[co[v:v+n][r['groups'][s]].mean(0) for s in ('launch','landing')]
                fixtures.setdefault(r['name'],set()).add(k)
        cat=lambda parts:np.concatenate(parts) if parts else np.empty((0,3,3),'f')
        chunks.append(dict(soil=cat(soil),paving=cat(paving),framing=cat(framing),beds=cat(beds),
                           columns=columns,hearths=hearths,flames=flames,
                           bounds=np.array((co.min(0),co.max(0)))))
    return doc,chunks,roots,fixtures,anchors


def contact_surfaces(scene):
    _,chunks,_,_,_=geometry(scene)
    return tuple(tree(np.concatenate([c[k] for c in chunks])) for k in ('soil','paving'))


def topology(chunks,homes):
    q=np.concatenate([c['soil'] for c in chunks]).astype('d')
    owners=np.repeat(np.arange(5),[len(c['soil']) for c in chunks])
    xy,ix=np.unique(q[:,:,:2].reshape(-1,2),axis=0,return_inverse=True)
    ix=ix.reshape(-1,3)
    z=q[:,:,2].ravel()
    low=np.full(len(xy),np.inf);high=-low.copy()
    np.minimum.at(low,ix.ravel(),z);np.maximum.at(high,ix.ravel(),z)
    edge=np.stack((ix,np.roll(ix,-1,axis=1)),axis=2).reshape(-1,2)
    key,which,times=np.unique(np.sort(edge,axis=1),axis=0,return_inverse=True,return_counts=True)
    which=which.ravel()
    boundary=key[times==1]
    box=np.array((xy.min(0),xy.max(0)))
    on_rim=np.any((xy[boundary]==box[0]).all(axis=1)|(xy[boundary]==box[1]).all(axis=1),axis=1)
    home_min=np.full(len(key),5);home_max=np.full(len(key),-1)
    np.minimum.at(home_min,which,np.repeat(owners,3));np.maximum.at(home_max,which,np.repeat(owners,3))
    border=home_min!=home_max
    pairs=Counter(f'{a+1:02}-{b+1:02}' for a,b in zip(home_min[border],home_max[border]))
    delta=q[:,1:,:2]-q[:,0,None,:2];area=(delta[:,0,0]*delta[:,1,1]-delta[:,0,1]*delta[:,1,0])*.5
    tokens=np.floor(q.mean(1)[:,:2]/TILE).astype('i')
    pieces=tile_components(homes)
    component_count=[sum(k==i for k,_ in pieces) for i in range(5)]
    bad=sum(homes.get(tuple(t))!=k for t,k in zip(tokens,owners))
    bad_winding=np.bincount(which,weights=np.where(edge[:,0]<edge[:,1],1,-1),minlength=len(key))
    return dict(tile_pitch_m=TILE,territory_cells=len(homes),cells_per_chunk=[list(homes.values()).count(i) for i in range(5)],
                connected_regions_per_chunk=component_count,foreign_tile_islands=sum(max(n-1,0) for n in component_count),
                misassigned_triangles=int(bad),primary_triangles=len(q),interchunk_edges=int(border.sum()),
                seam_edges_by_pair=dict(pairs),unpaired_interior_edges=int((~on_rim).sum()),
                nonmanifold_edges=int((times>2).sum()),inconsistent_edges=int(np.count_nonzero(bad_winding[times==2])),
                folded_triangles=int((area<=0).sum()),projected_area_error_m2=float(abs(np.prod(box[1]-box[0])-area.sum())),
                max_shared_xy_height_difference_m=float((high-low).max()),
                seam_height_difference_m=float((high-low)[key[border]].max()))


def camera_frame(station,yaw):
    yaw=math.radians(yaw);pitch=math.radians(24.5)
    right=np.array((math.cos(yaw),math.sin(yaw),0))
    rear=np.array((math.sin(yaw)*math.cos(pitch),-math.cos(yaw)*math.cos(pitch),math.sin(pitch)))
    eye=station+[0,0,1.35]+rear*24.5
    return eye,-rear,right,np.cross(rear,right)


def film_grid(w,h):
    f=math.tan(math.radians(12))
    u=((np.arange(w)+.5)*2/w-1)*f*16/9;v=((np.arange(h)+.5)*2/h-1)*f
    return np.column_stack([a.ravel() for a in np.meshgrid(u,v)])


def road_checks(doc,chunks,roots,fixtures,scene):
    all_soil=tree(np.concatenate([c['soil'] for c in chunks]))
    down=Vector((0,0,-1))
    bounds=np.array([c['bounds'] for c in chunks])
    primary_bounds=np.array([[c['soil'][:,:,:2].min((0,1)),c['soil'][:,:,:2].max((0,1))] for c in chunks])
    views={};examples=[];table={};contacts={}
    fixture_records=json.loads(scene['fixture_contacts'])
    fixture_records.extend((host,'flame_socket',pt,1.) for c in chunks for host,pt in c['flames'])
    # Validate the cup or hearth from the actual source under each of the 72 independent flame draws.
    hearths={host:tree(np.concatenate([c['hearths'][host] for c in chunks if host in c['hearths']]))
             for host in set(n for c in chunks for n in c['hearths'])}
    columns={name:(q,tree(q)) for c in chunks for name,q in c['columns'].items()}
    plant_xyz=np.array([feet.mean(0) for _,_,feet in roots])
    fixture_xyz=np.array([xyz for _,_,xyz,_ in fixture_records])
    coarse=film_grid(9,5);fine=film_grid(32,18)
    fr=math.tan(math.radians(12))
    fan=np.array([(x*fr*16/9,y*fr) for x in (-1,1) for y in (-1,1)])
    reach=150.;pad=2.5
    def surface(mask,key):
        if (mask,key) not in views:
            selected=[c for i,c in enumerate(chunks) if mask & (1<<i)]
            arr=np.concatenate([c[key] for c in selected])
            views[mask,key]=tree(arr) if len(arr) else None
        return views[mask,key]
    def vertical(bvh,p,raise_by,span):
        return bvh.ray_cast((p[0],p[1],p[2]+raise_by),down,span)[0] if bvh else None
    def contact(mask,typ,idx):
        key=(mask,typ,idx)
        if key in contacts:return contacts[key]
        ok=True
        if typ=='plant':
            home,fir,feet=roots[idx];mid=plant_xyz[idx]
            if not mask & (1<<home):return True
            # Fir cards represent an entire canopy, so their physical foot is the
            # trunk centre. A shrub or grass card must also bed both ends of its base.
            for p in [mid] if fir else [mid,*feet]:
                depths=[hit.z-p[2] for v in ('soil','paving') if (hit:=vertical(surface(mask,v),p,.26,.29)) is not None]
                ok &= any((.017<d<.025 if fir else .059<=d<=.251) for d in depths)
        else:
            name,kind,p,_=fixture_records[idx]
            if not any(mask & (1<<k) for k in fixtures.get(name,())):return True
            p=np.array(p)
            if kind=='lantern':ok=surface(mask,'framing').find_nearest(p,.085)[0] is not None
            elif kind=='flame_socket':
                ok=name in hearths and hearths[name].find_nearest(p,.25)[0] is not None
            else:
                scale=fixture_records[idx][3];half=max(.31,scale*.62)
                geom,bvh=columns[name]
                square=geom[(abs(geom[:,:,:2]-p[:2]).max((1,2))<half+.006)&(geom[:,:,2].max(1)<p[2]+.055)]
                if not len(square):
                    ok=False
                else:
                    bottom=square[:,:,2].min()
                    top_contacts=bed_contacts=0
                    for dx,dy in ((0,0),(-.64,0),(.64,0),(0,-.64),(0,.64),(.64,.64),(-.64,-.64),(.64,-.64),(-.64,.64)):
                        at=p+[dx*half,dy*half,0]
                        cap=vertical(bvh,at,.11,.18)
                        slab=vertical(surface(mask,'beds'),at,.11,425.)
                        soil=surface(mask,'soil').ray_cast((*at[:2],150),down,500)[0]
                        top_contacts+=int(cap is not None or any(h is not None and p[2]-.04<=h.z<=p[2]+.11
                                                                 for h in (slab,soil)))
                        bed_contacts+=int(any(h is not None and h.z>=bottom-.045 for h in (slab,soil)))
                    ok=top_contacts>=2 and bed_contacts>=2
        contacts[key]=bool(ok)
        if not ok and len(examples)<20:examples.append([typ,int(idx),mask,p.tolist()])
        return ok
    global_mask=31
    for i in range(len(roots)):contact(global_mask,'plant',i)
    for i in range(len(fixture_records)):contact(global_mask,'fixture',i)
    for guide in doc['surveys']:
        pts=np.asarray(guide['co']);width=np.array(guide['widths'])
        s=np.r_[0,np.cumsum(np.linalg.norm(np.diff(pts,axis=0),axis=1))]
        length=s[-1]
        # Exact arc-length quarter stations and a maximum 50 cm interval, including both ends.
        dist=np.unique(np.r_[np.linspace(0,length,math.ceil(length/.5)+1),np.arange(5)*length/4])
        row=Counter(stations=len(dist));quarters=[];loaded=set()
        for d in dist:
            p=np.array([np.interp(d,s,col) for col in pts.T])
            j=max(0,min(len(pts)-2,s.searchsorted(d,side='right')-1))
            vx,vy=(pts[j+1]-pts[j])[:2]
            side=np.array((-vy,vx))/max(1.e-12,math.hypot(vx,vy))
            w=np.interp(d,s,width)*.5
            off=[0,-w,w,-w-1,w+1,-5,5,-10,10]
            xs=p[:2]+np.array(off)[:,None]*side
            for xy in xs:
                mask=sum(1<<k for k,(low,high) in enumerate(primary_bounds) if ((xy>=low-pad)&(xy<=high+pad)).all())
                ref=all_soil.ray_cast((*xy,150),down,500)[0]
                hit=surface(mask,'soil').ray_cast((*xy,150),down,500)[0] if mask else None
                row['ground_probes']+=1
                row['ground_misses']+=int(ref is None or hit is None or abs(ref.z-hit.z)>.0001)
            at_quarter=abs(d*4/length-round(d*4/length))<1.e-9
            if at_quarter:quarters.append(round(d/length,2))
            for yaw in (-38,-8,22):
                eye,forward,right,up=camera_frame(p,yaw)
                far=eye+reach*(forward+fan[:,0,None]*right+fan[:,1,None]*up)
                box=np.vstack((far,eye,p));lo=box.min(0)-pad;hi=box.max(0)+pad
                mask=sum(1<<k for k,(a,b) in enumerate(bounds) if np.all(a<=hi) and np.all(b>=lo))
                loaded.add(mask);local=surface(mask,'soil')
                grid=fine if at_quarter else coarse
                directions=forward+grid[:,0,None]*right+grid[:,1,None]*up
                for direction in directions:
                    ray=Vector(direction).normalized()
                    ref=all_soil.ray_cast(eye,ray,reach*float(np.linalg.norm(direction)))[3]
                    dist_hit=local.ray_cast(eye,ray,reach*float(np.linalg.norm(direction)))[3]
                    row['film_rays']+=1
                    if ref is not None:
                        row['terrain_pixels']+=1
                        row['film_misses']+=int(dist_hit is None or abs(dist_hit-ref)>.002)
                if at_quarter:
                    for typ,xyz in (('plant',plant_xyz),('fixture',fixture_xyz)):
                        v=xyz-eye;z=v@forward
                        inside=(z>0)&(z<reach)&(abs(v@right)<z*fr*16/9+pad)&(abs(v@up)<z*fr+pad)
                        for idx in np.flatnonzero(inside):
                            ok=contact(mask,typ,int(idx))
                            row[typ+'_checks']+=1
                            row[typ+'_misses']+=int(not ok)
        row=dict(row)
        row['quarter_fractions']=sorted(set(quarters))
        row['visible_chunk_sets']=[[i+1 for i in range(5) if m & (1<<i)] for m in sorted(loaded)]
        table[guide['name'].split('.')[-1]]=row
    return dict(roads=table,station_pitch_m=.5,frustum_padding_m=pad,camera_far_m=reach,
                plant_cards=len(roots),brazier_bases=sum(r[1]=='brazier' for r in fixture_records),
                lanterns=sum(r[1]=='lantern' for r in fixture_records),
                fire_sockets=sum(r[1]=='flame_socket' for r in fixture_records),
                global_contact_failures=sum(not v for (mask,_,_),v in contacts.items() if mask==global_mask),
                examples=examples)


def verify(scene,layout):
    doc,chunks,roots,fixtures,anchors=geometry(scene)
    homes={(x,y):k for x,y,k in json.loads(scene['terrain_territories'])}
    seam=topology(chunks,homes)
    roads=road_checks(doc,chunks,roots,fixtures,scene)
    xyz=np.array([n['world_xyz_m'] for n in layout['nodes']])
    errors=[np.linalg.norm(np.asarray(scene.objects[f"Origin.{n['number']:02}_{n['id']}"].matrix_world.translation)-p)
            for n,p in zip(layout['nodes'],xyz)]
    ends={'zipline_lower':(xyz[10]+[1.25,-4.85,1.82],xyz[8]+[-.75,-3.15,.66]),
          'zipline_upper':(xyz[15]+[-2.1,5.35,1.82],xyz[17]+[2.55,-3.35,.66])}
    cable={key:float(np.max(np.linalg.norm(np.asarray(anchors[key])-val,axis=1))) for key,val in ends.items()}
    report=dict(seams=seam,roads=roads,max_node_error_m=float(max(errors)),zipline_endpoint_errors_m=cable)
    failures=[]
    if (seam['connected_regions_per_chunk']!=[1]*5 or any(seam[k] for k in (
            'misassigned_triangles','unpaired_interior_edges','inconsistent_edges','nonmanifold_edges','folded_triangles'))
            or seam['max_shared_xy_height_difference_m']>.0001 or seam['projected_area_error_m2']>1.e-5):
        failures.append('Primary terrain topology')
    for key,row in roads['roads'].items():
        if (row['quarter_fractions']!=[0,.25,.5,.75,1] or
                any(row.get(s,0) for s in ('ground_misses','film_misses','plant_misses','fixture_misses'))):
            failures.append('Road '+key)
    if len(roads['roads'])!=40 or roads['global_contact_failures']:failures.append('Prop contacts or road count')
    if max([*errors,*cable.values()])>=.001:failures.append('Node or cable registration')
    from ch2_coplanar import triangles,operations
    draw=[triangles(scene.objects[name].data) for name,_,_ in CHUNKS]
    q=np.concatenate(draw).astype('d')
    _,overlaps,_,_=operations(q,np.zeros(len(q),'i'))
    cuts=np.cumsum([len(t) for t in draw])
    report['global_near_coplanar_pairs']=len(overlaps)
    report['interchunk_near_coplanar_pairs']=sum(np.searchsorted(cuts,a,side='right')!=np.searchsorted(cuts,b,side='right')
                                                 for a,b in overlaps)
    report['interchunk_near_coplanar_pairs']=int(report['interchunk_near_coplanar_pairs'])
    if overlaps:failures.append('Near-coplanar draw interiors')
    report['failures']=failures
    return report


def require_survey(scene,layout):
    survey=verify(scene,layout)
    if survey['failures']:
        raise ValueError(f"Terrain/contact survey: {survey['failures']}; {survey['roads']['examples'][:8]}")
    return survey
