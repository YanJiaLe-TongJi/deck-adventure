"""Reopen Gate 1 from disk and measure the evaluated, world-space meshes, in metres."""
import hashlib
import json
import math
from pathlib import Path
import sys

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree

ROOT=Path(__file__).resolve().parents[2]
REVIEW=ROOT/'Review'
sys.dont_write_bytecode=True
sys.path[:0]=[str(ROOT/'Source/layout'),str(ROOT/'Source/verification')]
from ch2_stream_mesh import CARDS,restore_sources
TEXTURES={'cliff_granite','snow_cobble','glacier_ice','glacier_water','frozen_falls',
          'cliff_timber','fortress_stone','slate_roof','demon_banner','iron_chain'}
FINISH_TILES={'winter_ground','winter_track','shore_ice','snow_drift','stone_step','ancient_stone','icicle_crystal','dome_slate',
              'window_glow','cavern_ember','tent_canvas','pine_foliage','mist_ribbon'}
ACCEPTED_LAYOUT_SHA256='4cb18e328027f1ab76cc7a3484f640d2db52e19694b2271ad314563f1a23a10d'
CAMERAS=['01_Overview_Master','02_Zipline_Drop_View','03_Valley_Floor_View','04_Summit_Fortress_Cavern',
         '05_Summit_Gates_Hierarchy','06_Trifort_West_Facade','07_Trifort_Passage_Section']
# Independent fingerprints from the accepted layout before the three authorized relocations.
FIXED_STATIONS='5691d9fdbdcdb6712235ae5e240b3506d73089e33e74a767d229544ac030b635'
EDGES_SHA256='6a234b2b6748724c74df0533c8bd62887f90818044a2d4ebd115b6366e4aa4e8'
RETAINED_MESHES_SHA256='c6cf4ba3a054d070fdb89c47d0083025d645f6885e27b23c79d260fd9f53a5f5'
HALLS={24:(3.6,3.2,0),23:(4.2,3.8,2),19:(3.8,3.3,1)}
GATE_ROADS={7:['07_17'],8:['08_03'],9:['04_09'],11:['11_16'],14:['14_15'],15:['14_15','15_11'],
            17:['16_17'],18:['14_18'],19:['19_25'],20:['20_19'],23:['23_25'],24:['24_25']}


REGISTRATION_REFERENCE='2b8aa4dcf153243cd57500b26730fa30c34f29c6147ac1d5a7427f788472af84'
REGISTRATION_PINS=(
    (-53.835, 44.674, 36.967, 114.5, 44.5),
    (14.222, 50.097, 31.693, 609.5, 72.5),
    (-18.505, 43.618, 29.438, 371.5, 102.5),
    (-14.617, 41.136, 26.565, 396.5, 129.5),
    (48.317, 41.981, 32.0, 855.5, 147.5),
    (-47.626, 28.026, 20.181, 161.5, 212.5),
    (45.289, 34.348, 30.896, 831.5, 199.5),
    (-5.485, 23.444, 24.0, 450.5, 259.5),
    (27.778, 21.625, 29.35, 697.5, 280.5),
    (31.83, 18.389, 28.699, 724.5, 306.5),
    (-43.841, 11.459, 7.644, 183.5, 346.5),
    (47.184, 16.324, 27.5, 834.5, 334.5),
    (36.461, 11.737, 26.337, 752.5, 361.5),
    (-50.658, 2.744, 7.842, 132.5, 396.5),
    (48.011, 9.121, 25.867, 835.5, 388.5),
    (-58.984, -7.124, 17.215, 54.5, 443.5),
    (-52.751, -9.531, 9.608, 105.5, 472.5),
    (-45.479, -12.364, 5.0, 156.5, 500.5),
    (-49.155, -16.554, 3.651, 130.5, 526.5),
    (58.414, -8.145, 19.11, 887.5, 526.5),
    (62.609, -11.553, 18.571, 916.5, 554.5),
    (63.27, -15.235, 17.008, 916.5, 582.5),
    (21.843, -22.528, 13.893, 611.5, 607.5),
    (-40.124, -31.508, 0.054, 180.5, 631.5),
    (-56.708, -36.74, 11.149, 50.5, 657.5),
    (-23.838, -34.088, 1.165, 283.5, 659.5),
    (-51.259, -40.371, -1.514, 102.5, 684.5),
    (-11.701, -37.089, -1.551, 361.5, 686.5),
    (-34.856, -42.879, 0.359, 205.5, 712.5),
    (-3.334, -40.398, -2.075, 414.5, 713.5),
    (-34.523, -46.799, -0.396, 204.5, 739.5),
    (-55.059, -51.53, 10.35, 47.5, 767.5),
    (5.424, -47.686, -2.966, 467.5, 768.5),
)


class Surface:
    def __init__(self,ob,deps):
        evaluated=ob.evaluated_get(deps);mesh=evaluated.to_mesh();mesh.calc_loop_triangles()
        pts=[evaluated.matrix_world@v.co for v in mesh.vertices]
        tri=[tuple(p.vertices) for p in mesh.loop_triangles]
        self.tree=BVHTree.FromPolygons(pts,tri,all_triangles=True,epsilon=.00004)
        self.xyz=np.array(pts,dtype=float);idx=np.asarray(tri);self.tri=self.xyz[idx]
        self.drawn=np.unique(idx)
        evaluated.to_mesh_clear()

    def hit(self,p,up=.35,down=.7):
        pt,_,_,_=self.tree.ray_cast(p+V((0,0,up)),V((0,0,-1)),up+down)
        return pt.z if pt is not None else None


def even_samples(pts):
    p=np.array(pts);dist=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
    valid=np.r_[True,np.diff(dist)>1e-7];p=p[valid];dist=dist[valid]
    s=np.r_[np.arange(0,dist[-1],.5),dist[-1]]
    values=np.column_stack([np.interp(s,dist,p[:,k]) for k in range(3)])
    return dist[-1],s,values


def retained_geometry(nodes):
    """Compare ordered non-flame face corners and materials with the pre-winter master."""
    meshes=sorted((o for o in bpy.context.scene.objects if o.type=='MESH' and
                   (o.get('trifort_part') or o.get('gate_hardware') or
                    o.name in ('25 • landmark fabric','25 • carved landmark details') or
                    o.get('role') in ('zip_station','zipline','trolley'))),key=lambda o:o.name)
    digest=hashlib.sha256()
    for ob in meshes:
        digest.update(ob.name.encode('utf-8')+b'\0')
        digest.update(np.asarray(ob.matrix_world,dtype='<f4').tobytes())
        mesh=ob.data
        from ch2_uv import values
        names=[m.name for m in mesh.materials];mi=values(mesh.polygons,'material_index',1,'i')
        keep=~np.isin(np.asarray(names)[mi],['ember','fire','heart','fire_strip'])
        counts=values(mesh.polygons,'loop_total',1,'i')
        indices=values(mesh.loops,'vertex_index',1,'i')
        digest.update(counts[keep].tobytes())
        digest.update(values(mesh.vertices,'co',3,'f')[indices[np.repeat(keep,counts)]].tobytes())
        digest.update('\0'.join(names[i] for i in mi[keep]).encode('utf8'))
    return len(meshes),digest.hexdigest()


def runtime_landmarks(scene,require):
    """Compare the fixed cables and landmark envelopes to the accepted pre-repair master."""
    from ch2_uv import values
    cable_hashes={'zipline_lower':'4d4e75011904d2935b0610d70b5a36669f4eeda7351be3d583f87bbc02ce039c',
                  'zipline_upper':'e7c52d8b62aab9f5b89b028fbc6b8442554efe9b2333bea9d2578707d11ad2c0'}
    for name,digest in cable_hashes.items():
        m=scene.objects[name].data
        co=values(m.vertices,'co',3,'f')[values(m.loops,'vertex_index',1,'i')]
        require(hashlib.sha256(co.tobytes()).hexdigest()==digest,'Original cable profile '+name)
    bounds={'19 • South domed bastion / roof':[29.103,24.088,37.15,36.894,32.911,45.92],
        '19 • South domed bastion / through vault':[25.723,23.577,28.305,38.128,33.423,38.105],
        '23 • High command keep / roof':[26.58,32.061,41,36.42,43.939,50.28],
        '23 • High command keep / through vault':[24.123,31.554,28.63,37.3,44.42,47.59],
        '24 • North lancet ward / roof':[25.924,42.946,38.2,34.076,52.054,43.65],
        '24 • North lancet ward / through vault':[22.759,42.894,29.661,34.955,52.647,38.815],
        '25 • landmark fabric':[37.199,46.433,29.944,59.443,57.653,45.021]}
    errors={}
    for name,reference in bounds.items():
        ob=scene.objects[name];m=np.array(ob.matrix_world)
        co=values(ob.data.vertices,'co',3,'f')[np.unique(values(ob.data.loops,'vertex_index',1,'i'))]@m[:3,:3].T+m[:3,3]
        errors[name]=float(np.max(abs(np.r_[co.min(0),co.max(0)]-reference)))
        require(errors[name]<.15,'Changed landmark extent '+name)
    return dict(cable_geometry_sha256=cable_hashes,landmark_extent_errors_m=errors)


