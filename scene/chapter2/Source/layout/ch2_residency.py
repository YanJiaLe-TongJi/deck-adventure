"""Runtime node residency and the secondary exposed-rock surface at streaming boundaries."""
import itertools
import math
from collections import Counter

import bpy
import numpy as np
from mathutils import Vector
from ch2_stream_mesh import CHUNKS,OWNER,Packet
from ch2_surface import bounds_tree,candidate_pairs,xy_overlap
from ch2_uv import values,paint_uvs

TILE=5.


def tile_components(homes):
    remaining=set(homes)
    components=[]
    while remaining:
        first=min(remaining)
        remaining.remove(first)
        home=homes[first]
        queue=[first];component=[]
        while queue:
            x,y=queue.pop();component.append((x,y))
            for cell in ((x-1,y),(x+1,y),(x,y-1),(x,y+1)):
                if cell in remaining and homes[cell]==home:
                    remaining.remove(cell);queue.append(cell)
        components.append((home,component))
    return components


def smooth_territories(bounds,positions,weights,fixed,routes):
    """Balance whole road draws against contiguous parcels of the same height field."""
    low,high=np.floor(np.asarray(bounds)/TILE).astype(int)
    tokens=[(x,y) for x in range(low[0],high[0]+1) for y in range(low[1],high[1]+1)]
    centers=(np.asarray(tokens)+.5)*TILE
    d=np.linalg.norm(centers[:,None]-positions,axis=2)
    distances=np.stack([d[:,np.array(ids)-1].min(1) for _,_,ids in CHUNKS],axis=1)
    mass=np.array([weights.get(t,0) for t in tokens])
    roads=sorted(range(len(routes)),key=lambda j:(len(routes[j][2]),-len(routes[j][1].loops),j))
    def assign(bias):
        labels=np.argmin(distances+bias,axis=1).reshape(high-low+1)
        for _ in range(8):
            # A strict 3x3 majority removes single-cell spikes without moving a straight border.
            padded=np.pad(labels,1,mode='edge')
            votes=np.stack([sum((padded[x:x+labels.shape[0],y:y+labels.shape[1]]==k).astype('i')
                                for x,y in itertools.product(range(3),repeat=2)) for k in range(5)])
            result=np.where(votes.max(0)>=5,votes.argmax(0),labels)
            if np.array_equal(result,labels):break
            labels=result
        homes=dict(zip(tokens,labels.ravel().tolist()))
        parts=tile_components(homes)
        if {k for k,_ in parts}!=set(range(5)):return None
        # Retain each district's mainland. An isolated patch gives its cells to an
        # already contiguous neighbor, including singletons on the outside border.
        mainland={k:max((cells for h,cells in parts if h==k),key=len) for k in range(5)}
        connected={cell:k for k,cells in mainland.items() for cell in cells}
        pending=set(homes)-set(connected)
        while pending:
            updates={}
            for x,y in sorted(pending):
                votes=Counter(connected[t] for t in ((x-1,y),(x+1,y),(x,y-1),(x,y+1)) if t in connected)
                if votes:updates[x,y]=min(votes,key=lambda k:(-votes[k],k))
            if not updates:raise ValueError('Unreachable terrain cells')
            connected.update(updates);pending.difference_update(updates)
        labels=np.array([connected[t] for t in tokens])
        counts=fixed+np.bincount(labels,weights=mass,minlength=5).astype('i')
        road_homes={}
        # Leave headroom for exposed strata and fixture sockets added after this pass.
        for j in roads:
            rec,p,legal,ends=routes[j]
            home=min(sorted(legal),key=lambda k:(counts[k]+(1900 if k not in ends else 0),k))
            counts[home]+=int((p.sizes-2).sum());road_homes[j]=home
        return connected,road_homes,counts
    bias=np.zeros(5);best=None
    for iteration in range(28):
        trial=assign(bias)
        if trial is None:break
        counts=trial[2]
        cost=max(counts.max()-119500,62000-counts.min(),0)
        score=(cost,float(np.std(counts)))
        if best is None or score<best[0]:best=score,trial
        if cost==0:break
        bias=np.clip(bias+np.clip((counts-counts.mean())/3800,-4,4),-40,40)
    if best is None:raise ValueError('Terrain districts vanished')
    homes,road_homes,counts=best[1]
    print('Contiguous terrain parcels:',Counter(homes.values()),'projected loads',counts.tolist(),flush=True)
    return homes,road_homes


