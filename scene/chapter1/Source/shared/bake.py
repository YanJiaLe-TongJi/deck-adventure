"""Run with blender -b --factory-startup -P build_market.py to rebuild both deliverables."""
import bpy
import json
import math
import struct
import sys
import zlib
from collections import defaultdict
from pathlib import Path
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))



ROOT=HERE.parents[1]
ASSETS=ROOT/'Assets'
MODELS=ROOT/'Models'
ASSETS.mkdir(exist_ok=True);MODELS.mkdir(exist_ok=True)
GROUPS,BLOCKERS,LIGHTS={},[],[]
MAT={}
CLIP={'fire_strip','snowline','banner','traveler','sky','fir0','raid_ground','goblin_map'}
NOCAST={'fire_strip','snowline','sky','banner','fir0','honey','raid_ground'}
KEY=Vector((-.78,-.42,.91)).normalized()
U=Vector((-KEY.y,KEY.x,0)).normalized()
V=KEY.cross(U).normalized()
SPAN=52.; RANGE=80.; DEPTH_SIZE=896
CAMERA={'focus':[0,.50,1.58], 'distance':25.,'pitch_deg':24.,'vertical_fov_deg':24.}
ENCOUNTER={'feet':[.28,1.52],'radius':1.08,'seed':42,'battle_focus':[-1.05,-2.4,1.35],
           'battle_distance':15.4,'battle_pitch':17.0,'battle_yaw':0.0}
NEAR_FAR={'near':[0,-5.48],'middle':[0,.30],'far':[0,11.85]}

def game(v):return (v[0],v[2],-v[1])

def write_png(path,n,rows):
    def chunk(tag,data):
        return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data)&0xffffffff)
    with path.open('wb') as fp:
        fp.write(b'\x89PNG\r\n\x1a\n')
        fp.write(chunk(b'IHDR',struct.pack('>IIBBBBB',n,n,8,2,0,0,0)))
        fp.write(chunk(b'IDAT',zlib.compress(rows,6)));fp.write(chunk(b'IEND',b''))

def material(name):
    if name in MAT:return MAT[name]
    m=bpy.data.materials.new(name);m.use_nodes=True
    nodes=m.node_tree.nodes;links=m.node_tree.links; shader=nodes.get('Principled BSDF')
    shader.inputs['Roughness'].default_value=1;shader.inputs['Specular IOR Level'].default_value=0
    im=nodes.new('ShaderNodeTexImage'); im.image=bpy.data.images.load(str(ASSETS/(name+'.png')),check_existing=True)
    im.interpolation='Closest';im.extension='REPEAT';im.location=(-320,100)
    nodes.active=im
    if name=='fire_strip':
        uv=nodes.new('ShaderNodeTexCoord')
        mapping=nodes.new('ShaderNodeMapping')
        mapping.inputs['Scale'].default_value=(1./6,1,1)
        links.new(uv.outputs['UV'],mapping.inputs['Vector']);links.new(mapping.outputs['Vector'],im.inputs['Vector'])
        driver=mapping.inputs['Location'].driver_add('default_value',0).driver
        driver.expression='(floor(frame/3)%6)/6'
    links.new(im.outputs['Color'],shader.inputs['Base Color'])
    if name in CLIP:
        threshold=nodes.new('ShaderNodeMath');threshold.operation='GREATER_THAN';threshold.inputs[1].default_value=.48
        links.new(im.outputs['Alpha'],threshold.inputs[0]);links.new(threshold.outputs[0],shader.inputs['Alpha'])
    if name in ('fire_strip','lampglass','coals','sky','snowline'):
        links.new(im.outputs['Color'],shader.inputs['Emission Color'])
        shader.inputs['Emission Strength'].default_value=.65 if name in ('sky','snowline') else 1.2
    MAT[name]=m;return m

def geometry_object(name,faces):
    parent_name,_,short=name.partition(' / ')
    coll=bpy.data.collections.get(parent_name)
    if not coll:
        coll=bpy.data.collections.new(parent_name);bpy.context.scene.collection.children.link(coll)
    vertices=[];faces_idx=[];ids=[]; welded={}; names=list(dict.fromkeys(mat for mat,_,_ in faces))
    for mat,ps,_ in faces:
        ring=[]
        for point in ps:
            key=tuple(round(v,6) for v in point)
            if key not in welded:
                welded[key]=len(vertices);vertices.append(point)
            ring.append(welded[key])
        faces_idx.append(tuple(ring));ids.append(names.index(mat))
    mesh=bpy.data.meshes.new(short or name);mesh.from_pydata(vertices,[],faces_idx);mesh.update()
    obj=bpy.data.objects.new(short or name,mesh);coll.objects.link(obj)
    for n in names:mesh.materials.append(material(n))
    uv=mesh.uv_layers.new(name='Pixel UV')
    for poly,(_,_,uvs),mi in zip(mesh.polygons,faces,ids):
        poly.material_index=mi
        for loop,(u,v) in zip(poly.loop_indices,uvs):uv.data[loop].uv=(u,1-v)
    return obj

