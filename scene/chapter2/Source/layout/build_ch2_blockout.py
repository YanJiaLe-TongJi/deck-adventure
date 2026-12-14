"""Build the polished Chapter 02 scene and its byte-identical legacy entry point."""
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys

import bpy
from mathutils import Matrix,Vector as V

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
sys.dont_write_bytecode=True
sys.path.insert(0,str(HERE))
sys.path.insert(0,str(ROOT/'Source/verification'))
from ch2_geometry import collection,materials,Mesh,box,MATS,TEXTURE_NAMES
from ch2_routes import survey,build_roads,fit_shoulders
from ch2_landscape import Land,bearing_rubble
from ch2_landmarks import main_landmarks,ziplines,add_landmark_polish,rig_finish
from ch2_fortifications import build_fortifications,dress_garrison
from ch2_trifort_plan import FORWARD,RIGHT
from ch2_uv import paint_uvs
from ch2_stream_mesh import CARDS


def prepare_tiles():
    """A source-only rebuild can use Blender's Pillow or a local Python selected by CH2_PYTHON."""
    directory=ROOT/'Assets'/'textures'
    def current(name):
        tile=directory/(name+'.png')
        if not tile.is_file():return False
        with tile.open('rb') as stream:header=stream.read(24)
        side=512 if name in ('cliff_granite','fortress_stone','snow_cobble') else 256
        w,h=CARDS.get(name,(side,side))
        return header[:8]==b'\x89PNG\r\n\x1a\n' and header[16:24]==w.to_bytes(4,'big')+h.to_bytes(4,'big')
    if all(current(name) for name in (*TEXTURE_NAMES,*CARDS)):
        return directory
    try:
        from ch2_materials import generate
    except ModuleNotFoundError as exc:
        if exc.name!='PIL':raise
        # The last entry is the local desktop Python distribution used for this delivery.
        candidates=(os.environ.get('CH2_PYTHON'),shutil.which('python'),shutil.which('py'),
                    Path.home()/'.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe')
        for candidate in candidates:
            if not candidate or not Path(candidate).is_file():continue
            probe=subprocess.run([str(candidate),'-B','-c','import PIL, numpy'],cwd=ROOT,capture_output=True)
            if probe.returncode==0:
                subprocess.run([str(candidate),'-B',str(HERE/'ch2_materials.py')],cwd=ROOT,check=True)
                return directory
        raise RuntimeError('Set CH2_PYTHON to a local Python with Pillow and NumPy for a source-only rebuild.') from exc
    generate()
    return directory


