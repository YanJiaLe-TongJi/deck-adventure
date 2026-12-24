"""Blender -b --python-exit-code 1 -P Source/layout/bake_ch2_nav.py

Sample the final five draw meshes. Raster samples are west+i*step, south+j*step,
matching the first chapter. PNG scanlines run north to south.
"""
from collections import deque
import json
import math
from pathlib import Path
import struct
import sys
import zlib

try:import bpy
except ImportError:
    if __name__!='__main__':raise
    import os,shutil,subprocess
    engine=os.environ.get('BLENDER_EXE') or shutil.which('blender') or 'D:/blender/blender.exe'
    raise SystemExit(subprocess.call([engine,'-b','--factory-startup','--python-exit-code','1','-P',__file__]))
import numpy as np
from mathutils.bvhtree import BVHTree

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
sys.dont_write_bytecode=True
sys.path.insert(0,str(HERE))
from ch2_stream_mesh import CHUNKS, INDEX
from ch2_uv import values

MASTER=ROOT/'Review/Chapter02_GlacierCanyon.blend'
OUT=ROOT/'Assets/nav'
HEAD=struct.Struct('<2i3f')
STEP=float(np.float32(.09))
RADIUS=.22


class Chapter:
    def __init__(self):
        if Path(bpy.data.filepath).resolve()!=MASTER:bpy.ops.wm.open_mainfile(filepath=str(MASTER))
        scene=bpy.context.scene;doc=json.loads(bpy.data.texts[INDEX].as_string())
        self.nodes=json.loads((HERE/'chapter-two.json').read_text('utf8'))['nodes']
        self.points=np.asarray([n['world_xyz_m'] for n in self.nodes])
        self.guides={g['name'].split('.')[-1]:g for g in doc['surveys']}
        self.parts=[];self.cards=[];self.occluders=[];self.receivers=[];self.soft=[];self.water=[];self.terrain=[]
        self.soles=[];self.fixtures=[]
        for o in scene.objects:
            if o.type=='LIGHT' and 'fixture_kind' in o:
                x,y,z=map(float,o.matrix_world.translation)
                self.fixtures.append(dict(id=o.name,region=int(o['region']),kind=o['fixture_kind'],
                    blender=[x,y,z],cocos=[x,z,-y],intensity=float(o['intensity']),mesh=o['fixture_mesh']))
        self.fixtures.sort(key=lambda l:(l['region'],l['id']))
        for name,_,_ in CHUNKS:
            mesh=scene.objects[name].data;mesh.calc_loop_triangles()
            xyz=values(mesh.vertices,'co',3,'f')
            parent=values(mesh.loop_triangles,'polygon_index',1,'i')
            tri=xyz[values(mesh.loop_triangles,'vertices',3,'i')]
            material=values(mesh.polygons,'material_index',1,'i')[parent]
            slots=[m.name for m in mesh.materials]
            for rec in doc['sources']:
                for home,span in rec['parts']:
                    if home!=name:continue
                    p,nf=span[2:4];i,j=np.searchsorted(parent,[p,p+nf])
                    self.read_part(rec,tri[i:j],material[i:j],slots)

    def read_part(self,rec,tri,mi,slots):
        if not len(tri):return
        name=rec['name'];props=rec['props'];role=props.get('role')
        station=props.get('node_number') or (int(rec['col'][:2]) if rec['col'][:2].isdigit() else 0)
        norm=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
        up=norm[:,2]/np.maximum(np.linalg.norm(norm,axis=1),1.e-12)
        def mats(*names):return np.isin(mi,[i for i,s in enumerate(slots) if s in names])
        top=np.zeros(len(tri),bool)
        if role=='road':
            top=up>.18
        elif role=='junction':
            top=np.max(abs(tri[:,:,2]-self.points[station-1,2]),axis=1)<.002
        elif role=='zip_station':
            dz=tri[:,:,2]-self.points[station-1,2]
            top=(up>.97)&(dz.min(1)>.045)&(dz.max(1)<.115)&mats('stone_step','snowy_boards','cliff_timber')
        elif role=='winter_access':top=up>.25
        elif role=='winter_steps':
            top=mats('shore_ice')&(up>.88)
        elif role=='ford_treads':top=mats('shore_ice')&(up>.3)
        elif role in ('bank_transition','trail_verge'):
            top=abs(up)>.76
        elif name.startswith(('22 • river gravel','18 • river gravel')):
            top=mats('stone_step')&(up>.88)
        elif name=='11 • landmark fabric':
            top=mats('snow_cobble')&(up>.9)
        if top.any():
            edge=name.split('.')[-1] if role in ('road','trail_verge','ford_treads') else None
            self.soles.append((name,tri[top],station,edge))
            self.receivers.append(tri[top])
        if role=='terrain_backing':
            self.occluders.append(tri)
            return
        if role=='terrain':
            self.receivers.append(tri);self.occluders.append(tri)
            self.terrain.append(tri)
            self.soft.append(tri[up>.38]);return
        if role=='water':
            water=tri[mats('glacier_water')]
            self.water.append(water);self.receivers.append(water);return
        if role in ('road','junction','winter_access','winter_steps','ford_treads','bank_transition','trail_verge'):
            self.occluders.append(tri)
            # Vertical risers and road fascias are support, continuous treads share their edges.
            return
        if props.get('mist_layer') or role=='flame_cards':return
        cutout=mats('frost_grass','snow_shrub','pine_card0','pine_card1','pine_card2','icicle_fringe','fire_strip')
        for m in ('pine_card0','pine_card1','pine_card2','frost_grass','snow_shrub'):
            selected=tri[mats(m)]
            if len(selected):self.cards.append((m,selected))
        solid=~cutout & ~mats('mist_ribbon','glacier_water','frozen_falls','foam','demon_banner')
        if solid.any():self.occluders.append(tri[solid])
        if props.get('tree_count'):
            # The alpha foliage crown is overhead. The two coplanar feet define the trunk socket.
            for t in tri[::4]:
                base=t[np.argsort(t[:,2])[:2]].mean(axis=0)
                self.parts.append(('trunk',base))
            return
        if role in ('winter_plants','icicle_cards','zipline','trolley'):return
        if solid.any():
            treadwork=role=='bearing' or name.startswith(('Road finish.','Glacial cobbles.',
                '18 • river gravel','22 • river gravel'))
            self.parts.append(('treadwork' if treadwork else 'solid',tri[solid & ~top]))
            self.soft.append(tri[solid & ~top & ((abs(up) if treadwork else up)>.32)])