def point_tri(p,tri):
    """Squared point/triangle distances, including projected interiors and all edges."""
    a,b,c=tri[:,0],tri[:,1],tri[:,2];ab=b-a;ac=c-a;v=p-a
    dot=lambda x,y:np.sum(x*y,axis=-1)
    n=np.cross(ab,ac);n2=dot(n,n)
    u=dot(np.cross(v,ac),n);w=dot(np.cross(ab,v),n)
    face=(n2>1e-22)&(u>=0)&(w>=0)&(u+w<=n2*(1+1e-10))
    res=np.where(face,dot(v,n)**2/np.maximum(n2,1e-30),np.inf)
    for f,g in ((a,b),(b,c),(c,a)):
        d=g-f;t=np.clip(dot(p-f,d)/np.maximum(dot(d,d),1e-20),0,1)
        v=p-f-d*t[:,None];res=np.minimum(res,dot(v,v))
    return res


def edge_edge(a,b,c,d):
    """Squared minimum distance of finite segments, including parallel and endpoint cases."""
    u=b-a;v=d-c;w=a-c
    dot=lambda x,y:np.sum(x*y,axis=-1)
    aa=dot(u,u);bb=dot(u,v);cc=dot(v,v);dd=dot(u,w);ee=dot(v,w)
    det=aa*cc-bb*bb
    s=np.clip(np.where(det>1e-14,(bb*ee-cc*dd)/np.maximum(det,1e-20),0.),0,1)
    t=np.clip((bb*s+ee)/np.maximum(cc,1e-20),0,1)
    s=np.clip((bb*t-dd)/max(aa,1e-20),0,1)
    q=w+s[:,None]*u-t[:,None]*v
    return dot(q,q)


def mesh_distance(cable,objects):
    # BVH catches piercing faces. For separated meshes, test vertex/face and edge/edge features.
    # AABB lower bounds only prune pairs that cannot improve the current exact upper bound.
    for name,part in objects.items():
        if cable.tree.overlap(part.tree):return 0.,name
    tri=np.concatenate([p.tri for p in objects.values()])
    owners=np.concatenate([np.full(len(p.tri),i) for i,p in enumerate(objects.values())])
    names=list(objects);low=tri.min(1);high=tri.max(1)
    best=min(np.min(np.sum((tri[:,0]-pt)**2,axis=1)) for pt in cable.xyz)
    best_name=None
    for t in cable.tri:
        delta=np.maximum(np.maximum(low-t.max(0),t.min(0)-high),0)
        ix=np.flatnonzero(np.sum(delta*delta,axis=1)<=best+1.e-6)
        if not len(ix):continue
        others=tri[ix];d2=np.full(len(ix),np.inf);tile=np.broadcast_to(t,others.shape)
        for j in range(3):
            d2=np.minimum(d2,point_tri(t[j],others))
            d2=np.minimum(d2,point_tri(others[:,j],tile))
            for k in range(3):
                d2=np.minimum(d2,edge_edge(t[j],t[(j+1)%3],others[:,k],others[:,(k+1)%3]))
        i=int(np.argmin(d2))
        if d2[i]<=best+1e-10:best=float(d2[i]);best_name=names[owners[ix[i]]]
    return math.sqrt(best),best_name


def overlap_area(a,b):
    """Clip one XY triangle against the three oriented half-planes of the other."""
    def cross(u,v):return u[0]*v[1]-u[1]*v[0]
    direction=1 if cross(b[1]-b[0],b[2]-b[0])>0 else -1
    polygon=list(a)
    for i in range(3):
        if not polygon:return 0.
        edge=b[(i+1)%3]-b[i];prev=polygon[-1];dp=direction*cross(edge,prev-b[i]);out=[]
        for q in polygon:
            dq=direction*cross(edge,q-b[i])
            if (dq>0)!=(dp>0):out.append(prev+(q-prev)*(dp/(dp-dq)))
            if dq>=0:out.append(q)
            prev=q;dp=dq
        polygon=out
    return abs(sum(cross(polygon[i]-polygon[0],polygon[i+1]-polygon[0]) for i in range(1,len(polygon)-1)))*.5 if polygon else 0.


def footprint_intersections(decks):
    tiles={}
    for k,d in decks.items():
        t=d.tri[:,:,:2];u=t[:,1]-t[:,0];v=t[:,2]-t[:,0]
        t=t[abs(u[:,0]*v[:,1]-u[:,1]*v[:,0])>.000001]
        tiles[k]=(t,t.min(1),t.max(1))
    keys=list(tiles);bad=[]
    for i,k in enumerate(keys):
        a,al,ah=tiles[k]
        for l in keys[i+1:]:
            b,bl,bh=tiles[l];lb=bl.min(0);hb=bh.max(0)
            subset=np.flatnonzero(np.all((ah>lb)&(al<hb),axis=1));area=0.
            for ix in subset:
                bb=np.flatnonzero(np.all((bh>al[ix])&(bl<ah[ix]),axis=1))
                for j in bb:area+=overlap_area(a[ix],b[j])
            if area>.0001:bad.append([k,l,round(area,5)])
    return bad


def cavern_seam(pad,deck,port,outward,width):
    """Independently reconstruct the aperture of the deep cavern apron from its top triangles."""
    across=V((0,0,1)).cross(outward)
    top=pad.tri[np.all(abs(pad.tri[:,:,2]-port.z)<.002,axis=1)]-np.asarray(port)
    u=top@np.asarray(across);v=top@np.asarray(outward)
    lateral=np.unique(np.r_[np.linspace(-width/2,width/2,19),u[abs(u)<width/2]])
    errors=[]
    for x in lateral:
        distances=[]
        for i in range(3):
            j=(i+1)%3;span=u[:,j]-u[:,i]
            ok=(np.minimum(u[:,i],u[:,j])<=x+1e-6)&(np.maximum(u[:,i],u[:,j])>=x-1e-6)&(abs(span)>1e-7)
            distances.extend(v[ok,i]+(v[ok,j]-v[ok,i])*(x-u[ok,i])/span[ok])
        if not distances:return [float('inf')]
        q=port+across*float(x)+outward*float(max(distances))
        errors.append(max(pad.tree.find_nearest(q)[3],deck.tree.find_nearest(q)[3]))
    return errors


def clearance_sweep(guide,deck,pad_a,pad_b,width):
    """A closed pedestrian volume across the full carriageway, following its actual treads."""
    pts=[guide.matrix_world@v.co for v in guide.data.vertices]
    raw=np.array(pts);dist=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(raw,axis=0),axis=1))]
    stations=np.unique(np.r_[dist,np.arange(0,dist[-1],.22)])
    coords=np.column_stack([np.interp(stations,dist,raw[:,k]) for k in range(3)])
    widths=guide.data.attributes.get('paved_width_m')
    radii=(np.interp(stations,dist,[v.value for v in widths.data])*.5 if widths
           else np.full(len(coords),width*.5))
    verts=[];faces=[]
    for i,c in enumerate(coords):
        # Use separated samples to keep the lateral axis stable at a short tread joint.
        lo=max(0,np.searchsorted(stations,stations[i]-.15)-1)
        hi=min(len(coords)-1,np.searchsorted(stations,stations[i]+.15))
        side=V((0,0,1)).cross(V(coords[hi]-coords[lo])).normalized()
        q=V(c);sides=(q-side*radii[i],q+side*radii[i])
        def floor(p):
            choices=[z for sf in (deck,pad_a,pad_b) if (z:=sf.hit(p)) is not None]
            return min(choices,key=lambda z:abs(z-q.z)) if choices else q.z
        fl=[floor(p) for p in sides];j=len(verts)
        for ix,dz in ((0,.18),(1,.18),(1,2.15),(0,2.15)):
            p=sides[ix];verts.append((p.x,p.y,fl[ix]+dz))
        if i:
            for k in range(4):
                l=(k+1)%4;faces.append((j-4+k,j-4+l,j+l,j+k))
    j=len(verts)-4;faces.extend(((3,2,1,0),(j,j+1,j+2,j+3)))
    tree=BVHTree.FromPolygons(verts,faces,epsilon=.00001)
    xyz=np.array(verts)
    return tree,xyz.min(0),xyz.max(0)


def clip_triangles(triangles,limits):
    """Exact 3-D clipping, including grille tips and the edges between vertical ray samples."""
    for axis,lo,hi in limits:
        triangles=triangles[(triangles[:,:,axis].max(1)>=lo)&(triangles[:,:,axis].min(1)<=hi)]
    points=[]
    for tri in triangles:
        poly=list(tri)
        for axis,lo,hi in limits:
            for bound,sign in ((lo,1),(hi,-1)):
                if not poly:break
                out=[];a=poly[-1];da=sign*(a[axis]-bound)
                for b in poly:
                    db=sign*(b[axis]-bound)
                    if (da>=0)!=(db>=0):out.append(a+(b-a)*(da/(da-db)))
                    if db>=0:out.append(b)
                    a,da=b,db
                poly=out
        points.extend(poly)
    return np.asarray(points)