def atmosphere(scene,col):
    world=bpy.data.worlds.new('Polar night • blue hour');scene.world=world;world.use_nodes=True
    nt=world.node_tree;bg=nt.nodes.get('Background');bg.inputs['Strength'].default_value=.39
    tc=nt.nodes.new('ShaderNodeTexCoord');ns=nt.nodes.new('ShaderNodeTexNoise')
    ns.inputs['Scale'].default_value=3.8;ns.inputs['Detail'].default_value=3.1
    nt.links.new(tc.outputs['Normal'],ns.inputs['Vector'])
    cr=nt.nodes.new('ShaderNodeValToRGB');cr.color_ramp.elements[0].position=.20
    cr.color_ramp.elements[0].color=(.085,.139,.23,1);cr.color_ramp.elements[1].position=.83
    cr.color_ramp.elements[1].color=(.38,.53,.72,1)
    nt.links.new(ns.outputs['Fac'],cr.inputs[0]);nt.links.new(cr.outputs[0],bg.inputs[0])
    sky=nt.nodes.new('ShaderNodeBackground');night=nt.nodes.new('ShaderNodeValToRGB')
    night.color_ramp.elements[0].position=.20;night.color_ramp.elements[0].color=(.010,.022,.061,1)
    night.color_ramp.elements[1].position=.84;night.color_ramp.elements[1].color=(.070,.117,.22,1)
    nt.links.new(ns.outputs['Fac'],night.inputs[0]);nt.links.new(night.outputs[0],sky.inputs[0])
    rays=nt.nodes.new('ShaderNodeLightPath');mix=nt.nodes.new('ShaderNodeMixShader')
    nt.links.new(rays.outputs['Is Camera Ray'],mix.inputs[0]);nt.links.new(bg.outputs[0],mix.inputs[1]);nt.links.new(sky.outputs[0],mix.inputs[2])
    nt.links.new(mix.outputs[0],nt.nodes.get('World Output').inputs['Surface'])
    for name,at,energy,color,angle in [
        ('Glacial moon • west key',(-68,-51,78),1.88,(.66,.79,1.0),5),
        ('Ridge light • north east',(65,42,65),.94,(.43,.78,.96),8)]:
        l=bpy.data.lights.new(name,'SUN');l.energy=energy;l.color=color;l.angle=math.radians(angle)
        ob=bpy.data.objects.new(name,l);col.objects.link(ob);ob.location=at;ob.rotation_euler=(-V(at)).to_track_quat('-Z','Y').to_euler()
    center=V((31.5,38,36.5))
    for name,offset,energy,color,size in (
        ('Summit • snow bounce from western court',-FORWARD*16-RIGHT*10+V((0,0,15)),4600,(.88,.93,1),14),
        ('Summit • blue ridge rim',FORWARD*9+RIGHT*9+V((0,0,18)),4600,(.60,.79,1),11)):
        light=bpy.data.lights.new(name,'AREA');light.energy=energy;light.color=color;light.shape='DISK';light.size=size
        ob=bpy.data.objects.new(name,light);col.objects.link(ob);ob.location=center+offset
        ob.rotation_euler=(-offset).to_track_quat('-Z','Y').to_euler()
    for name,at,target,power,color,size in (
        ('Icefield • reflected sky along the deep river',(-3,-23,-22),(0,-11,-66),27000,(.43,.76,.92),20),
        ('Lower cirque • glacial bounce',(2,13,-35),(5,-6,-62),18300,(.40,.69,.93),16),
        ('Canyon mouth • blue snow bounce',(-5,-27,1),(12,4,-19),6900,(.47,.74,.90),15)):
        light=bpy.data.lights.new(name,'AREA');light.energy=power;light.color=color;light.shape='DISK';light.size=size
        ob=bpy.data.objects.new(name,light);col.objects.link(ob);ob.location=at
        ob.rotation_euler=(V(target)-V(at)).to_track_quat('-Z','Y').to_euler()
    # True local participating medium. Falloff on all six faces, with a noisy upper inversion.
    m=bpy.data.materials.new('Valley inversion • thin suspended ice');m.use_nodes=True;MATS['inversion']=m
    nt=m.node_tree;nt.nodes.clear();out=nt.nodes.new('ShaderNodeOutputMaterial')
    v=nt.nodes.new('ShaderNodeVolumePrincipled');v.inputs['Color'].default_value=(.57,.72,.92,1)
    tex=nt.nodes.new('ShaderNodeTexCoord');sep=nt.nodes.new('ShaderNodeSeparateXYZ');nt.links.new(tex.outputs['Generated'],sep.inputs[0])
    def calc(op,a,b):
        n=nt.nodes.new('ShaderNodeMath');n.operation=op
        for i,q in enumerate((a,b)):
            if isinstance(q,(int,float)):n.inputs[i].default_value=q
            else:nt.links.new(q,n.inputs[i])
        return n.outputs[0]
    fall=1.
    for i in range(3):
        diff=calc('ABSOLUTE',calc('SUBTRACT',sep.outputs[i],.5),0)
        ramp=calc('MAXIMUM',0,calc('SUBTRACT',1,calc('MULTIPLY',diff,2)))
        fall=calc('MULTIPLY',fall,ramp)
    noise=nt.nodes.new('ShaderNodeTexNoise');noise.inputs['Scale'].default_value=3.6;noise.inputs['Detail'].default_value=2.2
    nt.links.new(tex.outputs['Generated'],noise.inputs['Vector'])
    density=calc('MULTIPLY',calc('MULTIPLY',fall,noise.outputs['Fac']),.047)
    nt.links.new(density,v.inputs['Density']);nt.links.new(v.outputs['Volume'],out.inputs['Volume'])
    me=Mesh();box(me,(3,-1,-22),(66,105,70),'inversion');fog=me.object('Low canyon • frost mist',col);fog.display_type='WIRE'


def camera(col,name,pos,look,vertical_fov):
    data=bpy.data.cameras.new(name);data.sensor_fit='VERTICAL';data.sensor_height=32
    data.lens=32/(2*math.tan(math.radians(vertical_fov)*.5));data.clip_start=.10;data.clip_end=520
    cam=bpy.data.objects.new(name,data);col.objects.link(cam);cam.location=pos
    cam.rotation_euler=(V(look)-V(pos)).to_track_quat('-Z','Y').to_euler()
    cam['vertical_fov_deg']=vertical_fov
    return cam


