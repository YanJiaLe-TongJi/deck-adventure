"""Metric, world-aligned pixel painting for the transition from snowy slopes to exposed granite."""
from pathlib import Path
import numpy as np

ROOT=Path(__file__).resolve().parents[2]
NAME='wind_scoured_granite'
TILE=128
PANEL=TILE*4
SIZE=PANEL*4


def make_texture(directory):
    from PIL import Image
    near=Image.Resampling.NEAREST
    def ink(name):
        return np.asarray(Image.open(directory/(name+'.png')).convert('RGB').resize((TILE,TILE),near),dtype='f')
    snow=ink('snow_drift');rock=ink('cliff_granite')
    # Low, layered rock retains its cold slate colour under a dusting of powder.
    # Short exposed seams follow the grain of the pixel paintings at every level.
    y,x=np.mgrid[:TILE,:TILE]*(np.pi*2/TILE)
    wind=.17*np.sin(2*y+.80*np.sin(x)+.38*np.cos(3*x))+.08*np.sin(5*y+2*x)+.05*np.cos(9*y-x)
    vein=(rock.mean(2)-rock.mean())/255
    mask=np.clip(.48+wind+vein*.69,0,1)
    atlas=np.empty((SIZE,SIZE,3),'B')
    for tier in range(16):
        t=tier/15
        a=np.clip((t-mask+.22)/.44,0,1);a=a*a*(3-2*a)
        a=.12*t+.88*a
        painted=rock*(1-a[:,:,None])+snow*a[:,:,None]
        if tier==15:
            # At canyon scale the fine snow grain recedes into atmospheric light.
            painted=snow.mean((0,1))+.30*(snow-snow.mean((0,1)))
        block=np.tile(np.rint(painted).astype('B'),(4,4,1))
        # PNG row zero is north; Blender's V axis begins on the bottom row.
        j=3-tier//4;i=tier%4
        atlas[j*PANEL:(j+1)*PANEL,i*PANEL:(i+1)*PANEL]=block
    Image.fromarray(atlas).save(directory/(NAME+'.png'),compress_level=9)


def paint_massif(scene):
    import bpy,json
    from ch2_stream_mesh import INDEX
    from ch2_uv import values
    file=ROOT/'Assets/textures'/(NAME+'.png')
    src=bpy.data.materials['snow_drift']
    mat=bpy.data.materials.get(NAME)
    if mat is None:
        mat=src.copy();mat.name=NAME;mat['pixel_tile']=NAME
        tile=mat.node_tree.nodes.get('Image Texture')
        image=bpy.data.images.load(str(file),check_existing=True);image.pack()
        image.filepath='//../Assets/textures/'+file.name
        tile.image=image;tile.interpolation='Closest'
    doc=bpy.data.texts[INDEX];data=json.loads(doc.as_string());changed=0
    for rec in data['sources']:
        role=rec['props'].get('role')
        if role not in ('terrain','terrain_backing'):continue
        faces=[];refs=[]
        for home,span in rec['parts']:
            mesh=scene.objects[home].data;xyz=values(mesh.vertices,'co',3,'f')
            start=values(mesh.polygons,'loop_start',1,'i');num=values(mesh.polygons,'loop_total',1,'i')
            loop=values(mesh.loops,'vertex_index',1,'i');index=np.arange(span[2],span[2]+span[3])
            # Leave the vertical return of the boundary skirt in natural dark rock.
            index=index[num[index]==3]
            ix=start[index,None]+np.arange(3);q=xyz[loop[ix]]
            refs.append((mesh,index,ix));faces.append(q)
        q=np.concatenate(faces).astype('d')
        normal=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]);units=normal/np.maximum(np.linalg.norm(normal,axis=1)[:,None],1.e-12)
        _,shared=np.unique(q.reshape(-1,3).astype('f'),axis=0,return_inverse=True);ids=shared.reshape(-1,3)
        vn=np.zeros((int(ids.max())+1,3),'d')
        for j in range(3):np.add.at(vn,ids[:,j],normal)
        vn/=np.maximum(np.linalg.norm(vn,axis=1)[:,None],1.e-9)
        up=vn[ids,2].mean(1);c=q.mean(1)
        if role=='terrain':
            # Snow deposition follows a continuous slope field rather than
            # the original per-triangle material choices or the LOD diagonal.
            xy=(c[:,:2]-c[:,:2].min(0))/.68+4
            x,y=np.rint(xy).astype(int).T
            shape=(y.max()+5,x.max()+5)
            measure=np.maximum(abs(normal[:,2]),1.e-9)
            w=np.zeros(shape);z=np.zeros(shape)
            np.add.at(w,(y,x),measure);np.add.at(z,(y,x),measure*up)
            for _ in range(3):
                for axis_ in (0,1):
                    w=(2*w+np.roll(w,1,axis_)+np.roll(w,-1,axis_))*.25
                    z=(2*z+np.roll(z,1,axis_)+np.roll(z,-1,axis_))*.25
            field=z/np.maximum(w,1.e-15);i,j=np.floor(xy).astype(int).T
            u,v=xy[:,0]-i,xy[:,1]-j
            up=(1-v)*((1-u)*field[j,i]+u*field[j,i+1])+v*((1-u)*field[j+1,i]+u*field[j+1,i+1])
        wind=.035*np.sin(.35*c[:,0]+.21*c[:,1])+.025*np.cos(.29*c[:,1]-.18*c[:,0])
        cover=np.clip((up-.12+wind)/.52,0,1)
        tier=np.rint(14*cover).astype('i') if role=='terrain' else np.full(len(c),15,'i')
        axis=np.argmax(abs(units),axis=1);uv=np.zeros((len(q),3,2),'d')
        for d,plane in enumerate(((1,2),(0,2),(0,1))):
            pick=axis==d;uv[pick]=q[pick][:,:,plane]*31.76
        # Two extra repeats about the plate centre provide padding without
        # breaking a polygon or introducing a discontinuity at a tile wrap.
        uv-=np.rint(uv.mean(1)/TILE)[:,None,:]*TILE
        inside=(abs(uv).max((1,2))<PANEL*.5-1)
        uv+=PANEL*((np.column_stack((tier%4,tier//4))+.5)[:,None,:])
        uv/=SIZE
        use=inside&(np.linalg.norm(normal,axis=1)>.0005)&((up<.79) if role=='terrain' else (units[:,2]>.001))
        p=0
        for mesh,index,ix in refs:
            m=len(index);take=use[p:p+m];mi=values(mesh.polygons,'material_index',1,'i')
            if NAME not in mesh.materials:mesh.materials.append(mat)
            mi[index[take]]=mesh.materials.find(NAME)
            mesh.polygons.foreach_set('material_index',mi)
            layer=mesh.uv_layers.active.uv;mapping=values(layer,'vector',2,'f')
            mapping[ix[take]]=uv[p:p+m][take];layer.foreach_set('vector',mapping.ravel());mesh.update()
            changed+=int(take.sum());p+=m
        if NAME not in rec['slots']:rec['slots'].append(NAME)
    doc.clear();doc.write(json.dumps(data,ensure_ascii=False,separators=(',',':')))
    scene['massif_pixel_atlas']=NAME;scene['painted_massif_triangles']=changed
    print('Painted snow and granite over',changed,'terrain triangles',flush=True)


if __name__=='__main__':make_texture(ROOT/'Assets/textures')