def audit_hall(scene,k,ob,deck,pad,surface,require):
    up=V((0,0,1));frame=ob.matrix_world;origin=frame.translation
    right=frame.to_3x3()@V((1,0,0));forward=frame.to_3x3()@V((0,1,0))
    front,rear=ob['front_y_m'],ob['rear_y_m']
    grilles=[o for o in ob.children if o.get('gate_part')=='portcullis']
    w_min,h_min,expected_grilles=HALLS[k]
    require(len(grilles)==expected_grilles,f'Wrong number of raised grilles in hall {k}')
    rivets=[o for o in scene.objects if o.get('gate_hardware') and o.get('wing')==k]
    parts=[surface(o) for o in [ob]+grilles+rivets]
    shell=parts[0]
    local=(np.concatenate([p.tri for p in parts])-np.asarray(origin))@np.asarray(frame.to_3x3())
    # The clear width is the tightest uninterrupted rectangle across the whole pedestrian-height slab.
    wall=clip_triangles(local,[(1,front,rear),(2,.06,2.15)])
    left=wall[wall[:,0]<0,0];rightwall=wall[wall[:,0]>=0,0]
    width=float(min(rightwall)-max(left)) if len(left) and len(rightwall) else 0.
    overhead=clip_triangles(local[local[:,:,2].max(1)>.18],[(0,-1.2,1.2),(1,front,rear)])
    head=float(np.min(overhead[:,2])) if len(overhead) else 0
    floor_samples=[];finish_samples=[];misses=0;soffit_misses=0
    for y in np.linspace(front,rear,math.ceil((rear-front)/.085)+1):
        for x in np.linspace(-1.2,1.2,13):
            q=frame@V((x,y,0))
            heights=[z for sf in (pad,deck) if (z:=sf.hit(q)) is not None]
            if not heights:misses+=1;continue
            floor_samples.append(max(heights)-origin.z)
            finish=shell.hit(q,.085,.06)
            finish_samples.append(max(max(heights),finish if finish is not None else max(heights))-origin.z)
            if front+.29<y<rear-.29 and shell.tree.ray_cast(q+up*.20,up,15)[0] is None:soffit_misses+=1
    floor_range=max(floor_samples)-min(floor_samples) if floor_samples else math.inf
    require(floor_range<.005 and not misses,f'Incomplete or discontinuous hall floor {k}: {misses}, {floor_range}')
    require(not soffit_misses,f'Open roof inside barrel {k}: {soffit_misses}')
    head-=max(finish_samples,default=0.)
    require(width>=w_min and head>=h_min,f'Hall {k} clear opening {width:.3f} by {head:.3f} m')
    deps=bpy.context.evaluated_depsgraph_get();through=0
    for x in np.linspace(-1.2,1.2,9):
        for z in (.30,1.30,2.10):
            a=frame@V((x,front-.11,z))
            if not scene.ray_cast(deps,a,forward,distance=rear-front+.22)[0]:through+=1
    require(through==27,f'Blocked through-sightline in hall {k}: {through}/27')
    axis=scene.objects[f'Survey.{k:02}_25'];points=[axis.matrix_world@v.co for v in axis.data.vertices]
    align=(points[0]-origin).length
    east=max(abs((p-origin).dot(right)) for p in points[:axis['start_seam_index']+1])
    seam=(points[axis['start_seam_index']]-origin).dot(forward)
    require(align<.005 and east<.005 and seam>rear,f'Gate {k} is not centered over its outgoing road')
    return {'node':k,'edge':ob['gate_road'],'world_xyz_m':[round(v,4) for v in origin],'alignment_error_m':round(align,6),
            'projected_jamb_clear_width_m':round(width,4),'minimum_headroom_over_2p4m_lane_m':round(head,4),
            'required_width_height_m':[w_min,h_min],'portal_to_portal_depth_m':round(rear-front,3),
            'floor_probes':len(floor_samples),'floor_misses':misses,'soffit_misses':soffit_misses,
            'floor_variation_m':round(floor_range,6),'highest_finished_tread_above_datum_m':round(max(finish_samples),6),
            'clear_through_rays':through,'through_rays':27,
            'raised_grilles':len(grilles)}


def audit_defences(scene,nodes,decks,pads,surface,require):
    up=V((0,0,1));metrics={};actual={};hits=[];works={}
    for n in nodes:
        k=n['number'];col=bpy.data.collections[f"{k:02}_{n['id']}"]
        expected=(n['fortification_tier'],n['difficulty_band'])
        anchor=next(o for o in col.objects if o.get('role')=='node_center')
        require(expected[0] in ('main_citadel','aux_gate','outpost','wild') and
                expected[1] in ('elite','hard','normal','light'),f'Unknown defence classification at {k}')
        for owner in (col,anchor):
            require((owner.get('fortification_tier'),owner.get('difficulty_band'))==expected,f'Defence metadata at {k}')
        for ob in col.objects:
            if not ob.get('fortification_new'):continue
            sf=surface(ob);works[ob.name]=(sf,sf.xyz.min(0),sf.xyz.max(0))
            require(expected[0]!='wild',f'Fortification on wild node {k}')
            edge=ob.get('gate_road')
            if not edge:continue
            actual.setdefault(k,[]).append(edge)
            deck=decks[edge];guide=scene.objects['Survey.'+edge]
            if k in HALLS:
                metrics[ob.name]=audit_hall(scene,k,ob,deck,pads[k],surface,require)
                continue
            points=[guide.matrix_world@v.co for v in guide.data.vertices][guide['start_seam_index']:guide['end_seam_index']+1]
            xy=np.array(points)
            dist=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(xy[:,:2],axis=0),axis=1))]
            def at(s):return V(tuple(np.interp(s,dist,xy[:,i]) for i in range(3)))
            station=ob['gate_station_m'];q=at(station);origin=ob.matrix_world.translation
            alignment=(origin-q).length;require(alignment<.025,f'Gate off the road survey: {ob.name}')
            right=(ob.matrix_world.to_3x3()@V((1,0,0))).normalized()
            forward=(ob.matrix_world.to_3x3()@V((0,1,0))).normalized()
            along=at(station+.22)-at(station-.22);along.z=0;along.normalize()
            # Across the physical threshold, rays in both directions must meet jambs,
            # while a vertical ray must meet an actual overhead member.
            widths=[]
            grilles=[child for child in ob.children if child.get('gate_part')=='portcullis']
            require(not grilles,f'Unexpected portcullis at outer checkpoint: {ob.name}')
            members=[sf]+[surface(child) for child in grilles]
            for offset in (0,-.65,.65):
                for h in (.62,1.30,1.86):
                    start=q+forward*offset+up*h
                    d=[sf.tree.ray_cast(start,right*sg,5.1)[3] for sg in (-1,1)]
                    if None not in d:widths.append(sum(d)*abs(forward.dot(along)))
            overhead=sf.tree.ray_cast(q+up*.20,up,14)[3]
            require(bool(widths) and overhead is not None,f'Gate lacks physical jambs or lintel: {ob.name}')
            # Per-lane headroom includes the tips of a raised portcullis and the uphill
            # lip of a sloped approach. Values use the deck below each individual ray.
            heights=[]
            for s in np.arange(max(0,station-2.4),min(dist[-1],station+2.4)+.001,.075):
                center=at(s);v=up.cross(at(s+.08)-at(s-.08)).normalized()
                for x in np.linspace(-1.2,1.2,25):
                    p=center+v*float(x);z=deck.hit(p)
                    if z is None:continue
                    for member in members:
                        d=member.tree.ray_cast(V((p.x,p.y,z+.18)),up,14)[3]
                        if d is not None:heights.append(d+.18)
            width=min(widths,default=0);height=min(heights,default=0)
            require(width>=2.4 and height>=2.15,f'{ob.name} clear opening {width:.3f} by {height:.3f} m')
            metrics[ob.name]={'node':k,'edge':edge,'station_from_road_seam_m':round(station,3),
                'alignment_error_m':round(alignment,6),'projected_jamb_clear_width_m':round(width,4),
                'minimum_headroom_over_2p4m_lane_m':round(height,4)}
    require({k:sorted(v) for k,v in actual.items()}==GATE_ROADS,'Missing or misassigned checkpoint on a guarded road')
    # Every added dressing mesh, including the whole grove, rubble, and the hanging
    # bridge links, participates in the same full-width sweep as the original defences.
    finished={}
    for ob in scene.objects:
        if ob.type=='MESH' and ob.get('polish_obstacle'):
            part=surface(ob);finished[ob.name]=(part,part.xyz.min(0),part.xyz.max(0))
            if ob.get('fortification_new'):works[ob.name]=finished[ob.name]
    cave=surface(scene.objects['25 • landmark fabric'])
    cavern_checks=[]
    for edge,deck in decks.items():
        a,b=map(int,edge.split('_'))
        volume,low,high=clearance_sweep(scene.objects['Survey.'+edge],deck,pads[a],pads[b],scene.objects['Road.'+edge]['width_m'])
        candidates={**works,**finished}
        if b==25:
            cavern_checks.append(edge)
            candidates={**candidates,'25 • landmark fabric':(cave,cave.xyz.min(0),cave.xyz.max(0))}
        for name,(part,lo,hi) in candidates.items():
            if np.any(hi<low) or np.any(lo>high):continue
            overlap=volume.overlap(part.tree)
            if overlap:
                p=part.tri[overlap[0][1]].mean(0)
            else:
                # An isolated fitting wholly inside the volume need not touch its
                # boundary. From inside, an upward ray first exits through the lid.
                p=None
                mask=np.all((part.xyz>=low)&(part.xyz<=high),axis=1)
                for vertex in part.xyz[part.drawn[mask[part.drawn]]]:
                    _,normal,_,_=volume.ray_cast(V(vertex),up,2.24)
                    if normal is not None and normal.z>.10:
                        p=vertex;break
            if p is not None:hits.append({'edge':edge,'object':name,'near_xyz_m':np.round(p,2).tolist()})
    require(not hits,f'New structures enter a full-width walking envelope: {hits[:5]}')
    station_hits=[]
    for ob in scene.objects:
        if ob.get('role')!='zip_station':continue
        st=surface(ob)
        for name,(part,lo,hi) in works.items():
            if np.any(st.xyz.max(0)<lo) or np.any(st.xyz.min(0)>hi):continue
            if part.tree.overlap(st.tree):station_hits.append([ob.name,name])
    require(not station_hits,f'Fortification intersects a zipline platform or mechanism: {station_hits}')
    bodies={o['wing']:o for o in scene.objects if o.get('trifort_part')=='vault'}
    roofs={o['wing']:o for o in scene.objects if o.get('trifort_part')=='roof'}
    require(set(bodies)==set(roofs)==set(HALLS),'Missing wing or roof')
    crowns={k:float(surface(o).xyz[:,2].max()) for k,o in roofs.items()}
    require(crowns[23]>crowns[19]>crowns[24],'Incorrect three-wing roof silhouette')
    terrain=surface(next(o for o in scene.objects if o.get('role')=='terrain'))
    bonded={};street={}
    for k in (24,19):
        link=next(o for o in scene.objects if o.get('trifort_part')=='join' and o.get('wing')==k)
        wall=surface(link)
        connected=[v for v in (k,23) if wall.tree.overlap(surface(bodies[v]).tree)]
        buttress=surface(next(o for o in scene.objects if o.get('trifort_part')=='abutment' and o.get('wing')==k))
        keyed=bool(buttress.tree.overlap(terrain.tree) and buttress.tree.overlap(surface(bodies[k]).tree))
        bonded[str(k)]={'connected_wings':connected,'wing_wall_intersects_bastion_and_rock':keyed}
        require(len(connected)==2 and keyed,f'Unbonded curtain or cliff abutment at {k}')
        edge='23_24' if k==24 else '19_23';setbacks=[]
        for body in (bodies[k],bodies[23]):
            forward=np.asarray(body.matrix_world.to_3x3()@V((0,1,0)))
            y=(decks[edge].xyz-np.array(body.matrix_world.translation))@forward
            setbacks.append(float(body['front_y_m']-max(y)))
        setback=min(setbacks);street[edge]=round(setback,3)
        require(setback>.30,f'Lateral street {edge} runs inside the gate')
    return {'gate_count':len(metrics),'pedestrian_height_m':2.15,'central_lane_width_m':2.4,'gates':metrics,
            'roof_crowns_world_z_m':{str(k):round(v,3) for k,v in crowns.items()},'bonded_curtains':bonded,
            'west_cross_street_setback_m':street,
            'cavern_rock_and_brazier_full_width_checks':cavern_checks,
            'full_road_width_sweep_count':len(decks),'additional_finish_meshes_swept':len(finished),
            'full_width_intrusions':hits,'zip_station_intersections':station_hits}