class Raster:
    def __init__(self,chapter):
        feet=np.concatenate([q for _,q,_,_ in chapter.soles]).reshape(-1,3)
        self.west,self.south=map(float,np.floor(feet[:,:2].min(axis=0)-3))
        self.w,self.h=np.ceil((feet[:,:2].max(axis=0)+3-[self.west,self.south])/STEP).astype(int)+1
        self.size=self.w*self.h
        self.z=np.full(self.size,-np.inf,np.float32);self.region=np.zeros(self.size,np.uint8)

    def pairs(self,tri,pad=0):
        """Yield triangle / grid pairs in bounded batches, including both sides of chunk seams."""
        if not len(tri):return
        xy=tri[:,:,:2];origin=np.array((self.west,self.south))
        lo=np.maximum(np.ceil((xy.min(axis=1)-origin-pad-1.e-6)/STEP).astype(int),0)
        hi=np.minimum(np.floor((xy.max(axis=1)-origin+pad+1.e-6)/STEP).astype(int),(self.w-1,self.h-1))
        sizes=np.maximum(hi-lo+1,0);count=sizes[:,0]*sizes[:,1];bound=np.r_[0,np.cumsum(count)]
        a=0
        while a<len(tri):
            b=max(a+1,min(len(tri),int(np.searchsorted(bound,bound[a]+105000,side='right'))-1))
            ids=np.repeat(np.arange(a,b),count[a:b])
            if len(ids):
                local=np.arange(len(ids))-(bound[ids]-bound[a]);col=lo[ids,0]+local%sizes[ids,0]
                row=lo[ids,1]+local//sizes[ids,0]
                yield ids,row*self.w+col,self.west+col*STEP,self.south+row*STEP
            a=b

    @staticmethod
    def intercept(tri,x,y):
        a,b,c=tri[:,0],tri[:,1],tri[:,2];u=b-a;v=c-a
        det=u[:,0]*v[:,1]-u[:,1]*v[:,0];safe=np.where(abs(det)>1.e-12,det,1)
        dx=x-a[:,0];dy=y-a[:,1]
        s=(dx*v[:,1]-dy*v[:,0])/safe;t=(dy*u[:,0]-dx*u[:,1])/safe
        inside=(abs(det)>1.e-12)&(s>=-.00001)&(t>=-.00001)&(s+t<=1.00001)
        return inside,a[:,2]+s*u[:,2]+t*v[:,2]

    def paint(self,tri,labels,mode):
        for ids,cells,x,y in self.pairs(tri):
            inside,z=self.intercept(tri[ids],x,y)
            if mode=='detail':inside&=(z>self.z[cells])&(z<=self.base[cells]+.12501)
            elif mode=='water':
                hit=inside&(z>self.base[cells]+.025);self.block[cells[hit]]=True;continue
            elif mode=='ground':
                self.block[cells[inside&(z>self.base[cells]+.131)]]=True;continue
            k=cells[inside];h=z[inside];np.maximum.at(self.z,k,h)
            if mode=='sole':
                use=h>=self.z[k]-.00003
                self.region[k[use]]=labels if np.isscalar(labels) else labels[ids[inside][use]]

    def walls(self,tri,treadwork=False,min_height=None):
        """The distance to the XY projection of each triangle clipped to the character's Z slab.

        This tests both filled projections and all edges of the clipped polygon, including
        vertical, zero-projected-area masonry. Overhead arches stay open.
        """
        for ids,cells,x,y in self.pairs(tri,RADIUS):
            valid=np.isfinite(self.base[cells])&~self.block[cells]
            if not valid.any():continue
            ids,cells,x,y=ids[valid],cells[valid],x[valid],y[valid]
            # A horizontal sole can overlap the next two 0.195 m stair nosings.
            # Test the headroom above those construction pieces, while measuring their
            # visible tread heights directly underfoot. Furniture uses its full clearance.
            clearance=(.43 if treadwork else .131) if min_height is None else min_height
            q=tri[ids];lo=self.base[cells]+clearance;hi=self.z[cells]+1.82
            valid=(q[:,:,2].max(axis=1)>=lo)&(q[:,:,2].min(axis=1)<=hi)
            if not valid.any():continue
            q,x,y,lo,hi,cells=[a[valid] for a in (q,x,y,lo,hi,cells)]
            inside,z=self.intercept(q,x,y);hit=inside&(z>=lo)&(z<=hi)
            cut=[[],[]]
            def along(ax,ay,bx,by):
                dx,dy=bx-ax,by-ay
                t=np.clip(((x-ax)*dx+(y-ay)*dy)/np.maximum(dx*dx+dy*dy,1.e-20),0,1)
                return (x-ax-t*dx)**2+(y-ay-t*dy)**2<=RADIUS**2
            for j in range(3):
                a,b=q[:,j],q[:,(j+1)%3];d=b-a;dz=d[:,2]
                inv=1/np.where(abs(dz)>1.e-12,dz,1.)
                t0=(lo-a[:,2])*inv;t1=(hi-a[:,2])*inv
                left=np.maximum(0,np.minimum(t0,t1));right=np.minimum(1,np.maximum(t0,t1))
                level=abs(dz)<1.e-12
                left=np.where(level,0,left);right=np.where(level,1,right)
                active=(left<=right)&(~level|((a[:,2]>=lo)&(a[:,2]<=hi)))
                hit|=active&along(a[:,0]+left*d[:,0],a[:,1]+left*d[:,1],
                                  a[:,0]+right*d[:,0],a[:,1]+right*d[:,1])
                for k,t in enumerate((t0,t1)):
                    cut[k].append(((t>=0)&(t<=1)&~level,a[:,0]+t*d[:,0],a[:,1]+t*d[:,1]))
            for ring in cut:
                for j in range(3):
                    va,ax,ay=ring[j];vb,bx,by=ring[(j+1)%3]
                    hit|=va&vb&along(ax,ay,bx,by)
            self.block[cells[hit]]=True

    def build(self,ch):
        for name,tri,station,edge in ch.soles:
            labels=station
            if edge:
                guide=ch.guides[edge];pts=np.asarray(guide['co']);a,b=map(int,edge.split('_'))
                center=tri.mean(axis=1);d=np.diff(pts,axis=0);ds=np.linalg.norm(d,axis=1);s=np.r_[0,np.cumsum(ds)]
                labels=np.empty(len(tri),np.uint8)
                for i in range(0,len(tri),256):
                    q=center[i:i+256,None]-pts[:-1]
                    t=np.clip((q*d).sum(axis=2)/np.maximum(ds*ds,1.e-12),0,1)
                    seg=np.argmin(((q-t[:,:,None]*d)**2).sum(axis=2),axis=1)
                    arclen=s[seg]+ds[seg]*t[np.arange(len(q)),seg]
                    labels[i:i+len(q)]=np.where(arclen<s[-1]*.5,a,b)
            self.paint(tri,labels,'sole')
        raw=np.isfinite(self.z).reshape(self.h,self.w)
        self.base=self.z.copy();self.block=np.zeros(self.size,bool)
        # Erode the union once. Internal edges between boards, treads, parcels and chunks stay open.
        safe=raw.copy()
        for dx in range(-3,4):
            for dy in range(-3,4):
                if dx*dx+dy*dy<=(RADIUS/STEP)**2:safe&=np.roll(raw,(dy,dx),axis=(0,1))
        # Check the actual circular sole around shoreline / cliff cells between raster samples.
        interior=safe.copy()
        for dy,dx in ((-4,0),(4,0),(0,-4),(0,4),(-3,-3),(-3,3),(3,-3),(3,3)):
            interior&=np.roll(raw,(dy,dx),axis=(0,1))
        support=tree(np.concatenate([t for _,t,_,_ in ch.soles]))
        ring=[(RADIUS*math.cos(a),RADIUS*math.sin(a)) for a in np.arange(16)*math.tau/16]
        for j,i in np.argwhere(safe&~interior):
            x=self.west+i*STEP;y=self.south+j*STEP;z=self.base[j*self.w+i]
            if any(support.ray_cast((x+dx,y+dy,z+.42),(0,0,-1),.84)[0] is None for dx,dy in ring):
                safe[j,i]=False
        self.block|=~safe.ravel()
        for tri in ch.water:
            self.paint(tri,0,'water')
            self.walls(tri,min_height=.025)
        for tri in ch.terrain:
            self.paint(tri,0,'ground');self.walls(tri)
        # Height is the upper visible footing within the step envelope (stone joints, snow and board crowns).
        for tri in ch.soft:self.paint(tri,0,'detail')
        for kind,geometry in ch.parts:
            if kind!='trunk':self.walls(geometry,kind=='treadwork')
            else:
                x,y,z=geometry;i=round((x-self.west)/STEP);j=round((y-self.south)/STEP)
                if not (5<=i<self.w-5 and 5<=j<self.h-5):continue
                yy,xx=np.mgrid[j-5:j+6,i-5:i+6];k=yy*self.w+xx
                hit=((self.west+xx*STEP-x)**2+(self.south+yy*STEP-y)**2<(.13+RADIUS)**2)&(abs(self.base[k]-z)<1.1)
                self.block[k[hit]]=True
        # Resolve shared edges (particularly tiny threshold lips) in Blender's own ray precision.
        # The rasterized footprints and clipped collision faces still determine all clearances.
        finish=tree(np.concatenate(ch.soft));down=(0,0,-1)
        for k in np.flatnonzero(~self.block):
            j,i=divmod(int(k),self.w);x=self.west+i*STEP;y=self.south+j*STEP
            floor=support.ray_cast((x,y,125),down,250)[0]
            if floor is None:
                self.block[k]=True;continue
            face=finish.ray_cast((x,y,floor.z+.12501),down,.12503)[0]
            self.z[k]=max(floor.z,face.z) if face is not None else floor.z
        walk=(~self.block).reshape(self.h,self.w)
        # A heightfield cannot represent both sides of a vertical return at an
        # inside hairpin. The upper lip lacks continuous support for the sole;
        # keep the measured height and close the exposed lip itself.
        elev=self.z.reshape(walk.shape);lip=np.zeros_like(walk)
        for dy,dx in ((0,1),(1,0),(1,1),(1,-1)):
            beside=np.roll(walk,(-dy,-dx),(0,1))
            with np.errstate(invalid='ignore'):
                delta=elev-np.roll(elev,(-dy,-dx),(0,1))
            edge=walk&beside
            lip|=edge&(delta>.31999)
            lip|=np.roll(edge&(delta<-.31999),(dy,dx),(0,1))
        walk&=~lip
        start=self.index(ch.points[0]);reachable=flood(walk,start,self.z.reshape(walk.shape))
        misses=[i+1 for i,p in enumerate(ch.points) if not reachable[self.index(p)]]
        if misses:raise ValueError(f'Unreachable node(s) {misses}; inspect the physical floor and fixture clearances')
        self.detached=int(walk.sum()-reachable.sum())
        self.z[~reachable.ravel()]=0;self.region[~reachable.ravel()]=0
        # A clipped bend can leave the outer tip of a road triangle beyond the actual
        # district crossing. Give isolated tips to the adjacent, walk-connected district.
        ids=self.region.reshape(walk.shape);elev=self.z.reshape(walk.shape)
        assigned=np.zeros_like(reachable)
        for n,p in enumerate(ch.points,1):assigned|=flood(reachable&(ids==n),self.index(p),elev)
        pending=np.argwhere(reachable&~assigned)
        while len(pending):
            changes=[]
            for j,i in pending:
                hood=np.s_[j-1:j+2,i-1:i+2]
                adjacent=assigned[hood]&(abs(elev[hood]-elev[j,i])<=.32)
                if adjacent.any():changes.append((j,i,int(np.bincount(ids[hood][adjacent]).argmax())))
            if not changes:raise ValueError('A district tip has no adjacent walkable district')
            for j,i,n in changes:ids[j,i]=n;assigned[j,i]=True
            pending=np.argwhere(reachable&~assigned)
        return reachable

    def index(self,p):return round((p[1]-self.south)/STEP),round((p[0]-self.west)/STEP)


