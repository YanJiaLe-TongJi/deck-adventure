"""An editable pixel-art edition of the same survey. Run with Blender -- [make|render|export]."""
import math
import random
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parent))
import build
import bpy
import numpy as np
from PIL import Image,ImageDraw
from scipy.ndimage import binary_fill_holes
from meshwork import KEYS,PAINT
from streets import LOTS
from town_surface import SURFACES

BLEND=build.DATA/'河谷小镇 · 像素风.blend'
GLB=BLEND.with_suffix('.glb')
PALETTES={
    'cream':'857680 b49d8c eac798 fbe5ac',
    'stone':'51546a 797886 a49a9b c8b8a4',
    'slate':'34394f 535972 777e91 a6a8b2',
    'clay':'713e4e a54e4a d16b48 ee9561',
    'ochre':'8a5846 b87947 d99a50 f0bd69',
    'wood':'51364a 765046 9c694b bd8d5a',
    'beam':'3d3342 553f43 704f47 916448',
    'grass':'657343 829449 a2af59 c5c770',
    'leaf':'31564f 437057 679258 94ad61',
    'pine':'294b50 365f57 507d64 75946c',
    'earth':'86694f a28160 c29d74 e4bc88',
    'gold':'9a663e c79448 e7b956 f8d882',
    'red':'71394b 984350 c7564e eb7859',
    'iron':'354151 485765 67777d 95a09b',
    'teal':'316877 418997 61b0ab 97d1bf',
    'ice':'929ab2 b5bfd0 d5dbd8 f4eee0'}
GROUPS={'chalk':'cream','ashlar':'stone','pavers':'stone','rock':'slate','cliff':'earth','roof':'clay','tilegold':'ochre',
        'oak':'wood','beam':'beam','boards':'wood','grass':'grass','soil':'earth','verge':'grass','fallow':'ochre',
        'earth':'earth','pine':'pine','leaf':'leaf','willow':'grass','straw':'gold','sail':'gold','berry':'red',
        'wine':'red','linen':'cream','iron':'iron','glazing':'teal','water':'teal','shallows':'teal','foam':'ice',
        'snow':'ice','slate':'slate','gold':'gold','ember':'gold','ink':'beam','flowers':'cream'}
PALETTE=[tuple(bytes.fromhex(h)) for ramp in PALETTES.values() for h in ramp.split()]


def colour(key,tone):
    return list(PALETTES).index(GROUPS[key])*4+min(3,max(0,tone))


def pack_image(name,art):
    path=build.OUT/('pixel-'+name+'.png');art.save(path)
    image=bpy.data.images.load(str(path));image.name='Pixel • '+name;image.pack()
    return image


