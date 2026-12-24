"""Metric mesh tools. All generators produce editable meshes with authored UVs."""
import math
import random
from pathlib import Path
import bpy
from mathutils import Vector

V = Vector
Z = V((0, 0, 1))
TAU = 2 * math.pi
MATS = {}
TILE = 128 / 28  # Grain direction of the inherited charts. paint_uvs measures the final packed atlas.
TEXTURE_NAMES = ('cliff_granite','snow_cobble','glacier_ice','glacier_water','frozen_falls',
                 'cliff_timber','fortress_stone','slate_roof','demon_banner','iron_chain',
                 'snow_drift','stone_step','ancient_stone','icicle_crystal','dome_slate',
                 'window_glow','cavern_ember','tent_canvas','pine_foliage','mist_ribbon','winter_track','shore_ice')


def linear(c):
    s = c / 255
    return s / 12.92 if s <= .04045 else ((s + .055) / 1.055) ** 2.4


def rgb(hexcode):
    return tuple(linear(c) for c in bytes.fromhex(hexcode)) + (1,)


def materials(directory):
    for name in TEXTURE_NAMES:
        m = bpy.data.materials.new(name)
        if name=='shore_ice':m.use_fake_user=True
        m.use_nodes = True
        p = m.node_tree.nodes.get('Principled BSDF')
        p.inputs['Roughness'].default_value = .91
        p.inputs['Specular IOR Level'].default_value = .12 if name in ('glacier_ice','glacier_water') else .055
        t = m.node_tree.nodes.new('ShaderNodeTexImage')
        t.image = bpy.data.images.load(str(directory / (name+'.png')))
        t.image.pack()
        t.image.filepath = '//../Assets/textures/'+name+'.png'
        t.interpolation = 'Closest'
        t.location = (-350,200)
        m.node_tree.links.new(t.outputs['Color'],p.inputs['Base Color'])
        m['pixel_tile']=name
        m['texels_per_metre']=28
        if name in ('demon_banner','pine_foliage','mist_ribbon'):
            m.node_tree.links.new(t.outputs['Alpha'],p.inputs['Alpha'])
        if name in ('frozen_falls','glacier_ice','window_glow','cavern_ember','icicle_crystal'):
            m.node_tree.links.new(t.outputs['Color'],p.inputs['Emission Color'])
            p.inputs['Emission Strength'].default_value = {'window_glow':2.3,'cavern_ember':.88,
                'icicle_crystal':.16,'frozen_falls':.115,'glacier_ice':.075}[name]
        if name=='mist_ribbon':
            nt=m.node_tree
            fade=nt.nodes.new('ShaderNodeAttribute');fade.attribute_name='mist_opacity'
            opacity=nt.nodes.new('ShaderNodeMath');opacity.operation='MULTIPLY'
            nt.links.new(t.outputs['Alpha'],opacity.inputs[0]);nt.links.new(fade.outputs['Fac'],opacity.inputs[1])
            nt.links.new(opacity.outputs[0],p.inputs['Alpha'])
            p.inputs['Emission Color'].default_value=rgb('97bccd')
            p.inputs['Emission Strength'].default_value=.27
        MATS[name] = m
    worn=MATS['snow_cobble'].copy();worn.name='Gate passage • worn cobbles'
    nt=worn.node_tree;p=nt.nodes.get('Principled BSDF');tile=next(n for n in nt.nodes if n.type=='TEX_IMAGE')
    tint=nt.nodes.new('ShaderNodeMixRGB');tint.blend_type='MULTIPLY';tint.inputs[0].default_value=1
    tint.inputs[2].default_value=rgb('c1bcad')
    nt.links.new(tile.outputs['Color'],tint.inputs[1]);nt.links.new(tint.outputs[0],p.inputs['Base Color'])
    MATS['gate_pavers']=worn
    snowy_slate=MATS['slate_roof'].copy();snowy_slate.name='Slate • rime between the courses'
    nt=snowy_slate.node_tree;p=nt.nodes.get('Principled BSDF');tile=next(n for n in nt.nodes if n.type=='TEX_IMAGE')
    frost=nt.nodes.new('ShaderNodeMixRGB');frost.inputs[0].default_value=.48;frost.inputs[2].default_value=rgb('b6c9d4')
    nt.links.new(tile.outputs['Color'],frost.inputs[1]);nt.links.new(frost.outputs[0],p.inputs['Base Color'])
    MATS['frost_slate']=snowy_slate
    snowy=MATS['cliff_timber'].copy();snowy.name='Wind-packed deck boards'
    nt=snowy.node_tree;p=nt.nodes.get('Principled BSDF');tile=next(n for n in nt.nodes if n.type=='TEX_IMAGE')
    coords=nt.nodes.new('ShaderNodeTexCoord');grain=nt.nodes.new('ShaderNodeTexNoise')
    grain.inputs['Scale'].default_value=.91;grain.inputs['Detail'].default_value=3.75
    nt.links.new(coords.outputs['Object'],grain.inputs['Vector'])
    coverage=nt.nodes.new('ShaderNodeValToRGB');coverage.color_ramp.elements[0].position=.37
    coverage.color_ramp.elements[1].position=.59;nt.links.new(grain.outputs['Fac'],coverage.inputs[0])
    frost=nt.nodes.new('ShaderNodeMixRGB');frost.inputs[2].default_value=rgb('cedee6')
    nt.links.new(coverage.outputs[0],frost.inputs[0]);nt.links.new(tile.outputs['Color'],frost.inputs[1])
    nt.links.new(frost.outputs[0],p.inputs['Base Color']);MATS['snowy_boards']=snowy
    colors = {
        'powder':'ddeaf1','windcrust':'bdcfdf','snow_shadow':'91adc4','snow_light':'f2f3eb',
        'darkrock':'344357','rock_mid':'55677a','rock_light':'708494','basalt':'263344',
        'ice_edge':'9fe1eb','ice_deep':'559ab6','spindrift':'d4f4ed','foam':'709ba5',
        'spruce':'183a43','needles':'254c51','firlight':'36585a',
        'rope':'987857','bronze':'97724b','gold':'c49b64','strap':'404953',
        'cloth':'c6a67d','clothshade':'876b58','umber':'694839','red':'8b3640',
        'mortar':'57677b','cutstone':'8b98a6','lightstone':'acb8c2','ash':'333845',
        'void':'171d29','window':'faac53','ember':'fb6825','fire':'ffb844','heart':'ffeb94',
        'farblue':'8197ae','farsnow':'a4bbcc','midblue':'748aa1','pines_far':'475f72'
    }
    for name,code in colors.items():
        m=bpy.data.materials.new(name); m.diffuse_color=rgb(code); m.use_nodes=True
        p=m.node_tree.nodes.get('Principled BSDF')
        p.inputs['Base Color'].default_value=rgb(code);p.inputs['Roughness'].default_value=.96
        p.inputs['Specular IOR Level'].default_value=.06
        if name in ('window','ember','fire','heart'):
            p.inputs['Emission Color'].default_value=rgb(code)
            p.inputs['Emission Strength'].default_value={'window':2.8,'ember':3.0,'fire':5.0,'heart':6.5}[name]
        if name in ('powder','windcrust','snow_shadow','farsnow','farblue','midblue','rock_mid','cutstone','lightstone','mortar'):
            nt=m.node_tree;tex=nt.nodes.new('ShaderNodeTexCoord')
            snowy=name in ('powder','windcrust','snow_shadow','farsnow')
            source='snow_drift' if snowy else 'cliff_granite' if name in ('farblue','midblue','rock_mid') else 'fortress_stone'
            m['pixel_tile']=source;m['texels_per_metre']=28
            tile=nt.nodes.new('ShaderNodeTexImage');tile.image=MATS[source].node_tree.nodes.get('Image Texture').image
            tile.interpolation='Closest'
            grain=nt.nodes.new('ShaderNodeTexNoise');grain.inputs['Scale'].default_value=.23
            grain.inputs['Detail'].default_value=2.2;nt.links.new(tex.outputs['Object'],grain.inputs['Vector'])
            balance=nt.nodes.new('ShaderNodeMixRGB')
            balance.inputs[0].default_value=.89 if name in ('farblue','midblue','farsnow') else .16 if snowy else .55
            balance.inputs[2].default_value=rgb(code)
            nt.links.new(tile.outputs['Color'],balance.inputs[1])
            wash=nt.nodes.new('ShaderNodeMixRGB');wash.blend_type='MULTIPLY'
            wash.inputs[2].default_value=rgb('abbfce' if snowy else 'b6c7d0')
            nt.links.new(grain.outputs['Fac'],wash.inputs[0]);nt.links.new(balance.outputs[0],wash.inputs[1]);nt.links.new(wash.outputs[0],p.inputs['Base Color'])
        MATS[name]=m

    # A shared snow/gravel painting carries from the alluvial sites across their junctions.
    for label,stone,snow,low,high in (
        ('snow_trail','a99784','cedae2',.31,.64),
        ('yard_gravel','827d79','b8c4cb',.39,.70),
        ('glacial_scree','899ba2','c8d7de',.37,.67)):
        m=MATS['winter_track' if label=='snow_trail' else 'snow_drift'].copy();m.name=label;m.diffuse_color=rgb(snow)
        nt=m.node_tree;shader=nt.nodes.get('Principled BSDF')
        coords=nt.nodes.new('ShaderNodeTexCoord')
        grain=nt.nodes.new('ShaderNodeTexNoise');grain.inputs['Scale'].default_value=.82
        grain.inputs['Detail'].default_value=3.7;nt.links.new(coords.outputs['Object'],grain.inputs[0])
        ramp=nt.nodes.new('ShaderNodeValToRGB')
        ramp.color_ramp.elements[0].position=low;ramp.color_ramp.elements[0].color=rgb(stone)
        ramp.color_ramp.elements[1].position=high;ramp.color_ramp.elements[1].color=rgb(snow)
        nt.links.new(grain.outputs['Fac'],ramp.inputs[0])
        mix=nt.nodes.new('ShaderNodeMixRGB');mix.blend_type='MULTIPLY';mix.inputs[0].default_value=.37
        nt.links.new(ramp.outputs[0],mix.inputs[1]);nt.links.new(nt.nodes.get('Image Texture').outputs[0],mix.inputs[2])
        nt.links.new(nt.nodes.get('Image Texture').outputs[0] if label=='snow_trail' else mix.outputs[0],shader.inputs['Base Color']);MATS[label]=m


