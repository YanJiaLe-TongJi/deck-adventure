"""Metric planar charts with tangent-aligned wood grain and density measured on rendered triangles."""
import numpy as np


def values(seq, field, columns, dtype):
    out=np.empty(len(seq)*columns,dtype=dtype)
    seq.foreach_get(field,out)
    return out.reshape(-1,columns) if columns>1 else out


def unit(a):
    return a/np.maximum(np.linalg.norm(a,axis=1,keepdims=True),1.e-12)


def paint_uvs(ob):
    mesh=ob.data
    if not mesh.polygons or not any(m and m.get('pixel_tile') for m in mesh.materials):
        return
    nfaces=len(mesh.polygons)
    mats=values(mesh.polygons,'material_index',1,np.int32)
    sizes=np.array([m.node_tree.nodes.get('Image Texture').image.size[0] if m and m.get('pixel_tile') else 256
                    for m in mesh.materials])[mats]
    indices=values(mesh.loops,'vertex_index',1,np.int32)
    pts=values(mesh.vertices,'co',3,'f') [indices].astype('d')
    start=values(mesh.polygons,'loop_start',1,np.int32)
    counts=np.diff(np.r_[start,len(indices)])
    owner=np.repeat(np.arange(nfaces),counts)
    n=unit(values(mesh.polygons,'normal',3,'f').astype('d'))
    across=np.column_stack([-n[:,1],n[:,0],np.zeros(nfaces)])
    flat=np.abs(n[:,2])>.92
    across[flat]=np.array((1,0,0))-n[flat]*n[flat,0,None]
    across=unit(across)
    # Fix handedness across opposing wall faces without turning snow courses upside down.
    vertical=unit(np.cross(n,across))
    across[(across[:,0]<-.01)|((np.abs(across[:,0])<=.01)&(across[:,1]<0))]*=-1
    vertical[(vertical[:,2]<-.01)|(flat & (vertical[:,1]<0))]*=-1
    layer=mesh.uv_layers.active or mesh.uv_layers.new(name='Metric_28px_m')
    old=values(layer.uv,'vector',2,'f')
    # Beam end points and board direction were authored in the original UVs.
    timber=np.isin(mats,[i for i,m in enumerate(mesh.materials) if m and m.get('pixel_tile')=='cliff_timber'])
    if np.any(timber):
        a,b,c=start,start+1,start+2
        d1,d2=pts[b]-pts[a],pts[c]-pts[a]
        uv1,uv2=old[b]-old[a],old[c]-old[a]
        direction=d1*uv2[:,1,None]-d2*uv1[:,1,None]
        valid=timber & (np.linalg.norm(direction,axis=1)>1.e-6)
        across[valid]=unit(direction[valid])
        vertical[valid]=unit(np.cross(n[valid],across[valid]))
    cents=np.add.reduceat(pts,start,axis=0)/counts[:,None]
    rel=pts-cents[owner]
    pixels=np.column_stack(((rel*across[owner]).sum(1),(rel*vertical[owner]).sum(1)))
    # Anchor every chart to a persistent metric grid. The subpixel phase varies on hand-cut blocks.
    center_uv=np.column_stack(((cents*across).sum(1),(cents*vertical).sum(1)))*28
    # Heraldic badges use the original cloth frames. A pennon is a 32 x 64 cell in the atlas.
    flags=np.isin(mats,[i for i,m in enumerate(mesh.materials) if m and m.get('pixel_tile')=='demon_banner'])
    use=flags[owner]
    if np.any(use):
        motif=old*np.array((32,64))
        mean=np.add.reduceat(motif,start,axis=0)/counts[:,None]
        pixels[use]=(motif-mean[owner])[use]/28
        center_uv[flags]=mean[flags]
    # A warped polygon has a slightly different area from its mean plane. Match the sum
    # of its actual Blender loop triangles, including the curved strips of the dome.
    mesh.calc_loop_triangles()
    tri=values(mesh.loop_triangles,'loops',3,np.int32)
    parent=owner[tri[:,0]]
    a,b,c=(pts[tri[:,i]] for i in range(3))
    world=np.bincount(parent,weights=np.linalg.norm(np.cross(b-a,c-a),axis=1),minlength=nfaces)
    a,b,c=(pixels[tri[:,i]] for i in range(3))
    b=b-a;c=c-a
    proj=np.bincount(parent,weights=np.abs(b[:,0]*c[:,1]-b[:,1]*c[:,0]),minlength=nfaces)
    factor=np.sqrt(np.divide(world,proj,out=np.ones(nfaces),where=proj>1.e-15))
    uv=(pixels*(28*factor[owner,None])+center_uv[owner])/sizes[owner,None]
    if ob.get('role') in ('terrain','road','junction','trail_verge','bank_transition','winter_steps'):
        # Fixed planes preserve phase across adjacent triangles and chunk borders.
        ground=np.isin(mats,[i for i,m in enumerate(mesh.materials) if m and
            m.get('pixel_tile') in ('snow_drift','snow_cobble','winter_track','glacier_ice','cliff_granite','stone_step')])
        horizontal=abs(n[:,2])>=(.52 if ob.get('role')=='terrain' else .75)
        axis=np.argmax(abs(n),axis=1);axis[horizontal]=2
        for k,(u,v) in enumerate(((1,2),(0,2),(0,1))):
            select=ground[owner]&(axis[owner]==k)
            scale=np.where(horizontal[owner[select]],28.,31.9)/sizes[owner[select]]
            uv[select]=pts[select][:,[u,v]]*scale[:,None]
        if ob.get('role')=='road':
            trail=np.isin(mats,[i for i,m in enumerate(mesh.materials) if m and m.name=='snow_trail'])
            uv[trail[owner]]=old[trail[owner]]
    cards=np.isin(mats,[i for i,m in enumerate(mesh.materials) if m and m.get('card_texture')])
    uv[cards[owner]]=old[cards[owner]]
    # A few accepted apron triangles are several metres long but sub-micron wide.
    # Put those charts at a local UV origin to retain their height in Blender's float32 layer.
    for i in np.flatnonzero((world<.00009)&(world>1.e-12)&(counts==3)):
        ids=np.arange(start[i],start[i]+3);p=pts[ids]
        j=int(np.argmax(np.linalg.norm(np.roll(p,-1,axis=0)-p,axis=1)))
        edge=p[(j+1)%3]-p[j];length=np.linalg.norm(edge)
        if length<.02:continue
        chart=np.zeros((3,2));chart[(j+1)%3,0]=length
        chart[(j+2)%3]=(np.dot(p[(j+2)%3]-p[j],edge)/length,world[i]/length)
        uv[ids]=chart*28/sizes[i]
    layer.uv.foreach_set('vector',np.ascontiguousarray(uv,dtype='f').ravel())
    layer.name='Metric_28px_m'