def flood(walk,start,heights=None):
    """8-neighbour flood. Optional height limit rejects jumps between superposed levels."""
    h,w=walk.shape;seen=np.zeros_like(walk,np.uint8)
    if not walk[start]:return seen.view(bool)
    mask=walk.ravel();visited=seen.ravel();elev=heights.ravel() if heights is not None else None
    s=start[0]*w+start[1];stack=deque([s]);visited[s]=1
    for_edge=(-w-1,-w,-w+1,-1,1,w-1,w,w+1)
    while stack:
        i=stack.popleft()
        for d in for_edge:
            k=i+d
            if mask[k] and not visited[k] and (elev is None or abs(elev[k]-elev[i])<=.32):
                visited[k]=1;stack.append(k)
    return seen.view(bool)


def tree(tris):
    q=np.asarray(tris,np.float32).reshape(-1,3)
    return BVHTree.FromPolygons(q,np.arange(len(q),dtype='i').reshape(-1,3),all_triangles=True)


def masked_shadows(ch):
    """Cut the crossed cards into opaque pixel runs before tracing tree and thicket shadows."""
    shadow=[]
    for name,tri in ch.cards:
        im=bpy.data.images[name+'.png'];w,h=im.size
        pixels=np.empty(w*h*4,'f');im.pixels.foreach_get(pixels)
        rgba=pixels.reshape(h,w,4);rows=16;cols=12
        opaque=rgba[(np.arange(rows)*h//rows+h//(2*rows))[:,None],
                    np.arange(cols)*w//cols+w//(2*cols),3]>.5
        # Blender triangulates the registered quads in pairs. Recover LL, LR, UR, UL.
        pairs=tri.reshape(-1,6,3);points=[]
        for pair in pairs:
            unique=[]
            for p in pair:
                if not any(np.array_equal(p,k) for k in unique):unique.append(p)
            if len(unique)!=4:continue
            # Texture silhouettes are nearly symmetric; the first low corner preserves its handedness.
            low=sorted(unique,key=lambda p:p[2]);points.append((low[0],low[1]-low[0],low[3][2]-low[0][2]))
        if not points:continue
        a=np.array([p[0] for p in points]);side=np.array([p[1] for p in points])
        vertical=np.zeros_like(a);vertical[:,2]=[p[2] for p in points]
        for j,row in enumerate(opaque):
            ends=np.flatnonzero(np.diff(np.r_[False,row,False])).reshape(-1,2)
            for l,r in ends:
                left=a+side*(l/cols)+vertical*(j/rows);right=left+side*((r-l)/cols)
                top=vertical/rows
                shadow.extend([np.stack((left,right,right+top),axis=1),np.stack((left,right+top,left+top),axis=1)])
    return shadow


def grayscale(path,gray):
    def chunk(kind,data):return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data))
    h,w=gray.shape
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>2I5B',w,h,8,0,0,0,0))+
        chunk(b'IDAT',zlib.compress(np.pad(gray,((0,0),(1,0))).tobytes(),8))+chunk(b'IEND',b''))


