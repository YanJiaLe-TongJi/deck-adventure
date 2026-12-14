"""Two reproducible player-height exploration views from the finished chapter."""
import math
from pathlib import Path
import sys

import bpy
from mathutils import Vector as V

ROOT=Path(__file__).resolve().parents[2]
SHOTS=(('09_nearfield_falls_fix',(-40.05,-34.85,2.36),(-.55,-.84),20.0),
       ('10_nearfield_start_fix',(-42.1,-47.6,1.0),(.14,-.990),20.4))


def cameras(scene):
    from build_ch2_blockout import camera
    col=bpy.data.collections['Review cameras']
    for name,at,azimuth,dist in SHOTS:
        target=V(at);pitch=math.radians(25)
        back=V((*azimuth,0)).normalized()*math.cos(pitch)+V((0,0,math.sin(pitch)))
        ob=camera(col,name,target+back*dist,target,24)
        ob.data.dof.use_dof=True;ob.data.dof.focus_distance=dist
        ob.data.dof.aperture_fstop=2.5;ob['focus_world_m']=list(at)
        ob['pitch_deg']=25


def review_character(scene):
    """Registered cutout from the supplied benchmark, placed only in the temporary camera session."""
    import numpy as np
    ref=bpy.data.images.load(str(ROOT/'Reference/user_ch1_benchmark.jpg'))
    w,h=ref.size;pixels=np.empty(w*h*4,'f');ref.pixels.foreach_get(pixels)
    patch=pixels.reshape(h,w,4)[h-442:h-340,427:511].copy()
    rgb=patch[:,:,:3]
    rgb[:]=np.where(rgb<=.04045,rgb/12.92,((rgb+.055)/1.055)**2.4)
    contour=np.array([(182,33),(200,29),(209,35),(220,39),(224,54),(237,52),(237,44),(243,46),(248,58),
        (255,61),(260,72),(268,85),(267,104),(259,112),(251,115),(245,110),(241,126),(241,140),
        (234,148),(233,155),(246,158),(253,164),(254,183),(247,190),(246,205),(257,213),(259,225),
        (249,235),(254,252),(248,276),(253,295),(241,301),(232,294),(231,316),(240,330),(241,344),
        (218,350),(207,343),(201,348),(171,349),(164,346),(165,333),(170,321),(166,298),(161,288),
        (151,290),(139,285),(141,271),(147,264),(143,250),(139,243),(146,234),(140,225),(137,214),
        (144,203),(142,192),(132,204),(112,208),(98,217),(88,230),(77,230),(77,212),(84,203),
        (97,190),(117,177),(98,171),(81,174),(68,184),(49,187),(45,180),(50,162),(62,151),
        (78,142),(98,139),(119,143),(128,151),(142,161),(152,156),(149,139),(133,144),(132,133),
        (142,124),(133,118),(113,116),(106,103),(132,101),(135,95),(127,84),(121,84),(121,72),
        (133,62),(154,58),(150,50),(171,47),(180,43)])/4
    y,x=np.mgrid[:102,:84]+.5;y=102-y;mask=np.zeros(x.shape,bool)
    for (a,b),(c,d) in zip(contour,np.roll(contour,-1,axis=0)):
        if b!=d:mask^=((b>y)!=(d>y))&(x<a+(y-b)*(c-a)/(d-b))
    patch[:,:,3]=mask
    yy,xx=np.where(mask);patch=patch[yy.min():yy.max()+1,xx.min():xx.max()+1].copy()
    ih,iw=patch.shape[:2];im=bpy.data.images.new('Review player',width=iw,height=ih,alpha=True,float_buffer=True)
    im.pixels.foreach_set(patch.ravel())
    mat=bpy.data.materials.new('Review player');mat.use_nodes=True;nt=mat.node_tree;p=nt.nodes.get('Principled BSDF')
    tex=nt.nodes.new('ShaderNodeTexImage');tex.image=im;tex.interpolation='Closest'
    for key in ('Base Color','Emission Color'):nt.links.new(tex.outputs['Color'],p.inputs[key])
    nt.links.new(tex.outputs['Alpha'],p.inputs['Alpha']);p.inputs['Emission Strength'].default_value=.65
    p.inputs['Roughness'].default_value=1;p.inputs['Specular IOR Level'].default_value=0
    height=1.34;half=height*(iw/ih)*.5
    me=bpy.data.meshes.new('Review player');me.from_pydata([(-half,0,0),(half,0,0),(half,0,height),(-half,0,height)],[],[(0,1,2,3)])
    me.materials.append(mat);me.uv_layers.new().uv.foreach_set('vector',[0,0,1,0,1,1,0,1])
    player=bpy.data.objects.new('Review player',me);scene.collection.objects.link(player)
    return player


def render():
    sys.path.insert(0,str(ROOT/'Source/layout'))
    if not bpy.data.filepath:bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Review/Chapter02_GlacierCanyon.blend'))
    scene=bpy.context.scene;scene.render.engine='CYCLES'
    scene.cycles.samples=40;scene.cycles.adaptive_min_samples=8;scene.cycles.adaptive_threshold=.035
    scene.view_settings.exposure=.32;scene.render.resolution_x=1280;scene.render.resolution_y=720
    scene.render.resolution_percentage=100
    player=review_character(scene)
    from bake_ch2_nav import HEAD,OUT
    import numpy as np
    data=(OUT/'height.bin').read_bytes();w,h,x,y,step=HEAD.unpack_from(data)
    altitude=np.frombuffer(data,'<f4',offset=20).reshape(h,w)
    walk=np.fromfile(OUT/'walk.bin',dtype='u1',offset=20).reshape(h,w)
    for name,_,back,_ in SHOTS:
        scene.camera=scene.objects[name];scene.frame_set(7 if name.startswith('09') else 13)
        px,py=(-40.42,-34.60) if name.startswith('09') else (-41.35,-48.68)
        j,i=round((py-y)/step),round((px-x)/step)
        if not walk[j,i]:raise ValueError('Character reference must stand on the exported walk raster')
        player.location=(x+i*step,y+j*step,float(altitude[j,i])+.006)
        player.rotation_euler.z=math.atan2(back[0],-back[1])
        scene.render.filepath=str(ROOT/'Review'/(name+'.png'))
        bpy.ops.render.render(write_still=True)


if __name__=='__main__':render()
