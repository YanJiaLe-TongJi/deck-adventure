"""Reopen every delivered node file and measure its local camera, payload and full road interfaces."""
import hashlib
import json
import math
from pathlib import Path
import struct
import sys

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector as V

ROOT=Path(__file__).resolve().parents[2]
MASTER=ROOT/'Review/Chapter02_GlacierCanyon.blend'
REPORT=ROOT/'Review/ch2_models_check_report.json'
sys.dont_write_bytecode=True


def geometry_id(ob):
    h=hashlib.sha256()
    h.update(np.asarray(ob.matrix_world,dtype='<f4').tobytes())
    mesh=ob.data
    for seq,field,count,dtype in ((mesh.vertices,'co',3,'<f4'),(mesh.loops,'vertex_index',1,'<i4'),
                                  (mesh.polygons,'loop_start',1,'<i4'),(mesh.polygons,'material_index',1,'<i4')):
        array=np.empty(len(seq)*count,dtype);seq.foreach_get(field,array);h.update(array.tobytes())
    if mesh.uv_layers.active:
        uv=mesh.uv_layers.active.uv;array=np.empty(len(uv)*2,'<f4')
        uv.foreach_get('vector',array);h.update(array.tobytes())
    return h.hexdigest()


def png_size(path):
    with path.open('rb') as stream:header=stream.read(24)
    return list(struct.unpack('>II',header[16:24])) if header[:8]==b'\x89PNG\r\n\x1a\n' else []


def run():
    layout=json.loads((ROOT/'Source/layout/chapter-two.json').read_text('utf8'))
    records=layout['nodes'];folder=ROOT/'Models';errors=[];models=[]
    expected={item['blend'] for item in records}
    found={path.name for path in folder.glob('*.blend')}
    if expected!=found:errors.append({'missing':sorted(expected-found),'unexpected':sorted(found-expected)})
    tiles={f.name:hashlib.sha256(f.read_bytes()).digest() for f in (ROOT/'Assets/textures').glob('*.png')}
    master_id=hashlib.sha256(MASTER.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(MASTER));scene=bpy.context.scene
    if scene.get('polish_wave')==3:
        sys.path.insert(0,str(ROOT/'Source/layout'))
        from ch2_stream_mesh import restore_sources
        restore_sources(scene)
    names={}
    for item in records:
        n=item['number'];col=bpy.data.collections[f"{n:02}_{item['id']}"]
        edges=[o.name.split('.')[-1] for o in scene.objects if o.get('role')=='road' and n in (o['from_node'],o['to_node'])]
        owned={o.name:geometry_id(o) for o in col.all_objects if o.type=='MESH'}
        interfaces={o.name:geometry_id(o) for o in scene.objects if o.type=='MESH' and o.name.split('.')[-1] in edges}
        names[n]=sorted(edges),{**interfaces,**owned}
    full_ground=next(o for o in scene.objects if o.get('role')=='terrain')
    full_faces=len(full_ground.data.polygons)
    del full_ground,scene
    total_nodes=total_roads=total_bytes=total_refs=0
    for item in records:
        n=item['number'];file=folder/item['blend'];issues=[]
        def check(condition,hint):
            if not condition:issues.append(hint)
        result={'number':n,'name':item['name'],'blend':file.name}
        try:
            bpy.ops.wm.open_mainfile(filepath=str(file));scene=bpy.context.scene
            edges,witnesses=names[n]
            check(scene.get('node_number')==n and scene.get('node_id')==item['id'],'Node identity')
            check(scene.get('source_master_sha256')==master_id,'Stale master digest')
            check(scene.unit_settings.system=='METRIC' and scene.unit_settings.scale_length==1,'World metres')
            check(not list(bpy.data.libraries),'External linked library')
            anchors=[o for o in scene.objects if o.get('role')=='node_center' and o.get('node_id')==item['id']]
            deviation=(anchors[0].matrix_world.translation-V(item['world_xyz_m'])).length if len(anchors)==1 else math.inf
            check(deviation==0,'Origin differs from chapter-two.json')
            camera=scene.camera;check(camera and camera.type=='CAMERA' and camera.get('node_number')==n,'Local camera')
            focus=V(scene['local_focus_world_m']);uv=world_to_camera_view(scene,camera,focus)
            check(uv.z>0 and max(abs(uv.x-.5),abs(uv.y-.5))<.001,'Target outside camera centre')
            check(list(scene.get('connected_road_ids',[]))==edges,'Incident road table')
            bad=[key for key,value in witnesses.items() if key not in scene.objects or geometry_id(scene.objects[key])!=value]
            check(not bad,'Changed or missing editable meshes: '+', '.join(bad))
            ground=next(o for o in scene.objects if o.get('role')=='terrain')
            count=len(ground.data.polygons)
            check(1000<count<full_faces,'Expected a local, editable massif parcel')
            lights=[o for o in scene.objects if o.type=='LIGHT']
            check(any(o.data.type=='SUN' for o in lights) and any(o.data.type=='POINT' for o in lights),'Local lights')
            images={im.name:im for im in bpy.data.images if im.source=='FILE'}
            check(set(images)==set(tiles),'Image library membership')
            for name,im in images.items():
                check(im.packed_file and hashlib.sha256(bytes(im.packed_file.data)).digest()==tiles.get(name),f'Packed bytes: {name}')
            refs=[node for mat in bpy.data.materials if mat.node_tree for node in mat.node_tree.nodes if node.type=='TEX_IMAGE']
            check(refs and all(node.interpolation=='Closest' and node.image and node.image.name in images for node in refs),'Image node filter')
            check({node.image.name for node in refs if node.image}==set(tiles),'Unreachable texture')
            still=ROOT/'Preview/Nodes'/(file.stem+'.png');dims=png_size(still)
            check(dims==[640,360],'Local preview dimensions')
            file_bytes=file.stat().st_size
            result.update({'sha256':hashlib.sha256(file.read_bytes()).hexdigest(),'bytes':file_bytes,
                           'camera':camera.name,'origin_error_m':deviation,'incident_roads':edges,
                           'matching_master_meshes':len(witnesses)-len(bad),'terrain_faces':count,
                           'mesh_objects':sum(o.type=='MESH' for o in scene.objects),'lights':len(lights),
                           'packed_textures':len(images),'closest_image_nodes':sum(node.interpolation=='Closest' for node in refs),
                           'preview':str(still.relative_to(ROOT).as_posix()),'size_px':dims,'preview_sha256':hashlib.sha256(still.read_bytes()).hexdigest()})
            total_bytes+=file_bytes;total_roads+=len(edges);total_refs+=len(refs);total_nodes+=int(not issues)
        except Exception as exc:issues.append(repr(exc))
        result['status']='FAIL' if issues else 'PASS';result['failures']=issues;models.append(result)
        if issues:errors.append({'number':n,'issues':issues})
        print(result['status'],file.name,flush=True)
    report={'status':'FAIL' if errors else 'PASS','master_sha256':master_id,'expected_files':25,'found_files':len(found),
            'passed':total_nodes,'total_bytes':total_bytes,'road_endpoints_checked':total_roads,
            'packed_texture_instances':sum(r.get('packed_textures',0) for r in models),'texture_nodes_checked':total_refs,
            'models':models,'failures':errors}
    REPORT.write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8')
    if errors:raise AssertionError(errors)
    print('PASS',total_nodes,'local models,',total_roads,'complete road interfaces',flush=True)


if __name__=='__main__':run()