def topdown_camera(col):
    # Pixel registration of the supplied 1024 x 852 Blender viewport, including its
    # slight perspective and roll. Horizontal sensor fit keeps the plate independent
    # of the aspect ratio used by the six cinematic cameras.
    from mathutils import Euler
    name='08_Degraphed_Topdown'
    pose=Euler((.216335693,-.007895024,.092386202),'XYZ')
    depth=158.511589;scale=6.71572039
    target=V((-22.3390602,3.38056662,12))
    cam=camera(col,name,target+pose.to_matrix()@V((0,0,depth)),target,26)
    cam.rotation_euler=pose;cam.data.sensor_fit='HORIZONTAL';cam.data.sensor_width=36
    cam.data.lens=36*depth*scale/1024
    cam.data.shift_x=(512-317.397562)/1024;cam.data.shift_y=(403.921187-426)/1024
    cam['reference_image']='Reference/user_ref_degraph_topdown.jpg'
    cam['plate_pixels']=[1024,852]
    return cam


def configure(scene,col):
    scene.render.engine='CYCLES';scene.cycles.device='CPU';scene.cycles.samples=48
    scene.cycles.use_denoising=True;scene.cycles.max_bounces=4;scene.cycles.diffuse_bounces=2
    scene.cycles.glossy_bounces=1;scene.cycles.volume_bounces=0;scene.cycles.transparent_max_bounces=8
    scene.cycles.use_adaptive_sampling=True;scene.cycles.adaptive_threshold=.032
    scene.cycles.adaptive_min_samples=12
    scene.cycles.seed=72
    scene.render.resolution_x=1600;scene.render.resolution_y=900;scene.render.resolution_percentage=100
    scene.render.image_settings.file_format='PNG';scene.render.image_settings.color_mode='RGB'
    scene.render.film_transparent=False;scene.view_settings.view_transform='AgX'
    scene.view_settings.look='AgX - Medium High Contrast';scene.view_settings.exposure=.36
    # Physical off-axis camera fitted to the 25 reference pins, with summit/entrance frame margins.
    loc=V((1.2,-166.7,71.5));forward=V((-.13269,.94267,-.30620))
    loc-=forward*4.0
    master=camera(col,'01_Overview_Master',loc,loc+forward,24)
    master.rotation_euler=Matrix(((.98743,.15248,.04152),(-.08583,.29684,.95106),-forward)).transposed().to_euler()
    master.data.shift_x=.32;master.data.shift_y=-.04448;scene.camera=master
    loc=V((45.8,-15.8,26.8));yaw=math.radians(-73.0);pitch=math.radians(22.7)
    dire=V((math.sin(yaw)*math.cos(pitch),math.cos(yaw)*math.cos(pitch),-math.sin(pitch)))
    close=camera(col,'02_Zipline_Drop_View',loc,loc+dire*50,27.7);close.data.shift_y=.325
    camera(col,'03_Valley_Floor_View',(-2.04,-43.75,-1.73),(-1.38,2.0,2.68),27.7)
    camera(col,'04_Summit_Fortress_Cavern',(12.1,-72,78.9),(10.2,37.7,30.8),26.7)
    # The reference viewport places uphill to screen right and north towards the top.
    target=V((33.8,38.7,34.2))
    detail=camera(col,'05_Summit_Gates_Hierarchy',target+V((8.4,-29,44)),target,26)
    detail.data.type='ORTHO';detail.data.ortho_scale=34.8
    target=V((31.5,38.15,39.00))
    camera(col,'06_Trifort_West_Facade',target-FORWARD*59+V((0,0,4.15)),target,24.4)
    target=V((37.0,40.0,32.0))
    section=camera(col,'07_Trifort_Passage_Section',target+V((-.7,-8.5,63)),target,26)
    section.data.type='ORTHO';section.data.ortho_scale=39.6
    topdown_camera(col)
    # Bloom is restricted to emissive pixels. Stonework retains its nearest-neighbour detail.
    tree=bpy.data.node_groups.new('Ice air • restrained lamp bloom','CompositorNodeTree')
    scene.compositing_node_group=tree
    tree.interface.new_socket(name='Image',in_out='OUTPUT',socket_type='NodeSocketColor')
    rl=tree.nodes.new('CompositorNodeRLayers');gl=tree.nodes.new('CompositorNodeGlare')
    gl.inputs['Type'].default_value='Fog Glow';gl.inputs['Quality'].default_value='Medium'
    if gl.inputs.get('Threshold'):gl.inputs['Threshold'].default_value=2.1
    if gl.inputs.get('Strength'):gl.inputs['Strength'].default_value=.24
    dst=tree.nodes.new('NodeGroupOutput');tree.links.new(rl.outputs['Image'],gl.inputs['Image']);tree.links.new(gl.outputs['Image'],dst.inputs['Image'])
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                sp=area.spaces.active;sp.region_3d.view_perspective='CAMERA';sp.clip_end=600;sp.overlay.show_overlays=False
                sp.shading.color_type='TEXTURE';sp.shading.show_shadows=True;sp.region_3d.view_camera_zoom=-8


