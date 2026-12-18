"""Run with blender -b -P build.py -- [earth|assemble|render|export] [camera IDs]."""
import os
import sys
import math
from pathlib import Path

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
sys.path.insert(0,str(HERE))
if os.name=='nt':
    system_pkgs=Path(os.environ['LOCALAPPDATA'])/'Programs/Python'/f'Python{sys.version_info.major}{sys.version_info.minor}'/'Lib/site-packages'
    if system_pkgs.is_dir():sys.path.append(str(system_pkgs))
if os.environ.get('VALLEY_PYTHON_PACKAGES'):sys.path.append(os.environ['VALLEY_PYTHON_PACKAGES'])
import bpy
from mathutils import Vector
import meshwork
from plan import xy, ANGLE, SCALE, NODES
from earth import build_ground,banks
from masonry import paving,landings
from streets import City

DATA=ROOT/'art/chapter1/blender'
OUT=ROOT/'out/blender-valley'
REVIEW=Path(os.environ.get('VALLEY_REVIEW',str(ROOT.parent/'第一章建模验收'/'Blender重制')))
BLEND=DATA/'河谷小镇.blend'
GLB=DATA/'河谷小镇.glb'
LABELS={'M':'1-M 河谷小镇全景','E':'果园双门与礼拜堂','A':'1-A 风车与河谷','B':'1-B 上城广场',
        'P':'全章正俯视','S':'东侧台地 · 实模','R':'上城阶梯与铺装 · 实模','U':'集市仰看石阶 · 实模',
        'W':'西街房基与山体 · 实模','V':'广场挡墙与市集 · 实模','J':'城门至广场 · 道路俯视',
        'K':'城门内平市与上城石阶','L':'从城门内沿平街看广场'}
COL='08 • Lighting and surveyed cameras'


def mark(s):print('VALLEY | '+s,flush=True)


def cam(key,target,angle,span,az=0):
    radians=math.radians(az);dist=155
    direction=Vector((math.sin(radians)*math.cos(angle),-math.cos(radians)*math.cos(angle),math.sin(angle)))
    data=bpy.data.cameras.new(LABELS[key]);data.type='ORTHO';data.ortho_scale=span;data.clip_end=400
    ob=bpy.data.objects.new('Camera '+key,data);meshwork.collection(COL).objects.link(ob)
    ob.location=Vector(target)+dist*direction
    ob['view_key']=key
    ob['focus_m']=dist
    ob.rotation_euler=(-direction).to_track_quat('-Z','Y').to_euler()
    if key=='P':ob.rotation_euler=(0,0,0)
    return ob