def accepted_scenery():
    """Load authored meshes retained from the accepted scene; share the scene's packed materials."""
    scatter=('Granite • fluted escarpment and snow cornices','Frost-shattered rock fins and glacial erratics',
             'Wind-pruned silver fir • clustered treeline','Three receding alpine ridgelines')
    bundle=Path(__file__).resolve().parents[2]/'Assets/accepted_canyon_scenery.blend'
    with bpy.data.libraries.load(str(bundle)) as (source,target):
        target.meshes=[name for name in source.meshes if name in scatter]
    for mesh in target.meshes:
        for i,material in enumerate(mesh.materials):
            name=material.name.rsplit('.',1)[0] if material.name[-4:-3]=='.' and material.name[-3:].isdigit() else material.name
            mesh.materials[i]=bpy.data.materials[name]
    return target.meshes


def collection(name, parent=None):
    col=bpy.data.collections.new(name)
    (parent or bpy.context.scene.collection).children.link(col)
    return col


class Mesh:
    def __init__(self):
        self.v=[]; self.f=[]; self.mi=[]; self.uv=[]; self.slots={};self.brazier_feet=[];self.lamp_eyes=[]

    def face(self, points, material, uv=None):
        if len(points)<3:
            return
        points=[V(p) for p in points]
        offset=len(self.v)
        self.v.extend(points); self.f.append(tuple(range(offset,offset+len(points))))
        self.mi.append(self.slots.setdefault(material,len(self.slots)))
        if uv is None:
            n=(points[1]-points[0]).cross(points[-1]-points[0])
            if abs(n.z)>max(abs(n.x),abs(n.y)):
                uv=[(p.x/TILE,p.y/TILE) for p in points]
            elif abs(n.x)>abs(n.y):
                uv=[(p.y/TILE,p.z/TILE) for p in points]
            else:
                uv=[(p.x/TILE,p.z/TILE) for p in points]
        self.uv.extend(uv)

    def object(self,name,col,**properties):
        if not self.f:
            return None
        import numpy as np
        # Weld coincident vertices, including end-grain, cuboid sides and road risers.
        coords=np.asarray(self.v,dtype=np.float32)
        _,first,index=np.unique(np.rint(coords*100000).astype(np.int32),axis=0,return_index=True,return_inverse=True)
        me=bpy.data.meshes.new(name)
        lengths=np.fromiter(map(len,self.f),dtype=np.int32)
        starts=np.cumsum(lengths,dtype=np.int32)-lengths
        me.vertices.add(len(first));me.vertices.foreach_set('co',coords[first].ravel())
        me.loops.add(len(index));me.loops.foreach_set('vertex_index',index.astype(np.int32).ravel())
        me.polygons.add(len(starts));me.polygons.foreach_set('loop_start',starts)
        for material in self.slots: me.materials.append(MATS[material])
        me.polygons.foreach_set('material_index',np.asarray(self.mi,dtype=np.int32))
        me.update(calc_edges=True)
        layer=me.uv_layers.new(name='Metric_28px_m')
        layer.uv.foreach_set('vector',np.asarray(self.uv,dtype=np.float32).ravel())
        ob=bpy.data.objects.new(name,me);col.objects.link(ob)
        for k,v in properties.items(): ob[k]=v
        if self.brazier_feet:ob['brazier_feet']=[v for row in self.brazier_feet for v in row]
        if self.lamp_eyes:ob['lamp_eyes']=[v for row in self.lamp_eyes for v in row]
        return ob