def floor_ao(ch,raster,path):
    from mathutils import Vector
    blockers=tree(np.concatenate([*ch.occluders,*masked_shadows(ch)]))
    surfaces=tree(np.concatenate(ch.receivers));side=1024
    width=raster.w*STEP;height=raster.h*STEP
    xs=raster.west+(np.arange(side)+.5)*width/side
    ys=raster.south+height-(np.arange(side)+.5)*height/side
    gray=np.empty((side,side),np.uint8);down=(0,0,-1)
    rays=[]
    for j in range(12):
        angle=j*2.39996323;vz=(.25,.52,.83)[j%3];v=math.sqrt(1-vz*vz)
        rays.append((Vector((math.cos(angle)*v,math.sin(angle)*v,vz)),(4.0,8.,12.)[j%3]))
    for j,y in enumerate(ys):
        for i,x in enumerate(xs):
            point,normal,_,_=surfaces.ray_cast((x,y,125),down,240)
            if point is None:gray[j,i]=248;continue
            point.z+=.048;occlusion=0.
            for direction,reach in rays:
                hit=blockers.ray_cast(point,direction,reach)[3]
                if hit is not None:occlusion+=1/(1+.42*hit)*(1-hit/(reach*1.3))
            gray[j,i]=round(248-161*min(1.,occlusion/9.5))
    grayscale(path,gray)


