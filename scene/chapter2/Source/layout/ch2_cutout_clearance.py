"""Keep pixel-cutout quads intact while setting their planting angle clear of nearby faces."""
from collections import defaultdict
import math
import numpy as np

from ch2_coplanar import operations,PLANE
from ch2_surface import bounds_tree,candidate_pairs,xy_overlap
from ch2_stream_mesh import CHUNKS
from ch2_uv import values


def normals(q):
    n=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0])
    return n/np.maximum(np.linalg.norm(n,axis=1)[:,None],1.e-24)


def clashes(q,other,normal,centers):
    """Count real candidate projections for one proposed placement."""
    out=0
    for t,n in zip(q,normals(q)):
        a=(abs(normal@n)>.9799)
        a&=((other.min(1)<=t.max(0)+PLANE)&(other.max(1)>=t.min(0)-PLANE)).all(1)
        if not a.any():continue
        v=other[a];vn=normal[a];c=centers[a]
        d=(v-t.mean(0))@n;e=np.einsum('nkj,nj->nk',t[None]-c[:,None],vn)
        a=(d.min(1)<=PLANE)&(d.max(1)>=-PLANE)&(e.min(1)<=PLANE)&(e.max(1)>=-PLANE)
        axis=np.argmax(abs(n)+abs(vn[a]),axis=1);v=v[a]
        for k in np.unique(axis):
            xy=[j for j in range(3) if j!=k];vs=v[axis==k][:,:,xy]
            overlap=xy_overlap(np.broadcast_to(t[:,xy],vs.shape),vs,-.000006)
            out+=int(overlap.sum())
    return out


