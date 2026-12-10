"""Losslessly partition mesh loops, corner UVs and shader attributes in world metres."""
import base64
import json
import zlib

import bpy
import numpy as np
from mathutils import Matrix
from ch2_uv import values

CHUNKS=(
    ('Chunk_01_Valley','chunk_01_valley',(1,2,4,5,8,9,10)),
    ('Chunk_02_LowerCliff','chunk_02_lowercliff',(3,6,7,12)),
    ('Chunk_03_MidChasm','chunk_03_midchasm',(11,13,14,15)),
    ('Chunk_04_IceDamWall','chunk_04_icedamwall',(16,17,18,20)),
    ('Chunk_05_TriFortSummit','chunk_05_summit',(19,21,22,23,24,25)))
OWNER={n:i for i,(_,_,nodes) in enumerate(CHUNKS) for n in nodes}
CARDS={'pine_card0':(256,384),'pine_card1':(256,384),'pine_card2':(256,384),
       'ch2_peaks_backdrop':(2048,768),'ch2_valley_horizon':(1536,512),'ch2_abyss_mist_card':(1024,512),
       'frost_grass':(36,30),'snow_shrub':(48,35),'fire_strip':(192,40),'icicle_fringe':(48,24)}
SWITCH='验收视图 · 收起远景幕布'
INDEX='Chapter02 • editable source ranges'
ATTRS={'mist_opacity':('POINT','FLOAT','f'),'fitting_station':('FACE','INT','i'),
       'fir_id':('FACE','INT','i')}


def plain(obj):
    if hasattr(obj,'to_dict'):return obj.to_dict()
    if hasattr(obj,'to_list'):return obj.to_list()
    return obj


def world_points(co,frame):
    m=np.asarray(frame,dtype='d')
    return np.ascontiguousarray(co@m[:3,:3].T+m[:3,3],dtype='f')


def to_local(co,frame):
    return world_points(co,np.linalg.inv(np.asarray(frame,dtype='d')))


class Packet:
    """Arrays correspond to Blender's point, face and corner domains."""
    def __init__(self,co,loops,sizes,mat,smooth,uv,slots,attrs=None,normals=None):
        self.co=co;self.loops=loops;self.sizes=sizes;self.mat=mat;self.smooth=smooth
        self.uv=uv;self.slots=slots;self.attrs=attrs or {};self.normals=normals
        self.starts=np.cumsum(sizes,dtype='i')-sizes

    @classmethod
    def read(cls,mesh):
        loops=values(mesh.loops,'vertex_index',1,'i')
        starts=values(mesh.polygons,'loop_start',1,'i')
        uv=mesh.uv_layers.active
        attrs={}
        for name,(domain,kind,dt) in ATTRS.items():
            att=mesh.attributes.get(name)
            if att:
                if (att.domain,att.data_type)!=(domain,kind):raise ValueError((name,att.domain,att.data_type))
                attrs[name]=values(att.data,'value',1,dt)
        smooth=values(mesh.polygons,'use_smooth',1,'?');sizes=np.diff(np.r_[starts,len(loops)]).astype('i')
        normals=None
        if smooth.any():
            normals=values(mesh.corner_normals,'vector',3,'f');normals[~np.repeat(smooth,sizes)]=0
        return cls(values(mesh.vertices,'co',3,'f'),loops,sizes,
                   values(mesh.polygons,'material_index',1,'i'),smooth,
                   values(uv.uv,'vector',2,'f') if uv else np.zeros((len(loops),2),'f'),
                   [m.name for m in mesh.materials],attrs,normals)

    def centers(self):
        return np.add.reduceat(self.co[self.loops],self.starts,axis=0)/self.sizes[:,None]

    def select(self,mask):
        use=np.repeat(mask,self.sizes)
        verts,loops=np.unique(self.loops[use],return_inverse=True)
        return Packet(self.co[verts],loops.astype('i'),self.sizes[mask],self.mat[mask],self.smooth[mask],
            self.uv[use],self.slots,{k:a[verts if ATTRS[k][0]=='POINT' else mask] for k,a in self.attrs.items()},
            self.normals[use] if self.normals is not None else None)

    def mesh(self,name):
        m=bpy.data.meshes.new(name)
        for s in self.slots:m.materials.append(bpy.data.materials[s])
        m.vertices.add(len(self.co));m.vertices.foreach_set('co',self.co.ravel())
        m.loops.add(len(self.loops));m.loops.foreach_set('vertex_index',self.loops)
        m.polygons.add(len(self.sizes));m.polygons.foreach_set('loop_start',self.starts)
        m.polygons.foreach_set('material_index',self.mat);m.polygons.foreach_set('use_smooth',self.smooth)
        m.update(calc_edges=True)
        if self.normals is not None and self.smooth.any():
            m.normals_split_custom_set(self.normals)
        m.uv_layers.new(name='Metric_28px_m').uv.foreach_set('vector',np.ascontiguousarray(self.uv,'f').ravel())
        for k,a in self.attrs.items():
            domain,kind,_=ATTRS[k]
            m.attributes.new(k,kind,domain).data.foreach_set('value',a)
        return m

    def subset_range(self,span,slots,attrs):
        v,nv,p,nf,l,nl=span
        data={}
        for k in attrs:data[k]=self.attrs[k][v:v+nv] if ATTRS[k][0]=='POINT' else self.attrs[k][p:p+nf]
        reverse={self.slots.index(s):i for i,s in enumerate(slots)}
        mapped=np.array([reverse.get(j,-1) for j in range(len(self.slots))],'i')[self.mat[p:p+nf]]
        if (mapped<0).any():raise ValueError('Undeclared material in source range')
        return Packet(self.co[v:v+nv].copy(),self.loops[l:l+nl]-v,self.sizes[p:p+nf],mapped,
                      self.smooth[p:p+nf],self.uv[l:l+nl],slots,data,
                      self.normals[l:l+nl].copy() if self.normals is not None and self.smooth[p:p+nf].any() else None)


