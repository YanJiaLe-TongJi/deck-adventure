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
import north_plan as plan
folder=root/'Assets/nodes/town'
data=(folder/'height.bin').read_bytes()
W,H,west,south,pitch=struct.unpack_from('<2i3f',data)
height=np.frombuffer(data,'<f4',offset=20).reshape(H,W)
walk=np.fromfile(folder/'walk.bin','u1',offset=20).reshape(H,W)
def cell(x,y):return round((y-south)/pitch),round((x-west)/pitch)
raw=(folder/'stage.mesh').read_bytes()
material={'town/north_lanes','town/east_paving','town/east_street','town/terrace_lanes','town/ferry_quay','town/grain_road','road/causeway','road/flagstone','setts','road/deep_slate','road/brass_stone','road/ashlars','road/bond'}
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
        if xmax<-20 or xmin>54 or ymax<-4 or ymin>57:continue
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
def near(x,y,z):
    result=[(h,m) for h,m in caps(x,y) if abs(h-z)<.080]
    # On coplanar grid edges, a sample can lie on a shared triangle boundary. Probe an inset.
    if not result:result=[(h,m) for h,m in caps(x+.00009,y-.00012) if abs(h-z)<.080]
    return result
count=0;worst=0
for edge,road in plan.ROADS.items():
    for a,b in zip(road,road[1:]):
        dx=b[0]-a[0];dy=b[1]-a[1];length=math.hypot(dx,dy)
        for t in (.197,.407,.618,.827):
            for offset in (-.44,.013,.38):
                x=a[0]+dx*t+offset*dy/length;y=a[1]+dy*t-offset*dx/length
                j,i=cell(x,y)
                if not walk[j,i]:
                    assert offset!=.013,(edge,x,y,'blocked road')
                    continue
                px=west+i*pitch;py=south+j*pitch;z=height[j,i];hit=near(px,py,z)
                assert hit,(edge,px,py,z,'no visible sole')
                top=max(h for h,m in hit)
                matches=[(h,m) for h,m in hit if top-h<.0035]
                assert len(matches)==1,(edge,px,py,'coincident caps',matches)
                err=abs(top-z);worst=max(worst,err);count+=1
                assert err<.026,(edge,px,py,z,hit)
# Cross each bridge abutment alongside both lanes; compare the actual underlying triangles.
abut=0
for xx in (-.60,18.60):
    for y in np.linspace(31.31,34.66,35):
        for d in (-.0073,.0073):
            hit=near(xx+d,y,4.66)
            assert hit and abs(max(h for h,m in hit)-4.66)<.075,(xx,y,d,hit)
            abut+=1
for x,y in [(8.60,29.03),(8.60,37.72),(14.32,54.52),(24.9,36.29),(-10.10,49.49)]:
    assert not walk[cell(x,y)],('river or occupied solid is walkable',x,y)
assert walk[cell(-6.75,49.49)] and walk[cell(-6.92,51.16)]
print(f'{count} sampled playable centre/shoulder cells, largest navigation-to-visible-floor difference {worst:.4f} m. {abut} bridge-abutment samples, two open gate cells, five river/building exclusions.')

