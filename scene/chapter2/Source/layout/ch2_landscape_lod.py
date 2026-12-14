"""Build constrained terrain patches and resurface the accepted winter scenery."""
import math
import random

import bpy
import numpy as np
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree
from ch2_geometry import Mesh,MATS
from ch2_stream_mesh import Packet,CARDS,SWITCH
from ch2_uv import paint_uvs,values


def soften_cavern_apron(xyz,faces):
    # Lower only: the snow must stay beneath the three approach slabs. Follow
    # actual LOD edges after excavation, including the small ridges between roads.
    x,y=xyz[:,:2].T
    edge=np.minimum.reduce((x-30,58-x,y-26,48-y))
    weight=np.clip(edge/3.,0,1)
    weight=weight*weight*(3-2*weight)
    active=faces[(weight[faces]>0).any(1)]
    a=active.ravel();b=np.roll(active,-1,axis=1).ravel()
    i,j=np.r_[a,b],np.r_[b,a]
    run=np.linalg.norm(xyz[i,:2]-xyz[j,:2],axis=1)
    original=xyz[:,2].copy();z=original.copy()
    for _ in range(20):
        old=z.copy()
        np.minimum.at(z,i,old[j]+.50*run)
        z=np.maximum(z,original-3.8)
        if np.array_equal(z,old):break
    for _ in range(4):
        average=np.bincount(i,weights=z[j],minlength=len(z))/np.maximum(1,np.bincount(i,minlength=len(z)))
        z=np.where(weight>0,np.minimum(z,.5*(z+average)),z)
    xyz[:,2]=original+(z-original)*weight
    return int(np.sum(abs(xyz[:,2]-original)>.001))


def seat_terrain_folds(xyz,faces):
    """Resolve overlapping side projections by grading rock, never opening the height field."""
    from ch2_coplanar import operations
    for _ in range(10):
        _,pairs,_,_=operations(xyz[faces].astype('d'),np.zeros(len(faces),'i'))
        if not pairs:return
        hit=np.unique(faces[np.asarray(pairs).ravel()])
        fan=faces[np.isin(faces,hit).any(1)]
        a=fan.ravel();b=np.roll(fan,-1,axis=1).ravel()
        i,j=np.r_[a,b],np.r_[b,a]
        reach=np.linalg.norm(xyz[i,:2]-xyz[j,:2],axis=1)
        grade=xyz[:,2].copy()
        np.minimum.at(grade,i,xyz[j,2]+2.5*reach)
        mean=np.bincount(i,weights=xyz[j,2],minlength=len(xyz))/np.maximum(1,np.bincount(i,minlength=len(xyz)))
        xyz[hit,2]=np.minimum(grade[hit],.55*xyz[hit,2]+.45*mean[hit])
    raise ValueError('Near-parallel fold on the primary terrain')


def replace_mesh(ob,packet,paint=True):
    old=ob.data;ob.data=packet.mesh(ob.name+' • stream')
    if not old.users:bpy.data.meshes.remove(old)
    if paint:paint_uvs(ob)