def polish_metrics(scene,require):
    """Measure UV area from saved loop coordinates, separately from the authoring code."""
    total_v=total_f=total_t=meshes=0
    coverage={};violations=[];densities=[];per_node={};floors=[]
    def array(items,attribute,n,dtype):
        data=np.empty(len(items)*n,dtype=dtype);items.foreach_get(attribute,data)
        return data.reshape(-1,n) if n>1 else data
    for ob in scene.objects:
        if ob.type!='MESH' or ob.hide_render or not ob.data.polygons:continue
        mesh=ob.data;mesh.calc_loop_triangles();meshes+=1
        total_v+=len(mesh.vertices);total_f+=len(mesh.polygons);total_t+=len(mesh.loop_triangles)
        if ob.get('role')=='junction':floors.append(ob.vertex_groups.get(ob.users_collection[0].name) is not None)
        if ob.get('polish_station') or ob.get('trifort_part')=='vault':
            per_node[str(ob.get('polish_station') or ob['wing'])]=ob.name
        names=[]
        for m in mesh.materials:
            tiles=[n.image for n in m.node_tree.nodes if n.type=='TEX_IMAGE' and n.image] if m and m.node_tree else []
            names.append(Path(tiles[0].name).stem if tiles else '')
        if not any(names):continue
        require(mesh.uv_layers.active is not None,f'Missing UVs on {ob.name}')
        if not mesh.uv_layers.active:continue
        mat=array(mesh.polygons,'material_index',1,'i')
        painted=np.array([bool(k) and k not in CARDS for k in names])[mat]
        for j,name in enumerate(names):
            if name:coverage[name]=coverage.get(name,0)+int(np.sum(mat==j))
        sizes=np.array([bpy.data.images[name+'.png'].size[0] if name else 0 for name in names])[mat]
        tri=array(mesh.loop_triangles,'loops',3,'i')
        owner=array(mesh.loop_triangles,'polygon_index',1,'i');count=len(mat)
        uv=array(mesh.uv_layers.active.uv,'vector',2,'f').astype('d')[tri]
        s,t=uv[:,1]-uv[:,0],uv[:,2]-uv[:,0]
        pixel_area=np.bincount(owner,weights=abs(s[:,0]*t[:,1]-s[:,1]*t[:,0]),minlength=count)*sizes**2
        co=array(mesh.vertices,'co',3,'f').astype('d')@np.asarray(ob.matrix_world.to_3x3()).T
        verts=co[array(mesh.loop_triangles,'vertices',3,'i')]
        world_area=np.bincount(owner,weights=np.linalg.norm(np.cross(verts[:,1]-verts[:,0],verts[:,2]-verts[:,0]),axis=1),minlength=count)
        valid=painted&(world_area>2.e-8)
        d=np.sqrt(pixel_area[valid]/world_area[valid]);densities.extend(d)
        bad=(d<24)|(d>32)
        if np.any(bad):violations.append([ob.name,int(np.sum(bad)),round(float(d.min()),3),round(float(d.max()),3)])
    required=TEXTURES|FINISH_TILES
    if scene.get('polish_wave')==3:required=(required-{'pine_foliage'})|set(CARDS)
    if scene.get('massif_pixel_atlas'):required=required|{scene['massif_pixel_atlas']}
    require(set(k for k,v in coverage.items() if v)==required,'Incorrect set of paintings on rendered faces')
    require(not violations,f'Texel density out of 24–32 px/m on {violations[:7]}')
    require(len(per_node)==25 and len(floors)==25 and all(floors),'Expected 25 detailed landmarks and named apron vertex groups')
    mist=[o for o in scene.objects if o.get('mist_layer')]
    fog_top=max((ob.matrix_world@v.co).z for ob in mist for v in ob.data.vertices)
    deck_low=min((ob.matrix_world@v.co).z for ob in scene.objects if ob.get('role')=='road' for v in ob.data.vertices)
    cable_low=min((ob.matrix_world@v.co).z for ob in scene.objects if ob.get('role')=='zipline' for v in ob.data.vertices)
    require(len(mist)==4 and fog_top<min(deck_low,cable_low),'Mist intersects the road or cable elevation band')
    shaders=[m.node_tree.nodes.get('Principled BSDF') for m in bpy.data.materials if m.node_tree and
             any(n.type=='TEX_IMAGE' for n in m.node_tree.nodes)]
    rough=[p.inputs['Roughness'].default_value for p in shaders]
    specular=[p.inputs['Specular IOR Level'].default_value for p in shaders]
    require(min(rough)>=.89 and max(specular)<=.13,'A painted material exceeds the matte highlight budget')
    return {'renderable_mesh_objects':meshes,'vertices':total_v,'polygons':total_f,'loop_triangles':total_t,
            'landmark_detail_objects':per_node,'named_station_vertex_groups':sum(floors),
            'forest_trees':sum(o.get('tree_count',0) for o in scene.objects),
            'grounded_contact_clusters':sum(o.get('grounded_contact_clusters',0) for o in scene.objects),
            'point_lights':sum(o.type=='LIGHT' and o.data.type=='POINT' for o in scene.objects),
            'mist_layers':len(mist),'top_of_ribbon_fog_m':round(fog_top,3),
            'minimum_elevation_separation_above_fog_m':{'roads':round(deck_low-fog_top,3),'cables':round(cable_low-fog_top,3)},
            'textured_faces_by_image':coverage,'uv_density':{'metric':'area-equivalent texels per world metre per nondegenerate polygon',
            'faces_measured':len(densities),'min':round(min(densities),4),'max':round(max(densities),4),
            'median':round(float(np.median(densities)),4),'out_of_range':violations},
            'painted_materials':{'minimum_roughness':round(min(rough),3),'maximum_specular_ior_level':round(max(specular),3)}}


