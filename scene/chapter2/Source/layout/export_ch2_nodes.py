"""Export editable local scenes in world metres, reopen and render them, then assemble the atlas.

blender -b --python-exit-code 1 -P Source/layout/export_ch2_nodes.py
Optional Blender arguments after -- are --nodes 8,15 and --no-render.
A standalone Python with Pillow can regenerate the sheet with --atlas.
"""
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[2]
MASTER=ROOT/'Review/Chapter02_GlacierCanyon.blend'
MODELS=ROOT/'Models'
PREVIEW=ROOT/'Preview'
LAYOUT=ROOT/'Source/layout/chapter-two.json'
sys.dont_write_bytecode=True

# World-space subject offset, camera-side horizontal direction and frame width in metres.
PORTRAITS={
    1:((-.82,1.22,1.42),(.48,-1),12), 2:((-.64,.87,.70),(.58,-1),14),
    3:((-.65,.12,.67),(-.63,-1),17), 4:((2.31,2.54,1.08),(.26,-1),15.2),
    5:((-4.84,1.10,2.02),(.43,-1),14.7), 6:((-.77,.12,-.10),(-1,-.63),17),
    7:((1.78,-1.63,4.82),(-.54,-1),21), 8:((-.15,-.10,-.47),(-.24,-1),16),
    9:((3.44,-2.80,1.42),(.72,-1),19), 10:((-1.58,.35,.65),(.66,-1),14),
    11:((5.86,-.88,1.70),(-.17,-1),20.2), 12:((.32,.02,.47),(-.26,-1),25),
    13:((-4.85,1.00,1.73),(.53,-1),19), 14:((2.24,2.58,1.19),(-.78,-1),18),
    15:((1.75,.50,1.68),(-.17,-1),35), 16:((-.04,1.85,.80),(-1,-.61),20.2),
    17:((2.19,3.86,1.80),(-.62,-1),24), 18:((-.30,4.37,3.02),(.20,-1),23),
    19:((.03,.02,5.79),(-1,-.46),27), 20:((4.69,-.20,2.52),(-.56,-1),20),
    21:((-9.30,.40,-1.68),(-.19,-1),27), 22:((-2.04,2.63,2.01),(.40,-1),17),
    23:((.08,0,8.03),(-1,-.29),38), 24:((.12,-.10,5.33),(-1,.10),25),
    25:((.28,1.82,3.80),(.18,-1),23.5),
}


def data_array(seq,key,n,dtype):
    import numpy as np
    out=np.empty(len(seq)*n,dtype=dtype)
    seq.foreach_get(key,out)
    return out.reshape(-1,n) if n>1 else out


def crop_landscape(ob,parcel):
    """Extract whole faces, retaining original world placement, face slots, UVs and shader attributes."""
    import bpy
    import numpy as np
    old=ob.data
    if not old.polygons:return True
    co=data_array(old.vertices,'co',3,'f')
    matrix=np.asarray(ob.matrix_world)
    xyz=co@matrix[:3,:3].T+matrix[:3,3]
    point_mask=parcel(xyz)
    if point_mask.all():return True
    starts=data_array(old.polygons,'loop_start',1,'i')
    loops=data_array(old.loops,'vertex_index',1,'i')
    faces=np.logical_or.reduceat(point_mask[loops],starts)
    if not np.any(faces):return False
    if faces.all():return True
    counts=np.diff(np.r_[starts,len(loops)]).astype('i')
    corners=np.repeat(faces,counts)
    vertex_ids,remap=np.unique(loops[corners],return_inverse=True)
    material=data_array(old.polygons,'material_index',1,'i')[faces]
    smooth=data_array(old.polygons,'use_smooth',1,'?')[faces]
    new=bpy.data.meshes.new(old.name+' • parcel')
    new.vertices.add(len(vertex_ids));new.vertices.foreach_set('co',co[vertex_ids].ravel())
    new.loops.add(len(remap));new.loops.foreach_set('vertex_index',remap.astype('i'))
    new.polygons.add(int(faces.sum()))
    new.polygons.foreach_set('loop_start',np.cumsum(counts[faces],dtype='i')-counts[faces])
    for m in old.materials:new.materials.append(m)
    new.polygons.foreach_set('material_index',material);new.polygons.foreach_set('use_smooth',smooth)
    new.update(calc_edges=True)
    if smooth.any():
        normals=data_array(old.corner_normals,'vector',3,'f')[corners]
        normals[~np.repeat(smooth,counts[faces])]=0
        new.normals_split_custom_set(normals)
    for layer in old.uv_layers:
        uv=new.uv_layers.new(name=layer.name)
        uv.uv.foreach_set('vector',data_array(layer.uv,'vector',2,'f')[corners].ravel())
    for attr in old.attributes:
        if attr.name not in ('alpine_snow','mist_opacity','fitting_station','fir_id'):continue
        sel=vertex_ids if attr.domain=='POINT' else faces
        t='f' if attr.data_type=='FLOAT' else 'i'
        new.attributes.new(attr.name,attr.data_type,attr.domain).data.foreach_set('value',data_array(attr.data,'value',1,t)[sel])
    ob.data=new
    if not old.users:bpy.data.meshes.remove(old)
    return True