def terrain_lod(scene,ob):
    """Keep a regular 0.81 m lattice beside walkable footprints; stitch hanging edges to coarse rock."""
    src=Packet.read(ob.data)
    nx=(len(np.arange(-106,112,1.22))-1)*3+1
    grid=src.co.reshape(-1,nx,3);ny=len(grid);step=1.22/3
    # A single-valued ground sheet gives every cliff an unbroken base. The
    # projecting shelves are separate solid granite courses above this grid.
    grid[:,:,0]=-106+np.arange(nx)*step
    grid[:,:,1]=-89+np.arange(ny)[:,None]*step
    near=np.zeros((ny,nx),bool);ceiling=np.full((ny,nx),np.inf)
    def protect(p,r):
        i,j=round((p[0]+106)/step),round((p[1]+89)/step);rr=math.ceil(r/step)+2
        sl=np.s_[max(0,j-rr):min(ny,j+rr+1),max(0,i-rr):min(nx,i+rr+1)]
        q=grid[sl][...,:2]
        d2=np.sum((q-np.asarray(p)[:2])**2,axis=2)
        near[sl]|=(d2<=r*r)&(abs(grid[sl][...,2]-p[2])<=r)
        under=(d2<=(r-9.5)**2)&(abs(grid[sl][...,2]-p[2])<=2.4)
        ceiling[sl]=np.where(under,np.minimum(ceiling[sl],p[2]+.055),ceiling[sl])
    for o in scene.objects:
        if o.get('role')=='survey':
            pts=values(o.data.vertices,'co',3,'f')
            widths=values(o.data.attributes['paved_width_m'].data,'value',1,'f')
            for a,b,width in zip(pts,pts[1:],np.maximum(widths[:-1],widths[1:])):
                for t in np.linspace(0,1,max(2,math.ceil(np.linalg.norm(b[:2]-a[:2])/.65)+1)):
                    protect(a+(b-a)*t,10.35+width*.5)
        elif o.get('role')=='junction':
            poly=np.asarray(o['site_boundary_xy']).reshape(-1,2)
            top=float(values(o.data.vertices,'co',3,'f')[:,2].max())
            for a,b in zip(poly,np.roll(poly,-1,axis=0)):
                for t in np.linspace(0,1,max(2,math.ceil(np.linalg.norm(b-a)/.65)+1)):
                    protect((*tuple(a+t*(b-a)),top),10.35)
    # Melt local ridges down towards their neighbours without ever raising rock into a road,
    # lowering a tall cliff ledge, or changing water levels. The source bearings remain embedded.
    z=grid[:,:,2].copy()
    sm=z.copy()
    for _ in range(3):
        q=np.pad(sm,1,mode='edge')
        sm=(4*q[1:-1,1:-1]+2*(q[:-2,1:-1]+q[2:,1:-1]+q[1:-1,:-2]+q[1:-1,2:])+
            q[:-2,:-2]+q[:-2,2:]+q[2:,:-2]+q[2:,2:])/16
    grid[:,:,2]-=np.where(near,np.clip(z-sm,0,.12),0)
    near_cells=near[:-1,:-1]|near[:-1,1:]|near[1:,:-1]|near[1:,1:]
    leaves=[];used=np.zeros_like(near);worst=0.
    weights={n:np.mgrid[0:n+1,0:n+1]/n for n in (2,4,8,16)}
    def visit(x,y,n):
        nonlocal worst
        if x>=nx-1 or y>=ny-1:return
        if n>1:
            contained=x+n<nx and y+n<ny
            if contained:
                patch=grid[y:y+n+1,x:x+n+1].astype('d')
                b,a=weights[n];a=a[:,:,None];b=b[:,:,None]
                ideal=patch[0,0]+a*(patch[0,-1]-patch[0,0])+b*(patch[-1,0]-patch[0,0])
                ideal+=np.minimum(a,b)*(patch[-1,-1]-patch[0,-1]-patch[-1,0]+patch[0,0])
                err=np.linalg.norm(patch-ideal,axis=2).max()
                close=near_cells[y:y+n,x:x+n].any()
                lifted=(ideal[:,:,2]>ceiling[y:y+n+1,x:x+n+1])&(ideal[:,:,2]>patch[:,:,2]+.025)
                threshold=.018 if lifted.any() else .20 if close else 1.60
                steep_paving=close and np.isfinite(ceiling[y:y+n+1,x:x+n+1]).any() and np.ptp(patch[:,:,2])>.12
                if (not close or (n<=2 and not steep_paving)) and err<=threshold:
                    if close:worst=max(worst,float(err))
                else:contained=False
            if not contained:
                sub=n//2
                for j in range(y,y+n,sub):
                    for i in range(x,x+n,sub):visit(i,j,sub)
                return
        leaves.append((x,y,n));used[y,x]=used[y+n,x]=used[y,x+n]=used[y+n,x+n]=True
    for y in range(0,ny-1,16):
        for x in range(0,nx-1,16):visit(x,y,16)
    verts=grid[used].tolist();ids=np.full(near.shape,-1,'i');ids[used]=np.arange(len(verts))
    faces=[];near_tris=0;near_face=[]
    for x,y,n in leaves:
        a,b,c,d=ids[y,x],ids[y,x+n],ids[y+n,x+n],ids[y+n,x]
        boundary=[*ids[y,x:x+n],*ids[y:y+n,x+n],*ids[y+n,x+1:x+n+1][::-1],*ids[y+1:y+n+1,x][::-1]]
        edge=[i for i in boundary if i>=0]
        if len(edge)==4:
            faces.extend(((a,b,c),(a,c,d)));count=2
        else:
            mid=len(verts);verts.append(((grid[y,x].astype('d')+grid[y+n,x+n])*.5).tolist())
            faces.extend((i,j,mid) for i,j in zip(edge,edge[1:]+edge[:1]));count=len(edge)
        close=bool(near_cells[y:y+n,x:x+n].any());near_face.extend([close]*count)
        if close:near_tris+=count
    xyz=np.array(verts,'f');idx=np.array(faces,'i')
    from ch2_surface import excavate,excavation_floors
    cuts=excavate(xyz,idx,excavation_floors(scene))
    sculpted=soften_cavern_apron(xyz,idx)
    # Loader cameras can swing into the foreground ridge west of the falls.
    # Carve the orbit itself with a graded margin, retaining the surrounding hill.
    for origin in (o for o in scene.objects if o.get('node_id')=='frozen_falls' and o.get('role')=='node_center'):
        c=np.array(origin.location);pitch=math.radians(24.5);dist=24.5*math.cos(pitch)
        for yaw in np.radians(np.arange(-38,22.1,2)):
            eye=c[:2]+dist*np.array([math.sin(yaw),-math.cos(yaw)])
            d=np.linalg.norm(xyz[:,:2]-eye,axis=1)
            limit=c[2]+1.35+24.5*math.sin(pitch)-1.65+np.maximum(0,d-1.9)**2*.34
            xyz[:,2]=np.minimum(xyz[:,2],limit)
    q=xyz[idx];c=q.mean(axis=1)
    norm=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]);wn=np.zeros_like(xyz)
    for j in range(3):np.add.at(wn,idx[:,j],norm)
    wn/=np.maximum(np.linalg.norm(wn,axis=1,keepdims=True),1.e-10)
    up=wn[idx,2].mean(axis=1)
    variation=.17*np.sin(.55*c[:,0]+.23*c[:,1])+.11*np.cos(.38*c[:,1]-.27*c[:,0]);snow=up+.48*variation
    mi=np.select([snow>.78,snow>.60,snow>.43,(up<.25)&(variation<-.18)],[1,2,3,4],0).astype('i')
    # Light and smooth vertex normals shape the near snow. A material change per triangle
    # on a shoulder otherwise paints the diagonal back onto a perfectly smooth surface.
    slots=list(src.slots)+['snow_drift']
    mi[np.asarray(near_face)&(up>.36)]=len(slots)-1
    replace_mesh(ob,Packet(xyz,idx.ravel(),np.full(len(idx),3,'i'),mi,np.ones(len(idx),bool),
                           np.zeros((idx.size,2),'f'),slots,normals=wn[idx.ravel()]))
    near_source=int(near_cells.sum())*2
    return dict(before=len(src.sizes),after=len(idx),excavated_vertices=cuts,cavern_sculpted_vertices=sculpted,near_source_triangles=near_source,
                near_output_triangles=near_tris,far_source_triangles=len(src.sizes)-near_source,
                far_output_triangles=len(idx)-near_tris,protected_radius_m=10,
                near_max_lattice_pitch_m=2*step,normal_weighting='world triangle area before partition',
                near_max_coarsened_patch_vertex_error_m=worst)