def build():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version=0
    scene=bpy.context.scene;scene.name='Winter Pass • Chapter 02'
    scene.unit_settings.system='METRIC';scene.unit_settings.scale_length=1;scene.unit_settings.length_unit='METERS'
    layout=json.loads((HERE/'chapter-two.json').read_text(encoding='utf-8'))
    materials(prepare_tiles())
    group=collection('Landmarks • 25 survey stations');cols={}
    for node in layout['nodes']:
        n=node['number'];col=collection(f"{n:02}_{node['id']}",group);cols[n]=col
        anchor=bpy.data.objects.new(f"Origin.{n:02}_{node['id']}",None);col.objects.link(anchor)
        anchor.location=node['world_xyz_m'];anchor.empty_display_type='PLAIN_AXES';anchor.empty_display_size=.70
        anchor['role']='node_center';anchor['node_id']=node['id'];anchor['name_zh']=node['name']
        for field in ('fortification_tier','difficulty_band'):
            anchor[field]=node[field];col[field]=node[field]
    roads=collection('Roads • physical network and survey');landcol=collection('Landscape • massif and ice')
    rigs=collection('Ziplines • high to low');lighting=collection('Atmosphere and daylight');cameras=collection('Review cameras')
    nodes,pads,routes=survey(layout)
    print('Building terrain and ice',flush=True);land=Land(nodes,routes,pads);land.build(landcol)
    print('Building forty roads',flush=True);build_roads(nodes,pads,routes,cols,roads,land.ground)
    print('Building the citadel and winches',flush=True);main_landmarks(nodes,routes,cols,land);ziplines(nodes,cols,rigs)
    build_fortifications(nodes,routes,cols,land.ground)
    # The four vault/curtain meshes whose buried foundations touched regraded approaches
    # retain the approved vertex coordinates as well as their visible masonry.
    with bpy.data.libraries.load(str(ROOT/'Assets/accepted_gate_foundations.blend')) as (src,dst):
        dst.meshes=list(src.meshes)
    for mesh in dst.meshes:
        ob=scene.objects[mesh['retained_solid']]
        original=ob.data
        for i,material in enumerate(mesh.materials):
            stem=material.name.rsplit('.',1)[0] if material.name[-4:-3]=='.' and material.name[-3:].isdigit() else material.name
            mesh.materials[i]=bpy.data.materials[stem]
        ob.data=mesh
        if not original.users:bpy.data.meshes.remove(original)
        mesh.name=ob.name
    print('Carving road furniture, the ice seal and the guarded stations',flush=True)
    detail_cols={n:collection(f'{n:02} • finish',parent) for n,parent in cols.items()}
    add_landmark_polish(nodes,routes,detail_cols,land)
    from ch2_shores import furnish_parcels,geomorphic_details
    furnish_parcels(nodes,pads,routes,detail_cols,land)
    geomorphic_details(nodes,detail_cols,land)
    rig_finish(nodes,detail_cols,land)
    dress_garrison(nodes,routes,detail_cols,land)
    bearing_rubble(scene,land,landcol)
    fit_shoulders(scene)
    for n,col in cols.items():
        pad=scene.objects[f'Junction.{n:02}']
        group=pad.vertex_groups.new(name=f"{n:02}_{layout['nodes'][n-1]['id']}")
        group.add(list(range(len(pad.data.vertices))),1.0,'REPLACE')
    print('Painting metric UV charts',flush=True)
    for ob in scene.objects:
        if ob.type=='MESH':paint_uvs(ob)
    atmosphere(scene,lighting);configure(scene,cameras)
    bpy.data.orphans_purge(do_recursive=True)
    scene['coordinate_system']='X east, Y north, Z up • metres'
    scene['layout_source']='//../Source/layout/chapter-two.json'
    out=ROOT/'Review';out.mkdir(exist_ok=True);scene.render.filepath='//01_polished_overview.png'
    scene['polish_wave']=2
    scene['world_texels_per_metre']=28
    if '--author-only' in sys.argv:
        bpy.ops.wm.save_as_mainfile(filepath=sys.argv[sys.argv.index('--author-only')+1],compress=True,relative_remap=False)
        return
    from optimize_ch2 import compile_scene,save
    compile_scene(scene,layout)
    if '--stage' in sys.argv:
        bpy.ops.wm.save_as_mainfile(filepath=str(Path(sys.argv[sys.argv.index('--stage')+1])),compress=True,relative_remap=False)
    else:save(scene)


if __name__=='__main__':build()