def lightmaps(points,polys,output=ASSETS):
    tree=BVHTree.FromPolygons(points,polys,all_triangles=True)
    n=DEPTH_SIZE;rows=bytearray()
    for row in range(n):
        rows.append(0);base=V*((.5-(row+.5)/n)*SPAN)+KEY*(RANGE/2)
        for col in range(n):
            start=base+U*(((col+.5)/n-.5)*SPAN)
            hit=tree.ray_cast(start,-KEY,RANGE)[3]
            q=0 if hit is None else int(65535*max(0,min(1,1-hit/RANGE))+.5)
            rows.extend((q//256,q%256,0))
    write_png(output/'sun_depth.png',n,rows)
    return floor_ao(tree,output/'floor_ao.png',output/'height.bin')

def floor_ao(tree,destination,height):
    # Geometry and the nav raster share Blender XY coordinates, south row first.
    # Older individual-block exports have no receiver grid.
    if height.is_file():
        import numpy as np
        with height.open('rb') as fp:
            header=fp.read(20)
            w,h,west,south,step=struct.unpack('<2i3f',header)
            support=np.fromfile(fp,dtype='<f4').reshape(h,w)
        with height.with_name("walk.bin").open('rb') as fp:
            if fp.read(20)!=header:
                raise ValueError("Floor AO needs aligned height and walk grids")
            walk=np.fromfile(fp,dtype='u1').reshape(h,w)
        n=768
        bounds=(west-step*.5,south-step*.5,w*step,h*step)
    else:
        n=320
        bounds=(-19.,-16.,38.,38.)
        support=None
    rows=bytearray();directions=[]
    for i in range(10):
        a=i*math.tau/10+.23;dz=.42 if i%2 else .85
        directions.append(Vector((math.cos(a),math.sin(a),dz)).normalized())
    for j in range(n):
        rows.append(0)
        for i in range(n):
            u,v=(i+.5)/n,(j+.5)/n
            if support is not None and not walk[int(v*h),int(u*w)]:
                rows.extend((255,255,255))
                continue
            z=float(support[int(v*h),int(u*w)]) if support is not None else 0.
            p=Vector((bounds[0]+u*bounds[2],bounds[1]+v*bounds[3],z+.09))
            shade=0
            for ray in directions:
                hit=tree.ray_cast(p,ray,2.25)[3]
                if hit is not None:shade+=max(0,1-hit/2.25)
            q=round(255*(1-.67*shade/len(directions)))
            rows.extend((q,q,q))
    write_png(destination,n,rows)
    return bounds

def ambient_normals(batches,points,polys):
    # A fixed mesh normal carries its unit direction and a separate visibility
    # in its length. The GLSL normalizes direction again before direct lighting.
    tree=BVHTree.FromPolygons(points,polys,all_triangles=True)
    cache={}
    samples=[(.23,.11,.96),(-.60,.12,.79),(.43,.60,.67),(-.20,-.76,.62),
             (.70,-.57,.43),(-.71,.55,.43),(.16,.92,.34)]
    for mat,(verts,_) in batches.items():
        if mat in NOCAST:continue
        for i,v in enumerate(verts):
            key=tuple(round(n,3) for n in v[:6])
            if key not in cache:
                x,up,south,nx,nu,ns=v[:6]
                n=Vector((nx,-ns,nu)).normalized()
                if n.length_squared<.1:cache[key]=1.
                else:
                    tangent=n.cross(Vector((0,0,1)) if abs(n.z)<.85 else Vector((0,1,0))).normalized()
                    bitangent=n.cross(tangent);p=Vector((x,-south,up))+n*.040;occluded=0.
                    for tx,ty,tz in samples:
                        ray=(tangent*tx+bitangent*ty+n*tz).normalized()
                        dist=tree.ray_cast(p,ray,2.60)[3]
                        if dist is not None:occluded+=max(0.,1-dist/2.60)
                    cache[key]=1.-.64*occluded/len(samples)
            ao=cache[key]
            verts[i]=(*v[:3],*(a*ao for a in v[3:6]),*v[6:])

