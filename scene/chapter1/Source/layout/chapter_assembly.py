"""Assemble the 25 authored locations into one editable, UV-preserving world mesh."""
from pathlib import Path
import hashlib
import json
import math
import re
import sys
import bpy
import numpy as np
from mathutils import Vector

here=Path(__file__).resolve().parent
sys.path[:0]=[str(here),str(here.parent/'roads'),str(here.parent/'shared')]
from layout import ROOT,NAMES
from hydraulics import WHEEL,ANGLE,OMEGA
from layout import local

def values(collection,field,shape,dtype):
    out=np.empty(shape,dtype)
    collection.foreach_get(field,out.ravel())
    return out

def camera(name,target,scale,angle=49,yaw=0):
    data=bpy.data.cameras.new(name)
    data.type='ORTHO';data.ortho_scale=scale;data.clip_end=1200
    obj=bpy.data.objects.new(name,data);scene.collection.objects.link(obj)
    elevation=math.radians(angle);bearing=math.radians(yaw)
    back=Vector((math.sin(bearing)*math.cos(elevation),-math.cos(bearing)*math.cos(elevation),math.sin(elevation)))
    obj.location=Vector(target)+back*210
    obj.rotation_euler=(-back).to_track_quat('-Z','Y').to_euler()
    return obj

bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.frame_set(0)
scene.render.engine='CYCLES'
scene.cycles.samples=8;scene.cycles.use_denoising=True
scene.render.resolution_x=1600;scene.render.resolution_y=1050;scene.render.resolution_percentage=100
scene.unit_settings.system='METRIC'
world=bpy.data.worlds.new('河谷暮色');world.use_nodes=True
world.node_tree.nodes.get('Background').inputs[0].default_value=(.37,.44,.60,1)
world.node_tree.nodes.get('Background').inputs[1].default_value=.78
scene.world=world
review=ROOT/'Review';review.mkdir(exist_ok=True)
official=json.loads((here/'chapter-one.json').read_text('utf-8-sig'))
verts=[];uvs=[];loops=[];sizes=[];materials=[];material_ids=[];imat={}
moving=[];backdrops=[];sites={};vertices=0
images={};source_objects=[];sun=False;lights=set()
for node in sorted(official['nodes'],key=lambda n:n['number']):
    key=node['id'];start=vertices
    with bpy.data.libraries.load(str(ROOT/'Models'/(NAMES[key]+'.blend')),link=False) as (src,dst):
        dst.objects=list(src.objects)
    objects=dst.objects
    for ob in objects:
        if ob.type=='MESH':scene.collection.objects.link(ob)
        elif ob.type=='LIGHT':
            if ob.data.type=='SUN' and not sun:sun=True;scene.collection.objects.link(ob)
            if ob.data.type=='POINT':
                k=tuple(round(float(n),4) for n in [*ob.location,ob.data.energy])
                if k not in lights:lights.add(k);scene.collection.objects.link(ob)
    scene.frame_set(0);bpy.context.view_layer.update()
    for ob in objects:
        if ob.type!='MESH':continue
        mesh=ob.data;count=len(mesh.vertices)
        matrix=np.array(ob.matrix_world)
        vs=values(mesh.vertices,'co',(count,3),'f4').astype('f8')
        verts.append((vs@matrix[:3,:3].T+matrix[:3,3]).astype('f4'))
        rotor=bool(ob.animation_data and any(f.data_path=='rotation_axis_angle' for f in ob.animation_data.drivers))
        moving.append(np.full(count,rotor,'?'))
        backdrops.append(np.full(count,'Continuous horizon and distant earth' in ob.name,'?'))
        loops.append(values(mesh.loops,'vertex_index',(len(mesh.loops),),'i4')+vertices)
        sizes.append(values(mesh.polygons,'loop_total',(len(mesh.polygons),),'i4'))
        uvs.append(values(mesh.uv_layers.active.data,'uv',(len(mesh.loops),2),'f4'))
        slots=[]
        for mat in mesh.materials:
            name=re.sub(r'\.\d{3,}$','',mat.name)
            if name not in imat:
                imat[name]=len(materials);materials.append(mat)
                for n in mat.node_tree.nodes:
                    if n.type!='TEX_IMAGE':continue
                    im=n.image;assert im and im.packed_file
                    digest=hashlib.sha256(im.packed_file.data).hexdigest()
                    if digest in images:n.image=images[digest]
                    else:images[digest]=im
            slots.append(imat[name])
        material_ids.append(np.asarray(slots,'i4')[values(mesh.polygons,'material_index',(len(mesh.polygons),),'i4')])
        vertices+=count
        source_objects.append(ob)
    sites[f"{node['number']:02} {node['name']}"]=(start,vertices)