def box(m,c,size,mat,angle=0,top=None):
    x,y,z=c; w,d,h=(v*.5 for v in size); u=V((math.cos(angle),math.sin(angle),0)); v=Z.cross(u)
    base=V((x,y,z-h)); a=[base+u*i+v*j for i,j in ((-w,-d),(w,-d),(w,d),(-w,d))]
    b=[p+Z*(2*h) for p in a]
    m.face(b,top or mat);m.face(a[::-1],mat)
    for i in range(4):
        j=(i+1)%4;m.face([a[i],a[j],b[j],b[i]],mat)


def beam(m,a,b,width,depth=None,mat='cliff_timber'):
    a,b=V(a),V(b); delta=b-a; length=delta.length
    if length<.002:return
    axis=delta/length
    side=axis.cross(Z)
    if side.length<.001: side=V((1,0,0))
    side.normalize(); other=axis.cross(side)
    d=(depth if depth is not None else width)*.5; w=width*.5
    ring=[side*i+other*j for i,j in ((w,d),(-w,d),(-w,-d),(w,-d))]
    for i,g in enumerate(ring):
        f=ring[(i+1)%4]; h=(f-g).length/TILE
        m.face([a+g,a+f,b+f,b+g],mat,[(0,0),(0,h),(length/TILE,h),(length/TILE,0)])
    m.face([a+g for g in reversed(ring)],mat);m.face([b+g for g in ring],mat)