def tiles():
    tile=16;atlas=Image.new('RGB',(256,256),PALETTE[1])
    for i,key in enumerate(KEYS):
        kind=PAINT[key][0]
        for variant in range(6):
            base=(1,2,2,1,2,2)[variant]
            if key in ('chalk','snow','linen','soil'):base=min(3,base+1)
            sw=lambda delta:PALETTE[colour(key,base+delta)]
            pix=Image.new('RGB',(tile,tile),sw(0));p=ImageDraw.Draw(pix);r=random.Random(i*61+variant)
            if kind in ('wood','fiber','linen'):
                for j in range(3):
                    x=r.randrange(2,11);y=j*5+2
                    p.line((x,y,x+3+j%2,y),fill=sw(-1 if j!=1 else 1))
            elif kind in ('leaf','grass'):
                for x,y in ((3,8),(9,3),(11,13)):
                    p.line((x-1,y+1,x+1,y+1),fill=sw(-1));p.point((x+2,y),fill=sw(-1))
            else:
                p.line((3,4,6,4),fill=sw(1));p.line((9,11,12,11),fill=sw(-1))
            ident=i*6+variant;atlas.paste(pix,(ident%16*tile,ident//16*tile))
    return pack_image('landscape-atlas',atlas)


def street_tile(role):
    n=96;kind='slate' if role=='flags-grey' else 'stone';r=random.Random(role)
    ramp=[PALETTE[colour('slate' if kind=='slate' else 'ashlar',i)] for i in range(4)]
    if role in ('lane','court','revet'):
        ink=(102,100,110) if role=='lane' else (119,99,87)
        body=[(153,147,149),(164,155,153),(173,161,154)] if role=='lane' else [(169,144,121),(180,153,129),(162,139,121)]
        art=Image.new('RGB',(n,n),ink);d=ImageDraw.Draw(art);rows=12 if role=='lane' else 6 if role=='revet' else 8;rh=n//rows
        for j in range(rows):
            for i in range(8):
                x=i*12+(j%2)*6;y=j*rh;v=r.choice(body)
                for xx in (x,x-n):
                    d.rectangle((xx+1,y+1,xx+11,y+rh-1),fill=v)
                    d.line((xx+2,y+1,xx+5,y+1),fill=tuple(min(255,k+12) for k in v))
                    d.point((xx+11,y+rh-1),fill=ink)
    else:
        fill=ramp[1] if role=='flags-bed' else (173,159,150)
        if role=='flags-warm':fill=(180,161,145)
        elif role=='flags-grey':fill=(163,156,154)
        art=Image.new('RGB',(n,n),fill);d=ImageDraw.Draw(art)
        for _ in range(16):
            x,y=r.randrange(n),r.randrange(n)
            d.line((x,y,x+r.randrange(2,6),y),fill=tuple(min(255,k+9) for k in fill))
    return pack_image(role,art)


def bind(mat,image):
    nodes=mat.node_tree.nodes;bs=nodes.get('Principled BSDF')
    for node in list(nodes):
        if node not in (bs,nodes.get('Material Output')):nodes.remove(node)
    image_node=nodes.new('ShaderNodeTexImage');image_node.image=image;image_node.interpolation='Closest'
    mat.node_tree.links.new(image_node.outputs['Color'],bs.inputs['Base Color'])
    bs.inputs['Roughness'].default_value=.89;bs.inputs['Metallic'].default_value=0


def pixel_materials():
    bind(bpy.data.materials['Valley • painted surfaces'],tiles())
    for role,(name,_,_) in SURFACES.items():bind(bpy.data.materials[name],street_tile(role))
    water=bpy.data.objects['Glacial stream and harbour channel'].data
    colours=water.color_attributes.active_color
    if colours:
        for pixel in colours.data:
            v=pixel.color_srgb[1];rgb=PALETTE[colour('water',1 if v<.49 else 2 if v<.60 else 3)]
            pixel.color_srgb=(*[c/255 for c in rgb],1)
    art=Image.new('RGB',(8,8));art.putdata(PALETTE)
    mat=bpy.data.materials.new('Pixel • exposed block faces');mat.use_nodes=True;bind(mat,pack_image('blocks',art));return mat


def voxel_mesh(source,scale,pitch,material):
    # Sample the actual painted triangle shells. Grid coordinates here are in
    # metres so buildings imported in a normalized local box keep their detail.
    source.calc_loop_triangles()
    v=np.empty((len(source.vertices),3),'f');source.vertices.foreach_get('co',v.ravel())
    v=v*scale
    faces=np.empty((len(source.loop_triangles),3),'i');source.loop_triangles.foreach_get('vertices',faces.ravel())
    loops=np.empty_like(faces);source.loop_triangles.foreach_get('loops',loops.ravel())
    coords=np.empty((len(source.loops),2),'f');source.uv_layers.active.data.foreach_get('uv',coords.ravel())
    uv=coords[loops].mean(axis=1)
    ids=np.clip(np.floor(uv[:,0]*16).astype(int)+16*np.floor((1-uv[:,1])*16).astype(int),0,len(KEYS)*6-1)
    tints=[];importance=[]
    for key in KEYS:
        for j in range(6):
            level=(1,2,2,1,2,2)[j]
            if key in ('chalk','linen','berry','sail','glazing','snow'):level=min(3,level+1)
            tints.append(1+colour(key,level))
            importance.append(7 if key in ('roof','tilegold') else 6 if key in ('berry','gold','glazing','flowers') else 5 if key in ('beam','iron') else 4 if key in ('oak','boards') else 2)
    # Combine feature priority and palette ID so trim, glazing and fruit survive
    # where several small source triangles land in the very same voxel.
    codes=np.asarray(importance)[ids]*128+np.asarray(tints)[ids]
    origin=np.floor(v.min(0)/pitch)*pitch-pitch*.501
    shape=tuple((np.floor((v.max(0)-origin)/pitch).astype(int)+2).tolist())
    grid=np.zeros(shape,'i2');triangles=v[faces]
    maxedge=np.linalg.norm(triangles-np.roll(triangles,1,axis=1),axis=2).max(1)
    density=np.maximum(1,np.ceil(maxedge*1.65/pitch).astype(int))
    for n in np.unique(density):
        indices=np.flatnonzero(density==n)
        w=np.array([(i/n,j/n) for i in range(n+1) for j in range(n+1-i)],'f')
        batch=max(1,42000//len(w))
        for j in range(0,len(indices),batch):
            take=indices[j:j+batch];faces_at=triangles[take];a=faces_at[:,0,None,:]
            pts=a+(faces_at[:,1,None,:]-a)*w[None,:,0,None]+(faces_at[:,2,None,:]-a)*w[None,:,1,None]
            ijk=np.floor((pts-origin)/pitch).astype('i').reshape(-1,3)
            np.maximum.at(grid,tuple(ijk.T),np.repeat(codes[take],len(w)))
    painted=(grid%128).astype('uint8')
    solid=binary_fill_holes(painted>0);painted[solid&(painted==0)]=1+colour('ashlar',1)
    faces=[];swatches=[];padded=np.pad(solid,1)
    for axis in range(3):
        u=(axis+1)%3;vaxis=(axis+2)%3
        for side in (-1,1):
            sl=[slice(1,-1)]*3;sl[axis]=slice(0,-2) if side<0 else slice(2,None)
            exposed=(solid&~padded[tuple(sl)])*painted
            slices=exposed.transpose(axis,u,vaxis)
            for h,row in enumerate(slices):
                if not row.any():continue
                plane=row.copy()
                for x,y in zip(*np.nonzero(row)):
                    tone=plane[x,y]
                    if not tone:continue
                    y2=y+1
                    while y2<plane.shape[1] and plane[x,y2]==tone:y2+=1
                    x2=x+1
                    while x2<plane.shape[0] and np.all(plane[x2,y:y2]==tone):x2+=1
                    plane[x:x2,y:y2]=0
                    corners=[]
                    for du,dv in [(x,y),(x2,y),(x2,y2),(x,y2)]:
                        xyz=[0,0,0];xyz[axis]=h+int(side>0);xyz[u]=du;xyz[vaxis]=dv;corners.append(xyz)
                    faces.append(corners if side>0 else corners[::-1]);swatches.append(tone-1)
    verts,idx=np.unique(np.asarray(faces).reshape(-1,3),axis=0,return_inverse=True)
    mesh=bpy.data.meshes.new('Pixel • '+source.name)
    mesh.from_pydata(((verts*pitch+origin)/scale).tolist(),[],idx.reshape(-1,4).tolist());mesh.materials.append(material)
    uv=mesh.uv_layers.new(name='Palette');colors=np.asarray(swatches)
    points=np.column_stack(((colors%8+.5)/8,1-(colors//8+.5)/8))
    uv.data.foreach_set('uv',np.repeat(points,4,axis=0).astype('f').ravel());mesh.update()
    return mesh


def make():
    bpy.ops.wm.open_mainfile(filepath=str(build.BLEND));scene=bpy.context.scene
    mat=pixel_materials();groups=defaultdict(list);houses={lot[0] for lot in LOTS}
    for ob in scene.objects:
        if ob.type=='MESH':groups[ob.data].append(ob)
    count=0;instances=0
    for mesh,objects in groups.items():
        first=objects[0];name=first.name.lower()
        plants=mesh.name.split(' • ')[0] in ('apple','willow','pine','stone','bush')
        house=any(o.name in houses or o.get('town_house') for o in objects)
        gate=first.get('through_width_m') or 'gatehouse' in name or 'wicket' in name
        if not (house or plants or gate or first.get('source_asset') or first.get('market_pitch') or
                name.startswith(('harvest mill','harvest wagon','ruined wayside chapel'))):continue
        scales=np.asarray([list(o.scale) for o in objects]);scale=np.median(abs(scales),axis=0)
        pitch=.225 if house else .28 if gate else .23 if plants else max(.095,min(.23,max(np.array(first.dimensions))*.039))
        replacement=voxel_mesh(mesh,scale,pitch,mat)
        for ob in objects:ob.data=replacement;ob['pixel_pitch_m']=round(float(pitch),3)
        count+=1;instances+=len(objects)
    # Linear vertex colour on the river carries the palette through glTF.
    scene['art_style']='pixel';scene['pixel_palette_colours']=len(PALETTE)
    scene['voxel_meshes']=count;scene['voxel_instances']=instances
    scene.view_settings.view_transform='Standard';scene.view_settings.look='None'
    bpy.data.objects['Warm sun from the left'].data.energy=2.75
    bpy.data.orphans_purge(do_recursive=True);bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(BLEND),compress=True)
    build.mark(f'Pixel geometry: {count} mesh designs, {instances} scene instances')


if __name__=='__main__':
    args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ['make']
    if args[0]=='make':make()
    else:
        build.BLEND=BLEND;build.GLB=GLB;build.REVIEW=build.REVIEW/'像素风';build.run()
