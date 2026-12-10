"""Editable Blender meshes with a packed painted surface atlas. All units are metres."""
import math
import random
from functools import lru_cache
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter

from plan import xy

# Six swatches per surface, each with a grain appropriate to the material.
PAINT={
 'chalk':('fac', ['e9cf9d','f4dcac','e7c89c','e3bf8d','f2d5a3','d4b487']),
 'ashlar':('stone',['c5b6a1','cfbfa6','baad9e','b9aa97','d9c8aa','a99e92']),
 'pavers':('stone',['c7b1a5','cebbb1','bdaea8','d6c0ad','cbb8a7','b9a59c']),
 'rock':('stone',['918b90','aca59e','99939a','c0afa1','8b8790','b4a69b']),
 'cliff':('stone',['a17c65','b79879','8f756d','aca08b','947e71','c3a486']),
 'roof':('clay',['c16c43','b95e3d','c37c54','a95539','cb8353','ae6246']),
 'tilegold':('clay',['ca8c49','c9924f','c17c42','d59b52','b58041','cb985a']),
 'oak':('wood',['936340','a27447','865d3b','b58752','90683f','ad7d4a']),
 'beam':('wood',['654331','73503a','7b5137','694834','835b3e','65442e']),
 'boards':('wood',['b48a5b','bd9260','a67c53','bd996b','a78155','cc9c68']),
 'grass':('grass',['94aa43','9caf49','a0b34b','adb84e','a4b449','a9b44c']),
 'soil':('earth',['dcb378','d8ae76','dab079','e1b67a','e3b97f','d4a671']),
 'verge':('grass',['bdab67','c3ad66','b9a85f','c9b077','acaa5f','c0aa62']),
 'fallow':('earth',['ca983f','d4a142','cda149','c79a43','d0a244','d4a651']),
 'earth':('earth',['a49078','aa947d','b09a84','a9917d','aa9680','b49e84']),
 'pine':('leaf',['4d6546','567447','789052','859352','697d48','435f49']),
 'leaf':('leaf',['718b37','789337','93a637','6e8b30','a6ad3e','627e32']),
 'willow':('leaf',['a1ab43','b1b94e','bac150','8e9e3e','a8b043','c2bf51']),
 'straw':('fiber',['ebbb55','e5ab3f','f4cb63','efbc54','d6a044','edc45c']),
 'sail':('linen',['f6c266','f4c573','e9b660','f7ca76','edbd68','ecb55a']),
 'berry':('clay',['a93123','bb3c25','d6522d','bb3424','ad3322','cb4827']),
 'wine':('linen',['9a3742','a54047','8a3340','a3414b','8c3543','a94147']),
 'linen':('linen',['e3c59b','f2d9ae','e9cb9c','edd1a5','dac096','f4dfb4']),
 'iron':('metal',['555754','615b55','5a5552','4d5051','67635a','585958']),
 'glazing':('metal',['5b685f','615f50','718076','53605b','837650','666454']),
 'water':('water',['398e94','48999a','45949a','408f96','539f9e','479ca1']),
 'shallows':('water',['77b7b5','8ac5ba','71b0ac','82bab1','75bbba','9bc8b8']),
 'foam':('linen',['cce4d8','c3e2df','def0df','a1cfcb','d8e8dd','bbdcd7']),
 'snow':('stone',['dbe5f1','e9edf4','f2f1ee','d6dfed','e6e9f0','f3f2f0']),
 'slate':('stone',['706b7c','898491','968f9b','797786','a298a1','7e7a8a']),
 'gold':('metal',['d6a14c','c99441','efba59','bd8941','d5a452','e3b24d']),
 'ember':('linen',['fdbb54','ef8b39','ffd783','e18438','ffce69','f3a746']),
 'ink':('stone',['50473e','554a40','675648','53463a','68574b','625246']),
 'flowers':('linen',['eee2ab','e3c862','efd988','e8d3a3','c1adba','f6df9b']),
}
TILE=128;COLS=16;SIZE=2048
KEYS=list(PAINT)
MAT=None;WET=None