def tube(m,a,b,radius,mat,sides=7,r2=None):
    a,b=V(a),V(b); axis=b-a
    if axis.length<.001:return
    axis.normalize();u=axis.cross(Z)
    if u.length<.01:u=V((1,0,0))
    u.normalize();v=axis.cross(u); dirs=[u*math.cos(TAU*i/sides)+v*math.sin(TAU*i/sides) for i in range(sides)]
    lo=[a+d*radius for d in dirs];hi=[b+d*(r2 if r2 is not None else radius) for d in dirs]
    for i in range(sides):
        j=(i+1)%sides;m.face([lo[i],lo[j],hi[j],hi[i]],mat)
    m.face(lo[::-1],mat);m.face(hi,mat)


def ring(m,c,u,v,ru,rv,thick,material,n=16):
    c,u,v=V(c),V(u).normalized(),V(v).normalized()
    pts=[c+u*(ru*math.cos(TAU*i/n))+v*(rv*math.sin(TAU*i/n)) for i in range(n)]
    for i,p in enumerate(pts): tube(m,p,pts[(i+1)%n],thick,material,5)


def block(m,x,y,z,w,d,h,mat='fortress_stone',cap=False,angle=0):
    # Quarried stone with clipped corners and a stepped powder lip.
    u=V((math.cos(angle),math.sin(angle),0));v=Z.cross(u);q=min(w,d)*.12
    xy=[(-w/2+q,-d/2),(w/2-q,-d/2),(w/2,-d/2+q),(w/2,d/2-q),(w/2-q,d/2),(-w/2+q,d/2),(-w/2,d/2-q),(-w/2,-d/2+q)]
    a=[V((x,y,z))+u*i+v*j for i,j in xy];b=[p+Z*h for p in a]
    for i,p in enumerate(a):
        j=(i+1)%8;m.face([p,a[j],b[j],b[i]],mat)
    m.face(a[::-1],mat)
    if cap:
        c=[p+Z*.105 for p in b]
        for i,p in enumerate(b):
            j=(i+1)%8;m.face([p,b[j],c[j],c[i]],'windcrust')
        m.face(c,'powder')
    else:m.face(b,mat)