xyz=np.concatenate(verts);wheel=np.concatenate(moving)
assert wheel.any()
# Preserve UVs per loop. Weld only truly coincident positions, keeping the rotor independent of its bearings.
backdrop=np.concatenate(backdrops)
keys=np.empty((len(xyz),4),'i4');keys[:,:3]=np.rint(xyz*1.e5).astype('i4');keys[:,3]=wheel+2*backdrop
_,first,vid=np.unique(keys,axis=0,return_index=True,return_inverse=True)
vid=vid.ravel();xyz=xyz[first]
li=vid[np.concatenate(loops)].astype('i4');nloop=np.concatenate(sizes)
starts=np.cumsum(nloop,dtype='i4')-nloop
mesh=bpy.data.meshes.new('River Town · 全章连续地形与建筑')
mesh.vertices.add(len(xyz));mesh.vertices.foreach_set('co',np.ascontiguousarray(xyz.ravel()))
mesh.loops.add(len(li));mesh.loops.foreach_set('vertex_index',li)
mesh.polygons.add(len(nloop));mesh.polygons.foreach_set('loop_start',starts)
for mat in materials:mesh.materials.append(mat)
mesh.polygons.foreach_set('material_index',np.concatenate(material_ids))
uv=mesh.uv_layers.new(name='Pixel UV');uv.data.foreach_set('uv',np.concatenate(uvs).ravel())
mesh.update(calc_edges=True)
obj=bpy.data.objects.new('第一章 · 河谷镇（25 个地点）',mesh);scene.collection.objects.link(obj)
for label,(start,end) in sites.items():
    obj.vertex_groups.new(name=label).add(np.unique(vid[start:end]).tolist(),1,'REPLACE')
obj.vertex_groups.new(name='MillWheel').add(np.unique(vid[wheel]).tolist(),1,'REPLACE')
back_group=obj.vertex_groups.new(name='远景幕布')
back_group.add(np.unique(vid[backdrop]).tolist(),1,'REPLACE')
mask=obj.modifiers.new('验收视图 · 收起远景幕布','MASK')
mask.vertex_group=back_group.name;mask.invert_vertex_group=True
for source in source_objects:bpy.data.objects.remove(source,do_unlink=True)
# A one-bone rig keeps the working waterwheel animatable within the single chapter mesh.
arm=bpy.data.armatures.new('水车机构');rig=bpy.data.objects.new('水车轴',arm);scene.collection.objects.link(rig)
bpy.context.view_layer.objects.active=rig;rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
pivot=Vector(local('bridge',*WHEEL));axis=Vector((math.sin(ANGLE),-math.cos(ANGLE),0))
bone=arm.edit_bones.new('MillWheel');bone.head=pivot;bone.tail=pivot+axis
bpy.ops.object.mode_set(mode='OBJECT')
pose=rig.pose.bones['MillWheel'];pose.rotation_mode='XYZ'
pose.driver_add('rotation_euler',1).driver.expression=f'frame*{OMEGA/24:.10f}'
mod=obj.modifiers.new('水车转轴','ARMATURE');mod.object=rig
rig.hide_set(True);rig.hide_render=True
scene.render.fps=24;scene.frame_start=1;scene.frame_end=240;scene.frame_set(1)
cam=camera('01 · 河谷镇全章',(3.,3.,2.0),200,49)
axes=np.array(cam.rotation_euler.to_matrix())[:,:2]
projection=(xyz[~backdrop[first]]-np.array([3.,3.,2.]))@axes
low,high=projection.min(axis=0),projection.max(axis=0)
cam.location+=Vector(axes@((low+high)*.5))
cam.data.ortho_scale=1.085*max(high[0]-low[0],(high[1]-low[1])*1600/1050)
camera('02 · 岗楼—军械库—拱桥',(22.0,32.,3.6),46,40)
camera('03 · 桥台、岩岸与桥底',(8.9,33.,1.65),31,24,-16)
camera('04 · 岗楼前场与接坡',(33.7,22.,2.65),24,31,15)
# Separate framing for outlying scenic cards and the full editable mesh's bounds.
corners=np.array([[x,y,z] for x in [xyz[:,0].min(),xyz[:,0].max()] for y in [xyz[:,1].min(),xyz[:,1].max()] for z in [xyz[:,2].min(),xyz[:,2].max()]])
center=corners.mean(axis=0);extent=corners.max(axis=0)-corners.min(axis=0)
camera('05 · 包含远景的全部几何',center,float(max(extent[0],(extent[1]*.82+extent[2]*.58)*1600/1050))*1.05,55)
scene.camera=cam
scene['districts']=25;scene['undirected_roads']=36;obj['world_metres']=True
scene['review']='选择网格，在顶点组中按总图编号选区。小键盘 0 切换相机视角，中键拖动环绕。'
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        vp=area.spaces.active;vp.clip_end=1300;vp.overlay.show_overlays=False
        vp.region_3d.view_location=(7.,2.,1.2);vp.region_3d.view_distance=140.;vp.region_3d.view_rotation=cam.rotation_euler.to_quaternion()
        vp.region_3d.view_perspective='CAMERA';vp.region_3d.view_camera_zoom=8
        vp.shading.type='MATERIAL';vp.shading.color_type='TEXTURE';vp.shading.use_scene_lights=True;vp.shading.use_scene_world=True
bpy.ops.object.select_all(action='DESELECT');bpy.context.view_layer.objects.active=obj
bpy.data.orphans_purge(do_recursive=True)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(review/'Chapter01_RiverTown.blend'),compress=True)
print('ASSEMBLED',len(mesh.vertices),'welded vertices,',len(mesh.polygons),'faces,',len(materials),'materials,',len(images),'packed images,',len(sites),'district groups',flush=True)