def card_materials(directory):
    for name in CARDS:
        m=bpy.data.materials.new(name);m.use_nodes=True;m['card_texture']=name
        nt=m.node_tree;p=nt.nodes.get('Principled BSDF')
        p.inputs['Roughness'].default_value=1.;p.inputs['Specular IOR Level'].default_value=.03
        image=bpy.data.images.load(str(directory/(name+'.png')));image.pack()
        image.filepath='//../Assets/textures/'+name+'.png'
        tex=nt.nodes.new('ShaderNodeTexImage');tex.image=image;tex.interpolation='Closest'
        vegetation=name.startswith('pine') or name in ('frost_grass','snow_shrub','icicle_fringe')
        tex.extension='EXTEND' if vegetation or name=='fire_strip' else 'REPEAT'
        nt.links.new(tex.outputs['Color'],p.inputs['Base Color'])
        nt.links.new(tex.outputs['Color'],p.inputs['Emission Color'])
        p.inputs['Emission Strength'].default_value=.06 if vegetation else 1.45 if name=='fire_strip' else .55
        if name=='fire_strip':
            nt.links.remove(p.inputs['Base Color'].links[0])
            p.inputs['Base Color'].default_value=(0,0,0,1)
            uv=nt.nodes.new('ShaderNodeTexCoord')
            scale=nt.nodes.new('ShaderNodeVectorMath');scale.operation='MULTIPLY'
            scale.inputs[1].default_value=(1/6,1,1);nt.links.new(uv.outputs['UV'],scale.inputs[0])
            shift=nt.nodes.new('ShaderNodeVectorMath');shift.operation='ADD'
            shift.inputs[1].driver_add('default_value',0).driver.expression='(floor((frame-1)/3)%6)/6'
            nt.links.new(scale.outputs[0],shift.inputs[0]);nt.links.new(shift.outputs[0],tex.inputs[0])
            m['frames']=6;m['fps']=8
        alpha=tex.outputs['Alpha']
        if name!='ch2_abyss_mist_card':
            cut=nt.nodes.new('ShaderNodeMath');cut.operation='GREATER_THAN';cut.inputs[1].default_value=.5
            nt.links.new(alpha,cut.inputs[0]);alpha=cut.outputs[0];m['alpha_cutoff']=.5
        nt.links.new(alpha,p.inputs['Alpha']);nt.nodes.active=tex;MATS[name]=m