def arch(m,c,r,spring,thick,depth,axis=(1,0,0),surround=True,ruin=0,relief=.035):
    """Voussoir barrel with an actual clear opening; c is the threshold centre."""
    c=V(c);u=V(axis).normalized();v=Z.cross(u); ang=math.atan2(u.y,u.x)
    for sign in (-1,1):
        at=c+u*sign*(r+thick*.52)
        count=max(2,round(spring/.6))
        for k in range(count):
            block(m,at.x,at.y,c.z+k*spring/count,thick*1.08,depth,spring/count,'fortress_stone',False,ang)
        at=c+u*sign*(r+thick*.5)+Z*spring
        box(m,at,(thick*1.30,depth+.22,.22),'lightstone',ang)
    count=13 if r>1.8 else 9
    for i in range(count):
        if ruin and i in (ruin,ruin+1):continue
        a=i*math.pi/count+.009;b=(i+1)*math.pi/count-.009
        out=r+thick+(.14 if i==count//2 else 0)
        profile=[(r*math.cos(a),r*math.sin(a)),(out*math.cos(a),out*math.sin(a)),(out*math.cos(b),out*math.sin(b)),(r*math.cos(b),r*math.sin(b))]
        p=[c+Z*spring+u*x+Z*z-v*(depth/2+relief) for x,z in profile];q=[pt+v*(depth+2*relief) for pt in p]
        mat=['cutstone','fortress_stone','lightstone','cutstone'][i%4]
        m.face(p,mat);m.face(q[::-1],mat)
        for j in range(4):
            h=(j+1)%4;m.face([p[j],q[j],q[h],p[h]],'powder' if (j==1 and 2<i<count-3) else mat)
        if surround:
            x0,z0=profile[1];x1,z1=profile[2]; top=r+thick+.27
            pp=[c+Z*spring+u*x+Z*z-v*(depth*.5-.04) for x,z in [(x0,z0),(x1,z1),(x1,top),(x0,top)]]
            qq=[pt+v*(depth-.08) for pt in pp];m.face(pp,'fortress_stone');m.face(qq[::-1],'fortress_stone');m.face([pp[2],pp[3],qq[3],qq[2]],'powder')


def banner(m,at,w,h,axis=(1,0,0)):
    c=V(at);u=V(axis).normalized();v=Z.cross(u)
    beam(m,c-u*(w*.64),c+u*(w*.64),.12,mat='bronze')
    rows=[]
    for j in range(5):
        row=[]
        for i in range(9):
            fx=i/8;fy=j/4
            rag=(.20*(.5+.5*math.sin(i*4.6)) if j==4 else 0)
            row.append(c+u*((fx-.5)*w+.13*fy*fy)+v*(math.sin(fx*8+fy)*(.05+.17*fy))+Z*(-fy*h+rag))
        rows.append(row)
    for j in range(4):
        for i in range(8):
            m.face([rows[j][i],rows[j+1][i],rows[j+1][i+1],rows[j][i+1]],'demon_banner',[(i/8,1-j/4),(i/8,1-(j+1)/4),((i+1)/8,1-(j+1)/4),((i+1)/8,1-j/4)])


def point_light(col,name,c,energy,radius=.65,color=(1,.43,.13)):
    l=bpy.data.lights.new(name,'POINT');l.energy=energy;l.shadow_soft_size=radius;l.color=color
    ob=bpy.data.objects.new(name,l);col.objects.link(ob);ob.location=c
    return ob


def flame(m,c,s=1):
    c=V(c)
    for ox,oy,scale,mat in [(0,0,1,'ember'),(-.19,.05,.68,'fire'),(.14,-.11,.82,'fire'),(0,-.14,.50,'heart')]:
        p=c+V((ox*s,oy*s,0));tube(m,p,p+Z*(scale*.45*s),.18*s*scale,mat,6,.34*s*scale)
        tube(m,p+Z*(scale*.45*s),p+V((.13*s,-.04*s,scale*1.28*s)),.34*s*scale,mat,6,.013*s)


def brazier(m,c,s=1):
    c=V(c);m.brazier_feet.append((*c,s))
    block(m,c.x,c.y,c.z,1.08*s,1.08*s,.38*s,cap=True)
    tube(m,c+Z*.40*s,c+Z*1.15*s,.32*s,'iron_chain',8,.26*s)
    tube(m,c+Z*s,c+Z*1.45*s,.30*s,'bronze',9,.62*s)
    ring(m,c+Z*1.52*s,(1,0,0),(0,1,0),.58*s,.58*s,.071*s,'strap',10)
    flame(m,c+Z*1.35*s,s)
    for i in range(6):
        d=V((math.cos(i*TAU/6),math.sin(i*TAU/6),0))
        tube(m,c+Z*1.05*s+d*.28*s,c+Z*1.68*s+d*.57*s,.045*s,'iron_chain',5)


def lantern(m,c,s=1):
    c=V(c);m.lamp_eyes.append((*c,s))
    box(m,c,(.38*s,.33*s,.55*s),'window')
    for dx in (-1,1):
        for dy in (-1,1):
            p=c+V((dx*.2*s,dy*.18*s,0));beam(m,p-Z*.30*s,p+Z*.30*s,.046*s,mat='strap')
    box(m,c-Z*.3*s,(.49*s,.43*s,.09*s),'bronze')
    tube(m,c+Z*.29*s,c+Z*.51*s,.34*s,'strap',4,.09*s)
    ring(m,c+Z*.59*s,(1,0,0),Z,.11*s,.13*s,.027*s,'bronze',8)
