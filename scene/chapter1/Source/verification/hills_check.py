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
import terrace_plan as plan
folder=root/'Assets/nodes/town'
data=(folder/'height.bin').read_bytes()
W,H,west,south,pitch=struct.unpack_from('<2i3f',data)
height=np.frombuffer(data,'<f4',offset=20).reshape(H,W)
walk=np.fromfile(folder/'walk.bin','u1',offset=20).reshape(H,W)
def cell(x,y):return round((y-south)/pitch),round((x-west)/pitch)
raw=(folder/'stage.mesh').read_bytes()
material={'town/terrace_lanes','town/ferry_quay','town/grain_road','road/causeway','road/flagstone','setts','road/deep_slate','road/brass_stone','road/ashlars','road/bond'}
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
        if xmax<-42 or xmin>-8 or ymax<-31 or ymin>18:continue
        entry=(a,ab,ac,den,mat)
        for i in range(math.floor(xmin),math.floor(xmax)+1):
            for j in range(math.floor(ymin),math.floor(ymax)+1):bins[i,j].append(entry)
def caps(x,y):
    layers=[]
    for a,b,c,den,mat in bins[math.floor(x),math.floor(y)]:
        xx=x-a[0];yy=y-a[1];u=(xx*c[1]-yy*c[0])/den;v=(b[0]*yy-b[1]*xx)/den
        if min(u,v,1-u-v)>1e-8:layers.append((a[2]+u*b[2]+v*c[2],mat))
    return layers
count=0;worst=0
for edge,road in plan.ROADS.items():
    for a,b in zip(road,road[1:]):
        vx=b[0]-a[0];vy=b[1]-a[1];length=math.hypot(vx,vy)
        for t in (.113,.303,.511,.733,.879):
            for side in (-.49,.011,.49):
                x=a[0]+t*vx+side*vy/length;y=a[1]+t*vy-side*vx/length
                j,i=cell(x,y)
                if side==.011:assert walk[j,i],('blocked lane',edge,x,y)
                if not walk[j,i]:continue
                # Test at the exact position of the stored foot sample; a tread edge is discontinuous.
                px=west+i*pitch;py=south+j*pitch;z=height[j,i]
                near=[h for h,mat in caps(px,py) if abs(z-h)<.065]
                assert near,('missing walking surface',edge,px,py,z)
                top=max(near)
                # A bridge carries mortar bedding below its stone deck.
                assert sum(top-h<.004 for h in near)==1,('coincident exposed paving',edge,px,py,near)
                err=abs(top-z);assert err<.013,(edge,x,y,z,near);worst=max(worst,err);count+=1
steps=0
for owner,(cx,y0,width,run,lo,rise,n) in plan.STAIRS.items():
    for k in range(n):
        for u in (.173,.422,.789):
            for side in (-.42,.04,.43):
                x=cx+side;y=y0+(k+u)*run;z=lo+(k+1)*rise
                hits=caps(x,y)
                assert not any(m=='town/terrace_lanes' for h,m in hits),(owner,k,'earth under step',hits)
                assert len([h for h,m in hits if abs(h-z)<.016])==1,(owner,k,hits)
                j,i=cell(x,y);assert walk[j,i] and abs(height[j,i]-z)<.003,(owner,k,x,y)
                steps+=1
    for y,h in [(y0-.041,lo),(y0+n*run+.044,lo+n*rise)]:
        hits=[z for z,mat in caps(cx+.022,y) if mat=='town/terrace_lanes'];assert len(hits)==1 and abs(hits[0]-h)<.019,(owner,y,hits)
for x,y,_,_,_ in plan.PADS[:3]:
    assert not walk[cell(x,y)],('house collision',x,y)
for x,y in [(-15.31,-7.47),(-18,-6.9),(-10.08,-8.57)]:
    assert not walk[cell(x,y)],('mill or river collision',x,y)
print(f'{count} exported walking-surface probes on the five river and hillside routes; one matching floor per sample, maximum height discrepancy {worst:.4f} m.')
print(f'{steps} tread samples on two seven-step stairs, four ground-level landings, three solid houses and three mill/river exclusions passed.')