def audit_sites(scene,centers,pads,roads,terrain,surface,require):
    """Read top faces from the saved meshes. No authoring outline or shape tag drives these tests."""
    details={};circular=[];counts=[]
    def hull(points):
        pts=sorted(set((float(x),float(y)) for x,y in points))
        def chain(seq):
            result=[]
            for p in seq:
                while len(result)>=2:
                    a,b=result[-2:]
                    if (b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0])>1e-7:break
                    result.pop()
                result.append(p)
            return result
        return np.array(chain(pts)[:-1]+chain(reversed(pts))[:-1])
    for n,pad in pads.items():
        tri=pad.tri[np.all(abs(pad.tri[:,:,2]-centers[n].z)<.002,axis=1)]
        xy=tri[:,:,:2];h=hull(xy.reshape(-1,2));nextp=np.roll(h,-1,axis=0)
        edges=nextp-h;length=np.linalg.norm(edges,axis=1)
        area=float(abs(np.sum(h[:,0]*nextp[:,1]-h[:,1]*nextp[:,0]))/2)
        covered=float(abs(np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])[:,2]).sum()/2)
        circ=4*math.pi*area/length.sum()**2
        dims=[]
        for axis in edges/length[:,None]:
            dims.append(sorted([np.ptp(h@axis),np.ptp(h@np.array((-axis[1],axis[0]))) ]))
        short,long=min(dims,key=lambda d:d[0]*d[1])
        ratio=long/short
        if circ>.935 and ratio<1.35:circular.append(n)
        require(.962<covered/area<1.008 if n in (7,12,15,17) else .44<covered/area<1.01,
                f'Invalid top coverage at {n}: {covered/area:.4f}')
        details[n]={'shape':scene.objects[f'Junction.{n:02}'].get('site_form'),'top_area_m2':round(covered,3),
                    'oriented_bounds_m':[round(float(long),3),round(float(short),3)],
                    'hull_circularity':round(float(circ),5),'top_to_hull':round(covered/area,4)}
        if n in (8,12,21):require(ratio>1.7,f'Bridge deck widened into a plaza at {n}')
        if n in (6,16):require(covered/area<.94,f'Missing inside corner at trestle {n}')
        if n==11:require(long>13 and ratio>1.75,'Gallery forecourt no longer follows the arches')
        if n==17:require(covered>140 and covered/area>.97,'Camp yard too small for the stockade')
        if n==25:require(long>14 and ratio>1.80,'Cavern threshold has lost its splayed apron')
    require(not circular,f'Circular station decks: {circular}')
    require(len(set(r['shape'] for r in details.values()))==25,'Missing or duplicate site design')
    banks={1,2,4,5,10,13}
    water=surface(next(o for o in scene.objects if o.get('role')=='water'))
    flooded=[];water_probes=0
    attached={};ground_fail=[];width_min=10.;width_max=0.;pavement=[];width_errors=[];landings=[]
    for edge in roads:
        a,b=map(int,edge.split('_'))
        guide=scene.objects['Survey.'+edge]
        widths=[v.value for v in guide.data.attributes['paved_width_m'].data]
        width_min=min(width_min,min(widths));width_max=max(width_max,max(widths))
        # Measure both visible edges of the actual deck on nearly straight cross sections.
        # Survey widths are compared to these ray hits, independently of the builder.
        deck=surface(scene.objects['Road.'+edge]);verts=guide.data.vertices
        start,end=guide['start_seam_index'],guide['end_seam_index']
        survey=np.asarray([list(v.co) for v in verts]);seg=np.diff(survey[:,:2],axis=0)
        length=np.linalg.norm(seg,axis=1);arc=np.r_[0.,np.cumsum(length)]
        directions=seg/np.maximum(length[:,None],1.e-9)
        for i in np.unique(np.linspace(start+3,end-3,11).astype(int)):
            if not start+1<i<end-1:continue
            q=verts[i].co;before=q-verts[i-2].co;after=verts[i+2].co-q
            before.z=after.z=0
            if before.normalized().dot(after.normalized())<.993:continue
            side=V((0,0,1)).cross(before+after).normalized();sides=[]
            for sign in (-1,1):
                lo,hi=0.,widths[i]*.80
                for _ in range(14):
                    x=(lo+hi)*.5
                    if deck.hit(q+side*(sign*x),.45,.75) is not None:lo=x
                    else:hi=x
                sides.append(lo)
            measured=sum(sides)
            pavement.append(measured)
            if abs(measured-widths[i])<=.12:continue
            # A level hairpin has two strips of paving. A transverse ray
            # can continue onto the next leg without crossing any open air.
            # Independently locate that second leg for the entire extra width.
            half=widths[i]*.5;shared=measured>widths[i] and min(sides)>=half-.12
            heading=np.array([side.y,-side.x])
            for sign,reach in zip((-1,1),sides):
                if reach<=half+.06:continue
                for offset in np.linspace(half+.06,reach-.02,7):
                    xy=survey[i,:2]+np.array([side.x,side.y])*sign*offset
                    t=np.clip(((xy-survey[:-1,:2])*seg).sum(1)/np.maximum(length**2,1.e-12),0,1)
                    dist=np.linalg.norm(survey[:-1,:2]+t[:,None]*seg-xy,axis=1)
                    z=survey[:-1,2]+t*np.diff(survey[:,2])
                    width=np.asarray(widths[:-1])+t*np.diff(widths)
                    other=(abs(arc[:-1]+t*length-arc[i])>.70)&(abs(directions@heading)<.985)
                    shared &= bool(np.any(other&(dist<=width*.5+.07)&(abs(z-q.z)<=.34)))
            record=(edge,int(i),round(measured,3),round(widths[i],3))
            (landings if shared else width_errors).append(record)
        if not ({a,b}&banks) and edge not in ('09_14','14_18'):continue
        deck=surface(scene.objects['Road.'+edge])
        raw=[v.co.copy() for v in guide.data.vertices]
        first,last=guide['start_seam_index'],guide['end_seam_index']
        tested=[];natural=[];bed=surface(scene.objects['Roadbed.'+edge])
        for i in range(first+1,last,3):
            q=raw[i]
            if 8 in (a,b) and q.x>-8.0:continue
            side=V((0,0,1)).cross(raw[i+1]-raw[i-1]).normalized()
            for offset in (-.8,0,.8):
                x=q+side*offset;top=deck.hit(x)
                if top is None:continue
                liquid=water.hit(x,4,8);water_probes+=1
                if liquid is not None and liquid>top+.03:flooded.append((edge,i,round(liquid-top,3)))
                z=terrain.hit(x,20,100)
                dz=top-z if z is not None else 1000.
                natural.append(dz)
                # The stone bedding carries a stepped track above excavated
                # rock. Count that solid only where its visible face is
                # physically below the pavement. Record bare rock separately.
                bedding=bed.hit(V((x.x,x.y,top-.0001)),0,1.)
                if bedding is not None:dz=min(dz,top-bedding)
                tested.append(dz)
                if not -.12<=dz<=.49:ground_fail.append((edge,i,round(dz,3)))
        if tested:attached[edge]={'probes':len(tested),'maximum_bed_depth_m':round(max(tested),3),
                                  'maximum_natural_rock_depth_m':round(max(natural),3)}
    bank_seats={}
    for n in sorted(banks|{9,14}):
        sf=pads[n];bounds=sf.xyz[:,:2];cz=centers[n].z;depths=[]
        for x in np.arange(bounds[:,0].min()+.39,bounds[:,0].max(),.73):
            for y in np.arange(bounds[:,1].min()+.39,bounds[:,1].max(),.73):
                q=V((x,y,cz));top=sf.hit(q,.055,.09)
                if top is None:continue
                g=terrain.hit(q,9,100);dz=top-g if g is not None else 1000.
                depths.append(dz);liquid=water.hit(q,4,8);water_probes+=1
                if liquid is not None and liquid>top+.03:flooded.append((n,[round(x,2),round(y,2)],round(liquid-top,3)))
        bank_seats[n]={'samples':len(depths),'maximum_depth_m':round(max(depths),3)}
        require(max(depths)<.60,f'Unsupported bank parcel {n}: {max(depths):.3f} m')
    require(not width_errors,f'Pavement width differs from survey: {width_errors[:8]}')
    require(not flooded,f'Liquid above a west-bank walking surface: {flooded[:8]}')
    require(not ground_fail,f'West bank trail separated from ground: {ground_fail[:8]}')
    require(width_min>=2.799 and width_max>=3.7 and width_max<=4.201,'Route widths lack the valley/fortress hierarchy')
    topcam=scene.objects.get('08_Degraphed_Topdown')
    require(topcam and topcam.type=='CAMERA' and list(topcam['plate_pixels'])==[1024,852],'Missing registered topdown camera')
    # Independent pixel-to-world correspondences picked on the unchanged reference viewport.
    plate=ROOT/'Reference/user_ref_degraph_topdown.jpg'
    require(hashlib.sha256(plate.read_bytes()).hexdigest()==REGISTRATION_REFERENCE,'Topdown reference image differs')
    rx,ry=scene.render.resolution_x,scene.render.resolution_y
    scene.render.resolution_x,scene.render.resolution_y=1024,852
    errors=[]
    for x,y,z,u,v in REGISTRATION_PINS:
        p=world_to_camera_view(scene,topcam,V((x,y,z)))
        errors.append(math.hypot(1024*p.x-u,852*(1-p.y)-v))
    scene.render.resolution_x,scene.render.resolution_y=rx,ry
    require(max(errors)<2.0,'Topdown camera is misregistered to the user reference')
    alignment={'size_px':[1024,852],'control_points':len(errors),'max_px':round(max(errors),3),
               'rms_px':round(math.sqrt(sum(e*e for e in errors)/len(errors)),3)}
    return {'reference_registration':alignment,'circular_node_decks':circular,'authored_sites':len(details),'site_measurements':details,
            'west_bank_ground_tests':attached,'bank_parcel_tests':bank_seats,'water_probes':water_probes,'flooded_walk_probes':flooded,'separated_west_bank_probes':ground_fail,
            'actual_paved_width_range_m':[round(width_min,3),round(width_max,3)],
            'mesh_width_cross_sections':len(pavement),'measured_width_range_m':[round(min(pavement),3),round(max(pavement),3)],
            'shared_switchback_landings':landings,'mesh_width_mismatches':width_errors}


