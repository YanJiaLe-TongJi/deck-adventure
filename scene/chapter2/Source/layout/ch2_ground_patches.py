"""Paint natural yards and road mouths on the same metric chart as the adjoining snow bank."""
import json
import os
from pathlib import Path
import subprocess
import sys

import numpy as np

SITES=(1,2,4,5,9,10,13,14,17)
TILE=512
SIZE=TILE*3


def paint(plan,directory):
    from PIL import Image
    rng=np.random.default_rng(17042)
    images={name:np.asarray(Image.open(directory/(name+'.png')).convert('RGB'))[::-1]
            for name in ('snow_drift','snow_cobble','winter_track')}
    def sample(name,x,y):
        tile=images[name]
        return tile[np.floor(y).astype(int)%len(tile),np.floor(x).astype(int)%tile.shape[1]].astype('f')
    def blend(a,b,f):
        f=np.clip(f,0.,1.)[:,:,None];return a+(b-a)*f
    atlas=np.zeros((SIZE,SIZE,3),'uint8')
    for ix,site in enumerate(plan):
        y,x=np.mgrid[:TILE,:TILE]+.5;ox,oy=site['origin'];px=x+ox;py=y+oy
        X,Y=px/28,py/28
        snow=sample('snow_drift',px,py);stone=sample('snow_cobble',px,py)
        grain=(snow[:,:,1]-157)/33
        noise=(.51*np.sin(.84*X+1.1*Y)+.30*np.sin(3.42*X-2.78*Y)+
               .14*np.cos(6.28*X+.85*Y)+.25*grain)
        def segment(a,b):
            d=np.subtract(b,a);L=np.linalg.norm(d)
            t=np.clip(((X-a[0])*d[0]+(Y-a[1])*d[1])/max(1.e-12,L*L),0,1)
            xx=X-a[0]-t*d[0];yy=Y-a[1]-t*d[1]
            return np.hypot(xx,yy),t,(yy*d[0]-xx*d[1])/max(.001,L),L
        poly=np.asarray(site['polygon']);inside=np.zeros(X.shape,bool);edge=np.full(X.shape,99.)
        for a,b in zip(poly,np.roll(poly,-1,axis=0)):
            d,_,_,_=segment(a,b);edge=np.minimum(edge,d)
            if abs(b[1]-a[1])>.0001:inside^=((a[1]>Y)!=(b[1]>Y))&(X<a[0]+(b[0]-a[0])*(Y-a[1])/(b[1]-a[1]))
        edge=np.where(inside,-edge,edge)
        nearest=np.full(X.shape,999.);along=np.zeros_like(X);offset=np.zeros_like(X);halfwidth=np.zeros_like(X)
        for lane in site['lanes']:
            pts=np.asarray(lane['xy']);dist=lane['s'];width=lane['width']
            for k,(a,b) in enumerate(zip(pts,pts[1:])):
                if min(a[0],b[0])>X[0,-1]+4 or max(a[0],b[0])<X[0,0]-4 or min(a[1],b[1])>Y[-1,0]+4 or max(a[1],b[1])<Y[0,0]-4:continue
                d,t,cross,L=segment(a,b)
                use=d<nearest;nearest[use]=d[use];offset[use]=cross[use]
                along[use]=(dist[k]+t*(dist[k+1]-dist[k]))[use];halfwidth[use]=.5*width[k]
        track=sample('winter_track',128+offset*28,along*28)
        rut=blend(snow,track,(halfwidth+.35+.34*noise-nearest)*2.5)
        # Worn carriageway meets interrupted stone courses under an irregular snow apron.
        packed=blend(stone,snow,np.clip((nearest-.75)*.26+.23+.28*noise,0,.89))
        winter=blend(rut,packed,np.clip((1.1-edge+.65*noise)/2.,0,1))
        # Melt at the toe reveals silty gravel and warm sedge litter, most visible in rock joints.
        dirt=np.clip((nearest-1.25)*.64,0,1)*np.clip(1-abs(edge-1)*.37,0,1)*np.clip(.5+.56*noise,0,1)
        winter=blend(winter,winter*np.array([.72,.63,.54])+np.array([18,18,14]),dirt*.82)
        winter+=rng.choice([-2,0,0,0,2],size=X.shape)[:,:,None]
        i,j=ix%3,ix//3;atlas[j*TILE:(j+1)*TILE,i*TILE:(i+1)*TILE]=np.clip(winter,0,212)
    Image.fromarray(atlas[::-1]).save(directory/'winter_ground.png',optimize=True)


