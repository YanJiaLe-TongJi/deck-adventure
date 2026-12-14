"""Reopen the delivery, audit the three binary rasters and trace every road in its own corridor."""
from collections import deque
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import zlib

ROOT=Path(__file__).resolve().parents[2]
sys.dont_write_bytecode=True
sys.path.insert(0,str(ROOT/'Source/layout'))
try:import bpy
except ImportError:
    if __name__!='__main__':raise
    blender=os.environ.get('BLENDER_EXE') or shutil.which('blender') or 'D:/blender/blender.exe'
    raise SystemExit(subprocess.call([blender,'-b','--factory-startup','--python-exit-code','1','-P',__file__]))
import numpy as np
from bake_ch2_nav import Chapter,Raster,OUT,MASTER,HEAD,flood,tree


def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()


def read_grid(name,dtype):
    data=(OUT/name).read_bytes();w,h,x,y,step=HEAD.unpack_from(data)
    if len(data)!=20+w*h*np.dtype(dtype).itemsize:raise ValueError(f'{name}: incorrect payload length')
    return data[:20],np.frombuffer(data,dtype,offset=20).reshape(h,w)


def read_gray(path):
    data=path.read_bytes()
    if data[:8]!=b'\x89PNG\r\n\x1a\n':raise ValueError('AO is not a PNG')
    size=struct.unpack_from('>2I5B',data,16)
    if size!=(1024,1024,8,0,0,0,0):raise ValueError(f'Expected an 8-bit grayscale AO: {size}')
    chunks=[];offset=8
    while offset<len(data):
        n=struct.unpack_from('>I',data,offset)[0];kind=data[offset+4:offset+8];payload=data[offset+8:offset+8+n]
        if zlib.crc32(kind+payload)!=struct.unpack_from('>I',data,offset+8+n)[0]:raise ValueError('AO CRC mismatch')
        if kind==b'IDAT':chunks.append(payload)
        offset+=12+n
    # The bake emits unfiltered scanlines, so bounds, texel values and north/south are directly inspectable.
    image=np.frombuffer(zlib.decompress(b''.join(chunks)),np.uint8).reshape(1024,1025)
    if image[:,0].any():raise ValueError('Unexpected AO scanline filter')
    return image[:,1:]


def connected_spans(mask,start):
    """Independently traverse touching horizontal runs, including diagonal corner contacts."""
    spans=[]
    for line in mask:
        ends=np.flatnonzero(np.diff(np.r_[False,line,False])).reshape(-1,2)
        spans.append(ends)
    result=np.zeros_like(mask);j,i=start
    if not mask[j,i]:return result
    first=int(np.searchsorted(spans[j][:,1],i,side='right'))
    queue=deque([(j,first)]);seen={(j,first)}
    while queue:
        j,n=queue.popleft();lo,hi=spans[j][n];result[j,lo:hi]=True
        for row in (j-1,j+1):
            if not 0<=row<len(spans):continue
            other=spans[row]
            a=np.searchsorted(other[:,1],lo);b=np.searchsorted(other[:,0],hi,side='right')
            for k in range(a,b):
                key=(row,k)
                if key not in seen:seen.add(key);queue.append(key)
    return result


