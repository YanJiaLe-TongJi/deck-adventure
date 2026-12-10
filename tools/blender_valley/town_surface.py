"""Seamless stone materials with metre-scaled UVs, color, relief and roughness."""
import math
import random
from pathlib import Path
import bpy
import numpy as np
from PIL import Image,ImageDraw
from scipy.ndimage import gaussian_filter,distance_transform_edt

SURFACES={'lane':('Town • market setts',5.80,-16),
          'court':('Town • yard paving',6.50,17),
          'revet':('Town • retaining masonry',4.50,0),
          'flags':('Town • dressed limestone',3.40,-11),
          'flags-warm':('Town • honey limestone',3.40,-11),
          'flags-grey':('Town • grey limestone',3.40,-11),
          'flags-bed':('Town • lime mortar bed',3.40,-11)}


def stone_maps(output,name,seed):
    n=1024;r=random.Random(seed);np_rng=np.random.default_rng(seed)
    x,y=np.meshgrid(np.arange(n),np.arange(n))
    def noise(sigma):
        g=gaussian_filter(np_rng.normal(size=(n,n)).astype('f'),sigma,mode='wrap')
        return g/max(.001,g.std())
    grain=.45*noise(22)+.35*noise(6)+.20*noise(1.3)
    mineral=.011*noise(1.2)+.018*grain+.005*np_rng.normal(size=(n,n))
    if name=='flags':
        layers=noise(35)+.65*noise(10)
        veins=np.exp(-((layers-.36)/.18)**2)*.039
        color=1+.035*layers+.021*grain-veins+.005*noise(1.6)
        rgb=np.array([181,158,138])[None,None,:]*color[:,:,None]
        rgb[:,:,0]+=2.6*grain;rgb[:,:,2]-=1.65*grain
        elevation=.94*grain+.22*noise(1.5)+3.6*veins;rough=.81+.036*grain
    else:
        lane=name=='lane';wall=name=='revet';rows=18 if lane else 10 if wall else 16;rh=n/rows
        indices=Image.new('I',(n,n),0);painter=ImageDraw.Draw(indices);colors=[[124,110,95] if lane else [133,115,96]]
        for row in range(rows):
            count=r.choice([13,14,15,16] if lane else [6,7,8] if wall else [12,13,14]);pitch=n/count;phase=(row*.497%1)*pitch
            widths=[i*pitch+r.uniform(-.17,.17)*pitch for i in range(count)]
            widths.append(widths[0]+n)
            for j in range(count):
                a,b=widths[j]+phase,widths[j+1]+phase
                gy=row*rh;gap=r.uniform(1.7,2.8) if lane else r.uniform(1.9,3.3)
                cut=r.uniform(3.1,7.2)
                pts=[(a+gap+cut,gy+gap),(b-gap-cut*.7,gy+gap),(b-gap,gy+gap+cut),
                     (b-gap,gy+rh-gap-cut*.7),(b-gap-cut,gy+rh-gap),(a+gap+cut*.7,gy+rh-gap),
                     (a+gap,gy+rh-gap-cut),(a+gap,gy+gap+cut*.7)]
                def bend(px,py):
                    return (px+2.9*math.sin(math.tau*(py/n+px/n)),
                            py+3.7*math.sin(math.tau*(2*px/n+py/n))+.9*math.cos(math.tau*4*px/n))
                pts=[bend(px,py) for px,py in pts]
                base=np.array(r.choice([(178,161,146),(189,169,148),(183,159,141),(177,160,151),
                                        (188,168,153)] if lane else [(166,145,123),(174,150,128),
                                        (159,143,128),(177,157,133)]))
                tone=r.uniform(.962,1.045);colors.append(np.clip(base*tone,0,255))
                i=len(colors)-1
                for dx in (-n,0,n):
                    for dy in (-n,0,n):
                        if a+dx>n+8 or b+dx< -8 or gy+dy>n+8 or gy+rh+dy< -8:continue
                        painter.polygon([(px+dx,py+dy) for px,py in pts],fill=i)
        ids=np.asarray(indices);mask=ids>0
        edge=distance_transform_edt(np.pad(mask,12,mode='wrap'))[12:-12,12:-12]
        relief=np.clip(edge/(4.9 if lane else 5.5),0,1);relief=relief*(2-relief)
        rgb=np.asarray(colors)[ids]*(.963+.037*relief[:,:,None]+mineral[:,:,None])
        elevation=relief*2.65+.32*grain*mask+.115*noise(1.1)
        rough=.84-.075*relief+.025*grain
    ex=(np.roll(elevation,-1,1)-np.roll(elevation,1,1))*.43
    ey=(np.roll(elevation,-1,0)-np.roll(elevation,1,0))*.43
    inv=1/np.sqrt(ex*ex+ey*ey+1)
    normal=np.dstack((.5-ex*inv*.5,.5+ey*inv*.5,.5+inv*.5))
    # glTF's metallic-roughness convention stores the roughness in green.
    orm=np.dstack((np.ones_like(rough),rough,np.zeros_like(rough)))
    for role,arr in [('color',rgb),('normal',normal*255),('orm',orm*255)]:
        Image.fromarray(np.uint8(np.clip(arr,0,255))).save(output/(name+'-'+role+'.png'))