def fit_fir(root,h,radius,yaw,ground,lanes):
    """Fit both crossed rectangles outside the actual width of nearby pedestrian corridors."""
    starts,ends,width=lanes;vec=ends-starts
    for attempt in range(5):
        hit=ground.ray_cast((root.x,root.y,130),(0,0,-1),260)[0]
        if hit is None:raise ValueError(f'Tree outside terrain at {root}')
        root.z=hit.z-.021
        offset=np.array((root.x,root.y))-starts[:,:2]
        t=np.clip(np.sum(offset*vec[:,:2],axis=1)/np.maximum(np.sum(vec[:,:2]**2,axis=1),1.e-10),0,1)
        delta=offset-t[:,None]*vec[:,:2];d=np.linalg.norm(delta,axis=1)
        height=starts[:,2]+t*vec[:,2]
        near=(d<radius+width+.18)&(height+2.45>root.z)&(height-.15<root.z+h)
        if not near.any():return radius,yaw
        normals=delta[near]/np.maximum(d[near,None],1.e-8);room=d[near]-width[near]-.115
        best=0.;best_angle=yaw
        for angle in yaw+np.arange(13)*math.pi/26:
            direction=np.array((math.cos(angle),math.sin(angle)))
            across=np.array((-direction[1],direction[0]))
            extent=np.maximum(abs(normals@direction),abs(normals@across))
            fit=min(radius,float(np.min(room/np.maximum(extent,1.e-7))))
            if fit>=radius:return radius,angle
            if fit>best:best=fit;best_angle=angle
        if best>.66*radius:return best,best_angle
        n=int(np.argmin(room));shift=max(.17,.79*radius-room[n])
        root.x+=float(normals[n,0]*shift);root.y+=float(normals[n,1]*shift)
    raise ValueError(f'Unable to seat an unobstructed fir at {root}')