def cameras(city):
    from plan import CX,CY,MARKET_Z,PLAZA_Z
    def target(u,v):
        # Center a crop of the approved overview without introducing a camera roll.
        return ((u-CX)/SCALE,0,(CY-v)/(SCALE*math.cos(ANGLE)))
    cam('M',(0,0,0),ANGLE,1448/SCALE)
    cam('J',(10.13,-1.16,12.50),math.radians(54.36),48.26,46.04)
    gate=Vector((*xy(*NODES['main_gate']),MARKET_Z));square=Vector((*xy(*NODES['square']),PLAZA_Z))
    market=cam('K',(gate+square)*.5,math.radians(36),69,4)
    right=market.rotation_euler.to_quaternion()@Vector((1,0,0));up=market.rotation_euler.to_quaternion()@Vector((0,1,0))
    frame=[(614,417,6.2),(1150,423,6.7),(784,607,0),(901,198,4.2),(1054,162,6.4),
           (1152,160,8.4),(837,305,6.7),(877,145,13.2),(1063,136,11.8)]
    points=[Vector((*xy(u,v),city.level(*xy(u,v))+dz)) for u,v,dz in frame]
    xs=[(p-market.location).dot(right) for p in points];ys=[(p-market.location).dot(up) for p in points]
    market.location+=right*((min(xs)+max(xs))*.5)+up*((min(ys)+max(ys))*.5)
    market.data.ortho_scale=max(max(xs)-min(xs),(max(ys)-min(ys))*1640/1060)*1.09
    from plan import EDGE_LINES,STAIRS
    entry=EDGE_LINES['main_gate','weigh_house'].interpolate(2.40);landing=STAIRS[0].path.interpolate(STAIRS[0].length*.30)
    eye=Vector((entry.x,entry.y,MARKET_Z+2.40));look=Vector((landing.x,landing.y,MARKET_Z+2.60))
    data=bpy.data.cameras.new(LABELS['L']);data.type='PERSP';data.lens=26;data.clip_start=.1;data.clip_end=350
    standing=bpy.data.objects.new('Camera L',data);meshwork.collection(COL).objects.link(standing)
    standing.location=eye;standing.rotation_euler=(look-eye).to_track_quat('-Z','Y').to_euler()
    standing['view_key']='L';standing['focus_m']=(look-eye).length
    # The supplied 468 x 477 crop covers x=920..1447 and y=240..777 of the master.
    cam('E',target(1183.45,508.4),ANGLE,537/SCALE)
    def contact(u,v):
        x,y=xy(u,v);return (x,y,city.level(x,y))
    cam('A',contact(691,749),math.radians(37.5),43.2)
    cam('B',contact(1019,214),math.radians(46),32.0)
    minx,miny,maxx,maxy=__import__('plan').EDGE.bounds
    cam('P',((minx+maxx)/2,(miny+maxy)/2,0),math.pi/2,max(maxx-minx,(maxy-miny)*1.32)*1.06)
    side=cam('S',(0,-10,12.2),math.radians(20.5),145,42)
    bpy.context.view_layer.update()
    basis=side.rotation_euler.to_quaternion();right=basis@Vector((1,0,0));up=basis@Vector((0,1,0))
    points=[]
    for ob in bpy.context.scene.objects:
        if ob.type!='MESH':continue
        verts=ob.data.vertices
        if max(ob.dimensions)>13:
            stride=max(1,len(verts)//2000)
            points.extend(ob.matrix_world@verts[i].co for i in range(0,len(verts),stride))
        else:points.extend(ob.matrix_world@Vector(p) for p in ob.bound_box)
    xs=[(p-side.location).dot(right) for p in points];ys=[(p-side.location).dot(up) for p in points]
    side.location+=right*((min(xs)+max(xs))/2)+up*((min(ys)+max(ys))/2)
    side.data.ortho_scale=max(max(xs)-min(xs),(max(ys)-min(ys))*1.5)*1.055
    # A fixed survey camera allows exact before/after comparisons of the hillside.
    cam('W',(-18.663417,25.819601,8.188401),math.radians(38),65,26)
    xx,yy=xy(1008,260)
    cam('V',(xx,yy,PLAZA_Z-1.85),math.radians(26),46,-12)
    s=STAIRS[0];top=s.path.interpolate(s.length)
    midway=s.path.interpolate(.25,normalized=True)
    direction=Vector((midway.x-top.x,midway.y-top.y,0)).normalized()
    lateral=Vector((-direction.y,direction.x,0))
    eye=Vector((top.x,top.y,s.high+5.15))-direction*4.2+lateral*.84
    aim=Vector((midway.x,midway.y,s.grade(.25)+.44))+direction*1.00
    foot=s.path.interpolate(0);above=s.path.interpolate(.64,normalized=True)
    front_eye=Vector((foot.x,foot.y,s.low+3.55))+direction*4.80-lateral*.62
    front_aim=Vector((above.x,above.y,s.grade(.64)+.64))
    for key,at,focus,lens in [('R',eye,aim,27),('U',front_eye,front_aim,28)]:
        data=bpy.data.cameras.new(LABELS[key]);data.type='PERSP';data.lens=lens;data.clip_start=.10;data.clip_end=350
        ob=bpy.data.objects.new('Camera '+key,data);meshwork.collection(COL).objects.link(ob);ob.location=at
        ob.rotation_euler=(focus-at).to_track_quat('-Z','Y').to_euler();ob['view_key']=key;ob['focus_m']=(focus-at).length
    bpy.context.scene.camera=bpy.data.objects['Camera M']


def lighting():
    scene=bpy.context.scene
    scene.render.engine='CYCLES';scene.cycles.samples=24;scene.cycles.use_denoising=True
    scene.cycles.max_bounces=5;scene.cycles.diffuse_bounces=3
    scene.world=bpy.data.worlds.new('Cool alpine daylight');scene.world.use_nodes=True
    tree=scene.world.node_tree;bg=tree.nodes.get('Background');bg.inputs['Color'].default_value=(.67,.77,.94,1)
    bg.inputs['Strength'].default_value=.46
    ray=tree.nodes.new('ShaderNodeLightPath');mix=tree.nodes.new('ShaderNodeMixShader')
    visible=tree.nodes.new('ShaderNodeBackground');visible.inputs[0].default_value=(.28,.48,.84,1)
    visible.inputs[1].default_value=.84
    tree.links.new(ray.outputs['Is Camera Ray'],mix.inputs[0]);tree.links.new(bg.outputs[0],mix.inputs[1]);tree.links.new(visible.outputs[0],mix.inputs[2])
    tree.links.new(mix.outputs[0],tree.nodes.get('World Output').inputs[0])
    sun=bpy.data.lights.new('Warm sun from the left','SUN');sun.energy=3.14;sun.angle=.115;sun.color=(1,.88,.71)
    ob=bpy.data.objects.new(sun.name,sun);meshwork.collection(COL).objects.link(ob)
    ob.rotation_euler=Vector((.80,.34,-.90)).to_track_quat('-Z','Y').to_euler()
    scene.view_settings.view_transform='AgX'
    scene.view_settings.look='AgX - Medium High Contrast'
    scene.render.image_settings.file_format='PNG';scene.render.image_settings.color_mode='RGB'
    scene.render.resolution_x=1600;scene.render.resolution_y=1200;scene.render.resolution_percentage=100
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                space=area.spaces.active;space.region_3d.view_perspective='CAMERA'
                space.overlay.show_overlays=False;space.shading.type='MATERIAL'
                space.shading.color_type='TEXTURE'


def render(keys):
    scene=bpy.context.scene;scene.render.engine='CYCLES'
    try:
        pref=bpy.context.preferences.addons['cycles'].preferences
        pref.compute_device_type='OPTIX';pref.refresh_devices()
        if any(d.type=='OPTIX' for d in pref.devices):
            for d in pref.devices:d.use=d.type=='OPTIX'
            scene.cycles.device='GPU'
    except (TypeError,RuntimeError):pass
    for key in keys:
        scene.camera=bpy.data.objects['Camera '+key]
        w,h={'M':(1600,1200),'E':(1120,1142),'A':(1400,870),'B':(1400,870),'P':(1440,1080),
             'S':(1560,1040),'R':(1560,1040),'U':(1560,1040),'W':(1560,1040),'V':(1560,1040),'J':(1680,1204),
             'K':(1640,1060),'L':(1560,960),'D':(1560,1040),'F':(1560,1040)}[key]
        scene.render.resolution_x=w;scene.render.resolution_y=h
        pixel=scene.get('art_style')=='pixel'
        scale=int(os.environ.get('VALLEY_SCALE','100'))
        if pixel:
            scene.render.resolution_x=round(w/3);scene.render.resolution_y=round(h/3)
            scene.cycles.pixel_filter_type='BOX';scene.cycles.use_denoising=False
        scene.render.resolution_percentage=scale
        scene.cycles.samples=int(os.environ.get('VALLEY_SAMPLES','32' if pixel else '24'))
        path=REVIEW/(LABELS[key]+'.png');scene.render.filepath=str(path);mark('Render '+key)
        bpy.ops.render.render(write_still=True)
        if pixel:
            from PIL import Image
            with Image.open(path) as native:
                enlarged=native.resize((round(w*scale/100),round(h*scale/100)),Image.Resampling.NEAREST)
            enlarged.save(path)


def shop_details():
    # Close-ups use the same built scene and lighting as the full survey views.
    scene=bpy.context.scene;saved=scene.camera
    for key,name,title,focus,angle,width,az in [
            ('D','Dyers apprentice','西街染坊与箍桶铺 · 建模近景',(0,-1.50,2.04),31,22.6,42),
            ('F','Smithy and bellows','集市铁匠铺与轮匠铺 · 建模近景',(0,-1.65,1.62),27,14.8,-24)]:
        LABELS[key]=title
        target=bpy.data.objects[name].matrix_world@Vector(focus)
        cam(key,target,math.radians(angle),width,az)
    try:render(['D','F'])
    finally:
        scene.camera=saved
        for key in ('D','F'):
            ob=bpy.data.objects['Camera '+key];data=ob.data
            bpy.data.objects.remove(ob,do_unlink=True);bpy.data.cameras.remove(data);LABELS.pop(key)


def run():
    args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    stage=args[0] if args else 'all'
    OUT.mkdir(exist_ok=True,parents=True);REVIEW.mkdir(exist_ok=True,parents=True);DATA.mkdir(exist_ok=True,parents=True)
    bpy.context.preferences.filepaths.save_version=0
    if stage in ('earth','all'):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        meshwork.texture(OUT/'surfaces.png')
        import town_surface
        town_surface.create(OUT);city=City()
        mark('Terrain');build_ground(city);mark('Paving');paving(city);banks(city)
        bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'earth.blend'),compress=True)
        if stage=='earth':return
    if stage in ('assemble','all'):
        if stage=='assemble':bpy.ops.wm.open_mainfile(filepath=str(OUT/'earth.blend'))
        meshwork.MAT=bpy.data.materials['Valley • painted surfaces'];meshwork.WET=bpy.data.materials['River • glacier water']
        from architecture import buildings,TEMPLATES
        from forts import fortifications
        from landmarks import landmarks,market
        from nature import landscape
        city=City();mark('Buildings');market(city);buildings(city);mark('Gates');fortifications(city)
        mark('Stone stairways');landings(city);mark('Landmarks');landmarks(city);mark('Planting');landscape(city)
        library=bpy.data.collections.get(TEMPLATES)
        if library:
            for ob in list(library.objects):bpy.data.objects.remove(ob,do_unlink=True)
            bpy.data.collections.remove(library)
        cameras(city);lighting();bpy.context.view_layer.update()
        from verify import survey
        survey(OUT,city)
        bpy.context.scene.camera=bpy.data.objects['Camera K']
        bpy.context.scene.render.resolution_x=1640;bpy.context.scene.render.resolution_y=1060
        bpy.context.preferences.filepaths.save_version=0
        bpy.ops.wm.save_as_mainfile(filepath=str(BLEND),compress=True)
        if stage=='assemble':return
    if stage in ('render','export','details'):bpy.ops.wm.open_mainfile(filepath=str(BLEND))
    if stage=='details':shop_details();return
    if stage in ('render','all'):render(args[1:] or list(LABELS))
    if stage=='all' or (stage=='render' and len(args)==1):shop_details()
    if stage in ('export','all'):
        mark('glTF')
        # MikkTSpace needs triangles or quads. Convert the export copy only, after
        # the editable n-gons and the review cameras have been saved in the .blend.
        import bmesh
        for mesh in {ob.data for ob in bpy.context.scene.objects if ob.type=='MESH'}:
            if not any(p.loop_total>4 for p in mesh.polygons):continue
            edit=bmesh.new();edit.from_mesh(mesh)
            bmesh.ops.triangulate(edit,faces=[f for f in edit.faces if len(f.verts)>4],ngon_method='BEAUTY')
            edit.to_mesh(mesh);edit.free();mesh.update()
        from valley_gltf import export_hooks
        with export_hooks():
            bpy.ops.export_scene.gltf(filepath=str(GLB),export_format='GLB',export_cameras=True,
                                      export_lights=False,export_animations=False,export_extras=True,
                                      export_texcoords=True,export_normals=True,export_tangents=bpy.context.scene.get('art_style')!='pixel',export_yup=True)
    mark('Done')


if __name__=='__main__':run()