def localize(record,digest):
    import bpy
    import numpy as np
    from mathutils import Vector as V
    n=record['number'];scene=bpy.context.scene;c=V(record['world_xyz_m'])
    own=bpy.data.collections[f"{n:02}_{record['id']}"]
    owned=set(own.all_objects)
    delta,side,width=PORTRAITS[n]
    look=c+V(delta);side=V((*side,0)).normalized();pitch=math.radians(25)
    fov=math.radians(26)
    distance=width/(2*(16/9)*math.tan(fov/2))
    back=side*math.cos(pitch)+V((0,0,1))*math.sin(pitch)
    subjects={
        7:('07 • landmark fabric',), 12:('12 • landmark fabric',),
        14:('14 • gorge approach / timber and stone toll gate','Junction.14'),
        15:('15W • West bridge guard tower','15E • East bridge guard tower','Junction.15'),
        18:('18 • landmark fabric','18 • carved landmark details','18 • dam crest lifting gear and standards'),
        20:('20 • ice curtain / inspection arch','Junction.20'),
        22:('22 • landmark fabric','22 • river gravel, coursing and site dress'),
        25:('25 • landmark fabric','25 • carved landmark details'),
    }
    selected=[scene.objects[key] for key in subjects.get(n,())]
    if n in (19,23,24):
        selected=[o for o in owned if o.get('trifort_part') in ('vault','roof')]
    if selected:
        arrays=[]
        for part in selected:
            transform=np.asarray(part.matrix_world)
            points=data_array(part.data.vertices,'co',3,'f')@transform[:3,:3].T+transform[:3,3]
            arrays.append(points[points[:,2]>c.z-(2.8 if n==18 else .45)])
        points=np.concatenate(arrays)
        right=V((0,0,1)).cross(back).normalized();up=back.cross(right)
        local=(points-np.asarray(look))@np.array([right,up,back]).T
        offset=(local.min(0)+local.max(0))*.5
        look+=right*float(offset[0])+up*float(offset[1]);local[:,:2]-=offset[:2]
        tangent=math.tan(fov/2)
        distance=max(distance,float(np.max(local[:,2]+abs(local[:,1])/(tangent*.86))),
                     float(np.max(local[:,2]+abs(local[:,0])/(tangent*16/9*.89))))
    eye=look+back*distance
    name=f'Explore.{n:02}_{record["id"]}'
    data=bpy.data.cameras.new(name);cam=bpy.data.objects.new(name,data);own.objects.link(cam)
    cam.location=eye;cam.rotation_euler=(look-eye).to_track_quat('-Z','Y').to_euler()
    data.sensor_fit='VERTICAL';data.sensor_height=32;data.lens=32/(2*math.tan(fov/2));data.clip_end=300
    cam['node_number']=n;cam['look_at_world_m']=list(look);scene.camera=cam
    scene.render.resolution_x=640;scene.render.resolution_y=360;scene.render.resolution_percentage=100
    scene.render.image_settings.file_format='PNG';scene.render.filepath='//../Preview/Nodes/'+Path(record['blend']).stem+'.png'
    scene.cycles.samples=24;scene.cycles.adaptive_min_samples=6;scene.cycles.adaptive_threshold=.048
    scene.view_settings.exposure=.48
    bpy.context.view_layer.update()
    source_roads={o.name.split('.')[-1] for o in scene.objects if o.get('role')=='road' and
                  n in (o['from_node'],o['to_node'])}
    ranges=[]
    for edge in sorted(source_roads):
        survey=scene.objects['Survey.'+edge]
        pts=np.array([survey.matrix_world@v.co for v in survey.data.vertices])
        # Broad corridor boxes around short consecutive pieces cover the entire incoming
        # foundations, including the further abutment. The local terrain stays editable.
        for i in range(0,len(pts)-1,18):
            section=pts[i:i+19,:2]
            ranges.append((section.min(0)-5.2,section.max(0)+5.2))
    eye_xy=np.asarray(eye)[:2];back=np.asarray(side)[:2];across=np.array((-back[1],back[0]))
    box=np.asarray(c)[:2];radius=max(17,width*.64)
    def parcel(xyz):
        xy=xyz[:,:2]
        selected=(abs(xy-box)<radius).all(axis=1)
        sight=xy-eye_xy;depth=-(sight[:,0]*back[0]+sight[:,1]*back[1])
        lateral=abs(sight[:,0]*across[0]+sight[:,1]*across[1])
        selected|=(depth>1)&(depth<distance+75)&(lateral<depth*.50+5.4)
        for low,high in ranges:
            selected|=(xy[:,0]>=low[0])&(xy[:,0]<=high[0])&(xy[:,1]>=low[1])&(xy[:,1]<=high[1])
        return selected
    land=bpy.data.collections['Landscape • massif and ice'];landscape=set(land.all_objects)
    retained=set()
    for o in list(scene.objects):
        if o==cam:retained.add(o);continue
        if o.name=='Backdrop_Cards':retained.add(o);continue
        if o.type=='CAMERA':continue
        if o.get('role')=='node_center' and o not in owned:continue
        if o in owned or o.name.split('.')[-1] in source_roads:
            retained.add(o);continue
        if o.type=='LIGHT':
            if o.data.type in ('SUN','AREA') or parcel(np.array([o.matrix_world.translation]))[0]:
                retained.add(o)
            continue
        if o.type!='MESH':continue
        if o in landscape:
            if crop_landscape(o,parcel):retained.add(o)
            continue
        if o.display_type=='WIRE' and o.data.polygons:
            retained.add(o);continue
        if o.get('role') in ('zipline','trolley','zip_station'):
            # Retain working line, car and fittings as one unit whenever either terminal belongs here.
            if n in (9,11,16,18) and (('lower' in o.name)==(n in (9,11))):retained.add(o)
            continue
        corners=np.array([o.matrix_world@V(v) for v in o.bound_box]);center=corners.mean(0)
        if parcel(np.vstack([corners,center])).any():retained.add(o)
    for o in list(retained):
        parent=o.parent
        while parent:
            retained.add(parent);parent=parent.parent
    bpy.data.batch_remove(ids=[o for o in scene.objects if o not in retained])
    # Keep complete paint box even at stations that do not themselves use banners or mist.
    tiles={p.stem for p in (ROOT/'Assets/textures').glob('*.png')}
    for mat in bpy.data.materials:
        if mat.name in tiles or mat.get('pixel_tile') in tiles:mat.use_fake_user=True
    for im in bpy.data.images:
        if im.packed_file:im.use_fake_user=True
    for col in reversed(list(bpy.data.collections)):
        if not col.all_objects:bpy.data.collections.remove(col)
    bpy.data.orphans_purge(do_recursive=True)
    scene.name=f'Chapter 02 • {n:02} {record["name"]}'
    scene['source_master_sha256']=digest;scene['node_number']=n;scene['node_id']=record['id']
    scene['connected_road_ids']=sorted(source_roads)
    scene['local_focus_world_m']=list(look)
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                space=area.spaces.active;space.region_3d.view_perspective='CAMERA'
                space.region_3d.view_location=look;space.region_3d.view_distance=distance
                space.region_3d.view_camera_zoom=0;space.overlay.show_overlays=False
    bpy.context.preferences.filepaths.save_version=0
    target=MODELS/record['blend']
    bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True,relative_remap=False)
    return target