def replacement_firs(ob,ground,first,lanes):
    old=ob.data;slot=old.materials.find('cliff_timber')
    faces=old.polygons;r=random.Random(31349+first);m=Mesh();ident=[];num=0
    for face in faces:
        if face.material_index!=slot or len(face.vertices)!=7 or face.normal.z>-.96:continue
        low=face.center;high=faces[face.index+1].center
        height=(high.z-low.z)/1.005
        root=low.lerp(high,.095/1.005)
        tree_id=first+num
        h=height*1.06;radius=h*r.uniform(.243,.280);angle=r.uniform(0,math.pi)
        radius,angle=fit_fir(root,h,radius,angle,ground,lanes)
        material=f'pine_card{tree_id%3}'
        for j in range(2):
            yaw=angle+j*math.pi/2;side=V((radius*math.cos(yaw),radius*math.sin(yaw),0))
            top=root+V((0,0,h))
            m.face((root-side,root+side,top+side,top-side),material,[(0,0),(1,0),(1,1),(0,1)])
            ident.append(tree_id)
        num+=1
    if num==0:raise ValueError('Did not find any planted trunks on '+ob.name)
    tree=m.object(ob.name+' • cards',ob.users_collection[0],tree_count=num,polish_obstacle=True)
    tree.data.attributes.new('fir_id','INT','FACE').data.foreach_set('value',np.array(ident,'i'))
    bpy.data.objects.remove(ob,do_unlink=True)
    return num


def backdrop(col):
    m=Mesh()
    # The southern camera stands outside the near landscape. Leave its approach open.
    for name,r,base,top,panels,repeats in (
            ('ch2_peaks_backdrop',227.,6.,88.,32,3),
            ('ch2_valley_horizon',201.,-14.,57.,28,3),
            ('ch2_abyss_mist_card',186.,-87.,16.,24,2)):
        for j in range(panels):
            def point(k,z):
                a=math.radians(-127+254*k/panels)
                return (r*math.sin(a),r*math.cos(a),z)
            u=j*repeats/panels;v=(j+1)*repeats/panels
            m.face((point(j,base),point(j+1,base),point(j+1,top),point(j,top)),name,
                   [(u,0),(v,0),(v,1),(u,1)])
    ob=m.object('Backdrop_Cards',col,stream_role='backdrop')
    ob.visible_shadow=False
    tree=bpy.data.node_groups.new(SWITCH,'GeometryNodeTree')
    tree.interface.new_socket(name='Geometry',in_out='INPUT',socket_type='NodeSocketGeometry')
    fold=tree.interface.new_socket(name='收起',in_out='INPUT',socket_type='NodeSocketBool');fold.default_value=False
    tree.interface.new_socket(name='Geometry',in_out='OUTPUT',socket_type='NodeSocketGeometry')
    inp=tree.nodes.new('NodeGroupInput');out=tree.nodes.new('NodeGroupOutput')
    sw=tree.nodes.new('GeometryNodeSwitch');sw.input_type='GEOMETRY'
    tree.links.new(inp.outputs['收起'],sw.inputs['Switch']);tree.links.new(inp.outputs['Geometry'],sw.inputs['False'])
    tree.links.new(sw.outputs[0],out.inputs[0])
    mod=ob.modifiers.new(SWITCH,'NODES');mod.node_group=tree
    ob['fold_socket']=fold.identifier
    return ob