def settle_cutouts(scene):
    # Keep the same four vertices, rectangle UVs and two orthogonal planes
    # per plant. Sources and planting positions are preserved for streaming.
    nodes=[];trilist=[];vertlist=[];groups={};members=[];mats=[];chunks=[];hinges=defaultdict(list)
    nv=0
    for name,_,_ in CHUNKS:
        mesh=scene.objects[name].data;xyz=values(mesh.vertices,'co',3,'f');mesh.calc_loop_triangles()
        tri=values(mesh.loop_triangles,'vertices',3,'i');parent=values(mesh.loop_triangles,'polygon_index',1,'i')
        mat=values(mesh.polygons,'material_index',1,'i');slots=[m.name for m in mesh.materials]
        is_card=np.array([bool(m.get('card_texture')) for m in mesh.materials])[mat]
        owners=np.full(len(mat),-1,'i');v0=values(mesh.polygons,'loop_start',1,'i')
        corners=values(mesh.loops,'vertex_index',1,'i');fir=mesh.attributes.get('fir_id')
        trees=values(fir.data,'value',1,'i') if fir else np.zeros(len(mat),'i')
        for f in np.flatnonzero(is_card):
            ids=corners[v0[f]:v0[f]+4];pts=xyz[ids]
            material=slots[mat[f]]
            root=(pts[0]+pts[1])*.5
            key=('fir',int(trees[f])) if trees[f] else (material,*np.round(root,3))
            g=groups.get(key)
            if g is None:
                g=len(nodes);groups[key]=g;nodes.append(root.copy());members.append([]);mats.append(material)
            members[g].extend(ids+nv);owners[f]=g
            if material in ('icicle_fringe','snow_shrub','frost_grass'):hinges[g].append(ids+nv)
        chunks.append((mesh,nv,nv+len(xyz)));nv+=len(xyz)
        trilist.append(tri+(nv-len(xyz)));vertlist.append(xyz);groups_face=owners[parent]
        chunks[-1]+=(groups_face,)
    xyz=np.concatenate(vertlist);tri=np.concatenate(trilist);owner=np.concatenate([c[3] for c in chunks])
    q=xyz[tri].astype('d');n=normals(q);cent=q.mean(1)
    # Swept bounds also cover yet-to-be-adjusted cutouts in the same pass.
    low=q.min(1);high=q.max(1);nodes=np.array(nodes,'d')
    members=[np.unique(ids) for ids in members];faces=defaultdict(list)
    for f in np.flatnonzero(owner>=0):faces[owner[f]].append(f)
    for g in faces:faces[g]=np.asarray(faces[g])
    gl=[];gh=[]
    for g,ids in enumerate(members):
        p=xyz[ids];r=np.linalg.norm(p[:,:2]-nodes[g,:2],axis=1).max()+.04
        if mats[g]=='icicle_fringe':r+=np.ptp(p[:,2])*.84
        base=nodes[g];lo=[base[0]-r,base[1]-r,p[:,2].min()-.022];hi=[base[0]+r,base[1]+r,p[:,2].max()+.022]
        low[faces[g]]=lo;high[faces[g]]=hi;gl.append(lo);gh.append(hi)
    _,pairs,_,_=operations(q,np.where(owner>=0,1,0))
    solids=[(a,b) for a,b in pairs if owner[a]<0 and owner[b]<0]
    if solids:raise ValueError(f'{len(solids)} near-coplanar solid pairs remain after partition')
    active=sorted({int(owner[i]) for pair in pairs for i in pair if owner[i]>=0})
    if not active:return
    if any(mats[g] in ('snow_shrub','frost_grass') for g in active):
        from ch2_dressing import fit_plant_card
        from ch2_seam_audit import contact_surfaces
        soil,paving=contact_surfaces(scene)
    near=defaultdict(list)
    for a,b in candidate_pairs(bounds_tree(np.asarray(gl)[active],np.asarray(gh)[active]),bounds_tree(low,high),PLANE):
        for i in np.unique(a):near[active[i]].extend(b[a==i])
    changes=0
    for g in active:
        ids=members[g];fs=faces[g];nb=np.array(near[g],dtype=int);nb=nb[owner[nb]!=g]
        other,vn,cc=q[nb],n[nb],cent[nb]
        indices=np.searchsorted(ids,tri[fs]);original=xyz[ids].astype('d')
        best=clashes(original[indices],other,vn,cc)
        if best==0:continue
        result=None;root=nodes[g]
        for degrees in (np.arange(1,181)*2.5):
            angle=math.radians(degrees if int(round(degrees/2.5))%2 else -degrees)
            c,s=math.cos(angle),math.sin(angle);p=original.copy()
            if mats[g]=='icicle_fringe':
                # Hinge thin ice at its upper fixed eave; both mounting ends
                # remain on the original beam. Try both faces of the beam.
                for face in hinges[g]:
                    l,r,b,a=np.searchsorted(ids,face)
                    width=original[b,:2]-original[a,:2]
                    side=np.array([-width[1],width[0]])/max(np.linalg.norm(width),1.e-9)
                    for foot,eave in ((l,a),(r,b)):
                        p[foot,:2]=original[eave,:2]+side*(original[eave,2]-p[foot,2])*s*.82
            else:
                p[:,:2]=(original[:,:2]-root[:2])@np.array([[c,s],[-s,c]])+root[:2]
                if mats[g] in ('snow_shrub','frost_grass'):
                    for face in hinges[g]:
                        corners=np.searchsorted(ids,face)
                        quad=fit_plant_card(p[corners].copy(),root,soil,paving)
                        if quad is None:break
                        p[corners]=quad
                    else:quad=True
                    if quad is None:continue
            hits=clashes(p[indices],other,vn,cc)
            if hits<best:result=p;best=hits
            if not hits:break
        if result is not None:
            xyz[ids]=result;q[fs]=xyz[tri[fs]];n[fs]=normals(q[fs]);cent[fs]=q[fs].mean(1);changes+=1
    if not changes:
        from collections import Counter
        raise ValueError(f'Could not seat {len(active)} cutout clumps: {Counter(mats[g] for g in active)}, '
                         f'examples {[(mats[g],nodes[g].round(3).tolist()) for g in active[:5]]}')
    for mesh,start,stop,_ in chunks:
        mesh.vertices.foreach_set('co',xyz[start:stop].ravel());mesh.update()
    scene['adjusted_cutout_clumps']=int(scene.get('adjusted_cutout_clumps',0))+changes
    print('Reoriented',changes,'of',len(active),'intersecting cutout clumps',flush=True)
    return changes