def map_scene(scene,nodes,pads):
    import bpy
    from ch2_geometry import MATS
    from ch2_uv import values
    directory=Path(__file__).resolve().parents[2]/'Assets/textures'
    plan=[]
    for n in SITES:
        origin=(np.rint(np.asarray(nodes[n])[:2]*28).astype(int)-TILE//2).tolist();lanes=[]
        for ob in scene.objects:
            if ob.get('role')!='survey' or n not in tuple(map(int,ob.name.split('.')[-1].split('_'))):continue
            xy=values(ob.data.vertices,'co',3,'f')[:,:2]
            ds=np.r_[0,np.cumsum(np.linalg.norm(np.diff(xy,axis=0),axis=1))];ds-=ds[ob['start_seam_index']]
            width=values(ob.data.attributes['paved_width_m'].data,'value',1,'f')
            lanes.append(dict(xy=xy.tolist(),s=ds.tolist(),width=width.tolist()))
        plan.append(dict(origin=origin,polygon=[list(p)[:2] for p in pads[n]],lanes=lanes))
    try:from PIL import Image
    except ImportError:
        python=os.environ.get('CH2_PYTHON') or Path.home()/'.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
        subprocess.run([str(python),'-B',__file__,'-',str(directory)],input=json.dumps(plan).encode(),check=True)
    else:paint(plan,directory)
    material=MATS['snow_cobble'].copy();material.name='winter_ground';material['pixel_tile']='winter_ground'
    tile=material.node_tree.nodes.get('Image Texture')
    tile.image=bpy.data.images.load(str(directory/'winter_ground.png'));tile.image.pack()
    tile.image.filepath='//../Assets/textures/winter_ground.png';MATS['winter_ground']=material
    for ob in scene.objects:
        if ob.get('role') not in ('terrain','road','junction','bank_transition','trail_verge'):continue
        mesh=ob.data
        mat=values(mesh.polygons,'material_index',1,'i');slots=[m.name for m in mesh.materials]
        valid=np.isin(mat,[i for i,s in enumerate(slots) if s in ('powder','windcrust','snow_shadow','snow_cobble',
            'snow_trail','snow_drift','yard_gravel','glacial_scree') or s.startswith('Worn')])
        start=values(mesh.polygons,'loop_start',1,'i');count=values(mesh.polygons,'loop_total',1,'i')
        co=values(mesh.vertices,'co',3,'f')[values(mesh.loops,'vertex_index',1,'i')]
        lo=np.minimum.reduceat(co,start,axis=0);hi=np.maximum.reduceat(co,start,axis=0)
        centers=(lo+hi)*.5;normal=values(mesh.polygons,'normal',3,'f')
        valid&=abs(normal[:,2])>.76
        layer=mesh.uv_layers.active;uv=values(layer.uv,'vector',2,'f');slot=len(slots)
        for ix,(n,data) in enumerate(zip(SITES,plan)):
            origin=data['origin'];use=valid&(abs(centers[:,2]-nodes[n].z)<2.9)
            use&=((lo[:,:2]*28>=np.asarray(origin)+1)&(hi[:,:2]*28<np.asarray(origin)+TILE-1)).all(axis=1)
            if not use.any():continue
            if len(mesh.materials)==slot:mesh.materials.append(material)
            mask=np.repeat(use,count)
            uv[mask]=(co[mask,:2]*28-origin+np.array((ix%3,ix//3))*TILE)/SIZE
            mat[use]=slot;valid[use]=False
        mesh.polygons.foreach_set('material_index',mat);layer.uv.foreach_set('vector',uv.ravel())


if __name__=='__main__':
    plan=json.load(sys.stdin) if sys.argv[1]=='-' else json.loads(Path(sys.argv[1]).read_text('utf8'))
    paint(plan,Path(sys.argv[2]))
