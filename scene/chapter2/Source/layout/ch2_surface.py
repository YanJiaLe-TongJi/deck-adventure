"""Triangle broad phase shared by the terrain excavation and exported-surface audits."""
import numpy as np


def bounds_tree(lo, hi):
    """Linear BVH, Morton sorted in world space. Padded leaves cannot intersect."""
    center=(lo+hi)*.5
    bins=np.clip((center-center.min(0))*1023/np.maximum(np.ptp(center,axis=0),1.e-10),0,1023).astype('u4')
    key=np.zeros(len(lo),'u4')
    for axis in range(bins.shape[1]):
        for bit in range(10):
            key|=((bins[:,axis]>>bit)&1)<<(3*bit+axis)
    order=np.argsort(key,kind='stable')
    count=1<<(len(order)-1).bit_length()
    low=np.full((count,lo.shape[1]),np.inf,'f'); high=np.full_like(low,-np.inf)
    low[:len(lo)]=lo[order];high[:len(hi)]=hi[order]
    levels=[(low,high)]
    while len(low)>1:
        low=np.minimum(low[::2],low[1::2]);high=np.maximum(high[::2],high[1::2])
        levels.append((low,high))
    return levels,order


def candidate_pairs(left,right=None,pad=0.):
    """Yield every overlapping pair once. Storage stays bounded on dense buildings."""
    same=right is None
    a,ai=left;b,bi=left if same else right
    def visit(i,j,ia,ib):
        al,ah=a[ia];bl,bh=b[ib]
        ok=((al[i]<=bh[j]+pad)&(bl[j]<=ah[i]+pad)).all(1)
        if same and ia==ib:ok&=i<=j if ia else i<j
        i=i[ok];j=j[ok]
        if not len(i):return
        if ia==ib==0:
            yield ai[i],bi[j];return
        for at in range(0,len(i),24000):
            u=i[at:at+24000];v=j[at:at+24000]
            if ia>=ib and ia:
                u=np.stack((2*u,2*u+1),axis=1).ravel();v=np.repeat(v,2)
            if ib>=ia and ib:
                v=np.stack((2*v,2*v+1),axis=1).ravel();u=np.repeat(u,2)
            yield from visit(u,v,ia-int(ia>=ib and ia>0),ib-int(ib>=ia and ib>0))
    zero=np.array([0],dtype='i')
    yield from visit(zero,zero,len(a)-1,len(b)-1)


def xy_overlap(a,b,margin=0.):
    """Separating axes of both projected triangles, with a metric collar."""
    ok=np.ones(len(a),bool)
    for polygon in (a,b):
        for k in range(3):
            edge=polygon[:,(k+1)%3]-polygon[:,k]
            axis=np.stack((-edge[:,1],edge[:,0]),axis=1)
            l=np.einsum('nvc,nc->nv',a,axis);r=np.einsum('nvc,nc->nv',b,axis)
            gap=np.linalg.norm(axis,axis=1)*margin
            ok&=(l.min(1)<r.max(1)+gap)&(r.min(1)<l.max(1)+gap)
    return ok


def within_collar(a,b,distance):
    """Exact Euclidean footprint distance for the rounded corners of a buffer."""
    overlap=xy_overlap(a,b,1.e-8)
    left=np.flatnonzero(~overlap)
    if len(left):
        x,y=a[left].astype('d'),b[left].astype('d')
        nearest=np.full(len(left),np.inf)
        for p,poly in ((x,y),(y,x)):
            for side in range(3):
                start=poly[:,side,None];edge=poly[:,(side+1)%3,None]-start
                delta=p-start
                along=np.clip((delta*edge).sum(2)/np.maximum((edge*edge).sum(2),1.e-25),0,1)
                nearest=np.minimum(nearest,((delta-along[:,:,None]*edge)**2).sum(2).min(1))
        overlap[left]=nearest<=distance**2
    return overlap


def excavation_floors(scene,roles=None):
    from ch2_uv import values
    floors=[]
    for ob in scene.objects:
        role=ob.get('role')
        if roles is not None and role not in roles:continue
        if role not in ('road','junction','winter_access','winter_steps','zip_station','ford_treads') and not ob.name.startswith(('18 • river gravel','22 • river gravel','11 • landmark fabric')):continue
        mesh=ob.data;mesh.calc_loop_triangles()
        co=values(mesh.vertices,'co',3,'f')
        q=co[values(mesh.loop_triangles,'vertices',3,'i')]
        normal=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0])
        up=normal[:,2]>np.linalg.norm(normal,axis=1)*.20
        if role=='junction':
            top=next(o.location.z for o in ob.users_collection[0].objects if o.get('role')=='node_center')
            up&=np.max(abs(q[:,:,2]-top),axis=1)<.002
        if role=='zip_station':
            top=next(o.location.z for o in ob.users_collection[0].objects if o.get('role')=='node_center')
            up&=(q[:,:,2].min(1)>top+.045)&(q[:,:,2].max(1)<top+.115)
        if role not in ('road','junction','winter_access'):
            slots=[m.name for m in mesh.materials]
            mat=values(mesh.loop_triangles,'material_index',1,'i')
            up&=np.isin(mat,[i for i,m in enumerate(slots) if m in ('shore_ice','stone_step','snow_cobble','snowy_boards','cliff_timber')])
        if up.any():floors.append(q[up])
    return np.concatenate(floors) if floors else np.empty((0,3,3),'f')


def excavate(verts,faces,floors):
    """Cut the actual LOD triangles, including triangles whose three vertices miss a tread.

    The cap is affine across the entire receiving triangle. Testing both sets of
    separating axes includes every triangle within the 35 cm footprint offset.
    """
    xy=verts[faces,:2].astype('d');fxy=floors[:,:,:2].astype('d')
    terrain=bounds_tree(xy.min(1),xy.max(1));paving=bounds_tree(fxy.min(1),fxy.max(1))
    tread_low=floors[:,:,2].min(1)
    ceiling=np.full(len(verts),np.inf)
    for ti,fi in candidate_pairs(terrain,paving,.352):
        use=xy_overlap(xy[ti],fxy[fi],.352)
        ti,fi=ti[use],fi[use]
        # The offset at an exposed nosing inherits the height of its lowest
        # corner. This bound also holds between vertices of a sloping triangle.
        np.minimum.at(ceiling,faces[ti].ravel(),np.repeat(tread_low[fi]-.202,3))
    before=verts[:,2].copy()
    verts[:,2]=np.minimum(before,ceiling)
    return int((before>verts[:,2]+1.e-5).sum())