def create(output):
    output=Path(output)
    for index,(role,(name,_,_)) in enumerate(SURFACES.items()):
        if role.startswith('flags-'):
            with Image.open(output/'flags-color.png') as base:
                gain={'flags-warm':(1.045,1.012,.965),'flags-grey':(.955,.987,1.031),'flags-bed':(.68,.70,.72)}[role]
                Image.fromarray(np.uint8(np.clip(np.asarray(base)*np.array(gain),0,255))).save(output/(role+'-color.png'))
        else:stone_maps(output,role,4510+index)
        mat=bpy.data.materials.new(name);mat.use_nodes=True;tree=mat.node_tree
        bs=tree.nodes.get('Principled BSDF')
        def tex(suffix):
            source='flags' if role.startswith('flags-') and suffix!='color' else role
            image_name=SURFACES[source][0]+' • '+suffix
            im=bpy.data.images.get(image_name) or bpy.data.images.load(str(output/(source+'-'+suffix+'.png')))
            im.name=image_name
            if suffix!='color':im.colorspace_settings.name='Non-Color'
            im.pack();node=tree.nodes.new('ShaderNodeTexImage');node.image=im;node.extension='REPEAT'
            return node.outputs['Color']
        tree.links.new(tex('color'),bs.inputs['Base Color'])
        nr=tree.nodes.new('ShaderNodeNormalMap');nr.inputs['Strength'].default_value=.69
        tree.links.new(tex('normal'),nr.inputs['Color']);tree.links.new(nr.outputs['Normal'],bs.inputs['Normal'])
        sep=tree.nodes.new('ShaderNodeSeparateColor');tree.links.new(tex('orm'),sep.inputs[0])
        tree.links.new(sep.outputs['Green'],bs.inputs['Roughness']);tree.links.new(sep.outputs['Blue'],bs.inputs['Metallic'])


def map_faces(mesh,points,loops,face_idx,axis,uv,groups):
    slots=np.zeros(len(mesh.polygons),dtype='int32')
    for role,face_ids in groups.items():
        if not face_ids:continue
        name,repeat,angle=SURFACES[role];slot=len(mesh.materials);mesh.materials.append(bpy.data.materials[name])
        slots[face_ids]=slot;m=np.isin(face_idx,face_ids)
        p=points[loops[m]];a=axis[m];c=math.cos(math.radians(angle));s=math.sin(math.radians(angle))
        if role in ('court','lane','flags-bed'):a=np.full_like(a,2)
        # World-aligned, continuous coordinates are shared across triangle, lot and lane boundaries.
        uv[m,0]=np.where(a==2,p[:,0]*c-p[:,1]*s,np.where(a==0,p[:,1],p[:,0]))/repeat
        uv[m,1]=np.where(a==2,p[:,0]*s+p[:,1]*c,p[:,2])/repeat
    mesh.polygons.foreach_set('material_index',slots)
