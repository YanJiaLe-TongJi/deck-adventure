"""Read back the master. Survey physical geometry and render the two field inspection views."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector

ROOT=Path(__file__).resolve().parents[2]
sys.dont_write_bytecode=True
sys.path.insert(0,str(ROOT/'Source/layout'))
from ch2_dress_audit import scan_parts,saved_parts
from ch2_seam_audit import verify
from build_ch2_blockout import camera

SHOTS=(
    ('fix2_25_cavern_entrance',(48.0,15.5,40.0),(47.6,43.0,35.0),32),
    ('fix2_chunk_seams_overview',(57.0,4.0,48.0),(36.0,22.0,27.9),37),
)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def add_overview(scene,frame):
    # The inset covers the extent of every road. Its marker is the surveyed
    # 17–19 boundary crossing visible in the foreground render.
    camera_col=bpy.data.collections['Review cameras']
    cam=camera(camera_col,'Road network locator',(2,0,180),(2,0,0),30)
    cam.rotation_euler=(0,0,0);cam.data.type='ORTHO';cam.data.ortho_scale=121
    scene.camera=cam;scene.render.resolution_x=328;scene.render.resolution_y=250
    scene.cycles.samples=24
    with tempfile.TemporaryDirectory(prefix='.seam-render-',dir=ROOT/'Review') as temp:
        path=Path(temp)/'overview.png';scene.render.filepath=str(path)
        bpy.ops.render.render(write_still=True)
        images=[bpy.data.images.load(str(p),check_existing=False) for p in (frame,path)]
        def pixels(im):
            w,h=im.size;buf=np.empty((h,w,4),'f');im.pixels.foreach_get(buf.ravel());return buf
        canvas,tile=map(pixels,images)
        h,w=tile.shape[:2];margin=16;y=canvas.shape[0]-h-margin;x=margin
        mark=world_to_camera_view(scene,cam,Vector((38.74,20,27.72)))
        i,j=int(mark.x*w),int(mark.y*h)
        for dx,dy in ((-1,-1),(-1,1),(1,1),(1,-1)):
            for n in range(6,13):
                tile[j+12*dy:j+12*dy+2,i+n*dx:i+n*dx+2]=[1,.48,.045,1]
                tile[j+n*dy:j+n*dy+2,i+12*dx:i+12*dx+2]=[1,.48,.045,1]
        canvas[y-3:y+h+3,x-3:x+w+3]=[.025,.045,.065,1]
        canvas[y-1:y+h+1,x-1:x+w+1]=[.82,.89,.93,1]
        canvas[y:y+h,x:x+w]=tile
        images[0].pixels.foreach_set(canvas.ravel());images[0].save()
        for im in images:bpy.data.images.remove(im)
    return dict(orthographic_vertical_span_m=121,size=[328,250],marked_crossing_blender_m=[38.74,20,27.72])


def render(scene,folder):
    scene.render.engine='CYCLES';scene.cycles.samples=36;scene.cycles.adaptive_min_samples=8
    scene.cycles.adaptive_threshold=.035;scene.render.resolution_x=1280;scene.render.resolution_y=720
    scene.render.resolution_percentage=100;scene.frame_set(7)
    frames={}
    for name,eye,target,fov in SHOTS:
        scene.camera=camera(bpy.data.collections['Review cameras'],name,eye,target,fov)
        scene.render.filepath=str(folder/(name+'.png'))
        bpy.ops.render.render(write_still=True)
        frame=Path(scene.render.filepath)
        inset=add_overview(scene,frame) if name=='fix2_chunk_seams_overview' else None
        frames[frame.name]=dict(size=[1280,720],eye_m=eye,target_m=target,vertical_fov_deg=fov,sha256=digest(frame))
        if inset:frames[frame.name]['locator']=inset
    return frames


def run():
    master=Path(bpy.data.filepath) if bpy.data.filepath else ROOT/'Review/Chapter02_GlacierCanyon.blend'
    if not bpy.data.filepath:bpy.ops.wm.open_mainfile(filepath=str(master))
    scene=bpy.context.scene
    layout=json.loads((ROOT/'Source/layout/chapter-two.json').read_text('utf8'))
    rep=verify(scene,layout)
    dressing,_=scan_parts(saved_parts(scene))
    if dressing['findings']:rep['failures'].append('Unsupported draw components')
    rep.update(master_sha256=digest(master),final_dressing_audit=dressing,
               source_repairs=json.loads(scene['lod_measurements'])['dressing'],
               final_draw_cleanup=json.loads(scene['dressing_cleanup']))
    target=Path(sys.argv[sys.argv.index('--report')+1]) if '--report' in sys.argv else ROOT/'Review/cavern_seam_check.json'
    if '--render' in sys.argv and not rep['failures']:
        rep['frames']=render(scene,ROOT/'Preview')
    rep['status']='FAIL' if rep['failures'] else 'PASS'
    target.write_text(json.dumps(rep,ensure_ascii=False,indent=2),'utf8')
    print(rep['status'],rep['seams'],dressing['counts'],rep['failures'],rep['roads']['examples'][:5],flush=True)
    if rep['failures']:raise ValueError('Cavern and seam check failed')


if __name__=='__main__':run()