def assemble(packets,slots=None):
    slots=list(slots) if slots is not None else list(dict.fromkeys(s for p in packets for s in p.slots))
    which={s:i for i,s in enumerate(slots)}
    ranges=[];v=f=l=0;loop=[];mat=[]
    attrs={k:[] for k in ATTRS if any(k in p.attrs for p in packets)}
    for p in packets:
        nv,nf,nl=len(p.co),len(p.sizes),len(p.loops)
        ranges.append([v,nv,f,nf,l,nl]);loop.append(p.loops+v)
        mat.append(np.array([which[s] for s in p.slots],'i')[p.mat])
        for k,ls in attrs.items():
            ls.append(p.attrs[k] if k in p.attrs else np.zeros(nv if ATTRS[k][0]=='POINT' else nf,ATTRS[k][2]))
        v+=nv;f+=nf;l+=nl
    cat=np.concatenate
    normals=cat([p.normals if p.normals is not None else np.zeros((len(p.loops),3),'f') for p in packets]
                ) if any(p.normals is not None for p in packets) else None
    return Packet(cat([p.co for p in packets]),cat(loop),cat([p.sizes for p in packets]),cat(mat),
                  cat([p.smooth for p in packets]),cat([p.uv for p in packets]),slots,
                  {k:cat(ls) for k,ls in attrs.items()},normals),ranges


def metadata(ob):
    return dict(name=ob.name,col=ob.users_collection[0].name,props={k:plain(v) for k,v in ob.items()},
                frame=[list(row) for row in ob.matrix_world],parent=ob.parent.name if ob.parent else None,
                loc=list(ob.location),rot=list(ob.rotation_euler),scale=list(ob.scale),
                parent_inverse=[list(row) for row in ob.matrix_parent_inverse] if ob.parent else None)