def node_visibility(layout):
    ids={n['id']:n['number'] for n in layout['nodes']}
    live={n:{home} for n,home in OWNER.items()}
    for edge in layout['edges']:
        a,b=ids[edge['from']],ids[edge['to']]
        live[a].add(OWNER[b])
        if not edge['directed']:live[b].add(OWNER[a])
    return live


def tile_homes(center,positions,live):
    d=np.linalg.norm(positions-center,axis=1);order=np.argsort(d,kind='stable')
    near=order[d[order]<=42.]
    if len(near)<2:near=order[:2]
    visible=[live[int(n)+1] for n in near]
    common=set.intersection(*visible)
    if common:return common
    union=set.union(*visible)
    def rank(home):
        hits=np.array([home in s for s in visible])
        return (int(hits.sum()),float((1/(1+d[near][hits])).sum()),home==OWNER[int(order[0])+1])
    return {max(sorted(union),key=rank)}


def seat_exposed_footings(terrain,homes,backing,live,positions,col):
    from ch2_geometry import Mesh,block
    from bake_ch2_nav import tree
    from ch2_coplanar import triangles
    q=triangles(terrain.data);sheets={}
    for k in range(len(CHUNKS)):
        blocks=[q[homes==k]]+[triangles(o.data) for i,o in backing if i==k]
        sheets[k]=tree(np.concatenate(blocks))
    result=[]
    for ob in list(bpy.context.scene.objects):
        if ob.get('role')!='cliff_foundation':continue
        n=ob['station'];home=OWNER[n];m=Mesh();points=np.asarray(ob['rock_sockets']).reshape(-1,3)
        seated=[]
        for x,y,z in sorted(points,key=lambda p:-p[2]):
            heights={}
            for k,sheet in sheets.items():
                p=sheet.ray_cast((x,y,135),(0,0,-1),500)[0]
                if p is not None:heights[k]=p.z
            seats=[max(heights[k] for k in ks if k in heights) for other,ks in live.items()
                   if home in ks and np.linalg.norm(positions[other-1]-[x,y])<48 and ks&heights.keys()]
            if seats and min(seats)<z-.02:
                bottom=min(seats)-.24
                # A battered stone shoe carries the toe through the weathered
                # boundary stratum to rock in every local residency state.
                radius=.34 if n==12 else .48
                if any(math.hypot(px-x,py-y)<.10 for px,py in seated):continue
                seated.append((x,y))
                block(m,x,y,bottom,radius*2,radius*1.9,z+.072-bottom,'cliff_granite',angle=.21)
        shoe=m.object(f'{n:02} • rock sockets below exposed toes',col,role='bearing_shoe',resident_chunk=home+1)
        if shoe:paint_uvs(shoe);result.append((home,shoe))
    return result