def audit_walk(walk,z,grid,ch):
    """Measure the exported 8-neighbour field, including direct per-edge corridor floods."""
    walk=walk.astype(bool);w=grid.w;h=grid.h
    anchor=[grid.index(p) for p in ch.points]
    seen=flood(walk,anchor[0],z)
    if not np.array_equal(seen,walk) or not all(seen[p] for p in anchor):raise ValueError('Disconnected navigation')
    slopes={}
    for key,dy,dx in (('x',0,1),('y',1,0),('ne',1,1),('nw',1,-1)):
        adj=walk&np.roll(walk,(-dy,-dx),(0,1))
        delta=abs(z-np.roll(z,(-dy,-dx),(0,1)))[adj]
        slopes[key]=dict(max_m=float(delta.max()),over_032=int((delta>.320001).sum()))
    if any(v['over_032'] for v in slopes.values()):raise ValueError(f'Unsafe neighbouring foot heights: {slopes}')
    cols=np.flatnonzero((grid.west+np.arange(w)*STEP>=-34)&(grid.west+np.arange(w)*STEP<=-27))
    rows=np.flatnonzero((grid.south+np.arange(h)*STEP>=23)&(grid.south+np.arange(h)*STEP<=25.5))
    zone=walk[np.ix_(rows,cols)]
    def runs(arr):
        boundaries=np.flatnonzero(np.diff(np.r_[False,arr,False]))
        return list(zip(boundaries[::2],boundaries[1::2]))
    spans=runs(zone.all(1))
    lo,hi=max(spans,key=lambda r:r[1]-r[0],default=(0,0))
    if (hi-lo)*STEP<1.8:
        failing=[(round(grid.west+i*STEP,2),int(zone[:,j].sum())) for j,i in enumerate(cols) if zone[:,j].sum()*STEP<1.8]
        raise ValueError(f'Ice dam west passage: common clear width {(hi-lo)*STEP:.3f} m; blocked sections {failing[:16]}')
    groups={}
    for name,tri,_,_ in ch.soles:
        if name.startswith(('Road.','Junction.')):
            acc=groups.setdefault(name,[])
            for ids,cc,xx,yy in grid.pairs(tri):
                use,_=grid.intercept(tri[ids],xx,yy);acc.append(cc[use])
    cells={name:np.unique(np.concatenate(cs)) for name,cs in groups.items()}
    directions=0
    for edge in ch.guides:
        a,b=map(int,edge.split('_'))
        yy,xx=np.divmod(np.concatenate([cells['Road.'+edge],cells[f'Junction.{a:02}'],cells[f'Junction.{b:02}']]),w)
        j=yy.min()-1;i=xx.min()-1;window=np.s_[j:yy.max()+2,i:xx.max()+2]
        local=np.zeros_like(walk[window]);local[yy-j,xx-i]=walk[yy,xx]
        A=(anchor[a-1][0]-j,anchor[a-1][1]-i);B=(anchor[b-1][0]-j,anchor[b-1][1]-i)
        if not (flood(local,A,z[window])[B] and flood(local,B,z[window])[A]):
            raise ValueError(f'No direct two-way passage on {edge}')
        directions+=2
    widths=route_clear_widths(walk,grid,ch)
    narrow={e:v for e,v in widths.items() if v['min_center_lane_m']<1.8}
    if narrow:raise ValueError(f'Physical player clearance on route cross-sections: {narrow}')
    return dict(neighbor_dz=slopes,anchors=len(anchor),reachable_cells=int(seen.sum()),road_directions=directions,
        road_clear_widths=widths,
        ice_dam_west=dict(bounds_xy=[-34,-27,23,25.5],columns=len(cols),uninterrupted_rows=int(hi-lo),
            width_m=(hi-lo)*STEP,clear_centers_y=[grid.south+int(rows[lo])*STEP,grid.south+int(rows[hi-1])*STEP],
            checked_cells=int(zone[lo:hi].size),blocked=int((~zone[lo:hi]).sum()),
            range_z_m=[float(z[np.ix_(rows[lo:hi],cols)].min()),float(z[np.ix_(rows[lo:hi],cols)].max())]))