def capture_part(ob,packet):
    meta=metadata(ob);meta.update(slots=packet.slots,attrs=list(packet.attrs),parts=[],groups={})
    if len(set(packet.slots))<len(packet.slots):
        # A few accepted solids use two local slots for the same Blender material.
        meta['alias_faces']={str(i):np.flatnonzero(packet.mat==i).tolist() for i,s in enumerate(packet.slots)
                             if packet.slots.count(s)>1}
    for group in ob.vertex_groups:
        meta['groups'][group.name]=[v.index for v in ob.data.vertices if any(m.group==group.index for m in v.groups)]
    if not ob.matrix_world.is_identity:
        local=packet.co;packet.co=world_points(local,meta['frame'])
        if packet.normals is not None:
            packet.normals=packet.normals@np.linalg.inv(np.asarray(meta['frame'])[:3,:3])
            packet.normals=np.asarray(packet.normals/np.maximum(np.linalg.norm(packet.normals,axis=1,keepdims=True),1.e-10),'f')
        # Store only quantization residuals of the affine round trip. The actual geometry
        # remains in the chunk. This also preserves original local-space audit fingerprints.
        residue=local.view('u4')^to_local(packet.co,meta['frame']).view('u4')
        meta['local_roundoff']=base64.b64encode(zlib.compress(residue.tobytes(),9)).decode('ascii')
    return meta


def restore_sources(scene):
    """Reconstitute editable parts from the live chunks for authoring and collision audits."""
    doc=json.loads(bpy.data.texts[INDEX].as_string())
    chunks={name:Packet.read(scene.objects[name].data) for name,_,_ in CHUNKS}
    bpy.data.batch_remove(ids=[scene.objects[k] for k in chunks])
    objects={}
    for rec in doc['sources']:
        pieces=[chunks[k].subset_range(span,rec['slots'],rec['attrs']) for k,span in rec['parts']]
        p=pieces[0] if len(pieces)==1 else assemble(pieces,rec['slots'])[0]
        for index,ids in rec.get('alias_faces',{}).items():
            if any(p.slots[j]!=p.slots[int(index)] for j in np.unique(p.mat[ids])):raise ValueError('Material alias changed')
            p.mat[ids]=int(index)
        if not np.array_equal(np.asarray(rec['frame']),np.eye(4)):
            local=to_local(p.co,rec['frame'])
            if 'local_roundoff' in rec:
                residual=np.frombuffer(zlib.decompress(base64.b64decode(rec['local_roundoff'])),dtype='u4').reshape(local.shape)
                local=(local.view('u4')^residual).view('f')
            p.co=local
            if p.normals is not None:p.normals=np.asarray(p.normals@np.asarray(rec['frame'])[:3,:3],'f')
        mesh=p.mesh(rec['name'])
        ob=bpy.data.objects.new(rec['name'],mesh);bpy.data.collections[rec['col']].objects.link(ob)
        for group,ids in rec['groups'].items():ob.vertex_groups.new(name=group).add(ids,1.,'REPLACE')
        objects[rec['name']]=ob
    for rec in doc['sources']:
        ob=objects[rec['name']]
        if rec['parent']:
            ob.parent=scene.objects[rec['parent']];ob.matrix_parent_inverse=Matrix(rec['parent_inverse'])
        ob.location=rec['loc'];ob.rotation_euler=rec['rot'];ob.scale=rec['scale']
        for k,v in rec['props'].items():ob[k]=v
    for guide in doc['surveys']:
        pts=guide['co'];me=bpy.data.meshes.new(guide['name'])
        me.from_pydata(pts,[(i,i+1) for i in range(len(pts)-1)],[])
        me.attributes.new('paved_width_m','FLOAT','POINT').data.foreach_set('value',np.asarray(guide['widths'],'f'))
        ob=bpy.data.objects.new(guide['name'],me);bpy.data.collections[guide['col']].objects.link(ob)
        for k,v in guide['props'].items():ob[k]=v
        ob.hide_render=True;ob.hide_set(True)
    bpy.data.texts.remove(bpy.data.texts[INDEX])
    bpy.context.view_layer.update()
    bpy.data.orphans_purge(do_recursive=True)