def simplify_rocks(ob,erratics=False,walk=None):
    mesh=ob.data;m=Mesh();slots=[s.name for s in mesh.materials];count=0;seen=0;begin=0
    coords=values(mesh.vertices,'co',3,'f')
    # Every authored stone ends at the buried n-gon. Keep the original footprint,
    # outer shoulders, chipped ice or snow crown and individual material assignments.
    for f in mesh.polygons:
        if len(f.vertices)<5:continue
        n=len(f.vertices)
        if f.index-begin!=3*n:
            if not erratics:raise ValueError((ob.name,f.index,begin))
            for original in mesh.polygons[begin:f.index+1]:
                m.face([coords[id] for id in original.vertices],slots[original.material_index])
            begin=f.index+1;continue
        ring=[];cap=[];side=[];tops=[]
        for j in range(n):
            a,b,c=mesh.polygons[begin+3*j:begin+3*j+3]
            ring.append(coords[a.vertices[0]]);cap.append(coords[b.vertices[3]])
            side.append(slots[a.material_index]);tops.append(slots[c.material_index])
        center=coords[c.vertices[2]].copy()
        close=walk.find(center)[2] if walk else 100.
        seen+=1
        if not erratics and (seen%5 not in ((0,) if close<4 else (0,3))):
            begin=f.index+1;continue
        if close<11:
            # Low, rounded crowns beside the walking surface replace the pyramidal snow tops.
            cap=np.asarray(cap).copy();toe=np.asarray(ring)[:,2].min()
            cap[:,2]=toe+(cap[:,2]-toe)*.66
            center[2]=cap[:,2].mean()+min(.065,max(.016,(center[2]-toe)*.052))
        sides=min(n,5) if erratics else 4
        keep=[j*n//sides for j in range(sides)]
        for j,k in zip(keep,keep[1:]+keep[:1]):
            m.face([ring[j],ring[k],cap[k],cap[j]],side[j])
            m.face([cap[j],cap[k],center],tops[j])
        begin=f.index+1;count+=1
    for f in mesh.polygons[begin:]:m.face([coords[i] for i in f.vertices],slots[f.material_index])
    temp=m.object('LOD rocks',ob.users_collection[0]);old=ob.data;ob.data=temp.data
    bpy.data.objects.remove(temp,do_unlink=True);bpy.data.meshes.remove(old)
    paint_uvs(ob);ob['rock_count']=count;ob['triangles_per_rock']=15 if erratics else 12
    return count


def simplify_beds(ob,ground,walk):
    mesh=ob.data;m=Mesh();co=values(mesh.vertices,'co',3,'f');f=mesh.polygons;begin=0
    for end in range(len(f)):
        if len(f[end].vertices)!=5 or end<begin:continue
        n=(end-begin)//4
        if n<4:raise ValueError('Unexpected rock bedding topology')
        rows=[]
        for j in range(4):
            strip=f[begin+j*n:begin+(j+1)*n]
            rows.append([co[p.vertices[0]] for p in strip]+[co[strip[-1].vertices[1]]])
        rows.append([co[p.vertices[3]] for p in strip]+[co[strip[-1].vertices[2]]])
        # Discard a buried slab only after testing its projecting lip and snow cap.
        visible=False
        for j in (0,n//2,n):
            for row in (2,4):
                x,y,z=rows[row][j];hit=ground.ray_cast((x,y,130),(0,0,-1),260)[0]
                if hit is None or z+.13>=hit.z:visible=True;break
            if visible:break
        if visible:
            close=walk.find(rows[2][n//2])[2]<9.
            bands=((0,2,'cliff_granite'),(2,3,'windcrust'),(3,4,'snow_drift')) if close else (
                   (0,3,'cliff_granite'),(3,4,'snow_drift'))
            for j,k,mat in bands:
                for a,b in (((0,n//2),(n//2,n)) if close else ((0,n),)):
                    m.face([rows[j][a],rows[j][b],rows[k][b],rows[k][a]],mat)
        begin=end+2
    temp=m.object('LOD strata',ob.users_collection[0]);old=ob.data;ob.data=temp.data
    bpy.data.objects.remove(temp,do_unlink=True);bpy.data.meshes.remove(old);paint_uvs(ob)


def trim_tubes(ob):
    """Use four facets on small iron fittings and eight on larger collars."""
    p=Packet.read(ob.data);m=Mesh();keep=np.ones(len(p.sizes),bool);stations=[]
    for end in np.flatnonzero((p.sizes[1:]>=5)&(p.sizes[1:]==p.sizes[:-1]))+1:
        n=p.sizes[end];start=end-n-1
        if start<0 or not np.all(p.sizes[start:end-1]==4):continue
        cap=lambda i:p.loops[p.starts[i]:p.starts[i]+p.sizes[i]]
        a=cap(end-1)[::-1];b=cap(end)
        if not all(set(cap(start+j))=={a[j],a[(j+1)%n],b[j],b[(j+1)%n]} for j in range(n)):continue
        radius=max(np.linalg.norm(p.co[a]-p.co[a].mean(axis=0),axis=1).max(),
                   np.linalg.norm(p.co[b]-p.co[b].mean(axis=0),axis=1).max())
        facets=4 if radius<.116 else 8
        if n<=facets:continue
        pick=np.arange(facets)*n//facets;a=p.co[a[pick]];b=p.co[b[pick]]
        for j in range(facets):
            k=(j+1)%facets;m.face([a[j],a[k],b[k],b[j]],p.slots[p.mat[start+pick[j]]])
        m.face(a[::-1],p.slots[p.mat[end-1]]);m.face(b,p.slots[p.mat[end]])
        if 'fitting_station' in p.attrs:stations.extend([p.attrs['fitting_station'][end]]*(facets+2))
        keep[start:end+1]=False
    if keep.all():return
    temp=m.object('Stream hardware',ob.users_collection[0]);paint_uvs(temp)
    cap=Packet.read(temp.data)
    if stations:cap.attrs['fitting_station']=np.array(stations,'i')
    from ch2_stream_mesh import assemble
    result=assemble([p.select(keep),cap] if keep.any() else [cap])[0]
    bpy.data.objects.remove(temp,do_unlink=True);replace_mesh(ob,result,False)


def floe_shells(ob):
    mesh=ob.data;p=Packet.read(mesh);m=Mesh();i=0
    def verts(j):
        return p.co[p.loops[p.starts[j]:p.starts[j]+p.sizes[j]]]
    while i<len(p.sizes):
        sides=0
        while i+2<len(p.sizes) and tuple(p.sizes[i:i+3])==(4,4,3):
            foot,edge=verts(i),verts(i+1)
            m.face([foot[0],foot[1],edge[2],edge[3]],p.slots[p.mat[i+1]])
            m.face(verts(i+2),p.slots[p.mat[i+2]])
            i+=3;sides+=1
        if not 7<=sides<=11:raise ValueError('Unexpected ice raft topology')
        for j in range(i,i+4):m.face(verts(j),p.slots[p.mat[j]])
        i+=4
    temp=m.object('Glacial floes',ob.users_collection[0]);old=ob.data;ob.data=temp.data
    bpy.data.objects.remove(temp,do_unlink=True);bpy.data.meshes.remove(old);paint_uvs(ob)


def ground_tree(ob):
    p=Packet.read(ob.data)
    return BVHTree.FromPolygons(p.co,p.loops.reshape(-1,3),all_triangles=True)


def simplify_draw_detail(ob):
    """Spend the triangle budget on the visible silhouette of solid fittings.

    The quadric decimator retains the high-cost corners of each disconnected
    solid. Walking geometry, cable rigging, alpha cutouts and floor contacts
    are selected separately and keep their authored vertices.
    """
    role=ob.get('role')
    if (role in ('survey','terrain','road','junction','bearing','zipline','zip_station','winter_access',
                'winter_steps','ford_treads','winter_plants','icicle_cards','flame_cards','trail_verge',
                'bank_transition','cliff_foundation','fixture_bearing','water') or ob.get('tree_count')
            or ob.get('mist_layer') or ob.name.startswith(('18 • river gravel','22 • river gravel','11 • landmark fabric'))
            or ob.name=='Backdrop_Cards' or ob.name=='25 • landmark fabric'
            or ob.name.startswith('Road finish.')):return
    mesh=ob.data;mesh.calc_loop_triangles();size=len(mesh.loop_triangles)
    if size<360:return
    mod=ob.modifiers.new('LOD • solid silhouette','DECIMATE')
    mod.ratio=.46 if ob.get('trifort_part') or ob.name.startswith('25 •') else .50
    deps=bpy.context.evaluated_depsgraph_get()
    out=bpy.data.meshes.new_from_object(ob.evaluated_get(deps),preserve_all_data_layers=True,depsgraph=deps)
    ob.modifiers.remove(mod);ob.data=out
    if not mesh.users:bpy.data.meshes.remove(mesh)
    paint_uvs(ob)