def atlas():
    from PIL import Image,ImageDraw
    sys.path.insert(0,str(ROOT/'Source/verification'))
    from ch2_review import typeface
    font=typeface()
    nodes=json.loads(LAYOUT.read_text(encoding='utf-8'))['nodes']
    tw,th=480,270;gap=12;margin=24;caption=47;head=91
    w=margin*2+5*tw+4*gap;h=head+5*(th+caption)+4*gap+margin
    im=Image.new('RGB',(w,h),'#121d26');d=ImageDraw.Draw(im)
    d.text((margin,22),'第二章  雪岭冰关',font=font(40),fill='#ecede7')
    d.text((w-margin,49),'25 处地标  /  精模索引',font=font(25),anchor='rm',fill='#b5c9d0')
    fn=font(25);number_font=font(24)
    for node in nodes:
        n=node['number'];x=margin+((n-1)%5)*(tw+gap);y=head+((n-1)//5)*(th+caption+gap)
        with Image.open(PREVIEW/'Nodes'/(Path(node['blend']).stem+'.png')) as still:
            if still.size!=(640,360):raise ValueError(f'Incorrect preview size for {n}')
            im.paste(still.convert('RGB').resize((tw,th),Image.Resampling.LANCZOS),(x,y))
        d.rectangle((x,y+th,x+tw-1,y+th+caption-1),fill='#22323c')
        d.text((x+13,y+th+caption/2),f'{n:02}',font=number_font,fill='#f0c68d',anchor='lm')
        d.text((x+58,y+th+caption/2),node['name'],font=fn,fill='#eff3f0',anchor='lm')
    im.save(PREVIEW/'第二章25处精模总览.jpg',quality=95,subsampling=0,optimize=True)


def run():
    import bpy
    import tempfile
    sys.path.insert(0,str(LAYOUT.parent))
    from ch2_stream_mesh import restore_sources
    MODELS.mkdir(exist_ok=True);(PREVIEW/'Nodes').mkdir(parents=True,exist_ok=True)
    records=json.loads(LAYOUT.read_text(encoding='utf-8'))['nodes']
    numbers=set(map(int,sys.argv[sys.argv.index('--nodes')+1].split(','))) if '--nodes' in sys.argv else set(range(1,26))
    if not numbers or not numbers<=set(range(1,26)):raise ValueError('Expected station numbers 1–25')
    digest=hashlib.sha256(MASTER.read_bytes()).hexdigest()
    with tempfile.TemporaryDirectory(prefix='ch2-editable-') as temporary:
        bpy.ops.wm.open_mainfile(filepath=str(MASTER))
        source=MASTER;scene=bpy.context.scene
        if scene.get('polish_wave')==3:
            restore_sources(scene)
            source=Path(temporary)/'editable.blend'
            bpy.ops.wm.save_as_mainfile(filepath=str(source),compress=True,relative_remap=False)
        elif scene.get('polish_wave')!=2:raise ValueError('Expected a polished master')
        for record in records:
            if record['number'] not in numbers:continue
            bpy.ops.wm.open_mainfile(filepath=str(source))
            target=localize(record,digest)
            if '--no-render' not in sys.argv:
                bpy.ops.wm.open_mainfile(filepath=str(target));bpy.ops.render.render(write_still=True)
            print('Exported',target.name,flush=True)
        # Release the temporary file before cleaning up on Windows.
        bpy.ops.wm.read_factory_settings(use_empty=True)
    if len(numbers)==25 and '--no-render' not in sys.argv:
        try:atlas()
        except ModuleNotFoundError as exc:
            if exc.name!='PIL':raise
            runtime=Path.home()/'.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
            python=os.environ.get('CH2_PYTHON') or (str(runtime) if runtime.is_file() else shutil.which('python'))
            if not python:raise RuntimeError('Set CH2_PYTHON to a Python with Pillow')
            subprocess.run([python,'-B',str(Path(__file__).resolve()),'--atlas'],check=True,cwd=ROOT)


if __name__=='__main__':
    if '--atlas' in sys.argv:atlas()
    else:run()