def selected_blend():
    if '--blend' in sys.argv:
        return Path(sys.argv[sys.argv.index('--blend')+1]).resolve()
    return Path(bpy.data.filepath).resolve() if bpy.data.filepath else REVIEW/'Chapter02_Blockout.blend'


def report_file():
    return REVIEW/('polished_check_report.json' if selected_blend().stem=='Chapter02_GlacierCanyon' else 'blockout_check_report.json')


def run():
    target=selected_blend()
    if not bpy.data.filepath or Path(bpy.data.filepath).resolve()!=target:
        bpy.ops.wm.open_mainfile(filepath=str(target))
    scene=bpy.context.scene;deps=bpy.context.evaluated_depsgraph_get()
    src=ROOT/'Source/layout/chapter-two.json';layout=json.loads(src.read_text(encoding='utf-8'))
    nodes=layout['nodes'];byid={n['id']:n['number'] for n in nodes}
    polished=scene.get('polish_wave',0)>=1 or target.stem=='Chapter02_GlacierCanyon'
    issues=[];data={'status':'FAIL','blend':target.name,
                    'blend_sha256':hashlib.sha256(target.read_bytes()).hexdigest(),
                    'layout_sha256':hashlib.sha256(src.read_bytes()).hexdigest()}
    def require(ok,msg):
        if not ok:issues.append(msg)
    if scene.get('polish_wave')==3:
        from ch2_stream_check import check_streams
        data['performance']=check_streams(scene,layout,ROOT,require)
        restore_sources(scene)
        deps=bpy.context.evaluated_depsgraph_get()
    if polished:
        require(data['layout_sha256']==ACCEPTED_LAYOUT_SHA256,'The accepted 25-station layout bytes changed')
        require(scene.render.engine=='CYCLES' and scene.cycles.device=='CPU' and scene.cycles.use_denoising,'Cycles CPU / denoising')
    survey_hash=hashlib.sha256(json.dumps([(n['id'],n['world_xyz_m']) for n in nodes]+layout['edges'],
        ensure_ascii=False,sort_keys=True,separators=(',',':')).encode()).hexdigest()
    fixed=[(n['number'],n['id'],None if n['number'] in HALLS else n['world_xyz_m']) for n in nodes]
    fixed_hash=hashlib.sha256(json.dumps(fixed,ensure_ascii=False,separators=(',',':')).encode()).hexdigest()
    edge_hash=hashlib.sha256(json.dumps(layout['edges'],ensure_ascii=False,sort_keys=True,separators=(',',':')).encode()).hexdigest()
    require(fixed_hash==FIXED_STATIONS and edge_hash==EDGES_SHA256,'Protected node coordinates, IDs or edge table changed')
    data['topology']={'all_node_ids_and_22_fixed_coordinates_sha256':fixed_hash,'original_edge_table_sha256':edge_hash,
                      'undirected_roads':sum(not e['directed'] for e in layout['edges']),'directed_ziplines':sum(e['directed'] for e in layout['edges'])}
    count,signature=retained_geometry(nodes)
    repaired=scene.get('nearfield_revision',0)>=2
    if repaired:
        require(count==26,'Missing protected landmark or cable component')
        data['runtime_landmarks']=runtime_landmarks(scene,require)
    else:require(count==26 and signature==RETAINED_MESHES_SHA256,'Approved fortress, cave or cable geometry changed')
    data['retained_geometry']={'protected_landmark_numbers':[19,23,24,25],'includes_zipline_rigs':True,'protected_mesh_count':count,'sha256':signature,
                               'matches_accepted_scene':signature==RETAINED_MESHES_SHA256}
    data['coordinates_and_topology_sha256']=survey_hash
    require(scene.unit_settings.system=='METRIC' and abs(scene.unit_settings.scale_length-1)<1e-8,'Units must be metres')
    centers={};deviations={};pads={};geometry={};landmarks={}
    def surface(ob):
        if ob.name not in geometry:geometry[ob.name]=Surface(ob,deps)
        return geometry[ob.name]
    for n in nodes:
        k=n['number'];expected=V(n['world_xyz_m']);col=bpy.data.collections.get(f"{k:02}_{n['id']}")
        anchors=[] if col is None else [ob for ob in col.objects if ob.get('role')=='node_center' and ob.get('node_id')==n['id']]
        require(len(anchors)==1,f"Missing or duplicate origin at {n['id']}")
        if len(anchors)!=1:continue
        centers[k]=anchors[0].matrix_world.translation.copy();error=(centers[k]-expected).length
        deviations[n['id']]=round(error,7);require(error<.05,f'Origin {k} differs by {error:.4f} m')
        if polished:require(error==0.,f'Non-zero station error at {k}')
        pad=next((ob for ob in col.objects if ob.get('role')=='junction'),None)
        require(pad is not None,f'No physical apron at {k}')
        if pad:pads[k]=surface(pad)
        for ob in col.objects:
            if ob.get('role')=='landmark':landmarks[k]=surface(ob)
    require(len(centers)==len(pads)==len(landmarks)==25,'Expected 25 physical stations')
    data['nodes']={'count':len(centers),'max_center_error_m':max(deviations.values()),'errors_m':deviations,
                   'valley_09_m':centers[9].z,'gallery_11_m':centers[11].z,'dam_18_m':centers[18].z,'upper_16_m':centers[16].z,'summit_25_m':centers[25].z}
    roads={};lines={};decksurfs={};bad={};terrain=surface(next(ob for ob in scene.objects if ob.get('role')=='terrain'))
    penetrating=[];obstructions=[];lateral_misses=[];bearing_misses=[];bearing_checks=0;all_steps=[];sample_count=0
    structures={o.name:surface(o) for o in scene.objects if o.get('role') in ('landmark','zip_station','trolley')}
    bounds={key:(sf.xyz.min(0),sf.xyz.max(0)) for key,sf in structures.items()}
    zaxis=V((0,0,1));horizontal=V((1,0,0));junction_error=0
    for e in layout['edges']:
        if e['directed']:continue
        a,b=byid[e['from']],byid[e['to']];sid=f'{a:02}_{b:02}';ob=scene.objects.get('Road.'+sid);guide=scene.objects.get('Survey.'+sid)
        require(ob is not None and guide is not None,f'Missing walking surface or alignment {sid}')
        if ob is None or guide is None:continue
        require((ob.get('from_node'),ob.get('to_node'))==(a,b),f'Road {sid} endpoint identities')
        deck=surface(ob);decksurfs[sid]=deck;w=ob['width_m'];require(2.8<=w<=3.6,f'Width {sid}: {w}')
        bearing=surface(scene.objects['Roadbed.'+sid])
        p=[guide.matrix_world@v.co for v in guide.data.vertices];length,s,coords=even_samples(p)
        endpoint_errors=[(p[0]-centers[a]).length,(p[-1]-centers[b]).length]
        # Each of the two physical road edge corners must coincide with its actual apron seam.
        seams=[]
        first,last=guide['start_seam_index'],guide['end_seam_index']
        for idx,n,near in ((first,a,first+1),(last,b,last-1)):
            v=p[near]-p[idx];v.z=0;v.normalize();side=zaxis.cross(v)
            if n==25:
                seams.extend(cavern_seam(pads[n],deck,p[idx],v,w))
                continue
            for sign in (-1,1):
                q=p[idx]+side*sign*w*.5
                hub_distance=pads[n].tree.find_nearest(q)[3];edge_distance=deck.tree.find_nearest(q)[3]
                seams.append(max(hub_distance,edge_distance))
        junction_error=max(junction_error,max(seams))
        require(max(endpoint_errors)<.05 and max(seams)<.05,f'Portal seam {sid}: {max(seams):.4f} m')
        hits=[];devs=[];miss=0
        for i,xyz in enumerate(coords):
            q=V(xyz);side=zaxis.cross(V(coords[min(len(coords)-1,i+1)]-coords[max(0,i-1)]));side.normalize()
            surfaces=(deck,pads[a],pads[b])
            for frac in (0,-.43,.43):
                v=q+side*frac*w
                options=[h for sf in surfaces if (h:=sf.hit(v)) is not None]
                if not options:
                    if frac==0:miss+=1
                    else:lateral_misses.append((sid,round(s[i],2),frac))
                    continue
                z=min(options,key=lambda h:abs(h-q.z))
                if frac and deck.hit(v) is not None and 4.1<s[i]<length-4.1:
                    bearing_checks+=1
                    if bearing.hit(V((v.x,v.y,z-.045)),0,.88) is None:
                        bearing_misses.append([sid,round(s[i],2),frac])
                if frac==0:
                    hits.append(z);devs.append(abs(z-q.z))
                    hit=terrain.hit(v,120,130)
                    if hit is not None and hit>z+.12:penetrating.append((sid,round(s[i],2),round(hit-z,3)))
                    # Measure a human-height centre corridor against the finished landmark fabric.
                    for name,sf in structures.items():
                        low,high=bounds[name]
                        if low[0]<=v.x<=high[0] and low[1]<=v.y<=high[1] and low[2]<z+1.86 and high[2]>z+.24:
                            block=sf.tree.ray_cast(V((v.x,v.y,z+.24)),zaxis,1.62)[0]
                            if block is not None:obstructions.append((sid,name,round(s[i],2)))
        maxstep=float(np.max(np.abs(np.diff(hits)))) if len(hits)>1 else 0.
        if miss:bad[sid]=miss
        sample_count+=len(coords);all_steps.append(maxstep);lines[sid]=(s,coords)
        roads[sid]={'length_3d_m':round(float(length),4),'width_m':round(w,3),'stations':len(coords),'center_misses':miss,
                    'max_deck_to_survey_m':round(max(devs,default=0),4),'max_portal_seam_m':round(max(seams),5)}
    require(len(roads)==40 and len([o for o in scene.objects if o.get('role')=='road'])==40,'Expected exactly 40 road meshes')
    require(not bad,f'Walking surface gaps: {bad}')
    require(not lateral_misses,f'Lateral walkway gaps: {lateral_misses[:8]}')
    require(not bearing_misses,f'Missing roadbed below shoulder: {bearing_misses[:8]}')
    require(not penetrating,f'Terrain above walkway: {penetrating[:8]}')
    require(not obstructions,f'Landmark in pedestrian corridor: {obstructions[:8]}')
    # Test if the driving survey of one edge enters another physical carriageway outside their shared apron.
    overlaps=[]
    for key,(ss,coords) in lines.items():
        for other,sf in decksurfs.items():
            if other==key:continue
            xy=np.array(coords);mn=sf.xyz.min(0);mx=sf.xyz.max(0)
            mask=np.all((xy[:,:2]>mn[:2])&(xy[:,:2]<mx[:2]),axis=1)
            for i in np.flatnonzero(mask):
                q=V(coords[i]);h=sf.hit(q,110,145)
                if h is not None:overlaps.append((key,other,round(float(ss[i]),3),round(h-q.z,3)))
    require(not overlaps,f'Unscheduled road crossing: {overlaps[:6]}')
    footprints=footprint_intersections(decksurfs)
    require(not footprints,f'Overlapping road deck footprints: {footprints[:6]}')
    data['roads']={'count':len(roads),'total_length_m':round(sum(r['length_3d_m'] for r in roads.values()),3),
        'sample_interval_m':.5,'center_samples':sample_count,'lateral_probes':sample_count*2,'center_misses':sum(bad.values()),
        'lateral_misses':lateral_misses,'max_seam_m':round(junction_error,6),'max_observed_half_metre_rise_m':round(max(all_steps),4),
        'terrain_intrusions':penetrating,'landmark_intrusions':obstructions,'road_crossings':overlaps,
        'bearing_probes':bearing_checks,'bearing_misses':bearing_misses,'overlapping_deck_footprints':footprints,'edges':roads}
    data['degraph']=audit_sites(scene,centers,pads,roads,terrain,surface,require)
    data['fortifications']=audit_defences(scene,nodes,decksurfs,pads,surface,require)
    bay=pads[15];top=bay.tri[np.all(abs(bay.tri[:,:,2]-centers[15].z)<.002,axis=1)]
    guide=scene.objects['Survey.15_11'];axis=guide.data.vertices[2].co-guide.data.vertices[1].co
    axis.z=0;axis.normalize();cross=zaxis.cross(axis)
    bounds_xy=[np.ptp(top.reshape(-1,3)@np.array(direction)) for direction in (axis,cross)]
    area=float(np.abs(np.cross(top[:,1]-top[:,0],top[:,2]-top[:,0])[:,2]).sum()*.5)
    coverage=area/float(np.prod(bounds_xy))
    require(abs(1-coverage)<.002,'Bridge 15 landing does not fill its rectangular footprint')
    data['bridge_15_viewing_bay']={'length_m':round(float(bounds_xy[0]),3),'width_m':round(float(bounds_xy[1]),3),
                                  'deck_area_m2':round(area,3),'rectangle_coverage':round(coverage,5)}
    transects={}
    for n in (11,16):
        y=centers[n].y
        samples=[(x,terrain.hit(V((x,y,0)),140,180)) for x in np.arange(-14,19,.25)]
        x,z=min(((float(x),z) for x,z in samples if z is not None),key=lambda v:v[1])
        transects[str(n)]={'section_y_m':y,'lowest_terrain_xyz_m':[round(x,3),y,round(z,3)],'node_to_bed_m':round(centers[n].z-z,3)}
    data['cliff_sections']=transects
    bridge={o.name:surface(o) for o in scene.objects if o.type=='MESH' and (o.get('bridge15') or o.name in ('Junction.15','Road.14_15','Road.15_11','Road.15_16'))}
    data['ziplines']={};directed=[e for e in layout['edges'] if e['directed']]
    require(len(directed)==2,'Directed edge count')
    for edge in directed:
        key=edge['id'];a,b=byid[edge['from']],byid[edge['to']];ob=scene.objects.get(key)
        require(ob is not None and (ob.get('from_node'),ob.get('to_node'))==(a,b),f'Wrong cable orientation: {key}')
        if not ob:continue
        ends=[]
        for groupname in ('launch','landing'):
            group=ob.vertex_groups[groupname].index
            ps=[ob.matrix_world@v.co for v in ob.data.vertices if any(g.group==group for g in v.groups)]
            ends.append(sum(ps,V((0,0,0)))/len(ps))
        drop=ends[0].z-ends[1].z;node_drop=centers[a].z-centers[b].z
        clearance,nearest=mesh_distance(surface(ob),bridge)
        require(drop>=(16 if a==11 else 13) and node_drop>=(15 if a==11 else 12.5),f'Insufficient drop: {key}')
        require(clearance>=4.30,f'{key} / bridge envelope clearance {clearance:.4f} m to {nearest}')
        require(all(math.hypot(p.x-centers[n].x,p.y-centers[n].y)<6.0 for p,n in zip(ends,(a,b))),f'Station outside node apron: {key}')
        span=(ends[1]-ends[0]).length
        terrain_gap=1e4;cable_crossings=[]
        for s in np.arange(2.6,span-2.6,.38):
            p=ends[0].lerp(ends[1],s/span)
            height=terrain.hit(p,120,150)
            if height is not None:terrain_gap=min(terrain_gap,p.z-height-ob['radius_m'])
        for title,sf in decksurfs.items():
            if surface(ob).tree.overlap(sf.tree):cable_crossings.append(title)
        require(terrain_gap>0 and not cable_crossings,f'{key} cable hits terrain/deck: {terrain_gap:.3f} / {cable_crossings}')
        other_hits=[]
        for part in scene.objects:
            if part.type!='MESH' or not part.data.polygons or part.get('role') in ('zipline','zip_station','trolley','road') or part.display_type=='WIRE':continue
            if surface(ob).tree.overlap(surface(part).tree):other_hits.append(part.name)
        require(not other_hits,f'{key} cable intersects scenery: {other_hits}')
        data['ziplines'][key]={'from':a,'to':b,'launch_xyz_m':[round(v,4) for v in ends[0]],'landing_xyz_m':[round(v,4) for v in ends[1]],
             'node_drop_m':round(node_drop,4),'cable_drop_m':round(drop,4),'minimum_bridge_mesh_clearance_m':round(clearance,5),'nearest_bridge_mesh':nearest,
             'in_flight_terrain_clearance_m':round(terrain_gap,4),'road_mesh_intersections':cable_crossings,'unrelated_mesh_intersections':other_hits}
    data['bridge_clearance_method']='Minimum triangle-to-triangle distance in world space, including solid deck, tower, rail, flag and bearing meshes.'
    ims={};image_nodes=0
    for mat in bpy.data.materials:
        if not mat.node_tree:continue
        for n in mat.node_tree.nodes:
            if n.type!='TEX_IMAGE':continue
            require(n.image is not None and bool(n.image.packed_file) and n.interpolation=='Closest',f'External/filtered texture on {mat.name}')
            if n.image:
                im=n.image;stem=Path(im.name).stem;image_nodes+=1
                raw=bytes(im.packed_file.data) if im.packed_file else b''
                same=bool(raw) and hashlib.sha256(raw).digest()==hashlib.sha256((ROOT/'Assets/textures'/(stem+'.png')).read_bytes()).digest()
                require(same,f'Packed texture {stem} differs from delivered tile')
                ims[stem]={'packed_bytes':len(raw),'size':list(im.size),'interpolation':n.interpolation,'matches_png':same}
    require(TEXTURES.issubset(ims),'The ten original textures must all be used')
    expected_tiles=(TEXTURES|FINISH_TILES if polished else TEXTURES)
    if scene.get('polish_wave')==3:expected_tiles=expected_tiles|set(CARDS)
    if scene.get('massif_pixel_atlas'):expected_tiles=expected_tiles|{scene['massif_pixel_atlas']}
    require(set(ims)==expected_tiles,'Incorrect texture library membership')
    data['textures']={'unique_packed_count':len(ims),'image_nodes_checked':image_nodes,'images':ims}
    if polished:
        for name,spec in ims.items():
            side=512 if name in ('cliff_granite','fortress_stone','snow_cobble') else 256
            if name=='winter_ground':side=1536
            if name=='wind_scoured_granite':side=2048
            require(spec['size']==list(CARDS.get(name,(side,side))),f'Texture size on {name}')
        data['polished_scene']=polish_metrics(scene,require)
        if 'performance' in data:
            perf=data['performance']
            for key,src in [('renderable_mesh_objects','renderable_mesh_objects'),('vertices','vertices'),
                            ('polygons','polygons'),('loop_triangles','total_triangles')]:
                data['polished_scene'][key]=perf[src]
    W,H=layout['size'];projection={};errors=[];cams={}
    for name in CAMERAS:
        cam=scene.objects.get(name);require(cam is not None and cam.type=='CAMERA',f'Missing camera {name}')
        if cam:
            fov=math.degrees(2*math.atan(cam.data.sensor_height/(2*cam.data.lens)))
            if cam.data.type=='PERSP':
                cams[name]=round(fov,4);require(24-.001<=fov<=28.001,f'FOV {name}')
            else:data.setdefault('orthographic_camera_vertical_span_m',{})[name]=round(cam.data.ortho_scale,3)
            if name=='06_Trifort_West_Facade':
                visibility={}
                for ob in scene.objects:
                    if ob.get('trifort_part')=='vault':
                        p=world_to_camera_view(scene,cam,ob.matrix_world.translation+V((0,0,2.5)))
                        require(.035<p.x<.965 and .035<p.y<.965 and p.z>0,f'Summit gate out of detail frame: {ob.name}')
                        origin=cam.matrix_world.translation;seen=0
                        for x in (-.42,0,.42):
                            sight_target=ob.matrix_world@V((x,ob['front_y_m']+.65,1.5));ray=sight_target-origin
                            blocked=scene.ray_cast(deps,origin,ray.normalized(),distance=ray.length-.07)[0]
                            if not blocked:seen+=1
                        visibility[ob.name]=seen
                        require(seen>0,f'Detail camera cannot see into the opening: {ob.name}')
                data['summit_gate_visibility']={'rays_per_opening':3,'visible_rays':visibility}
            if name in ('05_Summit_Gates_Hierarchy','07_Trifort_Passage_Section'):
                for k in HALLS:
                    guide=scene.objects[f'Survey.{k}_25']
                    for v in guide.data.vertices:
                        uv=world_to_camera_view(scene,cam,guide.matrix_world@v.co)
                        require(.012<uv.x<.988 and .012<uv.y<.988 and uv.z>0,f'{name}: approach {k} to 25 leaves frame')
    master=scene.objects[CAMERAS[0]]
    for n in nodes:
        p=world_to_camera_view(scene,master,centers[n['number']]);px,py=p.x*W,(1-p.y)*H
        error=math.hypot(px-n['pin'][0],py-n['pin'][1]);errors.append(error)
        require(0<=p.x<=1 and 0<=p.y<=1 and p.z>0,f'Node outside overview: {n["id"]}')
        projection[n['id']]={'reference_px':n['pin'],'projected_reference_px':[round(px,2),round(py,2)],'error_px':round(error,2)}
    data['cameras_vertical_fov_deg']=cams
    plate_hash=hashlib.sha256((ROOT/'Reference/HD2D_Ch2_DioramaMap.png').read_bytes()).hexdigest()
    require(plate_hash==layout['overview_sha256'],'Incorrect concept plate revision')
    data['concept_alignment']={'reference_sha256':plate_hash,'reference_size':layout['size'],'in_frame':sum(0<=v['projected_reference_px'][0]<=W and 0<=v['projected_reference_px'][1]<=H for v in projection.values()),
        'rms_px':round(math.sqrt(sum(x*x for x in errors)/len(errors)),2),'max_px':round(max(errors),2),'nodes':projection}
    # A single ideal pinhole can reproduce all authored integer pins only if the normalised
    # camera-resection system admits a non-zero projection matrix (rank at most eleven).
    world=np.asarray([n['world_xyz_m'] for n in nodes],dtype=float)
    pins=np.asarray([n['pin'] for n in nodes],dtype=float)
    world=(world-world.mean(0))/world.std(0);pins=(pins-pins.mean(0))/pins.std(0)
    homogeneous=np.column_stack((world,np.ones(len(nodes))))
    equations=np.zeros((2*len(nodes),12))
    equations[::2,:4]=homogeneous;equations[1::2,4:8]=homogeneous
    equations[::2,8:]=-pins[:,0,None]*homogeneous;equations[1::2,8:]=-pins[:,1,None]*homogeneous
    rank=int(np.linalg.matrix_rank(equations))
    data['concept_alignment']['single_pinhole_consistency']={
        'normalized_resection_rank':rank,'exact_integer_pin_fit_possible':rank<12,
        'smallest_singular_value':round(float(np.linalg.svd(equations,compute_uv=False)[-1]),6)}
    if 'performance' in data:
        require(junction_error<=.0000385,'Wave-two portal seam tolerance exceeded')
        require(digest_pair(), 'Legacy and polished entry points differ')
        local=json.loads((REVIEW/'ch2_models_check_report.json').read_text('utf8'))
        digest=hashlib.sha256(target.read_bytes()).hexdigest()
        renders=json.loads((REVIEW/'polished_render_report.json').read_text('utf8'))
        archive_master=renders['blend_sha256'] if repaired else digest
        require(local.get('master_sha256')==archive_master and local.get('status')=='PASS' and local.get('passed')==25
                and local.get('road_endpoints_checked')==80 and all(
                    hashlib.sha256((ROOT/'Models'/model['blend']).read_bytes()).hexdigest()==model['sha256']
                    for model in local['models']),'25 local files must match the audited master and local geometry report')
        data['local_models']={k:local.get(k) for k in ('status','passed','total_bytes','road_endpoints_checked','packed_texture_instances')}
        comparison=renders.get('optimization_comparison',{})
        require(renders['blend_sha256']==archive_master and comparison.get('full_resolution_panels_verified') and
                comparison.get('sha256')==hashlib.sha256((REVIEW/'ch2_opt_before_after.png').read_bytes()).hexdigest(),
                'Optimization comparison must contain both verified full-resolution plates')
        evidence={}
        for stem in ('01_polished_overview','02_polished_zipline','06_polished_trifort_facade'):
            frame=renders['frames'][stem];raw=(REVIEW/(stem+'.png')).read_bytes()
            require(frame['sha256']==hashlib.sha256(raw).hexdigest() and frame['size']==[1600,900],f'Render revision {stem}')
            evidence[stem+'.png']=frame
        for stem in ('09_nearfield_falls_fix','10_nearfield_start_fix'):
            raw=(REVIEW/(stem+'.png')).read_bytes();camera=scene.objects[stem]
            dims=[int.from_bytes(raw[i:i+4],'big') for i in (16,20)]
            require(raw[:8]==b'\x89PNG\r\n\x1a\n' and dims==[1280,720] and camera.data.dof.use_dof
                    and abs(camera.data.angle_y-math.radians(24))<.002 and camera['pitch_deg']==25,
                    f'Nearfield registration or review image {stem}')
            evidence[stem+'.png']={'camera':camera.name,'size':dims,'sha256':hashlib.sha256(raw).hexdigest()}
        data['review_images']={'frames':evidence,'comparison':comparison}
        if repaired:
            data['archived_local_models_master_sha256']=archive_master
            runtime=json.loads((REVIEW/'scene_fix_check.json').read_text('utf8'))
            require(runtime['status']=='PASS' and runtime['master_sha256']==digest,'Runtime streamed ground / contact / coplanar survey')
            for frame,info in runtime.get('review_frames',{}).items():
                raw=(ROOT/'Preview'/frame).read_bytes()
                require(hashlib.sha256(raw).hexdigest()==info['sha256'] and raw[16:24]==bytes.fromhex('00000500000002d0'),
                        'Streaming review frame '+frame)
            require(len(runtime.get('review_frames',{}))==4,'Four registered streaming review frames')
    data['status']='PASS' if not issues else 'FAIL';data['failures']=issues
    report_file().write_text(json.dumps(data,ensure_ascii=False,indent=2),encoding='utf-8')
    if 'performance' in data:
        (REVIEW/'optimization_report.json').write_text(json.dumps(data,ensure_ascii=False,indent=2),encoding='utf8')
    print(data['status'],len(centers),'nodes,',len(roads),'roads,',sample_count,'stations;',data['ziplines'],flush=True)
    if issues:raise AssertionError('\n'.join(issues))


def digest_pair():
    return hashlib.sha256((REVIEW/'Chapter02_GlacierCanyon.blend').read_bytes()).digest()==hashlib.sha256(
        (REVIEW/'Chapter02_Blockout.blend').read_bytes()).digest()


if __name__=='__main__':
    try:
        run()
    except AssertionError:
        raise
    except Exception as exc:
        REVIEW.mkdir(exist_ok=True)
        report_file().write_text(json.dumps(
            {'status':'FAIL','failures':[f'{type(exc).__name__}: {exc}']},ensure_ascii=False,indent=2),encoding='utf-8')
        if bpy.context.scene.get('polish_wave')==3:
            (REVIEW/'optimization_report.json').write_bytes(report_file().read_bytes())
        raise
