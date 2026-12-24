"""Verify the shipped single mesh, bind pose, packed paint and two reported gaps in Blender."""
from pathlib import Path
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
root=Path(__file__).resolve().parents[2]
bpy.ops.wm.open_mainfile(filepath=str(root/'Review/Chapter01_RiverTown.blend'))
scene=bpy.context.scene
obj,=[o for o in scene.objects if o.type=='MESH']
assert len(obj.vertex_groups)==27 and obj.vertex_groups.get('MillWheel') and obj.vertex_groups.get('远景幕布')
assert len({g.name[:2] for g in obj.vertex_groups if g.name[:2].isdigit()})==25
assert not bpy.data.libraries and scene.camera and len([o for o in scene.objects if o.type=='CAMERA'])==5
images={n.image for m in obj.data.materials for n in m.node_tree.nodes if n.type=='TEX_IMAGE'}
assert all(im.packed_file for im in images)
assert all(n.interpolation=='Closest' for m in obj.data.materials for n in m.node_tree.nodes if n.type=='TEX_IMAGE')
assert obj.data.uv_layers.active and len(obj.data.uv_layers.active.data)==len(obj.data.loops)
def deformed(frame):
    scene.frame_set(frame);graph=bpy.context.evaluated_depsgraph_get()
    mesh=obj.evaluated_get(graph).data
    p=np.empty((len(mesh.vertices),3),'f4');mesh.vertices.foreach_get('co',p.ravel());return p
mask=next(m for m in obj.modifiers if m.type=='MASK')
assert mask.show_viewport
mask.show_viewport=False
diff=np.linalg.norm(deformed(13)-deformed(1),axis=1)
gid=obj.vertex_groups['MillWheel'].index
rotor=np.array([any(g.group==gid for g in v.groups) for v in obj.data.vertices])
assert diff[rotor].max()>.12 and diff[~rotor].max()<.0001
mask.show_viewport=True
scene.frame_set(1)
graph=bpy.context.evaluated_depsgraph_get()
tree=BVHTree.FromObject(obj,graph)
visible=obj.evaluated_get(graph).data
def hit(point,direction):
    pos,_,i,_=tree.ray_cast(Vector(point),Vector(direction),180)
    assert pos is not None,('uncovered',point,direction)
    return pos,visible.materials[visible.polygons[i].material_index].name
def top(x,y,z=7):
    return hit((x,y,z),(0,0,-1))
def near(a,b,t):return a+(b-a)*t
# The three public entrances share one datum, not just the two zone anchors.
count=0;err=0.
for a,b in [((35.60,30.90),(25.,30.30)),((25.,30.30),(18.6,33.65)),((18.6,33.65),(-.63,33.65))]:
    for t in np.linspace(.001,.999,71):
        for side in [-.48,.015,.48]:
            x=near(a[0],b[0],t);y=near(a[1],b[1],t)+side
            p,m=top(x,y,4.87)
            assert abs(p.z-4.66)<.006,(x,y,p,m)
            err=max(err,abs(p.z-4.66));count+=1
# The original gap in the east shoulder began just beyond the old court's x=38.20 cut.
for x in np.linspace(37.92,42.02,31):
    for y in np.linspace(17.5,22.08,29):
        point,m=top(x,y,2.72)
        assert abs(point.z-2.46)<.012,(point,m)
# Cast through the old visible gash from the actual bridge-side camera.
for u,v in [(260,124),(263,125),(265,125),(266,124)]:
    import math
    yaw,pitch=map(math.radians,(4,24))
    back=Vector((math.sin(yaw)*math.cos(pitch),-math.cos(yaw)*math.cos(pitch),math.sin(pitch)))
    eye=Vector((7.8,35.,4.27))+back*38.35
    right=(-back).cross(Vector((0,0,1))).normalized();up=right.cross(-back)
    d=(-back+right*((u-256)/144*math.tan(math.radians(12)))+up*((144-v)/144*math.tan(math.radians(12)))).normalized()
    p,m=hit(eye,d)
    assert 46<p.y<52 and m in ('road/gneiss','road/wet_lip'),(u,v,p,m)
# Probe underneath the river surface: a sheet of water would not pass these checks.
for y in np.linspace(27.0,46.7,43):
    from sys import path
    if str(root/'Source/roads') not in path:path.insert(0,str(root/'Source/roads'))
    from catchment import banks
    east,west=banks(y)
    for k in (.28,.42,.57,.72):
        x=west+(east-west)*k
        p,m=top(x,y,-1.71)
        assert -5.6<p.z<=-1.71 and m!='road/frost_verge',(x,y,p,m)
obj.data.calc_loop_triangles()
print(f'PASS one editable mesh, {len(obj.data.loop_triangles)} triangles, 25 district groups, {len(images)} packed images, animated rotor isolated')
print(f'PASS {count} bridge / armoury / watch court samples at 4.66 m; max deviation {err:.5f} m')
print('PASS 899 lower-yard shoulder samples, 4 oblique rays through prior gap and 172 submerged gorge transect samples')