def validate():
    head,walk=read_grid('walk.bin','u1');hh,z=read_grid('height.bin','<f4');rh,region=read_grid('region.bin','u1')
    if hh!=head or rh!=head:raise ValueError('Binary headers differ')
    w,h,x,y,step=HEAD.unpack(head)
    failures=[]
    def require(value,message):
        if not value:failures.append(message)
    require(.0799<=step<=.1001 and set(np.unique(walk))=={0,1},'Step or walk encoding')
    require(not walk[[0,-1],:].any() and not walk[:,[0,-1]].any(),'Reachable outer raster boundary')
    walk=walk.astype(bool)
    require(np.all(np.isfinite(z)) and not z[~walk].any(),'Foot heights are not finite/cleared')
    require(set(np.unique(region[walk]))==set(range(1,26)) and not region[~walk].any(),'District encoding')
    ch=Chapter();grid=Raster(ch);src=(x,y,x+w*step,y+h*step)
    require((w,h,x,y)==(grid.w,grid.h,grid.west,grid.south),'Grid does not register with the drawing')
    anchor=[grid.index(p) for p in ch.points];idx=tuple(np.asarray(anchor).T)
    visited=connected_spans(walk,anchor[0]);graded=flood(walk,anchor[0],z)
    error=abs(z[idx]-ch.points[:,2])
    require(visited[idx].all() and np.array_equal(graded,walk) and np.array_equal(visited,walk),'Disconnected walking pixels')
    require(np.array_equal(region[idx],np.arange(1,26)) and error.max()<.05,'Anchor district or sole')
    contiguous_regions=sum(np.array_equal(connected_spans(region==n,p),region==n) for n,p in enumerate(anchor,1))
    require(contiguous_regions==25,'Detached region label would toggle AP at a district crossing')
    groups={}
    for name,tri,_,_ in ch.soles:groups.setdefault(name,[]).append(tri)
    groups={name:np.concatenate(q) for name,q in groups.items()}
    def footprint(tri):
        rows=[]
        for ids,cc,xx,yy in grid.pairs(tri):
            use,_=grid.intercept(tri[ids],xx,yy);rows.append(cc[use])
        return np.unique(np.concatenate(rows))
    corridors={};feet={k:footprint(v) for k,v in groups.items() if k.startswith(('Junction.','Road.'))}
    for edge,g in ch.guides.items():
        a,b=map(int,edge.split('_'));cells=np.concatenate([feet['Road.'+edge],feet[f'Junction.{a:02}'],feet[f'Junction.{b:02}']])
        jj,ii=np.divmod(cells,w);j0,j1=jj.min()-1,jj.max()+2;i0,i1=ii.min()-1,ii.max()+2
        local=np.zeros((j1-j0,i1-i0),bool);local[jj-j0,ii-i0]=walk[jj,ii]
        A=(anchor[a-1][0]-j0,anchor[a-1][1]-i0);B=(anchor[b-1][0]-j0,anchor[b-1][1]-i0)
        hh=z[j0:j1,i0:i1]
        forward=flood(local,A,hh)[B];reverse=flood(local,B,hh)[A]
        road=feet['Road.'+edge];labels=set(map(int,np.unique(region.ravel()[road])))-{0}
        require(forward and reverse,f'Interrupted direct road {edge}')
        require(labels<={a,b},f'Unexpected district along {edge}: {labels}')
        corridors[edge]=dict(forward=bool(forward),reverse=bool(reverse),regions=sorted(labels))
    # Independent BVH intersection, using the actual draw triangles. Check every returned foot height.
    support=tree(np.concatenate(list(groups.values())));finish=tree(np.concatenate(ch.soft))
    worst=0.;missing=0;bad=[];maxpoint=None
    for j,i in np.argwhere(walk):
        xx=x+i*step;yy=y+j*step
        base=support.ray_cast((xx,yy,125),(0,0,-1),250)[0]
        if base is None:missing+=1;continue
        visible=finish.ray_cast((xx,yy,base.z+.12501),(0,0,-1),.12503)[0]
        real=max(base.z,visible.z if visible else base.z)
        err=abs(real-float(z[j,i]))
        if err>worst:worst=err;maxpoint=[float(xx),float(yy)]
        if err>=.05 and len(bad)<12:bad.append([int(i),int(j),round(err,5)])
    require(missing==0 and not bad,f'Height differs from visible mesh: {missing} misses, {bad}')
    steps={}
    for name,tri in groups.items():
        if 'blue ice shore stair' not in name and name not in ('18 • river gravel, coursing and site dress',
                '22 • river gravel, coursing and site dress','11 • landmark fabric'):continue
        levels={}
        for ids,cc,xx,yy in grid.pairs(tri):
            inside,zz=grid.intercept(tri[ids],xx,yy)
            for value in np.unique(zz[inside].round(2)):
                hit=inside&(abs(zz-value)<.006)&walk.ravel()[cc]&(abs(z.ravel()[cc]-zz)<.05)
                key=f'{value:.2f}';levels[key]=levels.get(key,0)+int(hit.sum())
        steps[name]=levels
        require(all(v>0 for v in levels.values()),f'Inaccessible auxiliary tread {name}: {levels}')
    lights=json.loads((OUT/'lights.json').read_text('utf8'));byid={q['id']:q for q in ch.fixtures}
    require(len(lights)==len(byid)>=40 and {q['id'] for q in lights}==set(byid),'Physical light inventory')
    require({q['region'] for q in lights}==set(range(1,26)),'Warm light coverage')
    for q in lights:
        X,Y,Z=q['blender']
        require(q==byid.get(q['id']) and q['cocos']==[X,Z,-Y] and .6<=q['intensity']<=1.6,'Invalid light '+q['id'])
    kinds={k:sum(q['kind']==k for q in lights) for k in sorted({q['kind'] for q in lights})}
    require({'brazier','lantern','wall_torch','gallery_hearth','cavern_ember'}<=set(kinds),'Missing fixture type')
    ao=read_gray(OUT/'floor_ao.png');require(int(np.ptp(ao))>=65 and len(np.unique(ao))>=64,'AO is flat')
    manifest=json.loads((ROOT/'Assets/chunks/chunks_manifest.json').read_text('utf8'))
    require(manifest.get('navigation',{}).get('bounds_blender_xy_m')==list(src),'AO/world rectangle in chunk manifest')
    file_names=['walk.bin','region.bin','height.bin','floor_ao.png','lights.json']
    from bake_ch2_nav import audit_walk
    strict=audit_walk(walk,z,grid,ch)
    report=dict(status='FAIL' if failures else 'PASS',runtime_walk_audit=strict,master_sha256=digest(MASTER),
        files_sha256={k:digest(OUT/k) for k in file_names},grid=dict(width=w,height=h,step_m=step,bounds_xy_m=src,radius_m=.22),
        walkable_cells=int(walk.sum()),bfs_8_reachable_cells=int(visited.sum()),bfs_8_anchors=int(visited[idx].sum()),
        height_limited_bfs_anchors=int(graded[idx].sum()),contiguous_regions=contiguous_regions,
        anchor_count=len(anchor),max_anchor_height_error_m=float(error.max()),
        max_visible_height_error_m=worst,max_error_xy_m=maxpoint,height_probes=int(walk.sum()),missing_height_hits=missing,
        directed_road_passes=sum(q['forward']+q['reverse'] for q in corridors.values()),roads=corridors,
        auxiliary_tread_coverage=steps,light_count=len(lights),light_regions=len({q['region'] for q in lights}),light_kinds=kinds,
        floor_ao=dict(width=1024,height=1024,minimum=int(ao.min()),maximum=int(ao.max()),levels=len(np.unique(ao)),
            png_row_zero='north',bounds_xy_m=src),failures=failures)
    (ROOT/'Review/nav_bake_check_report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),'utf8')
    print(report['status'],len(anchor),'stations,',report['directed_road_passes'],'directions,',int(visited.sum()),
          'connected cells,',len(lights),'warm lights',flush=True)
    if failures:raise AssertionError('\n'.join(failures))


if __name__=='__main__':validate()