def texture(out):
    global MAT,WET
    rg=np.random.default_rng(98213)
    atlas=Image.new('RGB',(SIZE,SIZE),'#f6f3e8')
    for key,(kind,colors) in PAINT.items():
        for slot,hx in enumerate(colors):
            n=TILE
            noise=rg.normal(size=(n,n))
            def smooth(scale):
                a=gaussian_filter(noise,scale,mode='wrap');return a/(a.std()+1.e-5)
            feature=.020*smooth(9)+.013*smooth(2.4)+.004*noise
            if kind=='wood':
                feature=.034*smooth((2,16))+.023*smooth((.7,12))
            if kind=='linen':
                a,b=np.indices((n,n));feature=.009*smooth(8)+.015*((a%4==0)+(b%5==0)-.4)
            if kind=='fiber':feature=.034*smooth((10,1))+.019*smooth((3,.65))
            base=np.asarray(list(bytes.fromhex(hx)))
            tile=Image.fromarray(np.clip(base*(1+feature[:,:,None]),0,255).astype('uint8'))
            d=ImageDraw.Draw(tile)
            if kind in ('grass','earth','stone','clay','leaf'):
                count={'grass':90,'earth':43,'stone':21,'clay':14,'leaf':25}[kind]
                for _ in range(count):
                    x,y=rg.integers(2,126,2);s=int(rg.integers(2,6));lum=rg.uniform(.91,1.09)
                    col=tuple(np.clip(base*lum,0,255).astype(int))
                    d.polygon(((x,y),(x+s,y-1),(x+s//2,y+2+(kind=='grass')*2)),fill=col)
            i=KEYS.index(key)*6+slot
            atlas.paste(tile,(i%COLS*TILE,i//COLS*TILE))
    out=Path(out);atlas.save(out)
    img=bpy.data.images.load(str(out));img.name='Hand-painted valley materials';img.pack()
    MAT=bpy.data.materials.new('Valley • painted surfaces');MAT.use_nodes=True
    tree=MAT.node_tree;shader=tree.nodes.get('Principled BSDF')
    tex=tree.nodes.new('ShaderNodeTexImage');tex.image=img;tex.interpolation='Linear'
    tree.links.new(tex.outputs['Color'],shader.inputs['Base Color']);shader.inputs['Roughness'].default_value=.78
    WET=MAT.copy();WET.name='River • glacier water'
    bs=WET.node_tree.nodes.get('Principled BSDF');bs.inputs['Roughness'].default_value=.26
    bs.inputs['Metallic'].default_value=.10


def material_id(key,rng):
    return (KEYS.index(key)*6+rng.randrange(6)) if isinstance(key,str) else key


def collection(name):
    c=bpy.data.collections.get(name)
    if not c:
        c=bpy.data.collections.new(name);bpy.context.scene.collection.children.link(c)
    return c


class Mesh:
    def __init__(self,seed=73):
        self.v=[];self.f=[];self.paint=[];self.lookup={};self.rng=random.Random(seed)

    def face(self,points,paint,normal=None):
        pts=list(dict.fromkeys(tuple(float(c) for c in p) for p in points))
        if len(pts)<3:return
        a,b,c=pts[:3]
        ux,uy,uz=(b[i]-a[i] for i in range(3));vx,vy,vz=(c[i]-a[i] for i in range(3))
        n=(uy*vz-uz*vy,uz*vx-ux*vz,ux*vy-uy*vx)
        if sum(t*t for t in n)<1e-18:return
        if normal is not None and sum(p*q for p,q in zip(n,normal))<0:pts.reverse()
        inds=[]
        for p in pts:
            idx=self.lookup.get(p)
            if idx is None:
                idx=len(self.v);self.v.append(p);self.lookup[p]=idx
            inds.append(idx)
        if len(set(inds))<3:return
        self.f.append(inds); self.paint.append(material_id(paint,self.rng))

    def shells(self,rings,paint,caps=True,alternate=False):
        # Rings run counter-clockwise as seen from above.
        color=material_id(paint,self.rng);n=len(rings[0])
        if caps:
            self.face(rings[0][::-1],color);self.face(rings[-1],color)
        for bot,top in zip(rings,rings[1:]):
            for i in range(n):
                j=(i+1)%n
                self.face([bot[i],bot[j],top[j],top[i]],paint if alternate else color)

    def box(self,x,y,z,w,d,h,paint,rot=0,bevel=.0):
        """Centered XY, bottom Z. Chamfers make stone and joinery catch the key light."""
        if min(w,d,h)<=1e-5:return
        ca,sa=math.cos(rot),math.sin(rot);w/=2;d/=2
        bevel=min(bevel,w*.36,d*.36,h*.24)
        def ring(zv,shrink):
            a,b=w-shrink,d-shrink;c=bevel*.78 if bevel else 0
            pts=[(-a+c,-b),(a-c,-b),(a,-b+c),(a,b-c),(a-c,b),(-a+c,b),(-a,b-c),(-a,-b+c)] if bevel else [(-a,-b),(a,-b),(a,b),(-a,b)]
            return [(x+ca*i-sa*j,y+sa*i+ca*j,zv) for i,j in pts]
        levels=[(z,bevel*.55),(z+bevel,0),(z+h-bevel,0),(z+h,bevel*.55)] if bevel else [(z,0),(z+h,0)]
        self.shells([ring(*level) for level in levels],paint)

    def lathe(self,x,y,rings,paint,sides=12,angle=0,alternate=False):
        pts=[[(x+rx*math.cos(i*math.tau/sides+angle),y+ry*math.sin(i*math.tau/sides+angle),z)
              for i in range(sides)] for z,rx,ry in rings]
        self.shells(pts,paint,alternate=alternate)

    def beam(self,a,b,r,paint,r2=None,n=7):
        a,b=Vector(a),Vector(b);axis=b-a
        if axis.length<1e-6:return
        axis.normalize();u=axis.cross(Vector((0,0,1)) if abs(axis.z)<.9 else Vector((0,1,0))).normalized()
        v=axis.cross(u);r2=r if r2 is None else r2
        dirs=[math.cos(i*math.tau/n)*u+math.sin(i*math.tau/n)*v for i in range(n)]
        self.shells([[tuple(a+r*t) for t in dirs],[tuple(b+r2*t) for t in dirs]],paint)

    def rock(self,x,y,z,rx,ry,rz,paint,n=8):
        spin=self.rng.uniform(0,6);rad=[self.rng.uniform(.83,1.13) for i in range(n)]
        rings=[]
        for lev,rr,off in [(-.62,.59,0),(-.16,1,0),(.46,.85,.14),(.88,.41,.25)]:
            ring=[]
            for i in range(n):
                a=spin+i*math.tau/n+off
                ring.append((x+rx*rad[i]*rr*math.cos(a),y+ry*rad[i]*rr*math.sin(a),
                             z+rz*(lev+self.rng.uniform(-.08,.08))))
            rings.append(ring)
        self.shells(rings,paint,alternate=False)

    def solid(self,poly,offset,paint,edge=None):
        a=[Vector(p) for p in dict.fromkeys(tuple(p) for p in poly)]
        if len(a)<3:return
        v=Vector(offset);b=[p+v for p in a];cen=sum(a+b,Vector())/(2*len(a))
        self.face(a,paint,a[0]-cen);self.face(b,edge or paint,b[0]-cen)
        for i in range(len(a)):
            j=(i+1)%len(a);pts=[a[i],a[j],b[j],b[i]]
            self.face(pts,edge or paint,sum(pts,Vector())/4-cen)

    def append(self,other,offset=(0,0,0),rot=0,scale=(1,1,1)):
        n=len(self.v);c,s=math.cos(rot),math.sin(rot);ox,oy,oz=offset
        self.v.extend([(ox+c*x*scale[0]-s*y*scale[1],oy+s*x*scale[0]+c*y*scale[1],oz+z*scale[2]) for x,y,z in other.v])
        self.f.extend([[i+n for i in f] for f in other.f]);self.paint.extend(other.paint)

    def object(self,name,group,wet=False,surfaces=None):
        if not self.f:return None
        mesh=bpy.data.meshes.new(name);mesh.from_pydata(self.v,[],self.f);mesh.update()
        mesh.materials.append(WET if wet else MAT)
        # Each face receives a coherent patch. Dominant-axis mapping also gives
        # roof boards, block sides and walls directional brushwork.
        vs=np.asarray(self.v,dtype='f')
        loops=np.empty(len(mesh.loops),'i');mesh.loops.foreach_get('vertex_index',loops)
        count=np.empty(len(mesh.polygons),'i');mesh.polygons.foreach_get('loop_total',count)
        normals=np.empty(len(count)*3,'f');mesh.polygons.foreach_get('normal',normals)
        face_idx=np.repeat(np.arange(len(count)),count)
        axis=np.abs(normals.reshape(-1,3)).argmax(1)[face_idx]
        p=vs[loops];uvraw=np.column_stack((np.where(axis==0,p[:,1],p[:,0]),np.where(axis==2,p[:,1],p[:,2])))
        starts=np.r_[0,np.cumsum(count)[:-1]]
        lo=np.minimum.reduceat(uvraw,starts,axis=0);hi=np.maximum.reduceat(uvraw,starts,axis=0)
        frac=(uvraw-lo[face_idx])/np.maximum(hi[face_idx]-lo[face_idx],.48)
        ids=np.asarray(self.paint)[face_idx]
        u=(ids%COLS+.035+.93*frac[:,0])/COLS
        v=1-(ids//COLS+.035+.93*(1-frac[:,1]))/COLS
        uv=mesh.uv_layers.new(name='Painted surface')
        coords=np.column_stack((u,v)).astype('f')
        if surfaces:
            from town_surface import map_faces
            map_faces(mesh,vs,loops,face_idx,axis,coords,surfaces)
        uv.data.foreach_set('uv',coords.ravel())
        mesh.validate(clean_customdata=False)
        ob=bpy.data.objects.new(name,mesh);collection(group).objects.link(ob)
        return ob


def place(proto,name,group,pos,deg=0,scale=(1,1,1)):
    ob=bpy.data.objects.new(name,proto.data);collection(group).objects.link(ob)
    ob.location=pos;ob.rotation_euler.z=math.radians(deg)
    ob.scale=(scale,)*3 if isinstance(scale,(float,int)) else scale
    return ob