def route_clear_widths(walk,grid,chapter):
    """Sample transverse player-centre clearance between the two physical portal seams."""
    measures={}
    for edge,rec in chapter.guides.items():
        first,last=(rec['props'][k] for k in ('start_seam_index','end_seam_index'))
        xy=np.array(rec['co'])[first:last+1,:2];paved=np.array(rec['widths'][first:last+1])
        d=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(xy,axis=0),axis=1))]
        at=np.arange(.24,d[-1]-.24,.21)
        pos=lambda t:np.column_stack([np.interp(t,d,xy[:,k]) for k in (0,1)])
        tangent=pos(at+.15)-pos(at-.15);side=tangent[:,::-1]*[-1,1]
        side/=np.maximum(np.linalg.norm(side,axis=1)[:,None],1.e-9)
        offset=np.arange(-2.1,2.111,.045)
        probes=pos(at)[:,None,:]+side[:,None,:]*offset[None,:,None]
        ij=np.rint((probes-[grid.west,grid.south])/STEP).astype('i')
        cross=walk[ij[:,:,1],ij[:,:,0]]&(abs(offset)<np.interp(at,d,paved)[:,None]*.5)
        widths=[]
        for row in cross:
            runs=np.flatnonzero(np.diff(np.r_[False,row,False])).reshape(-1,2)
            widths.append(.045*max((hi-lo for lo,hi in runs),default=0))
        ix=int(np.argmin(widths))
        measures[edge]=dict(cross_sections=len(at),min_center_lane_m=round(float(widths[ix]),3),
                            minimum_at_xy=pos(at)[ix].round(3).tolist())
    return measures


def bake():
    chapter=Chapter();grid=Raster(chapter)
    print('Baking physical floors, headroom and obstacle clearances',flush=True)
    walk=grid.build(chapter);header=HEAD.pack(grid.w,grid.h,grid.west,grid.south,STEP)
    metrics=audit_walk(walk,grid.z.reshape(walk.shape),grid,chapter)
    OUT.mkdir(exist_ok=True)
    for name,arr in [('walk',walk.astype('u1')),('height',grid.z.astype('<f4')),('region',grid.region)]:
        (OUT/(name+'.bin')).write_bytes(header+arr.tobytes())
    (OUT/'lights.json').write_text(json.dumps(chapter.fixtures,ensure_ascii=False,indent=1),'utf8')
    print('Tracing floor AO on the navigation rectangle',flush=True)
    floor_ao(chapter,grid,OUT/'floor_ao.png')
    print('Baked',metrics,flush=True)


if __name__=='__main__':bake()