def terrain_backing(ob,homes,live,col,limit=12000):
    """Fit a regular secondary sheet and cover node views lacking fine terrain.
    A conservative vertical fit keeps secondary sheets inside the primary rock.
    Boundary walls join different LODs without duplicating coplanar surfaces.
    """
    from ch2_geometry import Mesh
    mesh=ob.data;mesh.calc_loop_triangles()
    fine=values(mesh.vertices,'co',3,'f')[values(mesh.loop_triangles,'vertices',3,'i')].astype('d')
    xy=fine[:,:,:2]
    fine_bvh=bounds_tree(xy.min(1),xy.max(1))
    memberships=sorted({tuple(sorted(s)) for s in live.values()})
    deficiency=np.array([sum(1<<i for i,s in enumerate(memberships) if k not in s) for k in range(len(CHUNKS))])
    chunksets=list(itertools.chain.from_iterable(itertools.combinations(range(len(CHUNKS)),j) for j in range(1,6)))
    def cover(mask):
        demand=[s for i,s in enumerate(memberships) if mask&(1<<i)]
        return next((ks for ks in chunksets if all(any(k in s for k in ks) for s in demand)),()) if demand else ()
    from ch2_landscape_lod import ground_tree
    ground=ground_tree(ob)
    lo=xy.reshape(-1,2).min(0);hi=xy.reshape(-1,2).max(0)
    for pitch in (4.,4.7,5.4,6.2):
        xs,ys=[np.linspace(a,b,math.ceil((b-a)/pitch)+1) for a,b in zip(lo,hi)]
        x,y=np.meshgrid(xs,ys)
        level=[]
        for xx,yy in zip(x.ravel(),y.ravel()):
            at=np.clip([xx,yy],lo+.0005,hi-.0005)
            hit=ground.ray_cast((*at,135),(0,0,-1),320)[0]
            if hit is None:raise ValueError(f'Open primary massif at {xx}, {yy}')
            level.append(hit.z)
        pts=np.column_stack((x.ravel(),y.ravel(),level))
        nx=len(xs);a=(np.arange(len(ys)-1)[:,None]*nx+np.arange(nx-1)).ravel()
        inds=np.stack((a,a+1,a+nx+1,a,a+nx+1,a+nx),axis=1).reshape(-1,3)
        q=pts[inds];cxy=q[:,:,:2];norm=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0])
        grade=-norm[:,:2]/np.where(abs(norm[:,2:3])>1.e-10,norm[:,2:3],1)
        mask=np.zeros(len(q),'i');guard=np.zeros(len(q))
        tree=bounds_tree(cxy.min(1),cxy.max(1))
        for ci,fi in candidate_pairs(tree,fine_bvh,.002):
            sel=xy_overlap(cxy[ci],xy[fi],.002)
            ci,fi=ci[sel],fi[sel]
            np.bitwise_or.at(mask,ci,deficiency[homes[fi]])
            # Difference of two affine planes reaches its maximum at a vertex.
            # Extrapolating to the full fine triangle is conservative at its edge.
            diff=q[ci,0,2,None]+np.einsum('nvc,nc->nv',xy[fi]-cxy[ci,0,None,:],grade[ci])-fine[fi,:,2]
            np.maximum.at(guard,ci,diff.max(1))
        sets={m:cover(int(m)) for m in np.unique(mask)}
        under=np.zeros(len(pts))
        np.maximum.at(under,inds.ravel(),np.repeat(guard+.065,3))
        # A coarse V-shaped ravine must not fold back into a parallel face in
        # side projection. Erode the lips down to a bounded 2:1 grade while
        # preserving the conservative upper limit under the real rock.
        level=(pts[:,2]-under).reshape(x.shape)
        for _ in range(sum(x.shape)):
            prev=level.copy()
            level[:,1:]=np.minimum(level[:,1:],prev[:,:-1]+2*(xs[1]-xs[0]))
            level[:,:-1]=np.minimum(level[:,:-1],prev[:,1:]+2*(xs[1]-xs[0]))
            level[1:]=np.minimum(level[1:],prev[:-1]+2*(ys[1]-ys[0]))
            level[:-1]=np.minimum(level[:-1],prev[1:]+2*(ys[1]-ys[0]))
            if np.array_equal(prev,level):break
        lift=.145
        geom=[];total=0
        for k in range(len(CHUNKS)):
            use=np.array([k in sets[s] for s in mask])
            ids=inds[use]
            if not len(ids):continue
            e=np.concatenate((ids[:,[0,1]],ids[:,[1,2]],ids[:,[2,0]]))
            _,idx,num=np.unique(np.sort(e,axis=1),axis=0,return_index=True,return_counts=True)
            rim=e[idx[num==1]]
            total+=len(ids)+2*len(rim)
            geom.append((k,ids,norm[use],rim))
        if total<=limit:break
    if total>limit:raise ValueError(f'Boundary terrain exceeds {limit} triangles: {total}')
    out=[]
    for k,ids,norm,rim in geom:
        upper=pts.copy();upper[:,2]=level.ravel()-lift*(k+1)
        m=Mesh()
        for tri,n in zip(ids,norm):
            up=n[2]/max(1.e-12,np.linalg.norm(n))
            m.face(upper[tri],'snow_drift' if up>.69 else 'windcrust' if up>.43 else 'cliff_granite')
        low=upper.copy();low[:,2]-=np.maximum(.33,(6-k)*lift)
        # Inner partitions can share XY edges. Offset the toe toward the mesh,
        # so opposite rock strata cannot form coincident vertical wall faces.
        for a,b in rim:
            delta=upper[b,:2]-upper[a,:2];normal=np.array((-delta[1],delta[0]))/max(.001,np.linalg.norm(delta))
            toe=low[[b,a]].copy();toe[:,:2]+=normal*(.045+.025*k)
            m.face((upper[a],upper[b],toe[0],toe[1]),'cliff_granite')
        obj=m.object('Bedrock under streamed boundaries %02d'%(k+1),col,role='terrain_backing',resident_chunk=k+1)
        paint_uvs(obj);out.append((k,obj))
    return out,total
