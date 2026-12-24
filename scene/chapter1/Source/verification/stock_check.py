"""Check the installed Cocos mesh against the installed walk, height and region rasters."""
import json
import math
import struct
import sys
from collections import defaultdict
from pathlib import Path
import numpy as np
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'Source/layout'))
import stock_plan as plan
folder=root/'Assets/nodes/town'
data=(folder/'height.bin').read_bytes()
W,H,west,south,pitch=struct.unpack_from('<2i3f',data)
height=np.frombuffer(data,'<f4',offset=20).reshape(H,W)
walk=np.fromfile(folder/'walk.bin','u1',offset=20).reshape(H,W)
def cell(x,y):return round((y-south)/pitch),round((x-west)/pitch)
raw=(folder/'stage.mesh').read_bytes()
material={'town/east_street','town/east_paving','town/orchard_lane','postwood','nodes/forge/paving','town/terrace_lanes','town/ferry_quay','town/grain_road','road/causeway','road/flagstone','setts','road/deep_slate','road/brass_stone','road/ashlars','road/bond'}
bins=defaultdict(list)
for batch in json.loads((folder/'stage.json').read_text())['batches']:
    mat=batch['material']
    if mat not in material:continue
    n=batch['vertices'];offset=batch['offset']
    v=np.frombuffer(raw,'<f4',n*8,offset).reshape(-1,8)
    ix=np.frombuffer(raw,'<u2',batch['indices'],offset+n*32).reshape(-1,3)
    pts=v[:,[0,2,1]].astype('f8');pts[:,1]*=-1
    for tri in pts[ix]:
        a,b,c=tri;ab=b-a;ac=c-a;den=ab[0]*ac[1]-ab[1]*ac[0]
        if den<=1e-8:continue
        xmin,ymin=tri[:,:2].min(axis=0);xmax,ymax=tri[:,:2].max(axis=0)
        if xmax<12 or xmin>67 or ymax<-42 or ymin>22:continue
        entry=(a,ab,ac,den,mat)
        for i in range(math.floor(xmin),math.floor(xmax)+1):
            for j in range(math.floor(ymin),math.floor(ymax)+1):bins[i,j].append(entry)
def caps(x,y):
    layers=[]
    for a,b,c,den,mat in bins[math.floor(x),math.floor(y)]:
        xx=x-a[0];yy=y-a[1];u=(xx*c[1]-yy*c[0])/den;v=(b[0]*yy-b[1]*xx)/den
        if min(u,v,1-u-v)>1e-8:layers.append((a[2]+u*b[2]+v*c[2],mat))
    return layers
from PIL import Image
tested=0;worst=0
for edge,road in plan.ROADS.items():
    for a,b in zip(road,road[1:]):
        dx=b[0]-a[0];dy=b[1]-a[1];length=math.hypot(dx,dy)
        for t in (.153,.328,.574,.836):
            for side in (-.67,.013,.58):
                x=a[0]+dx*t+side*dy/length;y=a[1]+dy*t-side*dx/length
                j,i=cell(x,y)
                if not walk[j,i]:
                    assert side!=.013,('blocked centre',edge,x,y)
                    continue
                xx=west+i*pitch;yy=south+j*pitch;z=height[j,i]
                hits=[h for h,m in caps(xx,yy) if abs(h-z)<.065]
                assert hits,(edge,xx,yy,z)
                top=max(hits);assert sum(top-h<.0035 for h in hits)==1,('overlapping deck',edge,xx,yy,hits)
                e=abs(top-z);assert e<.012,(edge,xx,yy,top,z);worst=max(worst,e);tested+=1
for cx,start,width,run,z,rise,n in [plan.STAIR,(44.08,1.11,1.46,.36,1.12,.145,3)]:
    for k in range(n):
        for side in (-.31,.09,.32):
            x=cx+side;y=start+(k+.53)*run;expected=z+(k+1)*rise
            c=caps(x,y);assert not any(m=='town/east_street' for h,m in c),(x,y,c)
            assert sum(abs(h-expected)<.004 for h,m in c)==1,(x,y,c)
            j,i=cell(x,y);assert walk[j,i] and abs(height[j,i]-expected)<.004
for y in np.linspace(12.77,14.49,21):
    for x in (38.197,38.203):
        c=[h for h,m in caps(x,y) if abs(h-plan.WARD)<.008]
        assert c and abs(max(c)-plan.WARD)<.002 and sum(abs(h-max(c))<.003 for h in c)==1,(x,y,c)
def elevation(x,y):return next(h for h,m in caps(x,y) if m=='town/east_street')
drop=elevation(58.151,-19.187)-elevation(62.751,-19.187)
assert drop>6.0 and not walk[cell(62.751,-19.187)],drop
print(f'{tested} traversable lane centre/shoulder samples; largest sole error {worst:.4f} m. Eleven physical steps and 42 guard-deck abutment probes passed. Eastern bluff drops {drop:.2f} m.')