def fit_warped_charts(ob):
    """Curving boards and twisted verge quads can have more surface area than their XY chart."""
    m=ob.data;m.calc_loop_triangles()
    parent=values(m.loop_triangles,'polygon_index',1,'i');tri=values(m.loop_triangles,'loops',3,'i')
    co=values(m.vertices,'co',3,'f').astype('d')[values(m.loop_triangles,'vertices',3,'i')]
    area=np.bincount(parent,weights=np.linalg.norm(np.cross(co[:,1]-co[:,0],co[:,2]-co[:,0]),axis=1),minlength=len(m.polygons))
    layer=m.uv_layers.active;uv=values(layer.uv,'vector',2,'f').astype('d');a,b,c=uv[tri].transpose(1,0,2)
    d,e=b-a,c-a
    proj=np.bincount(parent,weights=abs(d[:,0]*e[:,1]-d[:,1]*e[:,0]),minlength=len(area))
    size=np.array([mat.node_tree.nodes.get('Image Texture').image.size[0] if mat.get('pixel_tile') else 0
                   for mat in m.materials])[values(m.polygons,'material_index',1,'i')]
    density=size*np.sqrt(proj/np.maximum(area,1.e-15))
    bad=(size>0)&(area>2.e-8)&(density>0)&((density<24.01)|(density>31.99))
    starts=values(m.polygons,'loop_start',1,'i');counts=values(m.polygons,'loop_total',1,'i')
    for i in np.flatnonzero(bad):
        sub=uv[starts[i]:starts[i]+counts[i]];center=sub.mean(axis=0)
        sub[:]=center+(sub-center)*(28/density[i])
    # Small trimmed triangles can lose a complete UV axis to float32 rounding.
    # Restore those charts in a local tangent frame before storing corner UVs.
    coords=values(m.vertices,'co',3,'f').astype('d')[values(m.loops,'vertex_index',1,'i')]
    for i in np.flatnonzero((size>0)&(area>2.e-8)&((density<1.)|(bad&(area<.00003)))):
        region=slice(starts[i],starts[i]+counts[i]);q=coords[region]-coords[starts[i]]
        u=q[np.argmax(np.linalg.norm(q,axis=1))];u=u/max(np.linalg.norm(u),1.e-30)
        across=np.cross(u,q);n=across[np.argmax(np.linalg.norm(across,axis=1))]
        n/=max(np.linalg.norm(n),1.e-30)
        uv[region]=np.column_stack((q@u,q@np.cross(n,u)))*28/size[i]
    layer.uv.foreach_set('vector',np.asarray(uv,'f').ravel())
